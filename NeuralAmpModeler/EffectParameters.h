#pragma once
#include <array>
#include <span>
#include <string_view>
#include <utility>
#include "EffectModes.h"
#include "TempoSync.h"
#include "SlotDynamics.h"
#include "NoisePrint.h"
#include "AIGate.h"

// Shared within a family, independent for every grid slot. Descriptors also drive
// the editor, so parameter ranges, defaults and the control positions agree.
enum UtilityParam
{
  // Persistent IDs: append only. Never renumber or reuse retired entries.
  uFrequency = 0,
  uGain = 1,
  uQ = 2,
  uBoostGain = 3,
  uBoostTilt = 4,
  uFilterCutoff = 5,
  uFilterResonance = 6,
  uFilterEnvelope = 7,
  uSwellRise = 8,
  uSwellThreshold = 9,
  uSwellRelease = 10,
  uDelayTime = 11,
  uDelayFeedback = 12,
  uDelayTone = 13,
  uDelayCharacter = 14,
  uDelayMix = 15,
  uReverbDecay = 16,
  uReverbSize = 17,
  uReverbTone = 18,
  uReverbPredelay = 19,
  uReverbMix = 20,
  uModRate = 21,
  uModDepth = 22,
  uModFeedback = 23,
  uModCharacter = 24,
  uModMix = 25,
  uTapeDrive = 26,
  uTapeBump = 27,
  uTapeMix = 28,
  uTapeOutput = 29,
  uCompAttack = 30,
  uCompMix = 31,
  uDelayMotion = 32,
  uDelayOutput = 33,
  uReverbMotion = 34,
  uReverbHighPass = 35,
  uTubeDrive = 36,
  uTubeBias = 37,
  uTubeMix = 38,
  uTubeOutput = 39,
  uPunchAttack = 40,
  uTempoSync = 41,
  uTempoDivision = 42,
  uUtilityLevel = 43,
  uUtilityBalance = 44,
  uUtilityStereo = 45,
  uUtilityInvertL = 46,
  uUtilityInvertR = 47,
  uDelayPingPong = 48,
  uChorusSpread = 49,
  uReverbStereo = 50,
  uSpringDecay = 51,
  uSpringDwell = 52,
  uSpringDrip = 53,
  uSpringMix = 54,
  uSpringOutput = 55,
  uWahPosition = 56,
  uWahResonance = 57,
  uWahRange = 58,
  uWahMix = 59,
  uWahOutput = 60,
  uUtilityDelay = 61,
  uRotarySlow = 62,
  uRotaryFast = 63,
  uRotarySpeed = 64,
  uRotaryAccel = 65,
  uRotaryDrive = 66,
  uRotarySpread = 67,
  uRotaryMix = 68,
  uVibeMode = 69,
  uLimiterCeiling = 70,
  uLimiterRelease = 71,
  uOctDry = 72,
  uOctSub = 73,
  uOctSub2 = 74,
  uOctTone = 75,
  uOctOutput = 76,
  uDoubleDetune = 77,
  uDoubleDelay = 78,
  uDoubleSpread = 79,
  uDoubleMix = 80,
  uDoubleOutput = 81,
  uFreezeHold = 82,
  uFreezeWindow = 83,
  uFreezeFade = 84,
  uFreezeTone = 85,
  uFreezeMix = 86,
  uStutterTime = 87,
  uStutterDuty = 88,
  uStutterFade = 89,
  uStutterMix = 90,
  uCrushBits = 91,
  uCrushRate = 92,
  uCrushTone = 93,
  uCrushMix = 94,
  uCrushOutput = 95,
  uRingFrequency = 96,
  uRingDepth = 97,
  uRingTone = 98,
  uRingMix = 99,
  uDualRatio = 100,
  uDualBalance = 101,
  uEQMode = 102,
  uJunoMode = 103,
  uJunoMix = 104,
  uJunoBrightness = 105,
  uShimmerMix = 106,
  uShimmerDecay = 107,
  uShimmerTone = 108,
  uShimmerPitch = 109,
  uShimmerAmount = 110,
  uShimmerMod = 111,
  uShimmerFreeze = 112,
  uShiftFrequency = 113,
  uShiftFeedback = 114,
  uShiftDelay = 115,
  uShiftSide = 116,
  uShiftTone = 117,
  uShiftStereo = 118,
  uShiftMix = 119,
  uDistStyle = 120,
  uDistDrive = 121,
  uDistTone = 122,
  uDistBias = 123,
  uDistMix = 124,
  uDistOutput = 125,
  uNoiseLearn = 126,
  uNoiseSensitivity = 127,
  uNoiseReduction = 128,
  uNoiseAttack = 129,
  uNoiseRelease = 130,
  uNoiseMix = 131,
  uNoiseGateThreshold = 132,
  uGateMode = 133,
  uFilterMode = 134,
  uLoFiSpeed = 135,
  uLoFiWow = 136,
  uLoFiFlutter = 137,
  uLoFiNoise = 138,
  uLoFiWear = 139,
  uLoFiMix = 140,
  uLoFiOutput = 141,
  uTapeHeads = 142,
  uDelayDiffusion = 143,
  uAirPlateInput = 144,
  uAirPlateSustain = 145,
  uAirPlateResolution = 146,
  uAirPlatePredelay = 147,
  uAirPlateMix = 148,
  uAirPlateLowCut = 149,
  uAirPlateOutput = 150,
  uAirHallSustain = 151,
  uAirHallResolution = 152,
  uAirHallTone = 153,
  uAirHallEarly = 154,
  uAirHallPosition = 155,
  uAirHallMix = 156,
  uAirHallOutput = 157,
  uSpaceReplace = 158,
  uSpaceBrightness = 159,
  uSpaceDetune = 160,
  uSpaceSize = 161,
  uSpaceResolution = 162,
  uSpaceMix = 163,
  uSpaceOutput = 164,
  uCosmicTime = 165,
  uCosmicWarp = 166,
  uCosmicFeedback = 167,
  uCosmicDensity = 168,
  uCosmicTone = 169,
  uCosmicMotion = 170,
  uCosmicMix = 171,
  uCosmicStyle = 172,
  uStripLowCut = 173,
  uStripHighCut = 174,
  uStripCompress = 175,
  uStripSpeed = 176,
  uStripSaturate = 177,
  uStripOutput = 178,
  uStripMix = 179,
  uColourInput = 180,
  uColourOutput = 181,
  uColourMix = 182,
  uColourDesk = 183,
  uConsoleTreble = 184,
  uConsoleMid = 185,
  uConsoleBass = 186,
  uConsoleTrebleFreq = 187,
  uConsoleBassFreq = 188,
  uConsoleHighCut = 189,
  uConsoleLowCut = 190,
  uButterCompress = 191,
  uButterOutput = 192,
  uButterMix = 193,
  uBlackThreshold = 194,
  uBlackMix = 195,
  uBlackOutput = 196,
  uBlackMode = 197,
  uLimiterClip = 198,
  uBlackHold = 199,
  uPedalStyle = 200,
  uPedalDrive = 201,
  uPedalTone = 202,
  uPedalBody = 203,
  uPedalSplit = 204,
  uPedalLowKeep = 205,
  uPedalOutput = 206,
  uPedalMix = 207,
  uPedalCharacter = 208,
  uParamLowQ = 209,
  uParamHighQ = 210,
  uParamShelfGain = 211,
  uParamLowMode = 212,
  uIRInput = 213,
  uIRMix = 214,
  uIRPredelay = 215,
  uIRLowCut = 216,
  uIRHighCut = 217,
  uIRLength = 218,
  uToneMidFrequency = 219,
  uEQOutput = 220,
  uBoostMidGain = 221,
  uTubeHighCut = 222,
  uGateAttack = 223,
  uGateHold = 224,
  uGateHysteresis = 225,
  uSmoothRatio = 226,
  uPunchRatio = 227,
  uCompDetectorCut = 228,
  uStripInput = 229,
  uLimiterInput = 230,
  uChorusDelay = 231,
  uJunoWidth = 232,
  uFlangerDelay = 233,
  uModSpread = 234,
  uPhaserStages = 235,
  uVibratoRise = 236,
  uRotaryBalance = 237,
  uVibeSpread = 238,
  uRingShape = 239,
  uOctTrackingFilter = 240,
  uDoubleHumanize = 241,
  uDoubleHighCut = 242,
  uDuckRelease = 243,
  uReverseFeedback = 244,
  uReverbDuck = 245,
  uSpringPredelay = 246,
  uFreezeAttack = 247,
  uFreezeRelease = 248,
  uStutterHold = 249,
  uLoFiDrive = 250,
  uUtilityMode = 251,
  uUtilitySkew = 252,
  uSwellCurve = 253,
  uSwellHold = 254,
  uSwellMix = 255,
  uDelayTimeChange = 256,
  uPedalCompSustain = 257,
  uPedalCompAttack = 258,
  uPedalCompFocus = 259,
  uPedalCompBlend = 260,
  uPedalCompLevel = 261,
  uPedalCompPickup = 262,
  uChorusVoices = 263,
  uSpringTank = 264,
  uDynamicEQFrequency = 265,
  uDynamicEQQ = 266,
  uDynamicEQThreshold = 267,
  uDynamicEQRange = 268,
  uDynamicEQAttack = 269,
  uDynamicEQRelease = 270,
  uDynamicEQOutput = 271,
  uDynamicEQMix = 272,
  uTransientShaperAttack = 273,
  uTransientShaperSustain = 274,
  uTransientShaperRecovery = 275,
  uTransientShaperSensitivity = 276,
  uTransientShaperOutput = 277,
  uTransientShaperMix = 278,
  uHarmonicCrossover = 279,
  uMultibandDepth = 280,
  uMultibandDownward = 281,
  uMultibandUpward = 282,
  uMultibandTime = 283,
  uMultibandLow = 284,
  uMultibandMid = 285,
  uMultibandHigh = 286,
  uMultibandOutput = 287,
  uMultibandLowSplit = 288,
  uMultibandHighSplit = 289,
  uMultibandThreshold = 290,
  uGraphicBand1 = 291,
  uGraphicBand2 = 292,
  uGraphicBand3 = 293,
  uGraphicBand4 = 294,
  uGraphicBand5 = 295,
  uGraphicBand6 = 296,
  uGraphicBand7 = 297,
  uGraphicLevel = 298,
  uGraphicVoicing = 299,
  uPitchInterval = 300,
  uPitchFine = 301,
  uPitchTone = 302,
  uPitchOutput = 303,
  uPitchMix = 304,
  uDistLowPreserve = 305,
  uNoiseGateRelease = 306,
  uNoiseTrackingMode = 307,
  uNoiseProtectAttack = 308,
  uAIGateReduction = 309,
  uAIGateSensitivity = 310,
  uAIGateMix = 311,
  uAIGateAttackProtection = 312,
  uPDistStyle = 313,
  uPDistGain = 314,
  uPDistTight = 315,
  uPDistBass = 316,
  uPDistMid = 317,
  uPDistMidFrequency = 318,
  uPDistTreble = 319,
  uPDistLevel = 320,
  uPDistMix = 321,
  uSpaceHeads = 322,
  uBBDVoice = 323,
  uPitchDelayMode = 324,
  uFeedbackFX = 325,
  uPatternFeedback = 326,
  uGrainDelayMode = 327,
  uEchoSpring = 328,
  uEchoRate = 329,
  uEchoDepth = 330,
  uEchoResonance = 331,
  uEchoRateSync = 332,
  uEchoInterval = 333,
  uEchoDetune = 334,
  uEchoShiftBlend = 335,
  uEchoWidth = 336,
  uEchoRingRate = 337,
  uGrainLength = 338,
  uGrainScatter = 339,
  uGrainDensity = 340,
  uTapTime1 = 341,
  uTapTime2 = 342,
  uTapTime3 = 343,
  uTapTime4 = 344,
  uTapLevel1 = 345,
  uTapLevel2 = 346,
  uTapLevel3 = 347,
  uTapLevel4 = 348,
  uTapPan1 = 349,
  uTapPan2 = 350,
  uTapPan3 = 351,
  uTapPan4 = 352,
  uDigitalDelayVoice = 353,
  uGranulatorMode = 354,
  uGranulatorPosition = 355,
  uGranulatorSize = 356,
  uGranulatorActivity = 357,
  uGranulatorShape = 358,
  uGranulatorFilter = 359,
  uGranulatorRepeats = 360,
  uGranulatorSpace = 361,
  uGranulatorMix = 362,
  uGranulatorFreeze = 363,
  uShimmerBloom = 364,
  uFilterSensitivity = 365,
  uFilterDecay = 366,
  uFilterDown = 367,
  uFilterOutput = 368,
  uFilterMix = 369,
  uRingLfoRate = 370,
  uRingSweep = 371,
  uVolumePosition = 372,
  uVolumeCurve = 373,
  uVolumeHeel = 374,
  uVolumeToe = 375,
  uVolumeSmoothing = 376,
  uVolumeCC = 377,
  uRingOutput = 378,
  uShimmerDensity = 379,
  uIRBalance = 380,
  uIRPhaseInvert = 381,
  uIRAlign = 382,
  uButterStyle = 383,
  uButterSpeed = 384,
  uLimiterMode = 385,
  uCrushDrive = 386,
  uCrushMode = 387,
  uDynamicEQShape = 388,
  uConsoleBassRange = 389,
  uConsoleBassLowFreq = 390,
  uToneVoicing = 391,
  uCutSlope = 392,
  uBoostVoicing = 393,
  uVolumeInvert = 394,
  uWahCC = 395,
  uWahVoicing = 396,
  uSwellRetrigger = 397,
  uTapeHeadroom = 398,
  uColourHeadroom = 399,
  uFlangerMode = 400,
  uVibeVoicing = 401,
  uTremoloMode = 402,
  uHarmonicTremMode = 403,
  uShiftMode = 404,
  uVibratoRetrigger = 405,
  uPitchMode = 406,
  uTapeWow = 407,
  uTapeFlutter = 408,
  uPedalLevelMatch = 409,
  uRotaryWetOutput = 410,
  uStereoFrequency = 411,
  uStereoBandwidth = 412,
  uStereoWidth = 413,
  uStereoDepth = 414,
  uStereoProtect = 415,
  uStereoMix = 416,
  uRoomBassDecay = 417,
  uHallBassDecay = 418,
  uTapeEchoPan = 419,
  uTapeSpringPan = 420,
  uOptoRatio = 421,
  uEchoReverb = 422,
  kUtilityControls,
};
inline constexpr const char* kParamLowModes[]{"Cut", "Shelf"};
inline constexpr const char* uPhaserStagesChoices[]{"4", "6", "8", "12"};
inline constexpr const char* uRingShapeChoices[]{"Sine", "Triangle", "Square"};
inline constexpr const char* uUtilityModeChoices[]{"Stereo", "Swap", "Left to both", "Right to both"};
inline constexpr const char* kIRLengths[]{"Cabinet", "Long IR"};
inline constexpr const char* kDelayTimeChanges[]{"Glide", "Crossfade"};
inline constexpr const char* kNoiseTrackingModes[]{"Fixed", "Follow"};
inline constexpr const char* kGraphicVoicings[]{"Guitar", "Bass", "Full range"};
inline constexpr const char* kSpaceHeads[]{"Head 1", "Head 2", "Head 3", "Heads 1 + 2", "Heads 1 + 3", "Heads 2 + 3", "All heads", "Reverb only"};
inline constexpr const char* kEchoReverbs[]{"Spring", "Plate", "Hall", "Space"};
inline constexpr const char* kLimiterModes[]{"Limiter", "Clipper"};
inline constexpr const char* kCrushModes[]{"Linear", "Companded", "Vintage DAC"};
inline constexpr const char* kButterStyles[]{"Silk", "Cream", "Snap"};
inline constexpr const char* kBBDVoice[]{"Compact", "Chorus", "Vibrato", "Clear", "Driven"};
inline constexpr const char* kPitchDelayMode[]{"Forward", "Reverse", "Stereo Octaves"};
inline constexpr const char* kFeedbackFX[]{"Sweep", "Phaser", "Tremolo", "Ring"};
inline constexpr const char* kPatternFeedback[]{"Repeat", "Swell", "Matrix", "Drum"};
inline constexpr const char* kDigitalDelayVoice[]{"Clean", "Rack", "Lo-fi"};
inline constexpr const char* kGrainDelayMode[]{"Scatter", "Reverse", "Glitch", "Shimmer"};
inline constexpr const char* kDynamicEQShapes[]{"Bell", "Low shelf", "High shelf"};
inline constexpr const char* kConsoleBassRanges[]{"Original", "Classic"};
inline constexpr const char* kToneVoicings[]{"Active", "Blackface", "Plexi", "Top Boost"};
inline constexpr const char* kCutSlopes[]{"6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct"};
inline constexpr const char* kBoostVoicings[]{"Clean", "JFET", "Rangemaster"};
inline constexpr const char* kWahVoicings[]{"Classic", "Crybaby", "Vox"};
inline constexpr const char* kSwellRetriggerModes[]{"Gate", "Onset"};
inline constexpr const char* kHeadroomModes[]{"Studio", "Guitar"};
inline constexpr const char* kFlangerModes[]{"Classic", "Jet +", "Jet -"};
inline constexpr const char* kVibeVoicings[]{"Classic", "Shin-ei 68"};
inline constexpr const char* kTremoloModes[]{"Auto", "Optical", "Triangle", "Square"};
inline constexpr const char* kHarmonicTremModes[]{"Classic", "Brownface"};
inline constexpr const char* kShiftModes[]{"Wide", "Fine 20 Hz", "Stereo Bipolar", "Fine Bipolar"};
inline constexpr const char* kVibratoRetriggerModes[]{"Gate", "Onset"};
inline constexpr const char* kPitchModes[]{"Classic", "Tight", "Smooth"};
inline constexpr std::span<const char* const> EffectChoices(int control)
{
  switch (control)
  {
    case uPhaserStages: return uPhaserStagesChoices;
    case uRingShape: return uRingShapeChoices;
    case uUtilityMode: return uUtilityModeChoices;
    case uIRLength: return kIRLengths;
    case uDelayTimeChange: return kDelayTimeChanges;
    case uParamLowMode: return kParamLowModes;
    case uTempoDivision: return grid_tempo::names;
    case uJunoMode: return effect_modes::junoNames;
    case uDistStyle: return effect_modes::distortionNames;
    case uPedalStyle: return effect_modes::pedalNames;
    case uPDistStyle: return effect_modes::pedalDistortionNames;
    case uSpaceHeads: return kSpaceHeads;
    case uEchoReverb: return kEchoReverbs;
    case uLimiterMode: return kLimiterModes;
    case uCrushMode: return kCrushModes;
    case uButterStyle: return kButterStyles;
    case uBBDVoice: return kBBDVoice;
    case uPitchDelayMode: return kPitchDelayMode;
    case uFeedbackFX: return kFeedbackFX;
    case uPatternFeedback: return kPatternFeedback;
    case uGrainDelayMode: return kGrainDelayMode;
    case uGranulatorMode: return effect_modes::granulatorNames;
    case uDigitalDelayVoice: return kDigitalDelayVoice;
    case uGateMode: return effect_modes::gateNames;
    case uFilterMode: return effect_modes::filterNames;
    case uTapeHeads: return effect_modes::tapeHeadNames;
    case uCosmicStyle: return effect_modes::cosmicNames;
    case uColourDesk: return effect_modes::deskNames;
    case uBlackMode: return effect_modes::blackNames;
    case uPedalCompPickup: return effect_modes::pickupNames;
    case uChorusVoices: return effect_modes::chorusVoiceNames;
    case uSpringTank: return effect_modes::springTankNames;
    case uGraphicVoicing: return kGraphicVoicings;
    case uNoiseTrackingMode: return kNoiseTrackingModes;
    case uDynamicEQShape: return kDynamicEQShapes;
    case uConsoleBassRange: return kConsoleBassRanges;
    case uToneVoicing: return kToneVoicings;
    case uCutSlope: return kCutSlopes;
    case uBoostVoicing: return kBoostVoicings;
    case uWahVoicing: return kWahVoicings;
    case uSwellRetrigger: return kSwellRetriggerModes;
    case uTapeHeadroom:
    case uColourHeadroom: return kHeadroomModes;
    case uFlangerMode: return kFlangerModes;
    case uVibeVoicing: return kVibeVoicings;
    case uTremoloMode: return kTremoloModes;
    case uHarmonicTremMode: return kHarmonicTremModes;
    case uShiftMode: return kShiftModes;
    case uVibratoRetrigger: return kVibratoRetriggerModes;
    case uPitchMode: return kPitchModes;
    default: return {};
  }
}
// This registry identifies algorithms independently of translated/display labels.
// Values are the native integers already stored in presets and scenes. Both the
// numeric value and key are permanent; new algorithms append at the end.
struct AlgorithmIdentity
{
  int value;
  const char* key;
};
namespace algorithm_identities
{
inline constexpr AlgorithmIdentity pedal[]{
  {0, "screamer"}, {1, "rodent"}, {2, "bass-edge"}, {3, "parallel-od"},
  {4, "sustain-fuzz"}, {5, "cascaded-preamp"}, {6, "treble-drive"},
  {7, "blues-breaker"}, {8, "transparent-od"}, {9, "vintage-fuzz"},
  {10, "bender-fuzz"}, {11, "octave-fuzz"}, {12, "gated-fuzz"}, {13, "sub-fuzz"}};
inline constexpr AlgorithmIdentity distortion[]{
  {0, "soft"}, {1, "hard"}, {2, "fuzz"}, {3, "foldback"}, {4, "diode"}, {5, "rectify"},
  {6, "overdrive"}, {7, "half-wave"}, {8, "sine-fold"}};
inline constexpr AlgorithmIdentity pedalDistortion[]{
  {0, "classic-dist"}, {1, "raw-dist"}, {2, "british-crunch"}, {3, "hot-lead"}, {4, "metal-stack"}, {5, "chainsaw"}};
inline constexpr AlgorithmIdentity juno[]{{0, "i"}, {1, "i-ii"}, {2, "ii"}, {3, "i-ii-vintage"}};
inline constexpr AlgorithmIdentity gate[]{{0, "natural"}, {1, "tight"}};
inline constexpr AlgorithmIdentity filter[]{{0, "low-pass"}, {1, "high-pass"}, {2, "band-pass"}, {3, "ladder-24"}, {4, "notch"}, {5, "formant"}};
inline constexpr AlgorithmIdentity heads[]{{0, "single"},      {1, "dual"},          {2, "syncopated"},
                                           {3, "all"},         {4, "early-pair"},    {5, "late-pair"},
                                           {6, "stereo-dual"}, {7, "stereo-cascade"}};
inline constexpr AlgorithmIdentity cosmic[]{
  {0, "gemini"}, {1, "sagittarius"}, {2, "virgo"}, {3, "centaurus"}, {4, "great-annihilator"}, {5, "lyra"}, {6, "orion"}, {7, "pulsar"}, {8, "nebula"}, {9, "photon-plate"},
  {10, "velvet-chamber"}, {11, "solstice-hall"}, {12, "mooncourt"}};
inline constexpr AlgorithmIdentity desk[]{
  {0, "dark"}, {1, "rock"}, {2, "lush"}, {3, "vibe"}, {4, "holo"}, {5, "punch"}, {6, "steel"}, {7, "tube"}};
inline constexpr AlgorithmIdentity black[]{{0, "zero-crossing"}, {1, "hysteresis"}};
inline constexpr AlgorithmIdentity eq[]{{0, "bell"}, {1, "notch"}};
inline constexpr AlgorithmIdentity eqLow[]{{0, "cut"}, {1, "shelf"}};
inline constexpr AlgorithmIdentity uPhaserStagesIdentities[]{{0, "4"}, {1, "6"}, {2, "8"}, {3, "12"}};
inline constexpr AlgorithmIdentity uRingShapeIdentities[]{{0, "sine"}, {1, "triangle"}, {2, "square"}};
inline constexpr AlgorithmIdentity uUtilityModeIdentities[]{{0, "stereo"}, {1, "swap"}, {2, "left-to-both"}, {3, "right-to-both"}};
inline constexpr AlgorithmIdentity irLength[]{{0, "cabinet-8192"}, {1, "long-ir-30s"}};
inline constexpr AlgorithmIdentity vibe[]{{0, "chorus"}, {1, "vibrato"}};
inline constexpr AlgorithmIdentity timeChange[]{{0, "glide"}, {1, "crossfade"}};
inline constexpr AlgorithmIdentity pickup[]{{0, "single-coil"}, {1, "humbucker"}, {2, "acoustic"}};
inline constexpr AlgorithmIdentity chorusVoices[]{{0, "one"}, {1, "three"}};
inline constexpr AlgorithmIdentity springTank[]{{0, "classic"}, {1, "dispersive"}};
inline constexpr AlgorithmIdentity noiseTracking[]{{0, "fixed"}, {1, "follow"}};
inline constexpr AlgorithmIdentity graphicVoicing[]{{0, "guitar"}, {1, "bass"}, {2, "full-range"}};
inline constexpr AlgorithmIdentity spaceHeads[]{{0, "head-1"}, {1, "head-2"}, {2, "head-3"}, {3, "heads-1-2"}, {4, "heads-1-3"}, {5, "heads-2-3"}, {6, "all-heads"}, {7, "spring-only"}};
inline constexpr AlgorithmIdentity echoReverb[]{{0, "spring"}, {1, "plate"}, {2, "hall"}, {3, "space"}};
inline constexpr AlgorithmIdentity limiterMode[]{{0, "limiter"}, {1, "clipper"}};
inline constexpr AlgorithmIdentity crushMode[]{{0, "linear"}, {1, "companded"}, {2, "vintage-dac"}};
inline constexpr AlgorithmIdentity butterStyle[]{{0, "silk"}, {1, "cream"}, {2, "snap"}};
inline constexpr AlgorithmIdentity bBDVoice[]{{0, "compact"}, {1, "chorus"}, {2, "vibrato"}, {3, "clear"}, {4, "driven"}};
inline constexpr AlgorithmIdentity pitchDelayMode[]{{0, "forward"}, {1, "reverse"}, {2, "stereo-octaves"}};
inline constexpr AlgorithmIdentity feedbackFX[]{{0, "sweep"}, {1, "phaser"}, {2, "tremolo"}, {3, "ring"}};
inline constexpr AlgorithmIdentity patternFeedback[]{{0, "repeat"}, {1, "swell"}, {2, "matrix"}, {3, "drum"}};
inline constexpr AlgorithmIdentity digitalDelayVoice[]{{0, "clean"}, {1, "rack"}, {2, "lo-fi"}};
inline constexpr AlgorithmIdentity grainDelayMode[]{{0, "scatter"}, {1, "reverse"}, {2, "glitch"}, {3, "shimmer"}};
inline constexpr AlgorithmIdentity granulator[]{
  {0, "cloud"}, {1, "haze"}, {2, "shimmer"}, {3, "tunnel"}, {4, "mosaic"}, {5, "reverse"}, {6, "blocks"}, {7, "interrupt"}, {8, "arp"},
  {9, "pick-burst"}};
inline constexpr AlgorithmIdentity dynamicEQShape[]{{0, "bell"}, {1, "low-shelf"}, {2, "high-shelf"}};
inline constexpr AlgorithmIdentity consoleBassRange[]{{0, "original"}, {1, "classic"}};
inline constexpr AlgorithmIdentity toneVoicing[]{{0, "active"}, {1, "blackface"}, {2, "plexi"}, {3, "top-boost"}};
inline constexpr AlgorithmIdentity cutSlope[]{{0, "6db"}, {1, "12db"}, {2, "18db"}, {3, "24db"}};
inline constexpr AlgorithmIdentity boostVoicing[]{{0, "clean"}, {1, "jfet"}, {2, "rangemaster"}};
inline constexpr AlgorithmIdentity wahVoicing[]{{0, "classic"}, {1, "crybaby"}, {2, "vox"}};
inline constexpr AlgorithmIdentity swellRetrigger[]{{0, "gate"}, {1, "onset"}};
inline constexpr AlgorithmIdentity headroomMode[]{{0, "studio"}, {1, "guitar"}};
inline constexpr AlgorithmIdentity flangerMode[]{{0, "classic"}, {1, "jet-pos"}, {2, "jet-neg"}};
inline constexpr AlgorithmIdentity vibeVoicing[]{{0, "classic"}, {1, "shinei-68"}};
inline constexpr AlgorithmIdentity tremoloMode[]{{0, "auto"}, {1, "optical"}, {2, "triangle"}, {3, "square"}};
inline constexpr AlgorithmIdentity harmonicTremMode[]{{0, "classic"}, {1, "brownface"}};
inline constexpr AlgorithmIdentity shiftMode[]{{0, "wide"}, {1, "fine"}, {2, "stereo-bipolar"}, {3, "fine-bipolar"}};
inline constexpr AlgorithmIdentity vibratoRetrigger[]{{0, "gate"}, {1, "onset"}};
inline constexpr AlgorithmIdentity pitchMode[]{{0, "classic"}, {1, "tight"}, {2, "smooth"}};
} // namespace algorithm_identities
inline constexpr std::span<const AlgorithmIdentity> AlgorithmIdentities(int control)
{
  using namespace algorithm_identities;
  switch (control)
  {
    case uPhaserStages: return uPhaserStagesIdentities;
    case uRingShape: return uRingShapeIdentities;
    case uUtilityMode: return uUtilityModeIdentities;
    case uIRLength: return irLength;
    case uDistStyle: return distortion;
    case uPedalStyle: return pedal;
    case uPDistStyle: return pedalDistortion;
    case uSpaceHeads: return spaceHeads;
    case uEchoReverb: return echoReverb;
    case uLimiterMode: return limiterMode;
    case uCrushMode: return crushMode;
    case uButterStyle: return butterStyle;
    case uBBDVoice: return bBDVoice;
    case uPitchDelayMode: return pitchDelayMode;
    case uFeedbackFX: return feedbackFX;
    case uPatternFeedback: return patternFeedback;
    case uGrainDelayMode: return grainDelayMode;
    case uGranulatorMode: return granulator;
    case uDigitalDelayVoice: return digitalDelayVoice;
    case uJunoMode: return juno;
    case uGateMode: return gate;
    case uFilterMode: return filter;
    case uTapeHeads: return heads;
    case uCosmicStyle: return cosmic;
    case uColourDesk: return desk;
    case uBlackMode: return black;
    case uEQMode: return eq;
    case uParamLowMode: return eqLow;
    case uVibeMode: return vibe;
    case uDelayTimeChange: return timeChange;
    case uPedalCompPickup: return pickup;
    case uChorusVoices: return chorusVoices;
    case uSpringTank: return springTank;
    case uGraphicVoicing: return graphicVoicing;
    case uNoiseTrackingMode: return noiseTracking;
    case uDynamicEQShape: return dynamicEQShape;
    case uConsoleBassRange: return consoleBassRange;
    case uToneVoicing: return toneVoicing;
    case uCutSlope: return cutSlope;
    case uBoostVoicing: return boostVoicing;
    case uWahVoicing: return wahVoicing;
    case uSwellRetrigger: return swellRetrigger;
    case uTapeHeadroom:
    case uColourHeadroom: return headroomMode;
    case uFlangerMode: return flangerMode;
    case uVibeVoicing: return vibeVoicing;
    case uTremoloMode: return tremoloMode;
    case uHarmonicTremMode: return harmonicTremMode;
    case uShiftMode: return shiftMode;
    case uVibratoRetrigger: return vibratoRetrigger;
    case uPitchMode: return pitchMode;
    default: return {};
  }
}
inline constexpr bool IsAlgorithmMode(int control)
{
  // Tempo division is a musical performance control and remains automatable.
  // New enum selectors must register permanent identities above (asserted below).
  return (!EffectChoices(control).empty() && control != uTempoDivision) || control == uEQMode || control == uVibeMode;
}
// Project/preset state schema. 1 is the baseline layout of tests/fixtures. Bump kEffectStateSchema
// when adding saved fields, and set `introducedIn` on each new control so older
// states gain that control's default. Never lower or reuse a schema number.
inline constexpr int kInitialEffectStateSchema = 1;
inline constexpr int kEffectStateSchema = 48; // 48 Space Tape Echo reverb type; 47 Opto Compressor; 46 Stereo Module, bass decay and Space Tape Echo pans; 45 Pedal Drive Level match and Rotary Wet output; 44 Tape Wow and Flutter; 43 Modulation & Pitch voicings (Flanger Jet, Uni-Vibe Shin-ei 68, Tremolo waveforms, Harmonic Tremolo Brownface, Frequency Shifter Fine/Bipolar, Vibrato Onset, Pitch Shift Tight/Smooth); 42 Tape/Console Colour Headroom calibration; 41 Volume Pedal Invert, Wah MIDI CC/Voicing, Auto Swell Retrigger; 40 Tone EQ Voicing, Cut EQ Slope and Boost Voicing; 39 Dynamic EQ Shape, Console Bass Range and Bass Corner; 38 Limiter Mode and Bitcrusher Drive/Mode; 37 Butter Comp Style and Speed; 36 Cabinet IR dual-IR blending (IR B, Balance, Phase Invert, Time Align); 35 Filter envelope controls, Ring LFO and Output, Volume Pedal, Shimmer Density; 34 Shimmer Bloom; 33 Granulator; 32 additional delays, Digital Delay voice and modulation.

struct EffectParameter
{
  // `name` is also the permanent host parameter name and preset/scene storage
  // key. Change `label` for editor wording; never rename a released `name`.
  const char* name;
  const char* label;
  double initial, minimum, maximum, step;
  const char* unit;
  int position;
  bool exponential = false;
  double power = 1.;
  // Set explicitly for future controls when bumping kEffectStateSchema.
  int introducedIn = kInitialEffectStateSchema;
};
inline constexpr std::array<EffectParameter, kUtilityControls> kEffectParameters{
  {{"Parametric Frequency", "Frequency", 800, 20, 20000, 1, "Hz", 0, true},
   {"Parametric Gain", "Gain", 0, -12, 12, .1, "dB", 1},
   {"Parametric Q", "Q", .7, .1, 20, .01, "", 2},
   {"Boost Gain", "Gain", 6, 0, 18, .1, "dB", 0},
   {"Boost Tilt", "Tilt", 0, -6, 6, .1, "dB", 1},
   {"Filter Cutoff", "Cutoff", 2500, 40, 12000, 1, "Hz", 0, true},
   {"Filter Resonance", "Resonance", .7, .5, 4, .01, "", 1},
   {"Filter Envelope", "Envelope", 0, 0, 4, .01, "oct", 2},
   {"Swell Rise", "Rise", 250, 10, 2000, 1, "ms", 0, true},
   {"Swell Threshold", "Threshold", -42, -72, -12, .1, "dB", 1},
   {"Swell Release", "Release", 120, 20, 800, 1, "ms", 2, true},
   {"Delay Time", "Time", 350, 5, 4000, 1, "ms", 0, false, 2.},
   {"Delay Feedback", "Feedback", 35, 0, 82, .1, "%", 1},
   {"Delay High Cut", "High cut", 5000, 800, 12000, 1, "Hz", 2, true},
   {"Delay Character", "Character", 20, 0, 100, .1, "%", 3},
   {"Delay Mix", "Mix", 25, 0, 100, .1, "%", 6},
   {"Reverb Decay", "Decay", 2, .15, 30, .01, "s", 0, true},
   {"Reverb Size", "Size", 100, 25, 200, .1, "%", 1},
   {"Reverb Damping", "Damping", 5500, 800, 12000, 1, "Hz", 2, true},
   {"Reverb Pre-delay", "Pre-delay", 15, 0, 200, .1, "ms", 3},
   {"Reverb Mix", "Mix", 20, 0, 100, .1, "%", 6},
   {"Mod Rate", "Rate", .8, .05, 10, .01, "Hz", 0, true},
   {"Mod Depth", "Depth", 50, 0, 100, .1, "%", 1},
   {"Mod Feedback", "Feedback", 20, 0, 75, .1, "%", 2},
   {"Mod Character", "Character", 0, 0, 100, .1, "%", 3},
   {"Mod Mix", "Mix", 50, 0, 100, .1, "%", 6},
   {"Tape Drive", "Drive", 0, -12, 12, .1, "dB", 0},
   {"Tape Bump", "Bump", 50, 0, 100, .1, "%", 1},
   {"Tape Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Tape Output", "Output", 0, -18, 6, .1, "dB", 4},
   {"Comp Attack", "Attack", 8, .5, 50, .1, "ms", 3, true},
   {"Comp Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Delay Modulation", "Modulation", 20, 0, 100, .1, "%", 5},
   {"Delay Output", "Output", 0, -18, 6, .1, "dB", 4},
   {"Reverb Modulation", "Modulation", 25, 0, 100, .1, "%", 4},
   {"Reverb Low Cut", "Low cut", 80, 0, 500, 1, "Hz", 5},
   {"Tube Drive", "Drive", 6, 0, 24, .1, "dB", 0},
   {"Tube Asymmetry", "Asymmetry", 25, 0, 100, .1, "%", 3},
   {"Tube Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Tube Output", "Output", 0, -18, 18, .1, "dB", 4},
   {"Punch Attack", "Attack", 25, .5, 50, .1, "ms", 3, true},
   {"Tempo Sync", "Sync", 0, 0, 1, 1, "", 5},
   {"Tempo Division", "Division", 5, 0, 9, 1, "", 0},
   {"Utility Output", "Output", 0, -60, 12, .1, "dB", 4},
   {"Utility Balance", "Balance", 0, -100, 100, .1, "%", 0},
   {"Utility Width", "Width", 0, -100, 100, .1, "%", 1},
   {"Utility Invert L", "Invert L", 0, 0, 1, 1, "", 2},
   {"Utility Invert R", "Invert R", 0, 0, 1, 1, "", 3},
   {"Delay Ping-Pong", "Ping-pong", 0, 0, 1, 1, "", 4},
   {"Chorus Spread", "Spread", 75, 0, 100, .1, "%", 3},
   {"Reverb Stereo Wet", "Stereo wet", 1, 0, 1, 1, "", 4},
   {"Spring Decay", "Decay", 1.8, .3, 4., .01, "s", 0, true},
   {"Spring Dwell", "Dwell", 3, 0, 12, .1, "dB", 1},
   {"Spring Drip", "Drip", 60, 0, 100, .1, "%", 2},
   {"Spring Mix", "Mix", 20, 0, 100, .1, "%", 6},
   {"Spring Output", "Output", 0, -12, 12, .1, "dB", 4},
   {"Wah Position", "Position", 50, 0, 100, .1, "%", 0},
   {"Wah Resonance", "Resonance", 3, 1, 6, .01, "Q", 1},
   {"Wah Register", "Register", 50, 0, 100, .1, "%", 2},
   {"Wah Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Wah Output", "Output", 0, -12, 12, .1, "dB", 4},
   {"Utility Fine Delay", "Fine delay", 0, 0, 20, .01, "ms", 5},
   {"Rotary Slow Rate", "Slow rate", .8, .1, 2, .01, "Hz", 0},
   {"Rotary Fast Rate", "Fast rate", 6, 2, 10, .01, "Hz", 1},
   {"Rotary Fast", "Fast", 0, 0, 1, 1, "", 2},
   {"Rotary Ramp Time", "Ramp time", 1, .1, 5, .01, "s", 3},
   {"Rotary Drive", "Drive", 3, 0, 18, .1, "dB", 4},
   {"Rotary Spread", "Spread", 80, 0, 100, .1, "%", 5},
   {"Rotary Mix", "Mix", 75, 0, 100, .1, "%", 6},
   {"Vibe Vibrato Mode", "Vibrato mode", 0, 0, 1, 1, "", 5},
   {"Limiter Ceiling", "Ceiling", -1, -24, 0, .1, "dB", 0},
   {"Limiter Release", "Release", 75, 10, 500, 1, "ms", 1, true},
   {"Octaver Dry", "Dry", 100, 0, 100, .1, "%", 0},
   {"Octaver 1 Oct Down", "1 oct down", 50, 0, 100, .1, "%", 1},
   {"Octaver 2 Oct Down", "2 oct down", 0, 0, 100, .1, "%", 2},
   {"Octaver High Cut", "High cut", 1000, 80, 5000, 1, "Hz", 3, true},
   {"Octaver Output", "Output", 0, -24, 6, .1, "dB", 4},
   {"Doubler Detune", "Detune", 9, 1, 25, .1, "cents", 0},
   {"Doubler Delay", "Delay", 12, 1, 30, .1, "ms", 1},
   {"Doubler Spread", "Spread", 100, 0, 100, .1, "%", 2},
   {"Doubler Mix", "Mix", 35, 0, 100, .1, "%", 6},
   {"Doubler Output", "Output", 0, -24, 6, .1, "dB", 4},
   {"Freeze Hold", "Hold", 0, 0, 1, 1, "", 0},
   {"Freeze Capture", "Capture", 500, 50, 2000, 1, "ms", 1, true},
   {"Freeze Crossfade", "Crossfade", 20, 1, 100, .1, "ms", 2},
   {"Freeze High Cut", "High cut", 6000, 200, 16000, 1, "Hz", 3, true},
   {"Freeze Held Level", "Held level", 35, 0, 100, .1, "%", 4},
   {"Stutter Window", "Window", 125, 10, 1000, 1, "ms", 0, true},
   {"Stutter Gate Length", "Gate length", 75, 5, 100, .1, "%", 1},
   {"Stutter Edge Fade", "Edge fade", 5, .1, 20, .1, "ms", 2},
   {"Stutter Mix", "Mix", 50, 0, 100, .1, "%", 6},
   {"Crusher Bits", "Bits", 8, 2, 16, 1, "bits", 0},
   {"Crusher Sample Rate", "Sample rate", 12000, 100, 48000, 1, "Hz", 1, true},
   {"Crusher High Cut", "High cut", 8000, 200, 20000, 1, "Hz", 2, true},
   {"Crusher Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Crusher Output", "Output", 0, -24, 6, .1, "dB", 4},
   {"Ring Frequency", "Frequency", 440, 1, 5000, .1, "Hz", 0, true},
   {"Ring Depth", "Depth", 100, 0, 100, .1, "%", 1},
   {"Ring High Cut", "High cut", 12000, 200, 20000, 1, "Hz", 2, true},
   {"Ring Mix", "Mix", 50, 0, 100, .1, "%", 6},
   {"Dual Delay Ratio", "Time ratio", 1.5, .25, 2, .01, "x", 3},
   {"Dual Delay Balance", "Tap balance", 50, 0, 100, .1, "%", 5},
   {"Parametric Notch Mode", "Notch mode", 0, 0, 1, 1, "", 5},
   {"Juno Mode", "Mode", 1, 0, 3, 1, "", 0},
   {"Juno Mix", "Mix", 50, 0, 100, .1, "%", 6},
   {"Juno Brightness", "Brightness", 100, 0, 100, .1, "%", 0},
   {"Shimmer Mix", "Mix", 35, 0, 100, .1, "%", 6},
   {"Shimmer Decay", "Decay", 3.5, .5, 20, .01, "s", 0, true},
   {"Shimmer Damping", "Damping", 5000, 800, 12000, 1, "Hz", 1, true},
   {"Shimmer Pitch", "Pitch", 12, -24, 24, 1, "st", 2},
   {"Shimmer Amount", "Amount", 35, 0, 100, .1, "%", 3},
   {"Shimmer Modulation", "Modulation", 25, 0, 100, .1, "%", 4},
   {"Shimmer Freeze", "Freeze", 0, 0, 1, 1, "", 5},
   {"Shifter Frequency", "Shift", 0, -2000, 2000, 1, "Hz", 0},
   {"Shifter Feedback", "Feedback", 35, 0, 100, .1, "%", 1},
   {"Shifter Delay", "Delay", 120, .05, 1000, .01, "ms", 2, true},
   {"Shifter Sideband", "Sideband", 100, -100, 100, .1, "%", 3},
   {"Shifter High Cut", "High cut", 8000, 200, 12000, 1, "Hz", 4, true},
   {"Shifter Spread", "Spread", 0, 0, 100, .1, "%", 5},
   {"Shifter Mix", "Mix", 50, 0, 100, .1, "%", 6},
   {"Distortion Style", "Style", 0, 0, effect_modes::distortionCount - 1, 1, "", 0},
   {"Distortion Drive", "Drive", 12, 0, 36, .1, "dB", 0},
   {"Distortion High Cut", "High cut", 8000, 200, 12000, 1, "Hz", 1, true},
   {"Distortion Bias", "Bias", 0, -100, 100, .1, "%", 2},
   {"Distortion Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Distortion Output", "Output", -6, -24, 6, .1, "dB", 4},
   {"Noise Learn", "Learn", 0, 0, 1, 1, "", 0},
   {"Noise Sensitivity", "Sensitivity", 1.5, -6, 12, .1, "dB", 1},
   {"Noise Reduction", "Reduction", 24, 0, 48, .1, "dB", 2},
   {"Noise Attack", "Attack", 2, .2, 20, .1, "ms", 3, true},
   {"Noise Release", "Release", 120, 20, 500, 1, "ms", 4, true},
   {"Noise Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Noise Gate Threshold", "Gate threshold", -100, -100, 0, .1, "dB", 5},
   {"Gate Mode", "Mode", 0, 0, 1, 1, "", 3},
   {"Filter Mode", "Mode", 0, 0, 5, 1, "", 0},
   {"LoFi Speed", "Speed", 7.5, 1.875, 30, .001, "ips", 0, true},
   {"LoFi Wow", "Wow", 25, 0, 100, .1, "%", 1},
   {"LoFi Flutter", "Flutter", 20, 0, 100, .1, "%", 2},
   {"LoFi Noise", "Noise", 20, 0, 100, .1, "%", 3},
   {"LoFi Wear", "Wear", 25, 0, 100, .1, "%", 5},
   {"LoFi Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"LoFi Output", "Output", 0, -24, 6, .1, "dB", 4},
   {"Tape Heads", "Heads", 1, 0, 7, 1, "", 3},
   {"Delay Diffusion", "Diffusion", 50, 0, 100, .1, "%", 3},
   {"Air Plate Input", "Input", 0, -18, 0, .1, "dB", 0},
   {"Air Plate Sustain", "Sustain", 50, 0, 100, .1, "%", 1},
   {"Air Plate Resolution", "Resolution", 100, 25, 100, .1, "%", 2},
   {"Air Plate Pre-delay", "Pre-delay", 15, 0, 200, .1, "ms", 3},
   {"Air Plate Mix", "Mix", 18, 0, 100, .1, "%", 6},
   {"Air Plate Low Cut", "Low cut", 100, 0, 500, 1, "Hz", 5},
   {"Air Plate Output", "Output", 0, -18, 6, .1, "dB", 4},
   {"Air Hall Sustain", "Sustain", 50, 0, 95, .1, "%", 0},
   {"Air Hall Resolution", "Resolution", 100, 25, 100, .1, "%", 1},
   {"Air Hall Brightness", "Brightness", 50, 0, 100, .1, "%", 2},
   {"Air Hall Early Level", "Early level", 50, 0, 100, .1, "%", 3},
   {"Air Hall Position", "Position", 50, 0, 100, 1, "%", 5},
   {"Air Hall Mix", "Mix", 20, 0, 100, .1, "%", 6},
   {"Air Hall Output", "Output", 0, -18, 6, .1, "dB", 4},
   {"Space Replace", "Replace", 50, 5, 100, .1, "%", 0},
   {"Space Brightness", "Brightness", 50, 5, 100, .1, "%", 1},
   {"Space Detune", "Detune", 35, 0, 100, .1, "%", 2},
   {"Space Size", "Size", 60, 5, 100, .1, "%", 3},
   {"Space Resolution", "Resolution", 100, 25, 100, .1, "%", 5},
   {"Space Mix", "Mix", 25, 0, 100, .1, "%", 6},
   {"Space Output", "Output", 0, -18, 6, .1, "dB", 4},
   {"Cosmic Time", "Time", 500, 20, 8000, 1, "ms", 0, false, 2.},
   {"Cosmic Warp", "Warp", 65, 0, 100, .1, "%", 1},
   {"Cosmic Feedback", "Feedback", 65, 0, 98, .1, "%", 2},
   {"Cosmic Density", "Density", 80, 0, 100, .1, "%", 3},
   {"Cosmic High Cut", "High cut", 6000, 200, 16000, 1, "Hz", 4, true},
   {"Cosmic Modulation", "Modulation", 25, 0, 100, .1, "%", 5},
   {"Cosmic Mix", "Mix", 25, 0, 100, .1, "%", 6},
   {"Cosmic Style", "Style", 0, 0, effect_modes::cosmicCount-1, 1, "", 0},
   {"Strip Low Cut", "Low cut", 0, 0, 100, .1, "%", 0},
   {"Strip High Cut", "High cut", 100, 0, 100, .1, "%", 1},
   {"Strip Compress", "Compress", 40, 0, 100, .1, "%", 2},
   {"Strip Comp Speed", "Comp speed", 25, 0, 100, .1, "%", 3},
   {"Strip Saturate", "Saturate", 15, 0, 100, .1, "%", 5},
   {"Strip Output", "Output", -2, -18, 6, .1, "dB", 4},
   {"Strip Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Console Colour Input", "Input", 0, -18, 18, .1, "dB", 0},
   {"Console Colour Output", "Output", 0, -18, 18, .1, "dB", 4},
   {"Console Colour Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Console Colour Desk", "Desk", 0, 0, 7, 1, "", 0},
   {"Console EQ Treble", "Treble", 0, -6, 6, .1, "dB", 0},
   {"Console EQ Mid", "Mid", 0, -6, 6, .1, "dB", 1},
   {"Console EQ Bass", "Bass", 0, -6, 6, .1, "dB", 2},
   {"Console EQ Treble Freq", "Treble freq", 4750, 1000, 16000, 1, "Hz", 3, true},
   {"Console EQ Bass Freq", "Bass freq", 300, 300, 16000, 1, "Hz", 4, true},
   {"Console EQ High Cut", "High cut", 100, 0, 100, .1, "%", 6},
   {"Console EQ Low Cut", "Low cut", 0, 0, 100, .1, "%", 5},
   {"Butter Compress", "Compress", 35, 0, 100, .1, "%", 0},
   {"Butter Output", "Output", -1, -18, 6, .1, "dB", 4},
   {"Butter Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Black Threshold", "Threshold", -55, -74, -10, .1, "dB", 0},
   {"Black Mix", "Mix", 100, 0, 100, .1, "%", 6},
   {"Black Output", "Output", 0, -18, 6, .1, "dB", 4},
   {"Black Mode", "Mode", 0, 0, 1, 1, "", 0},
   {"Limiter Clip", "Clip", 0, 0, 100, .1, "%", 2},
   {"Black Hold", "Hold", 0, 0, 200, .1, "ms", 1, false, 2., 2},
   {"Pedal Style", "Style", 0, 0, effect_modes::pedalCount - 1, 1, "", 0, false, 1., 3},
   {"Pedal Drive", "Drive", 9, 0, 36, .1, "dB", 0, false, 1., 3},
   {"Pedal High Cut", "High cut", 5500, 200, 12000, 1, "Hz", 1, true, 1., 3},
   {"Pedal Body", "Body", 0, -6, 6, .1, "dB", 2, false, 1., 3},
   {"Pedal Split", "Split", 180, 50, 500, 1, "Hz", 5, true, 1., 3},
   {"Pedal Low Keep", "Low keep", 0, 0, 100, .1, "%", 6, false, 1., 3},
   {"Pedal Output", "Output", -6, -24, 12, .1, "dB", 4, false, 1., 3},
   {"Pedal Mix", "Mix", 100, 0, 100, .1, "%", 7, false, 1., 3},
   {"Pedal Character", "Character", 0, -100, 100, .1, "%", 3, false, 1., 4},
   {"Parametric Low Q", "Low Q", .7071067811865476, .1, 4, .01, "", 5, false, 1., 5},
   {"Parametric High Q", "High Q", .7071067811865476, .1, 4, .01, "", 7, false, 1., 5},
   {"Parametric Shelf Gain", "Shelf gain", 0, -12, 12, .1, "dB", 3, false, 1., 5},
   {"Parametric Low Mode", "Low", 0, 0, 1, 1, "", 0, false, 1., 5},
   {"IR Input", "Input", 0, -36, 18, .1, "dB", 0, false, 1., 7},
   {"IR Mix", "Mix", 100, 0, 100, .1, "%", 5, false, 1., 7},
   {"IR Pre-delay", "Pre-delay", 0, 0, 500, .1, "ms", 3, false, 2., 7},
   {"IR Low Cut", "Low cut", 0, 0, 2000, 1, "Hz", 1, false, 2., 7},
   {"IR High Cut", "High cut", 20000, 200, 20000, 1, "Hz", 2, true, 1., 7},
   {"IR Length", "Length", 0, 0, 1, 1, "", 0, false, 1., 7},
   {"Tone Mid Frequency", "Mid freq", 800, 100, 4000, 1, "Hz", 0, false, 1., 8},
   {"EQ Output", "Output", 0, -24, 12, 0.1, "dB", 0, false, 1., 8},
   {"Boost Mid Gain", "Mid gain", 0, -12, 12, 0.1, "dB", 0, false, 1., 8},
   {"Tube High Cut", "High cut", 20000, 1000, 20000, 1, "Hz", 0, false, 1., 8},
   {"Gate Attack", "Attack", 0, 0, 20, 0.1, "ms", 0, false, 1., 8},
   {"Gate Hold", "Hold", 0, 0, 300, 0.1, "ms", 0, false, 1., 8},
   {"Gate Hysteresis", "Hysteresis", 3, 0, 12, 0.1, "dB", 0, false, 1., 8},
   {"Smooth Ratio", "Ratio", 2.5, 1, 20, 0.1, ":1", 0, false, 1., 8},
   {"Punch Ratio", "Ratio", 4, 1, 20, 0.1, ":1", 0, false, 1., 8},
   {"Comp Detector Low Cut", "Detector cut", 0, 0, 500, 1, "Hz", 0, false, 1., 8},
   {"Strip Input", "Input", 0, -18, 18, 0.1, "dB", 0, false, 1., 8},
   {"Limiter Input", "Input", 0, 0, 24, 0.1, "dB", 0, false, 1., 8},
   {"Chorus Base Delay", "Base delay", 18, 8, 35, 0.1, "ms", 0, false, 1., 8},
   {"Juno Width", "Width", 100, 0, 100, 0.1, "%", 0, false, 1., 8},
   {"Flanger Manual Delay", "Manual", 3, 3, 15, 0.01, "ms", 0, false, 1., 8},
   {"Mod Stereo Phase", "Stereo phase", 0, 0, 100, 0.1, "%", 0, false, 1., 8},
   {"Phaser Stages", "Stages", 1, 0, 3, 1, "", 0, false, 1., 8},
   {"Vibrato Rise", "Rise", 0, 0, 2000, 1, "ms", 0, false, 1., 8},
   {"Rotary Horn Drum Balance", "Horn / drum", 0, -100, 100, 0.1, "%", 0, false, 1., 8},
   {"Vibe Stereo Spread", "Spread", 0, 0, 100, 0.1, "%", 0, false, 1., 8},
   {"Ring Carrier Shape", "Carrier", 0, 0, 2, 1, "", 0, false, 1., 8},
   {"Octaver Tracking Filter", "Tracking filter", 450, 80, 1200, 1, "Hz", 0, false, 1., 8},
   {"Doubler Humanize", "Humanize", 0, 0, 100, 0.1, "%", 0, false, 1., 8},
   {"Doubler High Cut", "High cut", 20000, 1000, 20000, 1, "Hz", 0, false, 1., 8},
   {"Delay Duck Release", "Duck release", 150, 10, 1000, 1, "ms", 0, false, 1., 8},
   {"Reverse Feedback", "Feedback", 0, 0, 75, 0.1, "%", 0, false, 1., 8},
   {"Reverb Ducking", "Ducking", 0, 0, 100, 0.1, "%", 0, false, 1., 8},
   {"Spring Pre-delay", "Pre-delay", 0, 0, 200, 0.1, "ms", 0, false, 1., 8},
   {"Freeze Fade In", "Fade in", 5, 1, 2000, 1, "ms", 0, false, 1., 8},
   {"Freeze Fade Out", "Fade out", 5, 1, 4000, 1, "ms", 0, false, 1., 8},
   {"Stutter Hold", "Hold", 0, 0, 1, 1, "", 0, false, 1., 8},
   {"LoFi Drive", "Drive", 0, 0, 24, 0.1, "dB", 0, false, 1., 8},
   {"Utility Channel Mode", "Channels", 0, 0, 3, 1, "", 0, false, 1., 8},
   {"Utility Channel Delay", "Channel delay", 0, -20, 20, 0.01, "ms", 0, false, 1., 8},
   {"Swell Curve", "Rise curve", 1, 0.25, 4, 0.01, "", 0, false, 1., 8},
   {"Swell Re-arm Hold", "Re-arm hold", 40, 0, 500, 1, "ms", 0, false, 1., 8},
   {"Swell Mix", "Mix", 100, 0, 100, 0.1, "%", 0, false, 1., 8},
   {"Delay Time Change", "Time change", 0, 0, 1, 1, "", 0, false, 1., 12},
   {"Pedal Comp Sustain", "Sustain", 40, 0, 100, 0.1, "%", 0, false, 1., 13},
   {"Pedal Comp Attack", "Attack", 1, 0, 1, 1, "", 1, false, 1., 13},
   {"Pedal Comp Focus", "Body / Pick", 0, -100, 100, 0.1, "%", 2, false, 1., 13},
   {"Pedal Comp Blend", "Blend", 70, 0, 100, 0.1, "%", 6, false, 1., 13},
   {"Pedal Comp Level", "Level", 0, -12, 12, 0.1, "dB", 4, false, 1., 13},
   {"Pedal Comp Pickup", "Pickup", 1, 0, 2, 1, "", 0, false, 1., 13},
   {"Chorus Voices", "Voices", 0, 0, 1, 1, "", 0, false, 1., 14},
   {"Spring Tank", "Tank", 0, 0, 1, 1, "", 0, false, 1., 15},
   {"Dynamic EQ Frequency", "Frequency", 800, 20, 20000, 1, "Hz", 0, true, 1., 16},
   {"Dynamic EQ Q", "Q", 1, 0.2, 12, 0.01, "", 1, false, 1., 16},
   {"Dynamic EQ Threshold", "Threshold", -24, -72, 0, 0.1, "dB", 2, false, 1., 16},
   {"Dynamic EQ Range", "Range", 6, 0, 18, 0.1, "dB", 3, false, 1., 16},
   {"Dynamic EQ Attack", "Attack", 5, 0.2, 100, 0.1, "ms", 4, true, 1., 16},
   {"Dynamic EQ Release", "Release", 120, 10, 1000, 1, "ms", 5, true, 1., 16},
   {"Dynamic EQ Output", "Output", 0, -24, 12, 0.1, "dB", 6, false, 1., 16},
   {"Dynamic EQ Mix", "Mix", 100, 0, 100, 0.1, "%", 7, false, 1., 16},
   {"Transient Attack", "Attack", 0, -12, 12, 0.1, "dB", 0, false, 1., 17},
   {"Transient Sustain", "Sustain", 0, -12, 12, 0.1, "dB", 1, false, 1., 17},
   {"Transient Recovery", "Recovery", 100, 20, 500, 1, "ms", 2, true, 1., 17},
   {"Transient Sensitivity", "Sensitivity", 50, 0, 100, 0.1, "%", 3, false, 1., 17},
   {"Transient Output", "Output", 0, -24, 12, 0.1, "dB", 4, false, 1., 17},
   {"Transient Mix", "Mix", 100, 0, 100, 0.1, "%", 5, false, 1., 17},
   {"Harmonic Crossover", "Crossover", 500, 200, 2000, 1, "Hz", 3, true, 1., 18},
   // Multiband Dynamics: neutral bank defaults; the splits and Threshold are edited in the display.
   {"Multiband Depth", "Depth", 100, 0, 100, 0.1, "%", 0, false, 1., 19},
   {"Multiband Downward", "Downward", 0, 0, 100, 0.1, "%", 1, false, 1., 19},
   {"Multiband Upward", "Upward", 0, 0, 100, 0.1, "%", 2, false, 1., 19},
   {"Multiband Time", "Time", 100, 10, 1000, 1, "%", 3, true, 1., 19},
   {"Multiband Low", "Low", 0, -12, 12, 0.1, "dB", 4, false, 1., 19},
   {"Multiband Mid", "Mid", 0, -12, 12, 0.1, "dB", 5, false, 1., 19},
   {"Multiband High", "High", 0, -12, 12, 0.1, "dB", 6, false, 1., 19},
   {"Multiband Output", "Output", 0, -24, 12, 0.1, "dB", 7, false, 1., 19},
   {"Multiband Low Split", "Low split", 150, 40, 1000, 1, "Hz", 0, true, 1., 19},
   {"Multiband High Split", "High split", 2500, 1000, 12000, 1, "Hz", 0, true, 1., 19},
   {"Multiband Threshold", "Threshold", -30, -60, 0, 0.1, "dB", 0, false, 1., 19},
   // Graphic EQ: band labels follow the Voicing (effect_presentation::Label).
   {"Graphic Band 1", "Band 1", 0, -15, 15, 0.1, "dB", 0, false, 1., 20},
   {"Graphic Band 2", "Band 2", 0, -15, 15, 0.1, "dB", 1, false, 1., 20},
   {"Graphic Band 3", "Band 3", 0, -15, 15, 0.1, "dB", 2, false, 1., 20},
   {"Graphic Band 4", "Band 4", 0, -15, 15, 0.1, "dB", 3, false, 1., 20},
   {"Graphic Band 5", "Band 5", 0, -15, 15, 0.1, "dB", 4, false, 1., 20},
   {"Graphic Band 6", "Band 6", 0, -15, 15, 0.1, "dB", 5, false, 1., 20},
   {"Graphic Band 7", "Band 7", 0, -15, 15, 0.1, "dB", 6, false, 1., 20},
   {"Graphic Level", "Level", 0, -15, 15, 0.1, "dB", 7, false, 1., 20},
   {"Graphic Voicing", "Voicing", 0, 0, 2, 1, "", 0, false, 1., 20},
   {"Pitch Interval", "Interval", 0, -24, 24, 0.01, "st", 0, false, 1., 22},
   {"Pitch Fine", "Fine tune", 0, -50, 50, 0.1, "cents", 1, false, 1., 22},
   {"Pitch High Cut", "High cut", 16000, 800, 16000, 1, "Hz", 2, true, 1., 22},
   {"Pitch Output", "Output", 0, -18, 6, 0.1, "dB", 3, false, 1., 22},
   {"Pitch Mix", "Mix", 0, 0, 100, 0.1, "%", 4, false, 1., 22},
   {"Distortion Low Preserve", "Low preserve", 0, 0, 1000, 1, "Hz", 3, false, 2., 26},
   {"Noise Gate Release", "Gate release", 40, 1, 500, 1, "ms", 7, false, 2., 27},
   {"Noise Tracking", "Tracking", 0, 0, 1, 1, "", 0, false, 1., 28},
   {"Noise Protect Attack", "Protect attack", 100, 0, 100, 1, "%", 0, false, 1., 29},
   {"AI Gate Reduction", "Reduction", 40, 0, 60, .1, "dB", 0, false, 1., 30},
   {"AI Gate Sensitivity", "Sensitivity", 0, -100, 100, 1, "%", 1, false, 1., 30},
   {"AI Gate Mix", "Mix", 100, 0, 100, .1, "%", 6, false, 1., 30},
   {"AI Gate Protect Attack", "Protect attack", 50, 0, 100, .1, "%", 2, false, 1., 30},
   {"Pedal Dist Style", "Style", 0, 0, effect_modes::pedalDistortionCount - 1, 1, "", 0, false, 1., 31},
   {"Pedal Dist Gain", "Gain", 50, 0, 100, .1, "%", 0, false, 1., 31},
   {"Pedal Dist Tight", "Tight", 0, -100, 100, .1, "%", 5, false, 1., 31},
   {"Pedal Dist Bass", "Bass", 0, -12, 12, .1, "dB", 1, false, 1., 31},
   {"Pedal Dist Mid", "Mid", 0, -12, 12, .1, "dB", 2, false, 1., 31},
   {"Pedal Dist Mid Freq", "Mid freq", 800, 200, 5000, 1, "Hz", 6, true, 1., 31},
   {"Pedal Dist Treble", "Treble", 0, -12, 12, .1, "dB", 3, false, 1., 31},
   {"Pedal Dist Level", "Level", 0, -24, 12, .1, "dB", 4, false, 1., 31},
   {"Pedal Dist Mix", "Mix", 100, 0, 100, .1, "%", 7, false, 1., 31},
   {"Space Echo Heads", "Mode", 4, 0, 7, 1, "", 0, false, 1., 32},
   {"BBD Voice", "Mode", 1, 0, 4, 1, "", 0, false, 1., 32},
   {"Pitch Delay Mode", "Mode", 0, 0, 2, 1, "", 0, false, 1., 32},
   {"Delay Feedback FX", "Mode", 0, 0, 3, 1, "", 0, false, 1., 32},
   {"Pattern Delay Mode", "Mode", 0, 0, 3, 1, "", 0, false, 1., 32},
   {"Granular Delay Mode", "Mode", 0, 0, 3, 1, "", 0, false, 1., 32},
   {"Delay Spring", "Reverb", 20, 0, 100, 0.1, "%", 5, false, 1., 32},
   {"Delay Rate", "Rate", 0.8, 0.05, 20, 0.01, "Hz", 3, true, 1., 32},
   {"Delay Depth", "Depth", 30, 0, 100, 0.1, "%", 5, false, 1., 32},
   {"Delay Resonance", "Resonance", 25, 0, 100, 0.1, "%", 6, false, 1., 32},
   {"Delay Rate Sync", "Rate sync", 0, 0, 1, 1, "", 0, false, 1., 32},
   {"Delay Interval", "Interval", 12, -12, 12, 1, "st", 3, false, 1., 32},
   {"Delay Detune", "Detune", 0, 0, 25, 0.1, "cent", 5, false, 1., 32},
   {"Delay Shift Blend", "Shift blend", 35, 0, 100, 0.1, "%", 6, false, 1., 32},
   {"Delay Width", "Width", 80, 0, 100, 0.1, "%", 3, false, 1., 32},
   {"Delay Carrier", "Carrier", 110, 10, 2000, 0.1, "Hz", 3, true, 1., 32},
   {"Granular Grain", "Grain", 80, 12, 1000, 1, "ms", 3, true, 1., 32},
   {"Granular Scatter", "Scatter", 35, 0, 100, 0.1, "%", 5, false, 1., 32},
   {"Granular Density", "Density", 50, 0, 100, 0.1, "%", 6, false, 1., 32},
   {"Pattern Tap 1 Time", "Tap 1 time", 25, 5, 100, 0.1, "%", 0, false, 1., 32},
   {"Pattern Tap 2 Time", "Tap 2 time", 50, 5, 100, 0.1, "%", 1, false, 1., 32},
   {"Pattern Tap 3 Time", "Tap 3 time", 75, 5, 100, 0.1, "%", 2, false, 1., 32},
   {"Pattern Tap 4 Time", "Tap 4 time", 100, 5, 100, 0.1, "%", 3, false, 1., 32},
   {"Pattern Tap 1 Level", "Tap 1 level", 100, 0, 100, 0.1, "%", 4, false, 1., 32},
   {"Pattern Tap 2 Level", "Tap 2 level", 100, 0, 100, 0.1, "%", 5, false, 1., 32},
   {"Pattern Tap 3 Level", "Tap 3 level", 100, 0, 100, 0.1, "%", 6, false, 1., 32},
   {"Pattern Tap 4 Level", "Tap 4 level", 100, 0, 100, 0.1, "%", 7, false, 1., 32},
   {"Pattern Tap 1 Pan", "Tap 1 pan", -80, -100, 100, 0.1, "%", 0, false, 1., 32},
   {"Pattern Tap 2 Pan", "Tap 2 pan", 80, -100, 100, 0.1, "%", 1, false, 1., 32},
   {"Pattern Tap 3 Pan", "Tap 3 pan", -50, -100, 100, 0.1, "%", 2, false, 1., 32},
   {"Pattern Tap 4 Pan", "Tap 4 pan", 50, -100, 100, 0.1, "%", 3, false, 1., 32},
   {"Digital Delay Voice", "Voice", 0, 0, 2, 1, "", 0, false, 1., 32},
   // Granulator: Mode sets the grains' timing, pitch and motion; the knobs play it.
   {"Granulator Mode", "Mode", 0, 0, effect_modes::granulatorCount - 1, 1, "", 0, false, 1., 33},
   {"Granulator Position", "Position", 15, 0, 100, .1, "%", 0, false, 1., 33},
   {"Granulator Size", "Size", 180, 10, 1000, 1, "ms", 1, true, 1., 33},
   {"Granulator Activity", "Activity", 50, 0, 100, .1, "%", 2, false, 1., 33},
   {"Granulator Shape", "Shape", 50, 0, 100, .1, "%", 3, false, 1., 33},
   {"Granulator Filter", "Filter", 0, -100, 100, .1, "%", 4, false, 1., 33},
   {"Granulator Repeats", "Repeats", 20, 0, 100, .1, "%", 5, false, 1., 33},
   {"Granulator Space", "Space", 30, 0, 100, .1, "%", 6, false, 1., 33},
   {"Granulator Mix", "Mix", 40, 0, 100, .1, "%", 7, false, 1., 33},
   {"Granulator Freeze", "Freeze", 0, 0, 1, 1, "", 0, false, 1., 33},
   {"Shimmer Bloom", "Bloom", 0, 0, 100, .1, "%", 7, false, 1., 34},
   {"Filter Sensitivity", "Sensitivity", 0, -24, 24, 0.1, "dB", 0, false, 1., 35},
   {"Filter Decay", "Decay", 80, 20, 2000, 1, "ms", 0, true, 1., 35},
   {"Filter Down Sweep", "Down sweep", 0, 0, 1, 1, "", 0, false, 1., 35},
   {"Filter Output", "Output", 0, -24, 24, 0.1, "dB", 0, false, 1., 35},
   {"Filter Mix", "Mix", 100, 0, 100, 0.1, "%", 0, false, 1., 35},
   {"Ring LFO Rate", "LFO rate", 1, 0.05, 10, 0.01, "Hz", 0, true, 1., 35},
   {"Ring LFO Sweep", "Sweep", 0, 0, 100, 0.1, "%", 0, false, 1., 35},
   {"Volume Pedal Position", "Position", 100, 0, 100, 0.1, "%", 0, false, 1., 35},
   {"Volume Pedal Curve", "Curve", 0, -100, 100, 0.1, "%", 0, false, 1., 35},
   {"Volume Pedal Heel", "Heel level", -60, -60, 0, 0.1, "dB", 0, false, 1., 35},
   {"Volume Pedal Toe", "Toe level", 0, -24, 12, 0.1, "dB", 0, false, 1., 35},
   {"Volume Pedal Smoothing", "Smoothing", 20, 1, 500, 1, "ms", 0, true, 1., 35},
   {"Volume Pedal MIDI CC", "MIDI CC", 11, 0, 127, 1, "", 0, false, 1., 35},
   {"Ring Output", "Output", 0, -24, 24, 0.1, "dB", 0, false, 1., 35},
   {"Shimmer Density", "Density", 100, 0, 100, .1, "%", 5, false, 1., 35},
   {"IR Balance", "Balance", 50, 0, 100, .1, "%", 5, false, 1., 36},
   {"IR B Phase Invert", "Invert B", 0, 0, 1, 1, "", 0, false, 1., 36},
   {"IR Time Align", "Align", 0, -5, 5, .01, "ms", 6, false, 1., 36},
   {"Butter Style", "Style", 0, 0, 2, 1, "", 0, false, 1., 37},
   {"Butter Speed", "Speed", 50, 0, 100, .1, "%", 1, false, 1., 37},
   {"Limiter Mode", "Mode", 0, 0, 1, 1, "", 0, false, 1., 38},
   {"Bitcrusher Drive", "Drive", 0, 0, 30, .1, "dB", 0, false, 1., 38},
   {"Bitcrusher Mode", "Mode", 0, 0, 2, 1, "", 0, false, 1., 38},
   {"Dynamic EQ Shape", "Shape", 0, 0, 2, 1, "", 0, false, 1., 39},
   {"Console Bass Range", "Bass range", 0, 0, 1, 1, "", 0, false, 1., 39},
   {"Console Bass Low Freq", "Bass corner", 120, 30, 1600, 1, "Hz", 4, true, 1., 39},
   {"Tone EQ Voicing", "Voicing", 0, 0, 3, 1, "", 0, false, 1., 40},
   {"Cut EQ Slope", "Slope", 1, 0, 3, 1, "", 0, false, 1., 40},
   {"Boost Voicing", "Voicing", 0, 0, 2, 1, "", 0, false, 1., 40},
   {"Volume Pedal Invert", "Invert", 0, 0, 1, 1, "", 0, false, 1., 41},
   {"Wah MIDI CC", "MIDI CC", 0, 0, 127, 1, "", 3, false, 1., 41},
   {"Wah Voicing", "Voicing", 0, 0, 2, 1, "", 0, false, 1., 41},
   {"Auto Swell Retrigger", "Retrigger", 0, 0, 1, 1, "", 0, false, 1., 41},
   {"Tape Headroom", "Headroom", 0, 0, 1, 1, "", 0, false, 1., 42},
   {"Colour Headroom", "Headroom", 0, 0, 1, 1, "", 0, false, 1., 42},
   {"Flanger Mode", "Mode", 0, 0, 2, 1, "", 0, false, 1., 43},
   {"Uni-Vibe Voicing", "Voicing", 0, 0, 1, 1, "", 0, false, 1., 43},
   {"Tremolo Mode", "Mode", 0, 0, 3, 1, "", 0, false, 1., 43},
   {"Harmonic Trem Voicing", "Voicing", 0, 0, 1, 1, "", 0, false, 1., 43},
   {"Shift Mode", "Mode", 0, 0, 3, 1, "", 0, false, 1., 43},
   {"Vibrato Retrigger", "Retrigger", 0, 0, 1, 1, "", 0, false, 1., 43},
   {"Pitch Mode", "Mode", 0, 0, 2, 1, "", 0, false, 1., 43},
   {"Tape Wow", "Wow", 0, 0, 100, .1, "%", 2, false, 1., 44},
   {"Tape Flutter", "Flutter", 0, 0, 100, .1, "%", 3, false, 1., 44},
   {"Pedal Level Match", "Level match", 0, 0, 1, 1, "", 0, false, 1., 45},
   {"Rotary Wet Output", "Wet output", 0, -24, 12, .1, "dB", 6, false, 1., 45},
   {"Stereo Frequency", "Frequency", 2400, 100, 12000, 1, "Hz", 0, true, 1., 46},
   {"Stereo Bandwidth", "Bandwidth", 2, .5, 5, .01, "oct", 1, false, 1., 46},
   {"Stereo Width", "Width", 100, 0, 200, .1, "%", 2, false, 1., 46},
   {"Stereo Depth", "Depth", 35, 0, 100, .1, "%", 3, false, 1., 46},
   {"Stereo Bass Protect", "Bass protect", 150, 40, 800, 1, "Hz", 4, true, 1., 46},
   {"Stereo Mix", "Mix", 50, 0, 100, .1, "%", 5, false, 1., 46},
   {"Room Bass Decay", "Bass decay", 65, 20, 100, .1, "%", 6, false, 1., 46},
   {"Hall Bass Decay", "Bass decay", 90, 20, 100, .1, "%", 0, false, 1., 46},
   {"Tape Echo Pan", "Echo pan", 0, -100, 100, .1, "%", 0, false, 1., 46},
   {"Tape Spring Pan", "Reverb pan", 0, -100, 100, .1, "%", 1, false, 1., 46},
   {"Opto Ratio", "Ratio", 3, 1, 10, .1, ":1", 0, false, 1., 47},
   {"Space Echo Reverb", "Reverb type", 0, 0, 3, 1, "", 0, false, 1., 48}}};
static_assert([] {
  for (int i = 0; i < kUtilityControls; ++i)
  {
    const auto& p = kEffectParameters[i];
    if (!p.name || !p.label || p.minimum > p.initial || p.initial > p.maximum || p.step <= 0. || p.power <= 0.
        || p.position < 0 || p.position >= 8 || p.introducedIn < kInitialEffectStateSchema
        || p.introducedIn > kEffectStateSchema)
      return false;
    if (i >= uToneMidFrequency && std::string_view(p.name).size() + 7 >= 32) return false;
    const auto choices = EffectChoices(i);
    if (!choices.empty() && (p.minimum != 0. || p.maximum != choices.size() - 1 || p.step != 1.)) return false;
    if (IsAlgorithmMode(i))
    {
      const auto identities = AlgorithmIdentities(i);
      if (identities.size() != static_cast<size_t>(p.maximum + 1))
        return false;
      for (size_t mode = 0; mode < identities.size(); ++mode)
      {
        if (identities[mode].value != mode || !identities[mode].key || !identities[mode].key[0])
          return false;
        for (size_t previous = 0; previous < mode; ++previous)
          if (std::string_view(identities[mode].key) == identities[previous].key)
            return false;
      }
    }
  }
  return true;
}(), "Every utility parameter needs a valid descriptor and one of the seven editor positions");
inline constexpr int ExpandedDelayModeControl(SlotEffect effect)
{
  return uSpaceHeads + static_cast<int>(effect) - static_cast<int>(SlotEffect::SpaceTapeEcho);
}
// Head masks per Mode; Reverb only plays no heads.
inline constexpr std::array<unsigned, 8> spaceHeads{1, 2, 4, 3, 5, 6, 7, 0};
inline constexpr double HeadFraction(int head) { return (head + 1.) / 3.; }
// Space Tape Echo's loop gain for Feedback in percent: unchanged up to 60%, then rising
// smoothly (matching slope) to 1.25 at 82%, so the top of the range self-oscillates like
// an RE-201's Intensity. The tape stage's saturation bounds the runaway.
inline constexpr double SpaceTapeFeedback(double percent)
{
  const double f = .01 * percent, over = f > .6 ? f - .6 : 0.;
  return f + (.43 / (.22 * .22)) * over * over;
}
// Bucket Brigade loop gain for Feedback in percent: unchanged up to 65%, then rising
// smoothly (matching slope) to 1.22 at 82% so high settings reach analog self-oscillation
// bounded by the oversampled tanh BBD saturation stage.
inline constexpr double BBDFeedback(double percent)
{
  const double f = .01 * percent, over = f > .65 ? f - .65 : 0.;
  return f + (.40 / (.17 * .17)) * over * over;
}
inline constexpr bool IsExpandedDelay(SlotEffect e)
{ return e >= SlotEffect::SpaceTapeEcho && e <= SlotEffect::GranularDelay; }

inline bool IsDelay(SlotEffect e)
{
  if (IsExpandedDelay(e)) return true;
  switch (e)
  {
    case SlotEffect::DigitalDelay: case SlotEffect::AnalogDelay: case SlotEffect::TapeDelay:
    case SlotEffect::ReverseDelay: case SlotEffect::DualDelay: case SlotEffect::MultiHeadDelay: case SlotEffect::DiffusedDelay: return true;
    default: return false;
  }
}
inline bool IsReverb(SlotEffect e)
{
  switch (e)
  {
    case SlotEffect::RoomReverb: case SlotEffect::PlateReverb:
    case SlotEffect::CloudReverb: case SlotEffect::HallReverb: case SlotEffect::SpringReverb:
    case SlotEffect::AirPlate: case SlotEffect::AirHall: case SlotEffect::GalacticSpace: return true;
    default: return false;
  }
}
// Delays and reverbs whose tail rings out after bypass when the rig's Trails is on.
// Freeze and Stutter hold captured audio instead and keep their own bypass.
inline bool IsTrailEffect(SlotEffect e)
{ return IsDelay(e) || IsReverb(e) || e == SlotEffect::ShimmerReverb || e == SlotEffect::CosmicEcho || e == SlotEffect::Granulator; }
inline bool IsModulation(SlotEffect e)
{
  switch (e)
  {
    case SlotEffect::Chorus: case SlotEffect::Flanger: case SlotEffect::Phaser:
    case SlotEffect::Tremolo: case SlotEffect::Vibrato: case SlotEffect::HarmonicTremolo: return true;
    default: return false;
  }
}
// These processors own both channel histories or a linked detector. The other
// built-ins use separate Prepared channel instances; enum order is immaterial.
inline bool UsesCoupledStereo(SlotEffect e)
{
  if (IsExpandedDelay(e)) return true;
  switch (e)
  {
    case SlotEffect::NoiseGate: case SlotEffect::SmoothComp: case SlotEffect::PunchComp: case SlotEffect::OptoComp: case SlotEffect::AutoSwell:
    case SlotEffect::SynthFilter:
    case SlotEffect::Rotary: case SlotEffect::Limiter: case SlotEffect::Octaver:
    case SlotEffect::StereoModule: case SlotEffect::Doubler: case SlotEffect::ReverseDelay: case SlotEffect::DualDelay:
    case SlotEffect::Freeze: case SlotEffect::Stutter: case SlotEffect::ShimmerReverb:
    case SlotEffect::JunoChorus:
    case SlotEffect::FrequencyShifter:
    case SlotEffect::NoisePrint: case SlotEffect::AIGate: case SlotEffect::LoFiTape:
    case SlotEffect::RoomReverb: case SlotEffect::PlateReverb: case SlotEffect::CloudReverb: case SlotEffect::HallReverb:
    case SlotEffect::AirPlate: case SlotEffect::AirHall: case SlotEffect::GalacticSpace:
    case SlotEffect::MultiHeadDelay: case SlotEffect::DiffusedDelay: case SlotEffect::CosmicEcho:
    case SlotEffect::OutboardChannel: case SlotEffect::ConsoleColour: case SlotEffect::ConsoleEQ: case SlotEffect::ButterComp:
    case SlotEffect::DynamicEQ: case SlotEffect::TransientShaper: case SlotEffect::Multiband: case SlotEffect::GraphicEQ:
    case SlotEffect::PitchShift:
    case SlotEffect::DigitalBlack: case SlotEffect::PedalComp: case SlotEffect::Granulator: return true;
    default: return false;
  }
}
inline bool UsesUtility(SlotEffect e, int p)
{
  if (IsExpandedDelay(e))
  {
    if (p == uDelayTime || p == uDelayFeedback || p == uDelayTone || p == uDelayMix || p == uDelayOutput)
      return true;
    switch (e)
    {
      case SlotEffect::SpaceTapeEcho:
        return p == uSpaceHeads || p == uDelayCharacter || p == uDelayMotion || p == uEchoSpring
               || p == uTapeEchoPan || p == uTapeSpringPan || p == uEchoReverb;
      case SlotEffect::BucketBrigade:
        return p == uBBDVoice || p == uDelayCharacter || p == uDelayMotion || p == uEchoRate;
      case SlotEffect::PitchDelay:
        return p == uPitchDelayMode || p == uEchoInterval || p == uEchoDetune || p == uEchoShiftBlend;
      case SlotEffect::FeedbackFXDelay:
        return p == uFeedbackFX || p == uEchoRate || p == uEchoDepth || p == uEchoResonance
          || p == uEchoRateSync || p == uEchoRingRate;
      case SlotEffect::PatternDelay:
        return p == uPatternFeedback || p == uEchoWidth || (p >= uTapTime1 && p <= uTapPan4);
      case SlotEffect::GranularDelay:
        return p == uGrainDelayMode || p == uGrainLength || p == uGrainScatter || p == uGrainDensity || p == uEchoInterval;
      default: return false;
    }
  }
  if (p >= uAIGateReduction && p <= uAIGateAttackProtection) return e == SlotEffect::AIGate;
  if (p >= uPDistStyle && p <= uPDistMix) return e == SlotEffect::PedalDistortion;
  if (p >= uGranulatorMode && p <= uGranulatorFreeze) return e == SlotEffect::Granulator;
  if (p >= uFilterSensitivity && p <= uFilterMix) return e == SlotEffect::SynthFilter;
  if (p == uRingLfoRate || p == uRingSweep || p == uRingOutput) return e == SlotEffect::RingMod;
  if (p >= uStereoFrequency && p <= uStereoMix) return e == SlotEffect::StereoModule;
  if (p == uRoomBassDecay) return e == SlotEffect::RoomReverb;
  if (p == uHallBassDecay) return e == SlotEffect::HallReverb;
  if (p >= uVolumePosition && p <= uVolumeCC) return e == SlotEffect::VolumePedal;
  if (p == uLimiterMode) return e == SlotEffect::Limiter;
  if (p == uCrushDrive || p == uCrushMode) return e == SlotEffect::Bitcrusher;
  if (p == uButterStyle || p == uButterSpeed) return e == SlotEffect::ButterComp;
  if (p == uDynamicEQShape) return e == SlotEffect::DynamicEQ;
  if (p == uConsoleBassRange || p == uConsoleBassLowFreq) return e == SlotEffect::ConsoleEQ;
  if (p == uToneVoicing) return e == SlotEffect::ToneEQ;
  if (p == uCutSlope) return e == SlotEffect::CutEQ;
  if (p == uBoostVoicing) return e == SlotEffect::Boost;
  if (p == uVolumeInvert) return e == SlotEffect::VolumePedal;
  if (p == uWahCC || p == uWahVoicing) return e == SlotEffect::Wah;
  if (p == uSwellRetrigger) return e == SlotEffect::AutoSwell;
  if (p == uTapeHeadroom) return e == SlotEffect::Tape;
  if (p == uColourHeadroom) return e == SlotEffect::ConsoleColour;
  if (p == uFlangerMode) return e == SlotEffect::Flanger;
  if (p == uVibeVoicing) return e == SlotEffect::UniVibe;
  if (p == uTremoloMode) return e == SlotEffect::Tremolo;
  if (p == uHarmonicTremMode) return e == SlotEffect::HarmonicTremolo;
  if (p == uShiftMode) return e == SlotEffect::FrequencyShifter;
  if (p == uVibratoRetrigger) return e == SlotEffect::Vibrato;
  if (p == uPitchMode) return e == SlotEffect::PitchShift;
  if (p >= uIRBalance && p <= uIRAlign) return e == SlotEffect::CabinetIR;
  // Noise Gate (AI) shares Smart Gate's final gate.
  if (p == uNoiseGateThreshold || p == uNoiseGateRelease) return e == SlotEffect::NoisePrint || e == SlotEffect::AIGate;
  if (p == uNoiseGateRelease || p == uNoiseTrackingMode || p == uNoiseProtectAttack) return e == SlotEffect::NoisePrint;
  if (p == uDistLowPreserve) return e == SlotEffect::Distortion;
  if (p >= uPitchInterval && p <= uPitchMix) return e == SlotEffect::PitchShift;
  if (p >= uGraphicBand1 && p <= uGraphicVoicing) return e == SlotEffect::GraphicEQ;
  if (p >= uMultibandDepth && p <= uMultibandThreshold) return e == SlotEffect::Multiband;
  if (p >= uTransientShaperAttack && p <= uTransientShaperMix) return e == SlotEffect::TransientShaper;
  if (p >= uDynamicEQFrequency && p <= uDynamicEQMix) return e == SlotEffect::DynamicEQ;
  if (p >= uToneMidFrequency)
  {
    switch (p)
    {
      case uToneMidFrequency: return e == SlotEffect::ToneEQ;
      case uEQOutput: return e == SlotEffect::ToneEQ || e == SlotEffect::CutEQ || e == SlotEffect::ParametricEQ || e == SlotEffect::ConsoleEQ;
      case uBoostMidGain: return e == SlotEffect::Boost;
      case uTubeHighCut: return e == SlotEffect::TubeBoost;
      case uGateAttack: return e == SlotEffect::NoiseGate;
      case uGateHold: return e == SlotEffect::NoiseGate;
      case uGateHysteresis: return e == SlotEffect::NoiseGate;
      case uSmoothRatio: return e == SlotEffect::SmoothComp;
      case uPunchRatio: return e == SlotEffect::PunchComp;
      case uOptoRatio: return e == SlotEffect::OptoComp;
      case uCompDetectorCut: return e == SlotEffect::SmoothComp || e == SlotEffect::PunchComp || e == SlotEffect::OptoComp;
      case uStripInput: return e == SlotEffect::OutboardChannel;
      case uLimiterInput: return e == SlotEffect::Limiter;
      case uChorusDelay: return e == SlotEffect::Chorus;
      case uJunoWidth: return e == SlotEffect::JunoChorus;
      case uFlangerDelay: return e == SlotEffect::Flanger;
      case uModSpread: return e == SlotEffect::Flanger || e == SlotEffect::Phaser || e == SlotEffect::Tremolo
                              || e == SlotEffect::HarmonicTremolo;
      case uHarmonicCrossover: return e == SlotEffect::HarmonicTremolo;
      case uPhaserStages: return e == SlotEffect::Phaser;
      case uVibratoRise: return e == SlotEffect::Vibrato;
      case uRotaryBalance: case uRotaryWetOutput: return e == SlotEffect::Rotary;
      case uPedalLevelMatch: return e == SlotEffect::PedalDrive;
      case uVibeSpread: return e == SlotEffect::UniVibe;
      case uRingShape: return e == SlotEffect::RingMod;
      case uOctTrackingFilter: return e == SlotEffect::Octaver;
      case uDoubleHumanize: return e == SlotEffect::Doubler;
      case uDoubleHighCut: return e == SlotEffect::Doubler;
      case uDuckRelease: case uDigitalDelayVoice: return e == SlotEffect::DigitalDelay;
      case uReverseFeedback: return e == SlotEffect::ReverseDelay;
      case uReverbDuck: return e == SlotEffect::PlateReverb || e == SlotEffect::CloudReverb
                              || e == SlotEffect::HallReverb || e == SlotEffect::GalacticSpace;
      case uSpringPredelay: return e == SlotEffect::SpringReverb;
      case uShimmerBloom: case uShimmerDensity: return e == SlotEffect::ShimmerReverb;
      case uFreezeAttack: return e == SlotEffect::Freeze;
      case uFreezeRelease: return e == SlotEffect::Freeze;
      case uStutterHold: return e == SlotEffect::Stutter;
      case uLoFiDrive: return e == SlotEffect::LoFiTape;
      case uUtilityMode: return e == SlotEffect::Utility;
      case uUtilitySkew: return e == SlotEffect::Utility;
      case uSwellCurve: return e == SlotEffect::AutoSwell;
      case uSwellHold: return e == SlotEffect::AutoSwell;
      case uSwellMix: return e == SlotEffect::AutoSwell;
      case uDelayTimeChange: return e == SlotEffect::DigitalDelay;
      case uPedalCompSustain: case uPedalCompAttack: case uPedalCompFocus:
      case uPedalCompBlend: case uPedalCompLevel: case uPedalCompPickup: return e == SlotEffect::PedalComp;
      case uChorusVoices: return e == SlotEffect::Chorus;
      case uSpringTank: return e == SlotEffect::SpringReverb;
      case uTapeWow: case uTapeFlutter: return e == SlotEffect::Tape;
      default: return false;
    }
  }
  if (e == SlotEffect::CabinetIR) return p >= uIRInput && p <= uIRLength;
  if (e == SlotEffect::PedalDrive) return p >= uPedalStyle && p <= uPedalCharacter;
  if (e == SlotEffect::DigitalBlack) return (p >= uBlackThreshold && p <= uBlackMode) || p == uBlackHold;
  if (e == SlotEffect::OutboardChannel) return p >= uStripLowCut && p <= uStripMix;
  if (e == SlotEffect::ConsoleColour) return p >= uColourInput && p <= uColourDesk;
  if (e == SlotEffect::ConsoleEQ) return p >= uConsoleTreble && p <= uConsoleLowCut;
  if (e == SlotEffect::ButterComp) return p >= uButterCompress && p <= uButterMix;
  if (e == SlotEffect::CosmicEcho) return p >= uCosmicTime && p <= uCosmicStyle;
  if (e == SlotEffect::AirPlate) return p >= uAirPlateInput && p <= uAirPlateOutput;
  if (e == SlotEffect::AirHall) return p >= uAirHallSustain && p <= uAirHallOutput;
  if (e == SlotEffect::GalacticSpace) return p >= uSpaceReplace && p <= uSpaceOutput;
  if (e == SlotEffect::MultiHeadDelay)
    return (p >= uDelayTime && p <= uDelayMix) || p == uDelayMotion || p == uTapeHeads || p == uDelayOutput;
  if (e == SlotEffect::DiffusedDelay)
    return (p >= uDelayTime && p <= uDelayTone) || p == uDelayDiffusion || p == uDelayMotion || p == uDelayMix || p == uDelayOutput;
  if (e == SlotEffect::LoFiTape) return p >= uLoFiSpeed && p <= uLoFiOutput;
  if (e == SlotEffect::NoiseGate) return p == uGateMode;
  if (e == SlotEffect::Distortion) return p >= uDistStyle && p <= uDistOutput;
  if (e == SlotEffect::Rotary) return p >= uRotarySlow && p <= uRotaryMix;
  if (e == SlotEffect::UniVibe) return p == uModRate || p == uModDepth || p == uModCharacter || p == uModMix || p == uVibeMode;
  if (e == SlotEffect::Limiter) return (p >= uLimiterCeiling && p <= uLimiterRelease) || p == uLimiterClip;
  if (e == SlotEffect::Octaver) return p >= uOctDry && p <= uOctOutput;
  if (e == SlotEffect::Doubler) return p >= uDoubleDetune && p <= uDoubleOutput;
  if (e == SlotEffect::Freeze) return p >= uFreezeHold && p <= uFreezeMix;
  if (e == SlotEffect::Stutter) return p >= uStutterTime && p <= uStutterMix;
  if (e == SlotEffect::Bitcrusher) return p >= uCrushBits && p <= uCrushOutput;
  if (e == SlotEffect::RingMod) return p >= uRingFrequency && p <= uRingMix;
  if (e == SlotEffect::JunoChorus) return p >= uJunoMode && p <= uJunoBrightness;
  if (e == SlotEffect::ShimmerReverb) return p >= uShimmerMix && p <= uShimmerFreeze;
  if (e == SlotEffect::FrequencyShifter) return p >= uShiftFrequency && p <= uShiftMix;
  if (e == SlotEffect::ReverseDelay) return p == uDelayTime || p == uDelayTone || p == uDelayMix || p == uDelayOutput;
  if (e == SlotEffect::DualDelay) return p == uDelayTime || p == uDelayFeedback || p == uDelayTone || p == uDelayMix || p == uDelayOutput || p == uDualRatio || p == uDualBalance || p == uDelayMotion;
  if (e == SlotEffect::NoisePrint)
    return p >= uNoiseLearn && p <= uNoiseGateThreshold;
  if (e == SlotEffect::SpringReverb)
    return (p >= uSpringDecay && p <= uSpringOutput) || p == uReverbTone;
  if (e == SlotEffect::Wah)
    return p >= uWahPosition && p <= uWahOutput;
  if (e == SlotEffect::Chorus && p == uChorusSpread)
    return true;
  if (e == SlotEffect::Utility)
    return (p >= uUtilityLevel && p <= uUtilityInvertR) || p == uUtilityDelay;
  if (e == SlotEffect::ParametricEQ)
    return (p >= uFrequency && p <= uQ) || p == uEQMode || (p >= uParamLowQ && p <= uParamLowMode);
  if (e == SlotEffect::Boost)
    return p == uBoostGain || p == uBoostTilt;
  if (e == SlotEffect::TubeBoost)
    return p == uBoostTilt || (p >= uTubeDrive && p <= uTubeOutput);
  if (e == SlotEffect::SmoothComp)
    return p == uCompAttack || p == uCompMix;
  if (e == SlotEffect::PunchComp)
    return p == uPunchAttack || p == uCompMix;
  if (e == SlotEffect::OptoComp)
    return p == uCompAttack || p == uCompMix;
  if (e == SlotEffect::SynthFilter)
    return (p >= uFilterCutoff && p <= uFilterEnvelope) || p == uFilterMode;
  if (e == SlotEffect::AutoSwell)
    return p >= uSwellRise && p <= uSwellRelease;
  if (IsDelay(e))
    return (p >= uDelayTime && p <= uDelayMix) || p == uDelayOutput || p == uDelayMotion;
  if (IsReverb(e))
    return (p >= uReverbDecay && p <= uReverbMix) || p == uReverbMotion || p == uReverbHighPass;
  if (IsModulation(e))
    return p >= uModRate && p <= uModMix && (p != uModMix || e != SlotEffect::Vibrato)
           && (p != uModFeedback || e == SlotEffect::Flanger || e == SlotEffect::Phaser);
  if (e == SlotEffect::Tape)
    return p >= uTapeDrive && p <= uTapeOutput;
  return false;
}
struct ModuleExtensions
{
  double eqOutput = 0;
  double boostMidGain = 0;
  double tubeHighCut = 20000;
  double stripInput = 0;
  double limiterInput = 0;
  double chorusDelay = 18;
  double junoWidth = 100;
  double flangerDelay = 3;
  double modSpread = 0;
  double phaserStages = 1;
  double vibratoRise = 0;
  double rotaryBalance = 0, rotaryWetOutput = 0;
  double vibeSpread = 0;
  double ringShape = 0;
  double octTrackingFilter = 450;
  double doubleHumanize = 0;
  double doubleHighCut = 20000;
  double duckRelease = 150;
  double reverseFeedback = 0;
  double reverbDuck = 0;
  double roomBassDecay = 65., hallBassDecay = 90.;
  std::array<double, 2> tapePan{};
  int echoReverb = 0; // Space Tape Echo reverb type: 0 Spring, 1 Plate, 2 Hall, 3 Space.
  std::array<double, 6> stereo{2400., 2., 100., 35., 150., 50.};
  double springPredelay = 0;
  double freezeAttack = 5;
  double freezeRelease = 5;
  double stutterHold = 0;
  double lofiDrive = 0;
  double utilityMode = 0;
  double utilitySkew = 0;
  double swellCurve = 1;
  double swellHold = 40;
  double swellMix = 100;
  double delayTimeChange = 0; // 0 Glide (released behavior), 1 Crossfade.
  double chorusVoices = 0; // 0 one voice per channel (released behavior), 1 three voices.
  double springTank = 0; // 0 Classic (released behavior), 1 Dispersive.
  double harmonicCrossover = 500;
  // Synth Filter detector and output, Ring LFO; their defaults keep the released sound.
  double filterSensitivity = 0, filterDecay = 80, filterDown = 0, filterOutput = 0, filterMix = 100;
  double ringLfoRate = 1, ringSweep = 0, ringOutput = 0;
  // Volume Pedal Position through MIDI CC, in ID order.
  std::array<double, 6> volumePedal{100, 0, -60, 0, 20, 11};
};
struct UtilityControls
{
  double frequency = 800., gain = 0., q = .7, boost = 6., tilt = 0.;
  double paramLowQ = .7071067811865476, paramHighQ = .7071067811865476, paramShelfGain = 0.;
  int paramLowMode = 0;
  // Live pedal position (0..1) from the slot's MIDI CC, or -1 to follow Position.
  // Set per block by the plugin; not a saved control.
  double midiPedal = -1., wahMidiPedal = -1.;
  double cutoff = 2500., resonance = .7, envelope = 0.;
  int filterMode = 0;
  double rise = 250., threshold = -42., release = 120.;
  std::array<double, 5> delay{350., 35., 5000., 20., 25.};
  std::array<double, uDigitalDelayVoice - uSpaceHeads + 1> expandedDelay = [] {
    std::array<double, uDigitalDelayVoice - uSpaceHeads + 1> values{};
    for (size_t i = 0; i < values.size(); ++i) values[i] = kEffectParameters[uSpaceHeads + i].initial;
    return values;
  }();
  double DelayOption(int p) const { return expandedDelay[p - uSpaceHeads]; }
  std::array<double, 5> reverb{2., 100., 5500., 15., 20.};
  std::array<double, 5> modulation{.8, 50., 20., 0., 50.};
  std::array<double, 4> tape{0., 50., 100., 0.};
  double delayMotion = 20., delayOutput = 0., reverbMotion = 25., reverbHighPass = 80.;
  std::array<double, 4> tube{6., 25., 100., 0.};
  bool sync = false, invertL = false, invertR = false, pingPong = false, stereoReverb = true;
  double chorusSpread = 75.;
  std::array<double, 5> spring{1.8, 3., 60., 20., 0.};
  std::array<double, 5> wah{50., 3., 50., 100., 0.};
  int division = 5;
  bool constantDry = false; // Rig control, outside the slot/matrix parameter map.
  bool trails = false;      // Rig control: bypassed delays and reverbs ring out.
  double tempo = 120., level = 0., balance = 0., stereo = 0.;
  double fineDelay = 0., vibeMode = 0., eqMode = 0.;
  std::array<double, 7> rotary{.8, 6., 0., 1., 3., 80., 75.};
  std::array<double, 2> limiter{-1., 75.};
  double limiterClip = 0.; // Not contiguous with Ceiling/Release, so a separate field.
  double blackHold = 0.; // Dark Gate extra hold in ms.
  std::array<double, 5> octaver{100., 50., 0., 1000., 0.}, doubler{9., 12., 100., 35., 0.};
  std::array<double, 5> freeze{0., 500., 20., 6000., 35.};
  std::array<double, 4> stutter{125., 75., 5., 50.}, ring{440., 100., 12000., 50.};
  std::array<double, 5> crusher{8., 12000., 8000., 100., 0.};
  std::array<double, 2> dual{1.5, 50.};
  std::array<double, 3> juno{1., 50., 100.};
  std::array<double, 7> shimmer{35., 3.5, 5000., 12., 35., 25., 0.};
  double shimmerBloom = 0., shimmerDensity = 100.;
  std::array<double, 7> shift{0., 35., 120., 100., 8000., 0., 50.};
  std::array<double, 6> distortion{0., 12., 8000., 0., 100., -6.};
  double distortionLowPreserve = 0.;
  noise_print::Controls noise;
  ai_gate::Controls aiGate;
  std::array<double, 7> lofi{7.5, 25., 20., 20., 25., 100., 0.};
  double tapeWow = 0., tapeFlutter = 0.;
  int tapeHeads = 1;
  double delayDiffusion = 50.;
  std::array<double, 7> airPlate{0., 50., 100., 15., 18., 100., 0.};
  std::array<double, 7> airHall{50., 100., 50., 50., 50., 20., 0.};
  std::array<double, 7> space{50., 50., 35., 60., 100., 25., 0.};
  std::array<double, 7> cosmic{500., 65., 65., 80., 6000., 25., 25.};
  int cosmicStyle = 0;
  std::array<double, 7> strip{0., 100., 40., 25., 15., -2., 100.};
  std::array<double, 3> colour{0., 0., 100.};
  int colourDesk = 0;
  std::array<double, 7> consoleEQ{0., 0., 0., 4750., 300., 100., 0.};
  int limiterMode = 0, crushMode = 0;
  double crushDrive = 0.;
  int butterStyle = 0;
  double butterSpeed = 50.;
  int dynamicEQShape = 0, consoleBassRange = 0;
  double consoleBassLowFreq = 120.;
  int toneVoicing = 0, cutSlope = 1, boostVoicing = 0;
  bool volumeInvert = false;
  double wahCC = 0.;
  int wahVoicing = 0, swellRetrigger = 0;
  int tapeHeadroom = 0, colourHeadroom = 0;
  int flangerMode = 0, vibeVoicing = 0, tremoloMode = 0, harmonicTremMode = 0;
  int shiftMode = 0, vibratoRetrigger = 0, pitchMode = 0;
  std::array<double, 3> butter{35., -1., 100.};
  std::array<double, 3> black{-55.,100.,0.};
  int blackMode = 0;
  std::array<double, 9> pedal{0., 9., 5500., 0., 180., 0., -6., 100., 0.};
  double pedalLevelMatch = 0.;
  // Pedal Distortion Style, Gain, Tight, Bass, Mid, Mid freq, Treble, Level and Mix, in ID order.
  std::array<double, 9> pedalDistortion{0., 50., 0., 0., 0., 800., 0., 0., 100.};
  // Pedal Comp Sustain, Attack (0 Fast, 1 Slow), Focus (Body -100 to Pick +100), Blend and Level, in ID order.
  std::array<double, 5> pedalComp{40., 1., 0., 70., 0.};
  int pedalCompPickup = 1; // Humbucker: the 0 dB reference sensitivity.
  // Granulator Position through Mix, in ID order; Freeze is transient performance state.
  std::array<double, uGranulatorMix - uGranulatorPosition + 1> granulator = [] {
    std::array<double, uGranulatorMix - uGranulatorPosition + 1> values{};
    for (size_t i = 0; i < values.size(); ++i) values[i] = kEffectParameters[uGranulatorPosition + i].initial;
    return values;
  }();
  int granulatorMode = 0;
  bool granulatorFreeze = false;
  std::array<double, 8> dynamicEQ{800, 1, -24, 6, 5, 120, 0, 100};
  std::array<double, 6> transientShaper{0, 0, 100, 50, 0, 100};
  // Multiband Depth, Downward, Upward, Time, Low, Mid, High, Output; then the display's
  // Low split, High split and Threshold, in ID order.
  std::array<double, 8> multiband{100, 0, 0, 100, 0, 0, 0, 0};
  std::array<double, 3> multibandShape{150, 2500, -30};
  std::array<double, 8> graphicEQ{}; // Seven band gains, then Level, in dB.
  std::array<double, 5> pitchShift{0., 0., 16000., 0., 0.};
  int graphicVoicing = 0;             // 0 Guitar, 1 Bass, 2 Full range.
  ModuleExtensions extra;
  double irInput = 0., irMix = 100., irPredelay = 0., irLowCut = 0., irHighCut = 20000.;
  int irLength = 0;
  double irBalance = 50., irAlign = 0.;
  bool irPhaseInvert = false;
};
