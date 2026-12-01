#pragma once
#include "RoadmapEffects.h"
#include "SlotUtility.h"

void TestTier1Review()
{
  constexpr double rate = 48000.;
  for (int mode : {0, 1})
  {
    grid_roadmap::Limiter limiter;
    limiter.Reset(rate);
    UtilityControls c; c.limiter = {0., 10.}; c.limiterMode = mode;
    std::vector<double> audio(96000, .95);
    limiter.Process(audio.data(), nullptr, int(audio.size()), c);
    assert(std::abs(audio.back() - .95) < 1.e-5); // below Ceiling stays below threshold
  }
  {
    grid_roadmap::Limiter clipper;
    clipper.Reset(rate);
    UtilityControls c; c.limiter = {0., 10.}; c.limiterMode = 1; c.limiterClip = 100.;
    std::vector<double> audio(96000, 1.1);
    clipper.Process(audio.data(), nullptr, int(audio.size()), c);
    assert(std::abs(audio.back() - grid_roadmap::Limiter::SoftClip(1.1, 1.)) < 1.e-5);
    std::fill(audio.begin(), audio.end(), 2.);
    clipper.Process(audio.data(), nullptr, int(audio.size()), c);
    assert(clipper.Reduction() > 5.5);
    assert(audio.back() > .99 && audio.back() <= 1. + 1.e-12);
  }
  {
    pitch_shift::Grains moving, fixed;
    moving.Reset(rate); fixed.Reset(rate);
    moving.Compact(.01); fixed.Compact(.01);
    for (int i = 0; i < 1000; ++i)
    {
      moving.Tick(i * .0001, 0., 1., false);
      fixed.Tick(i * .0001, 0., 1., false);
    }
    moving.Compact(.011); // shift playback on the next sample, before any splice
    const auto a = moving.Tick(.1, 0., 1., false), b = fixed.Tick(.1, 0., 1., false);
    assert(std::abs((b[0] - a[0]) - .0048) < 1.e-10);
  }
  for (double duty : {99.1, 99.5, 99.9, 100.})
  {
    grid_roadmap::Capture stutter;
    stutter.Reset(rate);
    UtilityControls c; c.stutter = {100., duty, 20., 100.}; c.extra.stutterHold = 1.;
    std::vector<double> audio(24000);
    for (int i = 0; i < int(audio.size()); ++i)
      audio[i] = .2 * std::sin(2. * grid_fx::pi * 25. * i / rate);
    stutter.Process(audio.data(), nullptr, int(audio.size()), SlotEffect::Stutter, c);
    double peak = 0.;
    for (int i = int(.33 * rate); i < int(.36 * rate); ++i) peak = std::max(peak, std::abs(audio[i]));
    assert(peak > .19); // partial duty does not blend two opposite-phase reads throughout the slice
  }
  for (int mode : {3, 5})
  {
    SlotEnvelopeFilter filter;
    filter.Reset(rate);
    UtilityControls c; c.filterMode = mode; c.cutoff = 1000.; c.resonance = 4.;
    std::vector<double> audio(24000);
    const auto excite = [&] {
      for (int i = 0; i < int(audio.size()); ++i)
        audio[i] = .2 * std::sin(2. * grid_fx::pi * 700. * i / rate);
      filter.Process(audio.data(), int(audio.size()), c);
    };
    excite();
    c.filterMode = 0;
    excite(); // keep input playing until the outgoing mode has stopped ticking
    std::fill(audio.begin(), audio.end(), 0.);
    filter.Process(audio.data(), int(audio.size()), c);
    c.filterMode = mode;
    std::fill(audio.begin(), audio.end(), 0.);
    filter.Process(audio.data(), int(audio.size()), c);
    for (double sample : audio) assert(std::abs(sample) < 1.e-12);
  }
  {
    const auto level = [&](double drive, double balance, double input) {
      grid_roadmap::Rotary rotary;
      rotary.Reset(rate);
      UtilityControls c; c.rotary = {.8, 6., 0., 1., drive, 0., 100.}; c.extra.rotaryBalance = balance;
      std::vector<double> audio(192000);
      for (int i = 0; i < int(audio.size()); ++i)
        audio[i] = input * std::sin(2. * grid_fx::pi * 800. * i / rate);
      rotary.Process(audio.data(), nullptr, int(audio.size()), c);
      double energy = 0.;
      for (int i = 48000; i < int(audio.size()); ++i) energy += audio[i] * audio[i];
      return energy / (audio.size() - 48000);
    };
    const double inputPower = .01 * .01 * .5;
    const double crossoverPower = (level(0., -100., .01) + level(0., 100., .01)) / inputPower;
    assert(crossoverPower < .8);
    assert(level(18., -100., .8) > level(6., -100., .8)); // drive cannot lower the saturated output ceiling
  }
  std::cout << "Tier 1 review: ceiling, single clipping, GR, continuous delay, near-full duty, cold mode re-entry and rotary power/drive passed\n";
}
