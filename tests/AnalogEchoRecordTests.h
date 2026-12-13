#pragma once
#include "ExpandedDelay.h"
#include "SpectralAnalysis.h"
#include <cassert>
#include <iostream>

namespace analog_echo_test
{

constexpr int kRate = 48000;

inline double AnalogSweep(double frequency, double outputHz)
{
  SlotDelay delay;
  delay.Reset(kRate);
  UtilityControls c;
  c.delay = {600., 0., 5000., 0., 100.};
  c.delayMotion = 0.;
  constexpr int start = 3 * kRate / 4, window = kRate / 50;
  std::array<double, window> audio{};
  constexpr int measured = start + 9 * window;
  for (int i = 0; i < measured + window; ++i)
  {
    double sample = .02 * std::sin(2. * grid_fx::pi * frequency * i / kRate);
    if (i >= start) c.delay[0] = 600. - 2000. * (i - start) / kRate;
    delay.Process(&sample, 1, SlotEffect::AnalogDelay, c);
    if (i >= measured) audio[i - measured] = sample;
  }
  const int bin = static_cast<int>(outputHz * window / kRate);
  return spectral_test::ToneAmplitude(audio, bin) / .02;
}

inline double BBDProbe(double high)
{
  constexpr int block = 128, measurement = 24000;
  constexpr double note = 330.;
  std::vector<double> audio(3 * kRate);
  for (int i = 0; i < static_cast<int>(audio.size()); ++i)
    audio[i] = .05 * std::sin(2. * grid_fx::pi * note * i / kRate)
      + high * std::sin(2. * grid_fx::pi * 9000. * i / kRate);
  SlotExpandedDelay delay;
  delay.Reset(kRate, block, SlotEffect::BucketBrigade);
  UtilityControls c;
  c.delay = {800., 0., 5000., 25., 100.};
  c.delayMotion = 0.;
  c.expandedDelay[uBBDVoice - uSpaceHeads] = 1.;
  for (int i = 0; i < static_cast<int>(audio.size()); i += block)
    delay.Process(audio.data() + i, nullptr, std::min<int>(block, static_cast<int>(audio.size()) - i), c, false);
  return spectral_test::ToneAmplitude(std::span(audio).last(measurement), note * measurement / kRate);
}

} // namespace analog_echo_test

inline void TestAnalogEchoRecordBandwidth()
{
  // Decrease Time by 2 ms/ms to play the recorded tone at triple speed.
  // At 48 kHz, the 54 kHz image of 18 kHz folds back to 6 kHz.
  const double folded = analog_echo_test::AnalogSweep(18000., 6000.);
  const double inBand = analog_echo_test::AnalogSweep(1000., 3000.);
  std::cout << "Analog Echo folded gain " << folded << ", in-band gain " << inBand << '\n';
  assert(folded < .26 && inBand > .7);
}

inline void TestBBDRecordBandwidth()
{
  // A strong 9 kHz signal is above the clock bandwidth at 800 ms. It
  // should affect the sustained 330 Hz note less than in an unfiltered compander.
  const double reference = analog_echo_test::BBDProbe(0.);
  const double ratio = analog_echo_test::BBDProbe(.2) / reference;
  std::cout << "Bucket Brigade 330 Hz gain ratio with upper tone " << ratio << '\n';
  assert(reference > .043 && reference < .052);
  assert(ratio > .5);
}
