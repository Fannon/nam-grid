#pragma once
#include "PitchShiftTests.h"
#include "SlotPitchShift.h"
#include "SlotGuitarEffects.h"
#include "SlotUtility.h"
#include "SlotTimeEffects.h"
#include "SlotCreativeDelays.h"
#include "SlotHQEffects.h"
#include "SlotDefaults.h"
#include "dsp/airwindows/outboard/BussColors4.h"

inline void TestTier3DSPPolish()
{
  // 1. Pitch Shift: 16 ms match radius tracks low E / Drop B within 3 cents,
  //    and High Cut operates post-shift instead of double-filtering in the pre-filter.
  {
    for (double hz : {82.4069, 61.7354})
      for (double interval : {-12., 12.})
      {
        const auto audio = pitch_shift_test::Render(48000., hz, interval);
        const double wanted = hz * std::exp2(interval / 12.);
        const double measured = pitch_shift_test::PeakHz(audio, 48000.);
        const double cents = 1200. * std::log2(measured / wanted);
        assert(std::abs(cents) < 3.);
      }
    SlotPitchShift fx; fx.Reset(48000.);
    UtilityControls c; c.pitchShift = {-12., 0., 1500., 0., 100.};
    double power = 0.;
    constexpr int total = 48000;
    for (int i = 0; i < total; ++i)
    {
      double x = .2 * std::sin(2. * grid_fx::pi * 2400. * i / 48000.);
      fx.Process(&x, nullptr, 1, c);
      if (i >= total / 2) power += x * x;
    }
    // 2400 Hz shifted -12 st becomes 1200 Hz (below 1500 Hz HighCut); decoupled
    // anti-alias pre-filter (~19.2 kHz) passes 2400 Hz cleanly instead of cutting it -16 dB.
    assert(std::sqrt(power / (total / 2)) > .075);
  }

  // 2. Wah: 5 ms Position smoothing responds crisply on step automation, and ADAA1
  //    inductor saturation compresses loud resonant peaks relative to small signals.
  {
    const auto renderRms = [](double amp) {
      SlotWah wah; wah.Reset(48000.);
      UtilityControls c; c.wah = {50., 5., 50., 100., 0.};
      constexpr double hz = 920.; // Near geometric center at Position=50, Range=50.
      double power = 0.;
      for (int i = 0; i < 12000; ++i)
      {
        double x = amp * std::sin(2. * grid_fx::pi * hz * i / 48000.);
        wah.Process(&x, 1, c);
        if (i >= 6000) power += x * x;
      }
      return std::sqrt(power / 6000.) / amp;
    };
    const double smallGain = renderRms(.001);
    const double hotGain = renderRms(.8);
    assert(smallGain > .85 && hotGain < smallGain * .9);

    SlotWah stepWah; stepWah.Reset(48000.);
    UtilityControls c; c.wah = {0., 4., 0., 100., 0.};
    constexpr double toeHz = 1700.;
    for (int i = 0; i < 4800; ++i)
    {
      double x = .01 * std::sin(2. * grid_fx::pi * toeHz * i / 48000.);
      stepWah.Process(&x, 1, c);
    }
    c.wah[0] = 100.;
    double earlyPower = 0., midPower = 0., settledPower = 0.;
    for (int i = 0; i < 4800; ++i)
    {
      double x = .01 * std::sin(2. * grid_fx::pi * toeHz * i / 48000.);
      stepWah.Process(&x, 1, c);
      if (i >= 480 && i < 960) earlyPower += x * x;     // 10..20 ms after pedal stomp
      if (i >= 960 && i < 1440) midPower += x * x;      // 20..30 ms after pedal stomp
      if (i >= 4320) settledPower += x * x;             // 90..100 ms settled
    }
    // With 5 ms Position smoothing, 10..20 ms is >45% (vs <18% at 20 ms) and 20..30 ms is >85% of settled.
    const double settledRms = std::sqrt(settledPower / 480.);
    assert(std::sqrt(earlyPower / 480.) > .45 * settledRms);
    assert(std::sqrt(midPower / 480.) > .85 * settledRms);
  }

  // 3. TubeBoost: level-following grid-bias keeps even harmonics strong at +24 dB Drive.
  {
    auto measureSecondHarmonic = [](double driveDb, double biasPct, double amp) {
      SlotTubeBoost tube; tube.Reset(48000.);
      UtilityControls c; c.tube = {driveDb, biasPct, 100., 0.}; c.extra.tubeHighCut = 20000.;
      double sum = 0., s2 = 0., c2 = 0.;
      constexpr int total = 24000, start = 12000;
      for (int i = 0; i < total; ++i)
      {
        const double dry = amp * std::sin(2. * grid_fx::pi * 1000. * i / 48000.);
        double wet = dry;
        tube.Process(&wet, &dry, 1, c, {});
        if (i >= start)
        {
          const double angle = 4. * grid_fx::pi * 1000. * i / 48000.;
          s2 += wet * std::sin(angle);
          c2 += wet * std::cos(angle);
          sum += wet;
        }
      }
      assert(std::abs(sum / (total - start)) < 1.e-4);
      return 2. * std::hypot(s2, c2) / (total - start);
    };
    assert(measureSecondHarmonic(24., 0., .35) < 1.e-4);
    assert(measureSecondHarmonic(24., 100., .35) > .02);
  }

  // 4. AnalogDelay, TapeDelay, MultiHeadDelay: 60/70 Hz HPF sits inside the feedback
  //    loop so sub-bass (40 Hz) repeats decay faster than midrange (1000 Hz) repeats.
  {
    const auto decayRatio = [](SlotEffect effect, double hz) {
      UtilityControls c;
      c.delay = {50., 75., 12000., 100., 100.};
      c.delayMotion = 0.;
      if (effect == SlotEffect::MultiHeadDelay) c.tapeHeads = 3; // single full tap at 1.0x Delay Time
      SlotDelay delay; SlotMultiHeadDelay multi;
      delay.Reset(48000.); multi.Reset(48000.);
      const int burst = 960; // 20 ms tone burst
      std::vector<double> buf(static_cast<size_t>(48000 * .4), 0.);
      for (int i = 0; i < burst; ++i) buf[i] = .4 * std::sin(2. * grid_fx::pi * hz * i / 48000.);
      if (effect == SlotEffect::MultiHeadDelay)
        multi.Process(buf.data(), nullptr, static_cast<int>(buf.size()), c);
      else
        delay.Process(buf.data(), static_cast<int>(buf.size()), effect, c);
      auto windowRms = [&](int startMs, int lenMs) {
        double p = 0.;
        const int a = startMs * 48, b = (startMs + lenMs) * 48;
        for (int i = a; i < b; ++i) { assert(std::isfinite(buf[i]) && std::abs(buf[i]) < 2.); p += buf[i] * buf[i]; }
        return std::sqrt(p / (b - a));
      };
      const double rep1 = windowRms(50, 20);
      const double rep4 = windowRms(200, 20);
      assert(rep1 > 1.e-4);
      return rep4 / rep1;
    };
    for (auto effect : {SlotEffect::AnalogDelay, SlotEffect::TapeDelay, SlotEffect::MultiHeadDelay})
    {
      const double lowDecay = decayRatio(effect, 40.);
      const double midDecay = decayRatio(effect, 1000.);
      assert(lowDecay < midDecay * .6);
    }
  }

  // 5. ConsoleColour (BussColors4): post-stage clamps above pi/2 to avoid cosine wavefolding
  //    in both stereo Tick() and TickMono().
  {
    airwindows_outboard::BussColors4::Core core, monoCore;
    core.Reset(44100.);
    monoCore.Reset(44100.);
    const std::array<double, 4> ctrl{1. / 7., 1., .5, 1.}; // Rock desk, full Input
    core.Set(ctrl);
    monoCore.Set(ctrl);
    // Align 33 Rock FIR tap signs at t=33 so convolution drives |inputSample| past pi/2 (~2.79).
    static constexpr const char* signs = "+-+-+-+-+-+-+-+-+-+----------+-+-";
    for (int i = 0; i < 33; ++i)
    {
      double l = signs[32 - i] == '+' ? 10. : -10., r = l, m = l;
      core.Tick(l, r);
      monoCore.TickMono(m);
      assert(std::isfinite(l) && l == m);
    }
    double l = 10., r = 10., m = 10.;
    core.Tick(l, r);
    monoCore.TickMono(m);
    assert(std::isfinite(l) && l == m && l > 2.5);
  }

  // 6. Shimmer: mono processing (r == nullptr) matches identical stereo left channel while
  //    skipping tank 1, and crossGain smoothing stays continuous.
  {
    grid_hq::Shimmer mono, stereo;
    mono.Reset(48000.); stereo.Reset(48000.);
    UtilityControls c; c.shimmer = {50., 4., 5000., 60., 70., 30., 12.};
    constexpr int frames = 4096;
    std::vector<double> mL(frames), sL(frames), sR(frames);
    for (int i = 0; i < frames; ++i)
      mL[i] = sL[i] = sR[i] = .25 * std::sin(2. * grid_fx::pi * 220. * i / 48000.);
    mono.Process(mL.data(), nullptr, frames, c);
    stereo.Process(sL.data(), sR.data(), frames, c);
    for (int i = 0; i < frames; ++i)
      assert(std::isfinite(mL[i]) && std::abs(mL[i] - sL[i]) < 1.e-12);
  }

  // 7. SlotDefaults: tightened Chorus default delay (11 ms) and full-notch UniVibe Mix (100%).
  {
    const auto chorus = SlotDefaultValues(SlotEffect::Chorus);
    assert(chorus[17 + uChorusDelay] == 11.);
    const auto vibe = SlotDefaultValues(SlotEffect::UniVibe);
    assert(vibe[17 + uModMix] == 100.);
  }

  // 8. PR #208 review regressions:
  //    (a) PitchShift unison <-> shifted transitions stay continuous with 8 kHz content at 16 kHz High Cut;
  //    (b) Analog/Tape Echo enter ADAA continuously when Character leaves 0;
  //    (c) PitchShift::Grains::Match stays strictly within playable bounds [2, MaxDelay - 1] under bursts + noise.
  {
    SlotPitchShift fx; fx.Reset(48000.);
    UtilityControls c; c.pitchShift = {0., 0., 16000., 0., 100.};
    auto tone8k = [](int idx) { return .5 * std::sin(2. * grid_fx::pi * 8000. * idx / 48000. + .3); };
    int idx = 0;
    for (; idx < 24000; ++idx) { double x = tone8k(idx); fx.Process(&x, nullptr, 1, c); }
    c.pitchShift[0] = 12.;
    double firstLeave = tone8k(idx);
    fx.Process(&firstLeave, nullptr, 1, c);
    assert(std::abs(firstLeave - tone8k(idx)) < .002); // Old post-filter step departed dry by ~0.116.
    ++idx;
    for (int k = 0; k < 9600; ++k, ++idx) { double x = tone8k(idx); fx.Process(&x, nullptr, 1, c); }
    c.pitchShift[0] = 0.;
    const int fadeSamples = static_cast<int>(.02 * 48000.) + 16;
    const int fadeLen = static_cast<int>(.02 * 48000.);
    double prevRes = 0., maxEndResJump = 0.;
    for (int k = 0; k < fadeSamples; ++k, ++idx)
    {
      const double dry = tone8k(idx);
      double y = dry;
      fx.Process(&y, nullptr, 1, c);
      const double res = y - dry;
      if (k >= fadeLen - 4) maxEndResJump = std::max(maxEndResJump, std::abs(res - prevRes));
      prevRes = res;
    }
    assert(maxEndResJump < .004); // Old post-filter cutoff step jumped ~0.100 at final fade sample.

    for (auto effect : {SlotEffect::AnalogDelay, SlotEffect::TapeDelay})
    {
      SlotDelay d0, d1;
      d0.Reset(48000.); d1.Reset(48000.);
      UtilityControls dc0, dc1;
      dc0.delay = dc1.delay = {50., 0., 12000., 0., 100.};
      dc0.delayMotion = dc1.delayMotion = 0.;
      for (int i = 0; i < 24000; ++i)
      {
        double a = .1 * std::sin(2. * grid_fx::pi * 8000. * i / 48000. + .3), b = a;
        d0.Process(&a, 1, effect, dc0);
        d1.Process(&b, 1, effect, dc1);
      }
      dc1.delay[3] = 1.; // Character 0 -> 1%
      double a = .1 * std::sin(2. * grid_fx::pi * 8000. * 24000 / 48000. + .3), b = a;
      d0.Process(&a, 1, effect, dc0);
      d1.Process(&b, 1, effect, dc1);
      assert(std::abs(b - a) < 1.e-4); // Without soft entry, 0.5-sample ADAA shift jumped >0.030.
    }

    pitch_shift::Grains grains; grains.Reset(48000.);
    uint32_t rng = 0x12345678u;
    for (int i = 0; i < 96000; ++i)
    {
      rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
      const double noise = (static_cast<double>(rng & 0xffffu) / 32768. - 1.) * .04;
      const double burst = std::exp(-static_cast<double>(i % 8000) / 1600.)
                         * .25 * std::sin(2. * grid_fx::pi * 61.7354 * i / 48000.);
      const double x = burst + noise;
      grains.Tick(x, x, .5, false);
      const double nextDelay = grains.NextDelay();
      assert(nextDelay >= 2. && nextDelay <= grains.MaxDelay() - 1.);
    }
  }

  std::cout << "Tier 3 DSP polish: pitch match/filter, wah, tube grid bias, delay feedback HPF/ADAA, console clamp, shimmer mono & defaults passed\n";
}
