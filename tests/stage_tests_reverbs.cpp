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

std::vector<StageCase> StageCasesReverbs()
{
  return {
    {"bass-decay", "reverbs", TestBassDecay},
    {"reverb-delay-candidates", "reverbs", TestReverbDelayCandidates},
    {"cosmic-echo", "reverbs", TestCosmicEcho},
    {"cosmic-bypass-drain", "reverbs", TestCosmicBypassDrain},
    {"granulator", "reverbs", TestGranulator},
    {"spring-tank", "reverbs", TestSpringTank},
    {"cross-rate-delay-capacity", "reverbs", dsp_invariants::TestCrossRateDelayCapacity},
  };
}
