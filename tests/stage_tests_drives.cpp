#include "StageTestHarness.h"
#include "DistortionTests.h"
#include "PedalDistortionTests.h"
#include "LoFiTapeTests.h"
#include "TapeTests.h"
#include "ModuleControlsTests.h"
#include "PedalDriveTests.h"
#include "DriveAntialiasTests.h"
#include "FXMusicalTests.h"
#include "DSPInvariantsTests.h"

std::vector<StageCase> StageCasesDrives()
{
  return {
    {"distortion-and-mono-meters", "drives", TestDistortionAndMonoMeters},
    {"pedal-distortion", "drives", TestPedalDistortion},
    {"lo-fi-tape", "drives", TestLoFiTape},
    {"tape", "drives", TestTape},
    {"module-controls", "drives", TestModuleControls},
    {"pedal-drive", "drives", TestPedalDrive},
    {"drive-antialiasing", "drives", TestDriveAntialiasing},
    {"oversampled-wet-dry-blend", "drives", TestOversampledWetDryBlend},
    {"oversampled-mix-automation", "drives", TestOversampledMixAutomation},
    {"fx-visualization-math", "drives", TestFXVisualizationMath},
    {"dual-delay-musical-controls", "drives", TestDualDelayMusicalControls},
    {"distortion-tone-preview", "drives", TestDistortionTonePreview},
    {"distortion-mode-harmonics", "drives", TestDistortionModeHarmonics},
    {"hot-input-monotonicity", "drives", dsp_invariants::TestHotInputMonotonicity},
  };
}
