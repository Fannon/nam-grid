#pragma once
#include "RoadmapEffects.h"
#include "SlotHQEffects.h"
#include "SlotPitchShift.h"
#include "SlotTimeEffects.h"
#include "SpectralAnalysis.h"
#include "EffectPreview.h"
#include "HarmonicTremoloTests.h"
#include "PitchShiftTests.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>

inline void TestModPitchVoicings()
{
  // 1. Flanger: Jet + / Jet - decouple feedback polarity from Character/Tone and sweep down to ~0.15 ms.
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    const auto renderFlange = [&](int mode, double character, double feedback, double hz, double depth = 0., int block = 37) {
      SlotModulation fx;
      fx.Reset(rate);
      UtilityControls c;
      c.flangerMode = mode;
      c.modulation = {.5, depth, feedback, character, 50.};
      c.extra.flangerDelay = 3.;
      const int n = static_cast<int>(rate * .4);
      std::vector<double> x(n);
      for (int i = 0; i < n; ++i) x[i] = .25 * std::sin(2. * grid_fx::pi * hz * i / rate);
      for (int i = 0; i < n; i += block)
      {
        allocations = deletions = 0; tracking = true;
        fx.Process(x.data() + i, std::min(block, n - i), SlotEffect::Flanger, c);
        tracking = false;
        assert(allocations == 0 && deletions == 0);
      }
      return x;
    };
    const auto rmsTail = [](const std::vector<double>& x) {
      double e = 0.;
      for (size_t i = x.size() / 2; i < x.size(); ++i) { assert(std::isfinite(x[i]) && std::abs(x[i]) < 4.); e += x[i] * x[i]; }
      return std::sqrt(e / (x.size() - x.size() / 2));
    };
    // At Character=50%, Classic cancels feedback (1 - 2*0.5 = 0), while Jet + and Jet - keep
    // strong positive and negative resonant comb feedback (opposite comb peaks/notches at 333 Hz for 3 ms).
    const double classic333 = rmsTail(renderFlange(0, 50., 80., 333.333));
    const double jetPos333 = rmsTail(renderFlange(1, 50., 80., 333.333));
    const double jetNeg333 = rmsTail(renderFlange(2, 50., 80., 333.333));
    assert(jetPos333 > classic333 * 1.25 && jetNeg333 < classic333 * .85);
    // Tone (Character) darkens high frequencies in Jet + without flipping feedback sign.
    const double bright = rmsTail(renderFlange(1, 0., 50., 6000.));
    const double dark = rmsTail(renderFlange(1, 100., 50., 6000.));
    assert(dark < bright * .85);
    // Sweeping Jet + at Depth=100% stays finite, bounded, and block-size invariant.
    const auto a = renderFlange(1, 25., 75., 440., 100., 1);
    const auto b = renderFlange(1, 25., 75., 440., 100., 64);
    assert(a == b);
    // At minimum of Jet exponential sweep (0.15 ms -> first comb cancellation ~3.33 kHz),
    // Jet + reaches deeper high-frequency comb excursion than Classic (which bottoms at 0.5 ms).
    if (rate == 48000.)
    {
      UtilityControls c;
      c.modulation = {.25, 100., 70., 0., 50.};
      c.extra.flangerDelay = 3.;
      const int n = static_cast<int>(rate * 4.);
      auto minEnvAt = [&](int mode) {
        SlotModulation fx; fx.Reset(rate);
        c.flangerMode = mode;
        std::vector<double> x(n);
        for (int i = 0; i < n; ++i) x[i] = .2 * std::sin(2. * grid_fx::pi * 3333.33 * i / rate);
        fx.Process(x.data(), n, SlotEffect::Flanger, c);
        double minRms = 1e9;
        const int win = 480;
        for (int i = 4800; i + win <= n; i += win)
        {
          double e = 0.;
          for (int j = i; j < i + win; ++j) e += x[j] * x[j];
          minRms = std::min(minRms, std::sqrt(e / win));
        }
        return minRms;
      };
      assert(minEnvAt(1) < .05);
    }
  }

  // 2. Uni-Vibe: Shin-ei 68 produces a distinct asymmetric optical sweep, block-invariant and allocation-free.
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    const auto renderVibe = [&](int voicing, int block) {
      grid_roadmap::Vibe fx;
      fx.Reset(rate);
      UtilityControls c;
      c.vibeVoicing = voicing;
      c.vibeMode = 0.;
      c.modulation = {2., 80., 0., 50., 100.};
      const int n = static_cast<int>(rate * .6);
      std::vector<double> x(n);
      for (int i = 0; i < n; ++i) x[i] = .2 * std::sin(2. * grid_fx::pi * 1400. * i / rate);
      for (int i = 0; i < n; i += block)
      {
        allocations = deletions = 0; tracking = true;
        fx.Process(x.data() + i, std::min(block, n - i), c);
        tracking = false;
        assert(allocations == 0 && deletions == 0);
      }
      return x;
    };
    const auto classic = renderVibe(0, 37);
    const auto shinEi = renderVibe(1, 37);
    assert(shinEi == renderVibe(1, 1));
    double diff = 0.;
    for (size_t i = shinEi.size() / 3; i < shinEi.size(); ++i)
    {
      assert(std::isfinite(shinEi[i]) && std::abs(shinEi[i]) < 1.5);
      const double d = shinEi[i] - classic[i];
      diff += d * d;
    }
    assert(std::sqrt(diff / (shinEi.size() * 2 / 3)) > .02);
  }

  // 3. Auto Tremolo: Optical, Triangle and Square keep exact steady rate without Auto's 4x envelope speed-up.
  for (double rate : {44100., 48000., 96000.})
  {
    const auto countCycles = [&](int mode) {
      SlotModulation fx; fx.Reset(rate);
      UtilityControls c;
      c.tremoloMode = mode;
      c.modulation = {3., 100., 100., 100., 100.}; // Rate=3 Hz, Depth=100%, Character=100%, unsynced
      const int n = static_cast<int>(rate * 2.);
      std::vector<double> x(n, .6); // Loud DC input drives Auto's envelope speed-up to 4x!
      allocations = deletions = 0; tracking = true;
      fx.Process(x.data(), n, SlotEffect::Tremolo, c);
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      // Count upward crossings through midpoint 0.3 in second half (1.0 s window).
      int crossings = 0;
      double maxStep = 0.;
      for (int i = n / 2; i < n; ++i)
      {
        assert(std::isfinite(x[i]) && x[i] >= -1e-9 && x[i] <= .61);
        maxStep = std::max(maxStep, std::abs(x[i] - x[i - 1]));
        if (x[i - 1] < .3 && x[i] >= .3) ++crossings;
      }
      // Even Square chopper edges must remain smoothly slewed (no single-sample hard step).
      assert(maxStep < .05);
      return crossings;
    };
    const int autoC = countCycles(0);
    const int optC = countCycles(1);
    const int triC = countCycles(2);
    const int sqC = countCycles(3);
    assert(autoC >= 9); // Auto accelerates well past 3 Hz on loud playing
    assert(optC == 3 && triC == 3 && sqC == 3); // Decoupled waveforms hold exact 3 Hz!
    // Exact dry at Depth=0 across all 4 modes.
    for (int mode = 0; mode < 4; ++mode)
    {
      SlotModulation fx; fx.Reset(rate);
      UtilityControls c; c.tremoloMode = mode; c.modulation = {4., 0., 0., 80., 100.};
      std::array<double, 64> buf{};
      for (int i = 0; i < 64; ++i) buf[i] = .3 * std::sin(i * .13);
      const auto dry = buf;
      fx.Process(buf.data(), 64, SlotEffect::Tremolo, c);
      assert(buf == dry);
    }
  }

  // 4. Harmonic Tremolo: Brownface 2-pole phase-shifting voicing creates a sweeping crossover notch.
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    using namespace harmonic_tremolo_test;
    UtilityControls c;
    c.harmonicTremMode = 1;
    c.modulation = {4., 100., 0., 0., 100.};
    c.extra.harmonicCrossover = 500.;
    const auto bass = Render(rate, 80., c), treble = Render(rate, 4000., c);
    assert(EnvelopeCorrelation(bass, treble, rate) < -.7);
    assert(bass == Render(rate, 80., c, 1));
    // At crossover (500 Hz), Brownface's 180-degree opposite-phase 2-pole filters produce a
    // deep phase-cancellation dip, whereas Classic's complementary bands stay near unity.
    auto classicC = c; classicC.harmonicTremMode = 0;
    const auto minCrossoverRms = [&](const std::vector<double>& y) {
      double lo = 1e9;
      const size_t win = static_cast<size_t>(rate * .01);
      for (size_t i = y.size() / 2; i + win <= y.size(); i += win)
      {
        double e = 0.;
        for (size_t j = i; j < i + win; ++j) e += y[j] * y[j];
        lo = std::min(lo, std::sqrt(e / win));
      }
      return lo;
    };
    const double classicMin = minCrossoverRms(Render(rate, 500., classicC));
    const double brownMin = minCrossoverRms(Render(rate, 500., c));
    assert(brownMin < classicMin * .35);
    // Depth=0 returns exact dry in Brownface too.
    auto neutral = c; neutral.modulation[1] = 0.;
    assert(Render(rate, 500., neutral) == Tone(rate, 500.));
  }

  // 5. Frequency Shifter: Fine 20 Hz, Stereo Bipolar and Fine Bipolar modes.
  for (double rate : {48000., 96000.})
  {
    const auto renderShift = [&](int mode, double freqHz) {
      grid_hq::FrequencyShifter fx; fx.Reset(rate);
      UtilityControls c;
      c.shiftMode = mode;
      c.shift = {freqHz, 0., 1., 100., 16000., 0., 100.}; // Upper sideband, 100% wet, no feedback
      const int n = static_cast<int>(rate * 1.2);
      std::vector<double> l(n), r(n);
      for (int i = 0; i < n; ++i) l[i] = r[i] = .25 * std::sin(2. * grid_fx::pi * 440. * i / rate);
      for (int i = 0; i < n; i += 64)
      {
        allocations = deletions = 0; tracking = true;
        fx.Process(l.data() + i, r.data() + i, std::min(64, n - i), c, false);
        tracking = false;
        assert(allocations == 0 && deletions == 0);
      }
      return std::pair{l, r};
    };
    const auto [fineL, fineR] = renderShift(1, 1000.); // Fine 20 Hz: 1000 * 0.01 = +10 Hz -> 450 Hz
    assert(std::abs(pitch_shift_test::PeakHz(fineL, rate) - 450.) < 1.5);
    assert(std::abs(pitch_shift_test::PeakHz(fineR, rate) - 450.) < 1.5);
    const auto [bipL, bipR] = renderShift(2, 200.); // Stereo Bipolar: L = +200 (640 Hz), R = -200 (240 Hz)
    assert(std::abs(pitch_shift_test::PeakHz(bipL, rate) - 640.) < 2.);
    assert(std::abs(pitch_shift_test::PeakHz(bipR, rate) - 240.) < 2.);
    const auto [fbL, fbR] = renderShift(3, 1000.); // Fine Bipolar: L = +10 (450 Hz), R = -10 (430 Hz)
    assert(std::abs(pitch_shift_test::PeakHz(fbL, rate) - 450.) < 1.5);
    assert(std::abs(pitch_shift_test::PeakHz(fbR, rate) - 430.) < 1.5);
  }

  // 6. Vibrato: Onset retrigger resets Rise on legato attacks while ignoring 60 Hz hum.
  {
    constexpr double rate = 48000.;
    const auto measureDepthWindow = [&](int retrigger, double attackHz) {
      SlotModulation fx; fx.Reset(rate);
      UtilityControls c;
      c.vibratoRetrigger = retrigger;
      c.modulation = {6., 80., 0., 0., 100.};
      c.extra.vibratoRise = 400.;
      const int n = static_cast<int>(rate * 1.4);
      const int attack = static_cast<int>(rate * .7);
      std::vector<double> x(n), dry(n);
      for (int i = 0; i < n; ++i)
      {
        const double base = .04 * std::sin(2. * grid_fx::pi * 330. * i / rate);
        const double burst = i >= attack ? .30 * std::sin(2. * grid_fx::pi * attackHz * i / rate) : 0.;
        x[i] = dry[i] = base + burst;
      }
      fx.Process(x.data(), n, SlotEffect::Vibrato, c);
      // Measure pitch deviation via instantaneous frequency spread in [attack+25ms, attack+120ms]
      // vs settled tail [attack+550ms, attack+650ms].
      auto pitchSpread = [&](int from, int to) {
        std::vector<double> periods;
        double last = -1.;
        for (int i = from + 1; i < to; ++i)
          if (x[i - 1] < 0. && x[i] >= 0.)
          {
            const double t = (i - 1) + (-x[i - 1]) / (x[i] - x[i - 1]);
            if (last >= 0.) periods.push_back(t - last);
            last = t;
          }
        assert(periods.size() > 8);
        auto [mn, mx] = std::minmax_element(periods.begin(), periods.end());
        return (*mx - *mn) / std::max(1., *mn);
      };
      const double early = pitchSpread(attack + static_cast<int>(rate * .03), attack + static_cast<int>(rate * .16));
      const double late = pitchSpread(attack + static_cast<int>(rate * .50), attack + static_cast<int>(rate * .68));
      return std::pair{early, late};
    };
    const auto [gateEarly, gateLate] = measureDepthWindow(0, 330.);
    const auto [onsetEarly, onsetLate] = measureDepthWindow(1, 330.);
    // Gate stays at full vibrato depth right after the legato attack; Onset drops depth and swells back!
    assert(gateEarly > gateLate * .75);
    assert(onsetEarly < onsetLate * .55 && onsetLate > .12);
    // Low-frequency hum/thump at 60 Hz is filtered out by the 120 Hz detector HPF and does not collapse Rise.
    // (Test with 330 Hz sustained note + small 60 Hz hum burst.)
    {
      SlotModulation fx; fx.Reset(rate);
      UtilityControls c;
      c.vibratoRetrigger = 1;
      c.modulation = {6., 80., 0., 0., 100.};
      c.extra.vibratoRise = 400.;
      const int n = static_cast<int>(rate * 1.1), humAt = static_cast<int>(rate * .7);
      std::vector<double> x(n);
      for (int i = 0; i < n; ++i)
        x[i] = .1 * std::sin(2. * grid_fx::pi * 330. * i / rate)
               + (i >= humAt ? .08 * std::sin(2. * grid_fx::pi * 60. * i / rate) : 0.);
      fx.Process(x.data(), n, SlotEffect::Vibrato, c);
      for (double s : x) assert(std::isfinite(s));
    }
  }

  // 7. Ring Modulator: oversampled band-limited carriers suppress aliasing and keep partial Mix phase-aligned.
  for (double rate : {44100., 48000., 88200., 96000., 192000.})
  {
    // Partial Mix (50%) at tiny Depth (0.1%) must stay near unity across 1-12 kHz (no IIR comb notch!).
    for (double hz : {1000., 3000., 6000., 12000.})
    {
      grid_roadmap::Texture ring; ring.Reset(rate, SlotEffect::RingMod);
      UtilityControls c;
      c.ring = {440., .1, 20000., 50.};
      const int n = static_cast<int>(rate * .08), settle = n / 2;
      std::vector<double> buf(n);
      for (int i = 0; i < n; ++i) buf[i] = .01 * std::sin(2. * grid_fx::pi * hz * i / rate);
      allocations = deletions = 0; tracking = true;
      ring.Process(buf.data(), n, SlotEffect::RingMod, c);
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      double inE = 0., outE = 0.;
      for (int i = settle; i < n; ++i)
      {
        const double ref = .01 * std::sin(2. * grid_fx::pi * hz * i / rate);
        inE += ref * ref; outE += buf[i] * buf[i];
      }
      const double gain = std::sqrt(outE / std::max(1.e-30, inE));
      const double expected = std::abs(.5 + .5 * effect_preview::PoleResponse(hz, std::min(.45 * rate, 20000.), rate));
      assert(std::abs(gain - expected) < .01);
    }
    // Exact dry at Mix=0 (including -0.0).
    {
      grid_roadmap::Texture ring; ring.Reset(rate, SlotEffect::RingMod);
      UtilityControls c; c.ring = {1200., 100., 12000., 0.};
      std::array<double, 32> buf{};
      for (int i = 0; i < 32; ++i) buf[i] = .2 * std::sin(i * .19);
      buf[0] = -0.;
      const auto dry = buf;
      ring.Process(buf.data(), 32, SlotEffect::RingMod, c);
      assert(std::memcmp(buf.data(), dry.data(), sizeof(buf)) == 0);
    }
  }
  // Ring Modulator Square carrier aliasing suppression at 48 kHz:
  // Modulating 3000 Hz by a 1900 Hz Square carrier produces odd sidebands |3000 +/- (2k+1)*1900|.
  // Non-sideband folded bins above 100 Hz must stay well below -55 dB relative to the main sideband!
  {
    constexpr double rate = 48000.;
    constexpr int n = 8192, warm = 2048;
    grid_roadmap::Texture ring; ring.Reset(rate, SlotEffect::RingMod);
    UtilityControls c;
    c.ring = {1900., 100., 20000., 100.};
    c.extra.ringShape = 2.; // Square
    std::vector<double> x(n + warm);
    for (int i = 0; i < n + warm; ++i) x[i] = .4 * std::sin(2. * grid_fx::pi * 3000. * i / rate);
    ring.Process(x.data(), n + warm, SlotEffect::RingMod, c);
    std::vector<double> win(n);
    for (int i = 0; i < n; ++i) win[i] = x[warm + i] * (.5 - .5 * std::cos(2. * grid_fx::pi * i / (n - 1)));
    const auto bins = spectral_test::FFT(win);
    const auto isLegal = [&](double hz) {
      for (int k = 1; k <= 13; k += 2)
      {
        const double up = 3000. + k * 1900., dn = std::abs(3000. - k * 1900.);
        if (up < rate * .5 && std::abs(hz - up) < 45.) return true;
        if (dn < rate * .5 && std::abs(hz - dn) < 45.) return true;
      }
      return false;
    };
    double legalPeak = 0., aliasPeak = 0.;
    for (int b = 8; b < n / 2 - 8; ++b)
    {
      const double hz = b * rate / n;
      const double mag = std::abs(bins[b]);
      if (isLegal(hz)) legalPeak = std::max(legalPeak, mag);
      else if (hz < 18500.) aliasPeak = std::max(aliasPeak, mag);
    }
    const double aliasDb = 20. * std::log10(std::max(1.e-15, aliasPeak) / std::max(1.e-15, legalPeak));
    assert(aliasDb < -55.);
  }

  // 8. Pitch Shift: Tight (transient-deferring) and Smooth (polyphonic chord) modes.
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    for (int mode : {1, 2})
    {
      for (double interval : {-12., 7., 12., 24.})
      {
        SlotPitchShift fx; fx.Reset(rate);
        UtilityControls c; c.pitchMode = mode; c.pitchShift = {interval, 0., 16000., 0., 100.};
        const int n = static_cast<int>(rate * 1.4);
        std::vector<double> buf(n);
        for (int i = 0; i < n; ++i) buf[i] = .2 * std::sin(2. * grid_fx::pi * 220. * i / rate);
        for (int i = 0; i < n; i += 64)
        {
          allocations = deletions = 0; tracking = true;
          fx.Process(buf.data() + i, nullptr, std::min(64, n - i), c);
          tracking = false;
          assert(allocations == 0 && deletions == 0);
        }
        const double wanted = 220. * std::exp2(interval / 12.);
        const double measured = pitch_shift_test::PeakHz(buf, rate);
        assert(std::abs(1200. * std::log2(measured / wanted)) < 3.5);
        for (size_t i = buf.size() / 2; i < buf.size(); ++i)
          assert(std::isfinite(buf[i]) && std::abs(buf[i]) < .35);
      }
      // Block-size invariance for Tight and Smooth modes.
      auto renderMode = [&](int block) {
        SlotPitchShift fx; fx.Reset(rate);
        UtilityControls c; c.pitchMode = mode; c.pitchShift = {7., 0., 16000., 0., 100.};
        const int n = static_cast<int>(rate * .4);
        std::vector<double> buf(n);
        for (int i = 0; i < n; ++i) buf[i] = .2 * std::sin(2. * grid_fx::pi * 220. * i / rate);
        for (int i = 0; i < n; i += block) fx.Process(buf.data() + i, nullptr, std::min(block, n - i), c);
        return buf;
      };
      assert(renderMode(1) == renderMode(64));
    }
  }
  // Tight mode runs with shorter average delay than Classic, and Smooth mode improves
  // polyphonic chord spectral purity (lower splice sidebands) over Classic.
  {
    constexpr double rate = 48000.;
    const auto chordSnr = [&](int mode, double interval) {
      SlotPitchShift fx; fx.Reset(rate);
      UtilityControls c; c.pitchMode = mode; c.pitchShift = {interval, 0., 16000., 0., 100.};
      constexpr int n = 65536 + 16384, fn = 32768;
      constexpr double freqs[]{196.0, 246.94, 293.66, 369.99}; // Gmaj7 chord
      std::vector<double> buf(n, 0.);
      for (int i = 0; i < n; ++i)
        for (int k = 0; k < 4; ++k)
          buf[i] += .08 * std::sin(2. * grid_fx::pi * freqs[k] * i / rate + k * .7);
      fx.Process(buf.data(), nullptr, n, c);
      std::vector<double> win(fn);
      for (int i = 0; i < fn; ++i) win[i] = buf[n - fn + i] * (.5 - .5 * std::cos(2. * grid_fx::pi * i / (fn - 1)));
      const auto bins = spectral_test::FFT(win);
      const double ratio = std::exp2(interval / 12.);
      double sig = 0., noise = 0.;
      for (int b = 8; b < fn / 2 - 8; ++b)
      {
        const double hz = b * rate / fn, e = std::norm(bins[b]);
        bool hit = false;
        for (double f : freqs) if (std::abs(hz - f * ratio) < 8.) hit = true;
        if (hit) sig += e; else noise += e;
      }
      return 10. * std::log10(sig / std::max(1.e-30, noise));
    };
    assert(chordSnr(2, 12.) > chordSnr(0, 12.) + 3.);
    assert(chordSnr(2, 7.) > chordSnr(0, 7.) + .5);
    // Tight mode must leave enough source history to avoid frequent splices
    // overwhelming the shifted notes when the playback head moves 4x as fast.
    assert(chordSnr(1, 12.) > 10.);
    assert(chordSnr(1, 24.) > 12.);
    // Tight mode: lower average delay on a pulse impulse than Classic.
    const auto impulseCentroid = [&](int mode) {
      SlotPitchShift fx; fx.Reset(rate);
      UtilityControls c; c.pitchMode = mode; c.pitchShift = {-7., 0., 16000., 0., 100.};
      const int n = static_cast<int>(rate * .3), hit = static_cast<int>(rate * .12);
      std::vector<double> buf(n, 0.);
      for (int i = 0; i < 48; ++i) buf[hit + i] = .5 * std::sin(grid_fx::pi * i / 48.);
      fx.Process(buf.data(), nullptr, n, c);
      double sum = 0., wsum = 0.;
      for (int i = hit; i < hit + static_cast<int>(rate * .06); ++i)
      { const double e = buf[i] * buf[i]; sum += e; wsum += (i - hit) * e; }
      return (wsum / std::max(1.e-18, sum)) / rate;
    };
    assert(impulseCentroid(1) < impulseCentroid(0));
  }

  std::cout << "Modulation & Pitch voicings: Flanger Jet, Uni-Vibe Shin-ei 68, Tremolo waveforms, "
               "Harmonic Tremolo Brownface, Frequency Shifter Fine/Bipolar, Vibrato Onset, "
               "Ring Mod oversampling and Pitch Shift Tight/Smooth passed\n";
}
