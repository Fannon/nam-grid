#pragma once
#include "SlotStereoModule.h"

void TestStereoModule()
{
  for (const int rate : {44100, 48000, 96000, 192000})
  {
    const auto render = [rate](UtilityControls c, double frequency, int block, double rightGain) {
      SlotStereoModule stage;
      stage.Reset(rate);
      std::vector<double> left(rate / 4), right(left.size());
      for (int i = 0; i < int(left.size()); ++i)
      {
        left[i] = .25 * std::sin(2. * grid_fx::pi * frequency * i / rate);
        right[i] = rightGain * left[i];
      }
      const auto dry = left;
      const int before = allocations, freed = deletions;
      tracking = true;
      for (int i = 0; i < int(left.size()); i += block)
        stage.Process(left.data() + i, right.data() + i, std::min(block, int(left.size()) - i), c);
      tracking = false;
      assert(allocations == before && deletions == freed);
      for (size_t i = 0; i < left.size(); ++i)
      {
        assert(std::abs(left[i] + right[i] - (1. + rightGain) * dry[i]) < 1.e-14);
        if (c.extra.stereo[5] == 0.) assert(left[i] == dry[i] && right[i] == rightGain * dry[i]);
        // Pure side input cancels the reflections. Measure its output
        // directly, and measure only the added reflections for mono input.
        if (rightGain != -1.) left[i] -= dry[i];
      }
      return left;
    };
    const auto energy = [](const auto& signal) {
      double sum = 0.;
      for (size_t i = signal.size() / 2; i < signal.size(); ++i) sum += signal[i] * signal[i];
      return sum / signal.size();
    };
    UtilityControls c;
    const auto wide = render(c, 2400., 128, 1.);
    assert(energy(wide) > 1.e-6);
    assert(render(c, 2400., 37, 1.) == wide);
    assert(energy(render(c, 80., 128, 1.)) < .01 * energy(wide));
    c.extra.stereo[3] = 100.;
    const auto distant = render(c, 2400., 128, 1.);
    assert(distant != wide);
    for (int i = 0; i < rate / 100; ++i) assert(distant[i] == 0.);
    c.extra.stereo[5] = 0.;
    render(c, 1200., 61, -.25);
    // With no mid, Width should attenuate or boost only the selected band.
    c.extra.stereo[5] = 100.;
    const double center = energy(render(c, 2400., 61, -1.));
    const double bass = energy(render(c, 80., 61, -1.));
    c.extra.stereo[2] = 0.;
    assert(energy(render(c, 2400., 61, -1.)) < .02 * center);
    assert(std::abs(energy(render(c, 80., 61, -1.)) / bass - 1.) < .04);
    c.extra.stereo[2] = 200.;
    assert(energy(render(c, 2400., 61, -1.)) > 3.9 * center);

    // A mono lane may return to stereo without a reset. Reflections, side
    // filter decay and control ramps must match an equal-channel feed.
    SlotStereoModule switched, reference;
    switched.Reset(rate);
    reference.Reset(rate);
    for (int i = 0; i < rate / 20; ++i)
    {
      const bool monoBlock = i >= 31 && i < rate / 100;
      if (i == 45) c.extra.stereo[3] = 5.;
      double l = .2 * std::sin(i * .15), r = monoBlock ? l : -.4 * l;
      double a = l, b = r;
      switched.Process(&l, monoBlock ? nullptr : &r, 1, c);
      reference.Process(&a, &b, 1, c);
      if (!monoBlock) assert(l == a && r == b);
    }
    SlotStereoModule mono;
    mono.Reset(rate);
    double sample = .125;
    mono.Process(&sample, nullptr, 1, {});
    assert(sample == .125);
  }
}
