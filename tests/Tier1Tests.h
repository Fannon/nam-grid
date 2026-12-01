#pragma once
#include "RoadmapEffects.h"
#include "SlotUtility.h"
#include "dsp/StateVariableFilter.h"
#include <complex>

namespace tier1_tests
{
inline double Tone(const std::vector<double>& audio, double hz, double rate)
{
  std::complex<double> sum{};
  for (size_t i = audio.size() / 2; i < audio.size(); ++i)
    sum += audio[i] * std::polar(1., -2. * grid_fx::pi * hz * i / rate);
  return 4. * std::abs(sum) / audio.size();
}
inline void OctaverAndCrusher(double rate)
{
  UtilityControls c;
  grid_roadmap::Octaver octave;
  octave.Reset(rate);
  c.octaver = {0., 100., 0., 5000., 0.};
  c.extra.octTrackingFilter = 80.;
  std::vector<double> audio(static_cast<size_t>(rate));
  for (size_t i = 0; i < audio.size(); ++i)
    audio[i] = .2 * std::sin(2. * grid_fx::pi * 3000. * i / rate);
  octave.Process(audio.data(), nullptr, int(audio.size()), c);
  assert(Tone(audio, 1500., rate) > .05); // upper notes survive a low tracking cutoff
  std::fill(audio.begin(), audio.end(), 0.);
  octave.Process(audio.data(), nullptr, int(audio.size()), c);
  assert(std::abs(audio.back()) < 1.e-8); // muted divide-down cells leave no DC

  for (int mode = 1; mode < 3; ++mode)
  {
    grid_roadmap::Texture crusher;
    crusher.Reset(rate);
    c = {}; c.crusher = {3., 48000., 12000., 100., 0.}; c.crushMode = mode;
    for (size_t i = 0; i < audio.size(); ++i)
      audio[i] = .03 * std::sin(2. * grid_fx::pi * 220. * i / rate);
    crusher.Process(audio.data(), int(audio.size()), SlotEffect::Bitcrusher, c);
    assert(Tone(audio, 220., rate) > .005); // sustain below a linear quantizer's first step
  }
}
inline void CapturesAndDoubler(double rate)
{
  grid_roadmap::Capture stutter;
  stutter.Reset(rate);
  UtilityControls c;
  c.stutter = {20., 100., 5., 100.}; c.extra.stutterHold = 1.;
  std::vector<double> audio(static_cast<size_t>(rate), 1.);
  stutter.Process(audio.data(), nullptr, int(audio.size()), SlotEffect::Stutter, c);
  for (size_t i = audio.size() / 2; i < audio.size(); ++i)
    assert(std::abs(audio[i] - 1.) < 1.e-9); // full duty has no gate dip
  grid_roadmap::Capture freeze;
  freeze.Reset(rate);
  c = {}; c.freeze = {0., 100., 10., 12000., 100.}; c.extra.freezeAttack = 5.;
  std::fill(audio.begin(), audio.end(), 1.);
  freeze.Process(audio.data(), nullptr, int(audio.size()), SlotEffect::Freeze, c);
  c.freeze[0] = 1.;
  std::fill(audio.begin(), audio.end(), 1.);
  freeze.Process(audio.data(), nullptr, int(audio.size()), SlotEffect::Freeze, c);
  assert(std::abs(audio.back() - 1.) < 1.e-8); // captured DC is removed from the pad

  grid_roadmap::Doubler doubler;
  doubler.Reset(rate);
  c = {}; c.doubler = {9., 12., 100., 100., 0.};
  std::vector<double> left(4800), right(4800);
  left[0] = right[0] = 1.;
  doubler.Process(left.data(), right.data(), int(left.size()), c);
  const auto onset = [&](const auto& channel) {
    for (size_t i = 0; i < channel.size(); ++i)
      if (std::abs(channel[i]) > 1.e-5) return i / rate;
    return 1.;
  };
  assert(onset(left) < .02 && std::abs(onset(left) - onset(right)) > .005);
}
inline void FilterSweep(double rate)
{
  SlotEnvelopeFilter filter;
  filter.Reset(rate);
  grid_filter::StateVariable reference;
  UtilityControls c;
  c.envelope = 0.; c.resonance = .7;
  const double smoothing = std::exp(-1. / (.005 * rate));
  double cutoff = 2500., energy = 0., error = 0.;
  for (int i = 0; i < 20000; ++i)
  {
    c.cutoff = 400. + 7000. * (.5 + .5 * std::sin(i * .003));
    cutoff = std::abs(cutoff - c.cutoff) < 1.e-7 ? c.cutoff : c.cutoff + smoothing * (cutoff - c.cutoff);
    const double input = .1 * std::sin(i * .15);
    const double expected = reference.Tick(input, std::tan(grid_fx::pi * std::min(cutoff, .4 * rate) / rate), 1. / .7).low;
    double processed = input;
    filter.Process(&processed, 1, c);
    energy += expected * expected;
    error += (processed - expected) * (processed - expected);
  }
  assert(std::sqrt(error / energy) < 1.e-10);
}
inline void LimiterSpectrum()
{
  constexpr double rate = 48000., hz = 10001.953125;
  grid_roadmap::Limiter limiter;
  limiter.Reset(rate);
  UtilityControls c;
  c.extra.limiterInput = 12.; c.limiterClip = 100.;
  std::vector<double> audio(65536);
  for (size_t i = 0; i < audio.size(); ++i)
    audio[i] = .8 * std::sin(2. * grid_fx::pi * hz * i / rate);
  limiter.Process(audio.data(), nullptr, int(audio.size()), c);
  const double folded = Tone(audio, rate - 3. * hz, rate) / Tone(audio, hz, rate);
  assert(folded < .001); // folded third below -60 dBc on the driven coherent tone
}
inline void DrumStereo()
{
  constexpr double rate = 48000., drumHz = .584;
  grid_roadmap::Rotary rotary;
  rotary.Reset(rate);
  UtilityControls c;
  c.rotary = {.8, 6., 0., 1., 0., 100., 100.}; c.extra.rotaryBalance = -100.;
  const int count = int(rate * 4. / drumHz);
  std::vector<double> left(count, 1.), right(count, 1.);
  rotary.Process(left.data(), right.data(), count, c);
  std::complex<double> a{}, b{};
  for (int i = count / 2; i < count; ++i)
  {
    const auto phase = std::polar(1., -2. * grid_fx::pi * drumHz * i / rate);
    a += left[i] * phase; b += right[i] * phase;
  }
  assert(std::abs(std::arg(b / a) - grid_fx::pi * .5) < .01);
}
}

void TestTier1Upgrades()
{
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    tier1_tests::OctaverAndCrusher(rate);
    tier1_tests::CapturesAndDoubler(rate);
    tier1_tests::FilterSweep(rate);
  }
  tier1_tests::DrumStereo();
  tier1_tests::LimiterSpectrum();
  // Replacing the biquads must preserve recovery after one malformed sample.
  SlotEnvelopeFilter recovering;
  recovering.Reset(48000.);
  UtilityControls c;
  double malformed = std::numeric_limits<double>::quiet_NaN();
  recovering.Process(&malformed, 1, c);
  for (int i = 0; i < 128; ++i)
  {
    double sample = .1 * std::sin(i * .15);
    recovering.Process(&sample, 1, c);
    assert(std::isfinite(sample));
  }
  std::cout << "Tier 1: octave tracking, low-bit sustain, seamless full-duty Stutter, pad DC, tight Doubler, moving filter and drum quadrature passed\n";
}
