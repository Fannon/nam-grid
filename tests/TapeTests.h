#pragma once

#include "SlotTimeEffects.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <vector>

namespace tape_test
{
inline UtilityControls Patch(double drive = 0., double bump = 25., double mix = 100., double output = 0.,
                             double wow = 0., double flutter = 0., int headroom = 0)
{
  UtilityControls c;
  c.tape = {drive, bump, mix, output};
  c.tapeWow = wow;
  c.tapeFlutter = flutter;
  c.tapeHeadroom = headroom;
  return c;
}

inline std::vector<double> Render(double rate, UtilityControls c, double seconds = 1., double amplitude = .125,
                                  double hz = 1000.)
{
  SlotTape tape;
  tape.Reset(rate);
  std::vector<double> audio(static_cast<size_t>(rate * seconds));
  for (size_t i = 0; i < audio.size(); ++i)
    audio[i] = amplitude * std::sin(2. * grid_fx::pi * hz * i / rate);
  tape.Process(audio.data(), static_cast<int>(audio.size()), c);
  return audio;
}

inline double RMS(const std::vector<double>& audio)
{
  double sum = 0.;
  const size_t from = audio.size() / 2;
  for (size_t i = from; i < audio.size(); ++i) sum += audio[i] * audio[i];
  return std::sqrt(sum / static_cast<double>(audio.size() - from));
}

inline double DB(double x) { return 20. * std::log10(std::max(1.e-12, std::fabs(x))); }

inline double Amplitude(double rate, UtilityControls c, double hz, double amplitude)
{
  const auto audio = Render(rate, c, .5, amplitude, hz);
  const size_t from = audio.size() / 2, count = audio.size() - from;
  double re = 0., im = 0.;
  for (size_t i = 0; i < count; ++i)
  {
    const double phase = 2. * grid_fx::pi * hz * static_cast<double>(from + i) / rate;
    re += audio[from + i] * std::cos(phase);
    im += audio[from + i] * std::sin(phase);
  }
  return 2. * std::sqrt(re * re + im * im) / static_cast<double>(count);
}

inline double Harmonic3(const std::vector<double>& audio, double rate, double hz)
{
  // Project the settled second half onto the fundamental and third harmonic.
  const size_t from = audio.size() / 2, count = audio.size() - from;
  const auto project = [&](double f) {
    double re = 0., im = 0.;
    for (size_t i = 0; i < count; ++i)
    {
      const double phase = 2. * grid_fx::pi * f * static_cast<double>(from + i) / rate;
      re += audio[from + i] * std::cos(phase);
      im += audio[from + i] * std::sin(phase);
    }
    return std::sqrt(re * re + im * im) / static_cast<double>(count);
  };
  return project(3. * hz) / std::max(1.e-12, project(hz));
}
} // namespace tape_test

void TestTape()
{
  using namespace tape_test;
  constexpr double rate = 48000.;
  constexpr double reference = .125; // -18 dBFS peak sine.

  // Drive 0 dB with the insertion defaults stays at bypass level.
  {
    const double level = DB(Amplitude(rate, Patch(), 1000., reference) / reference);
    std::cerr << "Tape Drive 0 dB level " << level << " dB\n";
    assert(std::abs(level) < .5);
  }

  // Bump adds low end, Drive adds harmonics and compresses, and the two do not cancel.
  {
    const double none = Amplitude(rate, Patch(0., 0.), 60., .05);
    const double some = Amplitude(rate, Patch(0., 25.), 60., .05);
    const double more = Amplitude(rate, Patch(0., 100.), 60., .05);
    std::cerr << "Tape bump 0/25/100% at 60 Hz: " << DB(none) << ' ' << DB(some) << ' ' << DB(more) << " dB\n";
    assert(DB(some) > DB(none) + .2 && DB(more) > DB(some) + .2);
    const double bumpRatio = (more - none) / (some - none);
    assert(bumpRatio > 1.8 && bumpRatio < 2.2);

    const auto clean = Render(rate, Patch(0.), 1., .125, 1000.);
    const auto driven = Render(rate, Patch(12.), 1., .125, 1000.);
    const double cleanHarmonic = Harmonic3(clean, rate, 1000.), drivenHarmonic = Harmonic3(driven, rate, 1000.);
    std::cout << "Tape third harmonic clean/driven: " << DB(cleanHarmonic) << ' ' << DB(drivenHarmonic) << " dB\n";
    assert(drivenHarmonic > cleanHarmonic * 2.);
  }

  // Wow and Flutter add deterministic motion without changing unity level.
  {
    const auto still = Render(rate, Patch(0., 25., 100., 0., 0., 0.), 1., .125, 440.);
    const auto moving = Render(rate, Patch(0., 25., 100., 0., 100., 100.), 1., .125, 440.);
    const auto again = Render(rate, Patch(0., 25., 100., 0., 100., 100.), 1., .125, 440.);
    assert(moving == again);
    double difference = 0.;
    for (size_t i = moving.size() / 2; i < moving.size(); ++i) difference += std::abs(moving[i] - still[i]);
    assert(difference > 1.);
    assert(std::abs(DB(RMS(moving) / RMS(still))) < .5);
  }

  // With motion off, neither the wet signal nor partial Mix incurs a transport delay.
  for (const double mix : {50., 100.})
  {
    SlotTape tape;
    tape.Reset(rate, 1); // Use the native reference to isolate the transport from FIR phase.
    const auto controls = Patch(0., 25., mix);
    std::array<double, 2048> silence{};
    tape.Process(silence.data(), static_cast<int>(silence.size()), controls);
    double impulse = .1;
    tape.Process(&impulse, 1, controls);
    assert(impulse > .001);
  }

  // Mix 0 is exactly dry even with hot Drive and Bump.
  {
    std::array<double, 512> input{}, output{};
    for (size_t i = 0; i < input.size(); ++i) input[i] = .3 * std::sin(i * .07) + .1 * std::cos(i * .013);
    SlotTape tape;
    tape.Reset(rate);
    output = input;
    tape.Process(output.data(), static_cast<int>(output.size()), Patch(12., 80., 0., 0.));
    assert(output == input);
  }

  // Guitar headroom saturates guitar-level playing more than Studio and stays near unity.
  {
    const auto studio = Render(rate, Patch(0., 25., 100., 0., 0., 0., 0.), 1., .125, 1000.);
    const auto guitar = Render(rate, Patch(0., 25., 100., 0., 0., 0., 1), 1., .125, 1000.);
    assert(Harmonic3(guitar, rate, 1000.) > 2. * Harmonic3(studio, rate, 1000.));
    const double ratio = RMS(guitar) / RMS(studio);
    std::cout << "Tape guitar/studio level " << ratio << '\n';
    assert(ratio > .65 && ratio < 1.1);
  }

  // Every supported rate stays finite and deterministic.
  for (double hz : {44100., 48000., 96000., 192000.})
  {
    SlotTape first, second;
    first.Reset(hz); second.Reset(hz);
    std::vector<double> a(2048), b(2048);
    for (size_t i = 0; i < a.size(); ++i) a[i] = b[i] = .4 * std::sin(2. * grid_fx::pi * 5000. * i / hz);
    first.Process(a.data(), static_cast<int>(a.size()), Patch(12., 70., 100., 0., 60., 40.));
    second.Process(b.data(), static_cast<int>(b.size()), Patch(12., 70., 100., 0., 60., 40.));
    assert(a == b);
    for (double sample : a) assert(std::isfinite(sample) && std::abs(sample) < 16.);
  }
}
