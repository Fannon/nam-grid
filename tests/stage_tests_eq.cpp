#include "StageTestHarness.h"
#include "EQResponseTests.h"
#include "DynamicEQTests.h"
#include "GraphicEQTests.h"
#include "EQBandwidthTests.h"
#include "ModuleUpgradeTests.h"

std::vector<StageCase> StageCasesEQ()
{
  return {
    {"eq-response", "eq", TestEQResponse},
    {"dynamic-eq", "eq", TestDynamicEQ},
    {"graphic-eq", "eq", TestGraphicEQ},
    {"eq-bandwidth", "eq", TestEQBandwidth},
    {"console-eq-calibration", "eq", TestConsoleEQCalibration},
    {"envelope-filter-controls", "eq", TestEnvelopeFilterControls},
    {"ring-carrier-lfo", "eq", TestRingCarrierLfo},
    {"volume-pedal", "eq", TestVolumePedal},
  };
}
