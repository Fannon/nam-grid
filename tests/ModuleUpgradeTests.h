#pragma once
#include "SlotOutboard.h"
#include "RoadmapEffects.h"

// Steady-state quiet sine gain of Console EQ, in dB.
static double ConsoleEQGain(const std::array<double, 7>& eq, double hz, double level = 1.e-3,
                            int bassRange = 0, double bassLowFreq = 120., int factor = 0)
{
  constexpr double rate = 48000.;
  SlotOutboard strip; strip.Reset(rate, SlotEffect::ConsoleEQ, factor);
  UtilityControls c; c.consoleEQ = eq;
  c.consoleBassRange = bassRange; c.consoleBassLowFreq = bassLowFreq;
  const int n = 48000;
  std::vector<double> x(n);
  for (int i = 0; i < n; ++i) x[i] = level * std::sin(2. * grid_fx::pi * hz * i / rate);
  const auto dry = x;
  strip.Process(x.data(), nullptr, n, c);
  double in = 0., out = 0.;
  for (int i = n / 2; i < n; ++i) { in += dry[i] * dry[i]; out += x[i] * x[i]; }
  return 10. * std::log10(out / in);
}

void TestConsoleEQCalibration()
{
  // Each knob's decibels are the quiet-signal change. The CStrip2 band split this
  // replaces gave about +10 dB for +6 on every band and left Bass near 30 Hz.
  assert(std::abs(ConsoleEQGain({6., 6., 6., 4750., 300., 100., 0.}, 1000.) - 6.) < .05);
  assert(std::abs(ConsoleEQGain({-6., -6., -6., 4750., 300., 100., 0.}, 1000.) + 6.) < .05);
  // Bass and Treble are shelves at their labelled corners.
  assert(ConsoleEQGain({0., 0., 6., 4750., 300., 100., 0.}, 50.) > 5.5);
  assert(ConsoleEQGain({0., 0., 6., 4750., 300., 100., 0.}, 5000.) < .3);
  const double atCorner = ConsoleEQGain({0., 0., 6., 4750., 300., 100., 0.}, 300.);
  assert(atCorner > 3. && atCorner < 5.);
  assert(ConsoleEQGain({0., 0., 6., 4750., 1000., 100., 0.}, 300.) > atCorner + 1.);
  assert(ConsoleEQGain({6., 0., 0., 2000., 300., 100., 0.}, 15000.) > 5.2);
  assert(ConsoleEQGain({6., 0., 0., 2000., 300., 100., 0.}, 100.) < .3);
  // Mid peaks between the corners.
  assert(ConsoleEQGain({0., 6., 0., 4750., 300., 100., 0.}, 1200.) > 5.);
  assert(ConsoleEQGain({0., 6., 0., 4750., 300., 100., 0.}, 60.) < 1.5);
  // Louder notes still saturate a boosted band: less gain than on quiet ones.
  assert(ConsoleEQGain({0., 6., 0., 4750., 300., 100., 0.}, 1200., .5) < ConsoleEQGain({0., 6., 0., 4750., 300., 100., 0.}, 1200.) - .5);
  // Classic Bass Range puts the bass shelf at 30..1600 Hz instead of 300..16000 Hz.
  assert(ConsoleEQGain({0., 0., 6., 4750., 300., 100., 0.}, 50., 1.e-3, 1, 100.) > 4.5);
  assert(ConsoleEQGain({0., 0., 6., 4750., 300., 100., 0.}, 500., 1.e-3, 1, 100.) < .6);
  // Clamping bassHz <= trebleHz avoids phase inversion when Bass freq exceeds Treble freq.
  assert(ConsoleEQGain({0., 6., 0., 2000., 6000., 100., 0.}, 2000.) > -1.);
  // Low cut step ramps smoothly across control updates without single-sample jumps.
  {
    SlotOutboard lc; lc.Reset(48000., SlotEffect::ConsoleEQ);
    UtilityControls uc; uc.consoleEQ = {0., 0., 0., 4750., 300., 100., 0.};
    std::array<double, 512> warm{}; warm.fill(.2);
    lc.Process(warm.data(), nullptr, 512, uc);
    uc.consoleEQ[6] = 100.;
    std::array<double, 64> jump{}; jump.fill(.2);
    lc.Process(jump.data(), nullptr, 64, uc);
    double maxStep = 0.;
    for (size_t i = 1; i < jump.size(); ++i) maxStep = std::max(maxStep, std::abs(jump[i] - jump[i - 1]));
    assert(maxStep < .05);
  }
  // 2x halfband oversampling suppresses nonlinear band aliasing (folded 3rd harmonic of 10 kHz) at 48 kHz.
  {
    constexpr double rate = 48000.;
    constexpr int bin = 1707, count = 8192, foldedThird = count - 3 * bin;
    auto foldedAliasDB = [&](int factor) {
      SlotOutboard strip; strip.Reset(rate, SlotEffect::ConsoleEQ, factor);
      UtilityControls c; c.consoleEQ = {6., 3., 6., 4750., 300., 100., 0.};
      const int total = 4 * count;
      std::vector<double> x(total);
      for (int i = 0; i < total; ++i) x[i] = .8 * std::sin(2. * grid_fx::pi * bin * i / count);
      strip.Process(x.data(), nullptr, total, c);
      double s = 0., co = 0.;
      for (int i = total - count; i < total; ++i)
      {
        const double v = x[i], ph = 2. * grid_fx::pi * foldedThird * i / count;
        s += v * std::sin(ph); co += v * std::cos(ph);
      }
      return 20. * std::log10(std::max(1.e-12, 2. * std::hypot(s, co) / count));
    };
    assert(foldedAliasDB(2) < foldedAliasDB(1) - 35.);
  }
}

void TestEnvelopeFilterControls()
{
  constexpr double rate = 48000.;
  // Applied cutoff after a held note of the given peak level, then after `tail` seconds of silence.
  const auto sweep = [&](UtilityControls c, double peak, double tail = 0.) {
    SlotEnvelopeFilter f; f.Reset(rate);
    std::vector<double> x(static_cast<size_t>(.3 * rate));
    for (size_t i = 0; i < x.size(); ++i) x[i] = peak * std::sin(2. * grid_fx::pi * 220. * i / rate);
    f.Process(x.data(), static_cast<int>(x.size()), c);
    std::vector<double> silence(static_cast<size_t>(tail * rate));
    if (!silence.empty()) f.Process(silence.data(), static_cast<int>(silence.size()), c);
    return f.AppliedCutoff();
  };
  UtilityControls c; c.cutoff = 500.; c.resonance = .7; c.envelope = 2.;
  // Up (released) and Down sweeps from the resting cutoff.
  assert(sweep(c, .5) > 1900.);
  auto down = c; down.extra.filterDown = 1.;
  assert(sweep(down, .5) < 130.);
  // Sensitivity: -30 dBFS peaks barely move the filter until Sensitivity is raised.
  auto sensitive = c; sensitive.extra.filterSensitivity = 18.;
  assert(sweep(c, .03) < 650. && sweep(sensitive, .03) > 1700.);
  // Decay holds the sweep open after the note stops.
  auto slow = c; slow.extra.filterDecay = 1000.;
  auto fast = c; fast.extra.filterDecay = 20.;
  assert(sweep(slow, .5, .2) > 1200. && sweep(fast, .5, .2) < 520.);
  // Band-pass gains Q above 1, like an SVF band output: a resting sine at the cutoff.
  const auto level = [&](UtilityControls u, double hz) {
    SlotEnvelopeFilter f; f.Reset(rate);
    std::vector<double> x(static_cast<size_t>(rate));
    for (size_t i = 0; i < x.size(); ++i) x[i] = 1.e-3 * std::sin(2. * grid_fx::pi * hz * i / rate);
    const auto dry = x;
    f.Process(x.data(), static_cast<int>(x.size()), u);
    double in = 0., out = 0.;
    for (size_t i = x.size() / 2; i < x.size(); ++i) { in += dry[i] * dry[i]; out += x[i] * x[i]; }
    return 10. * std::log10(out / in);
  };
  UtilityControls band; band.filterMode = 2; band.cutoff = 1000.; band.resonance = 3.; band.envelope = 0.;
  assert(std::abs(level(band, 1000.) - 20. * std::log10(3.)) < .3);
  // Mix 0 with Output is exactly the dry signal scaled by Output.
  auto dryOnly = band; dryOnly.extra.filterMix = 0.; dryOnly.extra.filterOutput = -6.;
  assert(std::abs(level(dryOnly, 3000.) + 6.) < .01);
}

void TestRingCarrierLfo()
{
  constexpr double rate = 48000.;
  // Instantaneous carrier frequency from zero crossings of a ring-modulated DC input.
  const auto carrier = [&](UtilityControls c, double seconds) {
    grid_roadmap::Texture ring; ring.Reset(rate);
    std::vector<double> x(static_cast<size_t>(seconds * rate), .5);
    ring.Process(x.data(), static_cast<int>(x.size()), SlotEffect::RingMod, c);
    std::vector<std::pair<double, double>> hz; // (time, frequency)
    double last = -1.;
    for (size_t i = 1; i < x.size(); ++i)
      if (x[i - 1] < 0. && x[i] >= 0.)
      {
        const double t = (i - 1 + x[i - 1] / (x[i - 1] - x[i])) / rate;
        if (last >= 0.) hz.push_back({t, 1. / (t - last)});
        last = t;
      }
    return hz;
  };
  UtilityControls c; c.ring = {400., 100., 20000., 100.}; c.extra.ringLfoRate = 1.;
  const auto range = [](const std::vector<std::pair<double, double>>& hz) {
    double low = 1.e9, high = 0.;
    for (const auto& [t, f] : hz) if (t > .1) { low = std::min(low, f); high = std::max(high, f); }
    return high / low;
  };
  // Sweep 0 holds the carrier; full Sweep covers two octaves either way.
  assert(range(carrier(c, 2.)) < 1.01);
  auto swept = c; swept.extra.ringSweep = 100.;
  assert(range(carrier(swept, 2.)) > 12.);
  // Tempo sync: a quarter note at 120 BPM repeats the sweep every 0.5 s.
  auto synced = swept; synced.sync = true; synced.tempo = 120.; synced.division = 5; synced.extra.ringLfoRate = .05;
  const auto hz = carrier(synced, 2.);
  const auto at = [&](double t) {
    for (const auto& [time, f] : hz) if (time >= t) return f;
    return 0.;
  };
  assert(std::abs(at(1.1) / at(1.6) - 1.) < .05 && std::abs(at(1.225) / at(1.1) - 1.) > .3);
  // Output scales the whole ring path after Mix; 0 dB leaves it untouched.
  const auto render = [&](UtilityControls u) {
    grid_roadmap::Texture ring; ring.Reset(rate);
    std::vector<double> x(4800);
    for (size_t i = 0; i < x.size(); ++i) x[i] = .3 * std::sin(2. * grid_fx::pi * 220. * i / rate);
    ring.Process(x.data(), static_cast<int>(x.size()), SlotEffect::RingMod, u);
    return x;
  };
  auto quieter = c; quieter.extra.ringOutput = -6.;
  const auto plain = render(c), trimmed = render(quieter);
  for (size_t i = 0; i < plain.size(); ++i) assert(std::abs(trimmed[i] - plain[i] * std::pow(10., -.3)) < 1.e-12);
}

void TestVolumePedal()
{
  constexpr double rate = 48000.;
  std::array<double, 6> v{100., 0., -60., 0., 20., 11.};
  // Audio taper by default: position squared, so -12 dB at half travel; heel mutes.
  assert(SlotVolumePedal::Gain(1., v) == 1. && SlotVolumePedal::Gain(0., v) == 0.);
  assert(std::abs(20. * std::log10(SlotVolumePedal::Gain(.5, v)) + 12.04) < .01);
  auto linear = v; linear[1] = -50.;
  assert(std::abs(SlotVolumePedal::Gain(.5, linear) - .5) < 1.e-12);
  auto range = v; range[2] = -6.; range[3] = 6.;
  assert(std::abs(20. * std::log10(SlotVolumePedal::Gain(0., range)) + 6.) < 1.e-9);
  assert(std::abs(20. * std::log10(SlotVolumePedal::Gain(1., range)) - 6.) < 1.e-9);
  // The insertion default passes audio exactly; a MIDI position overrides Position
  // and glides there with Smoothing as its time constant.
  SlotVolumePedal pedal; pedal.Reset(rate);
  UtilityControls c; c.extra.volumePedal = v;
  std::vector<double> x(4800, .5);
  pedal.Process(x.data(), static_cast<int>(x.size()), c);
  for (double s : x) assert(s == .5);
  c.midiPedal = 0.;
  std::fill(x.begin(), x.end(), 1.);
  pedal.Process(x.data(), static_cast<int>(x.size()), c);
  assert(std::abs(x[959] - std::exp(-1.)) < .01); // 20 ms = 960 samples.
  assert(std::abs(x.back() - std::exp(-5.)) < .001 && pedal.Position() == 0.);
}
