#include "StageTestHarness.h"
#include "ReverbDelayCandidatesTests.h"
#include "CosmicEchoTests.h"
#include "GranulatorTests.h"
#include "SpringTankTests.h"
#include "DSPInvariantsTests.h"

std::vector<StageCase> StageCasesReverbs()
{
  return {
    {"reverb-delay-candidates", "reverbs", TestReverbDelayCandidates},
    {"cosmic-echo", "reverbs", TestCosmicEcho},
    {"cosmic-bypass-drain", "reverbs", TestCosmicBypassDrain},
    {"granulator", "reverbs", TestGranulator},
    {"spring-tank", "reverbs", TestSpringTank},
    {"cross-rate-delay-capacity", "reverbs", dsp_invariants::TestCrossRateDelayCapacity},
  };
}
