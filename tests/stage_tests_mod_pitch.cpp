#include "StageTestHarness.h"
#include "RoadmapEffectsTests.h"
#include "Tier1Tests.h"
#include "Tier1ReviewTests.h"
#include "HQEffectsTests.h"
#include "DSPBehaviorTests.h"
#include "Tier3DSPPolishTests.h"
#include "StereoGuitarEffectsTests.h"
#include "DSPReviewTests.h"
#include "HarmonicTremoloTests.h"
#include "PitchShiftTests.h"
#include "ChorusVoicesTests.h"
#include "ModPitchVoicingsTests.h"
#include "StereoModuleTests.h"

std::vector<StageCase> StageCasesModPitch()
{
  return {
    {"stereo-module", "mod-pitch", TestStereoModule},
    {"roadmap-effects", "mod-pitch", TestRoadmapEffects},
    {"tier1-review", "mod-pitch", TestTier1Review},
    {"tier1-upgrades", "mod-pitch", TestTier1Upgrades},
    {"hq-effects", "mod-pitch", TestHQEffects},
    {"dsp-behavior", "mod-pitch", TestDSPBehavior},
    {"tier3-dsp-polish", "mod-pitch", TestTier3DSPPolish},
    {"stereo-guitar-effects", "mod-pitch", TestStereoGuitarEffects},
    {"dsp-review-fixes", "mod-pitch", TestDSPReviewFixes},
    {"capture-seams", "mod-pitch", TestCaptureSeams},
    {"harmonic-tremolo", "mod-pitch", TestHarmonicTremolo},
    {"pitch-shift", "mod-pitch", TestPitchShift},
    {"chorus-voices", "mod-pitch", TestChorusVoices},
    {"mod-pitch-voicings", "mod-pitch", TestModPitchVoicings},
  };
}
