#pragma once
#include "SlotOperations.h"

inline void TestMeteringTransparency()
{
  for (const auto effect : {SlotEffect::ToneEQ, SlotEffect::CabinetIR, SlotEffect::SmoothComp, SlotEffect::NoisePrint,
                            SlotEffect::LoFiTape, SlotEffect::OutboardChannel, SlotEffect::FrequencyShifter, SlotEffect::Limiter})
  {
    SlotConfig config;
    config.effect = effect;
    NAMStage reference, hidden;
    auto prepare = [&]() {
      auto prepared = PrepareSlot(config, 48000., 128);
      if (effect == SlotEffect::CabinetIR)
        prepared.dsp->ir = std::make_unique<AdaptiveIR>(AdaptiveIR::IRData{{1.f}, 48000.}, 48000., 128);
      return std::move(prepared.dsp);
    };
    reference.Publish(prepare());
    hidden.Publish(prepare());
    reference.ResetStopped(48000., 128);
    hidden.ResetStopped(48000., 128);
    SignalCapture capture;
    hidden.AttachCapture(&capture);
    hidden.EnableMetering(false);
    for (int block = 0; block < 80; ++block)
    {
      const int frames = block % 2 ? 37 : 128;
      std::array<double, 128> l{}, r{};
      for (int i = 0; i < frames; ++i)
      {
        l[i] = .3 * std::sin((block * 128 + i) * .071);
        r[i] = .2 * std::cos((block * 128 + i) * .053);
      }
      auto hiddenL = l, hiddenR = r;
      UtilityControls controls;
      controls.shift[0] = block < 40 ? 110. : -220.;
      allocations = deletions = 0;
      tracking = true;
      reference.Process(l.data(), frames, true, 0., 0., {}, {}, controls, r.data());
      hidden.Process(hiddenL.data(), frames, true, 0., 0., {}, {}, controls, hiddenR.data());
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      assert(l == hiddenL && r == hiddenR);
      assert(hidden.TakeMeter().frames == 0 && capture.count == 0);
    }
    hidden.EnableMetering(true);
    std::array<double, 37> l{}, r{};
    hidden.Process(l.data(), 37, true, 0., 0., {}, {}, {}, r.data());
    assert(hidden.TakeMeter().frames == 37);
    if (ShowsSignalSpectrum(effect)) assert(capture.count == 37);
    hidden.EnableMetering(false);
    assert(hidden.TakeMeter().frames == 0);
  }
  // A peak on either channel is compared with the driven ceiling. A quiet
  // callback cannot clear an earlier crossing before the meter bin is taken.
  for (int mode : {0, 1})
  {
    SlotConfig config;
    config.effect = SlotEffect::Limiter;
    NAMStage stage;
    stage.Publish(std::move(PrepareSlot(config, 48000., 128).dsp));
    stage.ResetStopped(48000., 128);
    UtilityControls controls;
    controls.limiter = {-6., 75.};
    controls.limiterMode = mode;
    controls.extra.limiterInput = 6.;
    const auto feed = [&](double rightPeak, bool enabled = true) {
      std::array<double, 128> left{}, right{};
      right.fill(rightPeak);
      stage.Process(left.data(), 128, enabled, 0., 0., {}, {}, controls, right.data());
    };
    feed(.12);
    assert(!stage.TakeMeter().ceilingCrossed);
    feed(.37);
    feed(0.);
    assert(stage.TakeMeter().ceilingCrossed);
    feed(0.);
    assert(!stage.TakeMeter().ceilingCrossed);
    feed(.8, false);
    assert(!stage.TakeMeter().ceilingCrossed);
  }
  std::cout << "Editor metering: exact audio, no hidden capture/allocation, clean restart passed\n";
}
