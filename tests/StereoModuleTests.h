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
        left[i] -= dry[i];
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
    SlotStereoModule mono;
    mono.Reset(rate);
    double sample = .125;
    mono.Process(&sample, nullptr, 1, {});
    assert(sample == .125);
  }
}
