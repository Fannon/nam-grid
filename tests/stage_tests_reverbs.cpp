#include "StageTestHarness.h"
#include "ReverbDelayCandidatesTests.h"
#include "CosmicEchoTests.h"
#include "GranulatorTests.h"
#include "SpringTankTests.h"
#include "DSPInvariantsTests.h"

static void TestBassDecay()
{
  constexpr int rate = 48000;
  for (auto effect : {SlotEffect::RoomReverb, SlotEffect::HallReverb})
  {
    const auto lateBass = [effect](double percent) {
      SlotReverb tank;
      tank.Reset(rate, effect);
      UtilityControls c;
      c.reverb = {3., 100., 8000., 0., 100.};
      c.reverbMotion = c.reverbHighPass = 0.;
      if (effect == SlotEffect::HallReverb) c.extra.hallBassDecay = percent;
      else c.extra.roomBassDecay = percent;
      std::vector<double> signal(2 * rate);
      for (int i = 0; i < rate / 2; ++i)
        signal[i] = .2 * std::sin(2. * grid_fx::pi * 80. * i / rate);
      tank.Process(signal.data(), nullptr, int(signal.size()), c);
      double sum = 0.;
      for (int i = rate; i < 2 * rate; ++i) sum += signal[i] * signal[i];
      return sum;
    };
    const auto tight = lateBass(20.), longTail = lateBass(100.);
    assert(tight > 0. && longTail > 10. * tight);
  }
}

static void TestCachedDelayTaps()
{
  // 1. BasicPlateTank: sample-rate drop followed directly by Tick, or Configure(-1.),
  // must never read stale 96 kHz taps past the shrunk 44.1 kHz rings.
  auto checkPlate = [](auto& tank, auto& fresh) {
    tank.Reset(96000.);
    tank.Configure(1.5, 2.0, 6000., 0.2);
    for (int i = 0; i < 64; ++i)
    {
      const auto y = tank.Tick({i == 0 ? 1. : 0., i == 0 ? -1. : 0.});
      assert(std::isfinite(y[0]) && std::isfinite(y[1]));
    }

    // Direct Tick after a rate drop without Configure must stay in-bounds, finite, and silent on zero input.
    tank.Reset(44100.);
    assert((tank.Tick({0., 0.}) == grid_reverb::Stereo{0., 0.}));
    const auto afterDrop = tank.Tick({.5, -.5});
    assert(std::isfinite(afterDrop[0]) && std::isfinite(afterDrop[1]));

    // Passing -1. to Configure after a rate drop must still refresh taps (no -1. sentinel collision).
    tank.Reset(96000.);
    tank.Configure(1.5, 2.0, 6000., 0.2);
    tank.Reset(44100.);
    tank.Configure(-1., 2.0, 6000., 0.2);
    const auto afterNegSize = tank.Tick({.5, -.5});
    assert(std::isfinite(afterNegSize[0]) && std::isfinite(afterNegSize[1]));

    // Re-configuring with the same size after a rate drop must match a fresh 44.1 kHz tank bit-for-bit.
    tank.Reset(96000.);
    tank.Configure(1.5, 2.0, 6000., 0.2);
    tank.Reset(44100.);
    tank.Configure(1.5, 2.0, 6000., 0.2);
    fresh.Reset(44100.);
    fresh.Configure(1.5, 2.0, 6000., 0.2);
    for (int i = 0; i < 256; ++i)
    {
      const grid_reverb::Stereo in{i == 0 ? 1. : 0., i == 0 ? -.5 : 0.};
      assert(tank.Tick(in) == fresh.Tick(in));
    }
  };
  {
    grid_reverb::PlateTank tank, fresh;
    checkPlate(tank, fresh);
  }
  {
    grid_reverb::DensePlateTank tank, fresh;
    checkPlate(tank, fresh);
  }

  // 2. MovingDelay: steady fast path, <0.25 vs >=0.25 steps, 1-arg/2-arg handoff,
  // Clipped() latching after steady reads, and small-ring Read<Cubic> edges.
  {
    grid_reverb::MovingDelay delay;
    delay.Reset(1000., .05); // 40 ms fade = 40 samples; ring ~58 samples.
    for (int i = 1; i <= 32; ++i) delay.Push(static_cast<double>(i));
    const double initial = delay.Read(5.5);
    assert(std::abs(initial - 27.5) < 1e-12 && !delay.Clipped());

    // Steady fast path (samples == mTo) and sub-0.25 change keep the latched position.
    delay.Push(33.);
    assert(std::abs(delay.Read(5.5) - 28.5) < 1e-12);
    delay.Push(34.);
    assert(std::abs(delay.Read(5.6) - 29.5) < 1e-12);
    assert(!delay.Clipped());

    // 2-arg Read moves base delay by >= 0.25; once crossfaded, 1-arg Read sees the new base.
    for (int i = 0; i < 60; ++i)
    {
      delay.Push(35. + i);
      const double y = delay.Read(12.25, 0.);
      assert(std::isfinite(y));
    }
    const double handoff = delay.Read(12.25);
    // Ring last pushed 94.; 12.25 samples back is 95 - 12.25 = 82.75.
    assert(std::abs(handoff - 82.75) < 1e-9 && !delay.Clipped());

    // Out-of-range read after steady fast-path must still latch Clipped().
    const double oob = delay.Read(1e9);
    assert(std::isfinite(oob) && delay.Clipped());
    delay.Clear();
    assert(!delay.Clipped());

    // Cubic modulated reads at boundary delays on a minimal ring stay finite and exact.
    grid_reverb::MovingDelay tiny;
    tiny.Reset(100., .001);
    for (int i = 1; i <= 16; ++i) tiny.Push(static_cast<double>(i));
    const double c1 = tiny.Read<grid_reverb::MovingDelay::Interpolation::Cubic>(2., 0.);
    const double c2 = tiny.Read<grid_reverb::MovingDelay::Interpolation::Cubic>(1.5, 0.);
    const double c3 = tiny.Read<grid_reverb::MovingDelay::Interpolation::Cubic>(8., 1.);
    assert(std::isfinite(c1) && std::isfinite(c2) && std::isfinite(c3));
  }

  // 3. SlotSpring: rate drop 96 -> 44.1 kHz matches fresh instance, and tiny rate stays safe.
  {
    SlotSpring spring, fresh;
    UtilityControls c;
    c.spring = {2.5, 0., 50., 100., 0.};
    c.extra.springTank = 0.;
    spring.Reset(96000.);
    std::array<double, 256> l1{}, r1{}, l2{}, r2{};
    l1[0] = 1.; r1[0] = -.5;
    spring.Process(l1.data(), r1.data(), 256, c);
    spring.Reset(44100.);
    fresh.Reset(44100.);
    l1 = {}; r1 = {}; l1[0] = 1.; r1[0] = -.5;
    l2 = l1; r2 = r1;
    spring.Process(l1.data(), r1.data(), 256, c);
    fresh.Process(l2.data(), r2.data(), 256, c);
    assert(l1 == l2 && r1 == r2);

    spring.Reset(1.);
    std::array<double, 8> tinyL{1.}, tinyR{-1.};
    spring.Process(tinyL.data(), tinyR.data(), 8, c);
    for (int i = 0; i < 8; ++i)
      assert(std::isfinite(tinyL[i]) && std::isfinite(tinyR[i]));
  }

  // 4. CloudTank: zero-motion steady 1-arg path and motion toggle stay finite and unclipped.
  {
    grid_reverb::CloudTank cloud;
    cloud.Reset(48000.);
    cloud.Configure(1.0, 3.0, 8000., 0.0);
    double energy = 0.;
    for (int i = 0; i < 4096; ++i)
    {
      const auto y = cloud.Tick({i == 0 ? 1. : 0., i == 0 ? -.5 : 0.});
      assert(std::isfinite(y[0]) && std::isfinite(y[1]));
      energy += y[0] * y[0] + y[1] * y[1];
    }
    assert(energy > 1e-4 && !cloud.Clipped());
    cloud.Configure(1.0, 3.0, 8000., 0.5);
    for (int i = 0; i < 256; ++i)
    {
      const auto y = cloud.Tick({0., 0.});
      assert(std::isfinite(y[0]) && std::isfinite(y[1]));
    }
    cloud.Configure(1.0, 3.0, 8000., 0.0);
    for (int i = 0; i < 256; ++i)
    {
      const auto y = cloud.Tick({0., 0.});
      assert(std::isfinite(y[0]) && std::isfinite(y[1]));
    }
    assert(!cloud.Clipped());
  }
}

std::vector<StageCase> StageCasesReverbs()
{
  return {
    {"bass-decay", "reverbs", TestBassDecay},
    {"cached-delay-taps", "reverbs", TestCachedDelayTaps},
    {"reverb-delay-candidates", "reverbs", TestReverbDelayCandidates},
    {"cosmic-echo", "reverbs", TestCosmicEcho},
    {"cosmic-bypass-drain", "reverbs", TestCosmicBypassDrain},
    {"granulator", "reverbs", TestGranulator},
    {"spring-tank", "reverbs", TestSpringTank},
    {"cross-rate-delay-capacity", "reverbs", dsp_invariants::TestCrossRateDelayCapacity},
  };
}
