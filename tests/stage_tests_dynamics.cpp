#include "StageTestHarness.h"
#include "DynamicsTests.h"
#include "NoisePrintTests.h"
#include "AIGateTests.h"
#include "PedalCompTests.h"
#include "TransientShaperTests.h"
#include "MultibandTests.h"
#include "OutboardTests.h"
#include "DSPInvariantsTests.h"

std::vector<StageCase> StageCasesDynamics()
{
  return {
    {"dynamics", "dynamics", TestDynamics},
    {"noise-print", "dynamics", TestNoisePrint},
    {"ai-gate", "dynamics", TestAIGate},
    {"pedal-comp", "dynamics", TestPedalComp},
    {"module-presets", "dynamics", TestModulePresets},
    {"transient-shaper", "dynamics", TestTransientShaper},
    {"multiband", "dynamics", TestMultiband},
    {"outboard", "dynamics", TestOutboard},
    {"air-dynamics", "dynamics", TestAirDynamics},
    {"gate-low-e-stability", "dynamics", dsp_invariants::TestGateLowEStability},
  };
}
