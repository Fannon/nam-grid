#include "StageTestHarness.h"
#include "MixLawTests.h"
#include "TrailsTests.h"
#include "ClickTests.h"

std::vector<StageCase> StageCasesClicksTrails()
{
  return {
    {"mix-law", "clicks-trails", TestMixLaw},
    {"trails", "clicks-trails", TestTrails},
    {"clicks", "clicks-trails", TestClicks},
  };
}
