#pragma once
#include <algorithm>
#include <string>
#include "EffectParameters.h"
#include "GridLayout.h"
#include "GraphicEQVoicing.h"

// Shared controls may have effect-specific wording and layout. Unique controls
// take their labels directly from the host/state parameter descriptors.
namespace effect_presentation
{
// Granulator modes whose grains start at an even rate (see grid_granular::Voice).
inline bool grid_granular_regular(int mode)
{
  using M = effect_modes::GranulatorMode;
  const auto m = static_cast<M>(mode);
  return m == M::Mosaic || m == M::Blocks || m == M::Interrupt || m == M::Arp || m == M::PickBurst;
}
inline bool ChoiceDropdown(int p) { return EffectChoices(p).size() >= 3; }
inline const char* ChoiceDescription(int p, int mode)
{
  static constexpr const char* cosmic[]{
    "Dense, smooth ambience", "Slow, swelling echoes", "Dark, sparse repeats",
    "Swelling reverb bloom", "Long, evolving tails", "Clear, sparse repeats", "Echoes to a diffused guitar hall", "Pulsing stereo echoes", "Two-scale ambient wash", "Quick, dense multi-tap plate",
    "Close, soft studio chamber", "Smooth, wide hall", "Vast, slowly blooming space"};
  static_assert(std::size(cosmic) == effect_modes::cosmicCount, "Describe every Cosmic Echo style.");
  static constexpr const char* distortion[]{
    "Smooth, rounded drive", "Sharper, brighter drive", "Dense, compressed sustain",
    "Changing harmonic patterns", "Uneven clipping, even harmonics", "Octave-like buzz",
    "Open, touch-sensitive overdrive", "Gated, buzzing fuzz", "Smooth, synth-like folding"};
  static constexpr const char* juno[]{"Slower voice", "Both voices", "Faster voice", "Fast, shallow, centered vintage chorus"};
  static constexpr const char* dynamicShape[]{"Target one resonant band", "Reduce lows below Frequency", "Reduce highs above Frequency"};
  static constexpr const char* toneVoicing[]{
    "Independent active bass, mid and treble bands",
    "Classic American scooped-mid passive tone stack",
    "British upper-mid punch passive tone stack",
    "Chimey interactive bass and treble passive tone stack"};
  static constexpr const char* cutSlope[]{
    "Gentle 1-pole roll-off", "Classic 2-pole Butterworth",
    "Steep 3-pole Butterworth", "Sharp 4-pole Butterworth"};
  static constexpr const char* boostVoicing[]{
    "Linear level boost with no added saturation",
    "Warm asymmetric JFET preamp boost with subtle sheen",
    "Tight bass roll-off, upper-mid lift and germanium grit"};
  static constexpr const char* wahVoicing[]{
    "Original broadband bandpass wah sweep",
    "High-pass-biased throaty vocal sweep with rising toe Q",
    "Warm open high-pass-biased sweep with mid-focused Q"};
  static constexpr const char* swellRetrigger[]{
    "Re-arm only after pausing below Threshold",
    "Re-swell on fresh legato attacks with 120 Hz detector low cut"};
  static constexpr const char* headroomMode[]{
    "Original studio line-level calibration (0 dB)",
    "Guitar instrument headroom (+12 dB pre-drive, -12 dB post-trim)"};
  static constexpr const char* flangerMode[]{
    "Original linear sweep with coupled feedback polarity and tone",
    "Exponential jet sweep down to 0.15 ms with positive feedback and decoupled tone",
    "Exponential jet sweep down to 0.15 ms with hollow negative feedback and decoupled tone"};
  static constexpr const char* vibeVoicing[]{
    "Original even-spaced four-stage optical phase sweep",
    "Asymmetric 1968 pole ratios with incandescent bulb and CdS photocell slew"};
  static constexpr const char* tremoloMode[]{
    "Original envelope-accelerated pulse with tanh shaping",
    "Constant-rate asymmetric optical photocell pulse",
    "Constant-rate triangle wave with adjustable symmetry",
    "Constant-rate soft-edged square chopper"};
  static constexpr const char* harmonicTremMode[]{
    "Original complementary bass/treble crossfade",
    "2-pole phase-shifting Brownface voicing with sweeping crossover notch"};
  static constexpr const char* shiftMode[]{
    "Full +/-2000 Hz shift range on both channels",
    "Fine +/-20 Hz shift range (1/100 scale) for detune and phasing",
    "Opposite-sign stereo shift (+Hz left, -Hz right) across +/-2000 Hz",
    "Fine +/-20 Hz opposite-sign stereo shift (+Hz left, -Hz right)"};
  static constexpr const char* vibratoRetrigger[]{
    "Reset Rise only after pausing below the silence threshold",
    "Re-trigger Rise smoothly on fresh legato note attacks"};
  static constexpr const char* pitchMode[]{
    "Original 25 ms matched-grain pitch shift",
    "Shorter grain window that defers splices across pick transients",
    "Longer polyphonic overlap with wide-search crossfades for chords"};
  static constexpr const char* echoReverb[]{
    "Original warm spring tank", "Bright, dense plate tail",
    "Wide, longer hall", "Vast ambient space wash"};
  std::span<const char* const> descriptions;
  switch (p)
  {
    case uCosmicStyle: descriptions = cosmic; break;
    case uDistStyle: descriptions = distortion; break;
    case uPedalStyle: descriptions = effect_modes::pedalHelp; break;
    case uPDistStyle: descriptions = effect_modes::pedalDistortionHelp; break;
    case uGranulatorMode: descriptions = effect_modes::granulatorSummary; break;
    case uJunoMode: descriptions = juno; break;
    case uDynamicEQShape: descriptions = dynamicShape; break;
    case uToneVoicing: descriptions = toneVoicing; break;
    case uCutSlope: descriptions = cutSlope; break;
    case uBoostVoicing: descriptions = boostVoicing; break;
    case uWahVoicing: descriptions = wahVoicing; break;
    case uSwellRetrigger: descriptions = swellRetrigger; break;
    case uTapeHeadroom:
    case uColourHeadroom: descriptions = headroomMode; break;
    case uFlangerMode: descriptions = flangerMode; break;
    case uVibeVoicing: descriptions = vibeVoicing; break;
    case uTremoloMode: descriptions = tremoloMode; break;
    case uHarmonicTremMode: descriptions = harmonicTremMode; break;
    case uShiftMode: descriptions = shiftMode; break;
    case uVibratoRetrigger: descriptions = vibratoRetrigger; break;
    case uPitchMode: descriptions = pitchMode; break;
    case uEchoReverb: descriptions = echoReverb; break;
    default: break;
  }
  return mode >= 0 && mode < static_cast<int>(descriptions.size()) ? descriptions[mode] : "";
}
// Saved options sit in the editor header: Tempo sync on the left, one mode or option
// on the right (Digital Delay's Time change sits left of Tempo sync). The knob grid
// holds only the automatable musical controls.
inline bool HeaderControl(int p)
{
  return p == uTempoSync || p == uDelayPingPong || p == uReverbStereo || p == uNoiseLearn || p == uEchoRateSync
         || p == uGranulatorFreeze || p == uFilterDown || p == uShimmerFreeze || p == uFreezeHold
         || p == uIRPhaseInvert || p == uVolumeInvert || p == uPedalLevelMatch || p == uRotarySpeed || IsAlgorithmMode(p);
}
// Saved, automatable controls edited by dragging in the module display rather than with a
// knob. They take no place in the knob grid and are documented as prose.
inline bool DisplayControl(int p)
{ return p == uMultibandLowSplit || p == uMultibandHighSplit || p == uMultibandThreshold; }
// These parameters have their own editor page or replace another dial in a mode.
inline int DetailPage(SlotEffect e, int p)
{
  if (e == SlotEffect::PatternDelay)
  {
    if (p >= uTapTime1 && p <= uTapLevel4) return 1;
    if (p >= uTapPan1 && p <= uTapPan4) return 2;
  }
  return 0;
}
// The dynamics and meter displays keep their footer scales (none has time marks), and
// Multiband's handles assume the standard chart. Every other display uses the footer row,
// with time labels below its axis, and moves its footer text into the hover help.
inline bool KeepsFooter(SlotEffect e)
{
  switch (e)
  {
    case SlotEffect::Multiband:
    case SlotEffect::NoiseGate: case SlotEffect::NoisePrint: case SlotEffect::AIGate:
    case SlotEffect::SmoothComp: case SlotEffect::PunchComp: case SlotEffect::OptoComp: case SlotEffect::ButterComp: case SlotEffect::PedalComp:
    case SlotEffect::Limiter: case SlotEffect::DigitalBlack: case SlotEffect::TransientShaper:
    case SlotEffect::OutboardChannel: case SlotEffect::Utility: case SlotEffect::VolumePedal:
      return true;
    default: return false;
  }
}
inline int DetailPages(SlotEffect e) { return e == SlotEffect::PatternDelay ? 3 : 1; }
inline const char* PageLabel(SlotEffect, int page)
{ return page == 0 ? "Main" : page == 1 ? "Timing / Level" : "Pan"; }

inline constexpr int kMaxDials = 10;
inline constexpr grid_layout::DialGrid Dials(SlotEffect e)
{
  if (e == SlotEffect::SpaceTapeEcho) return {5, 5};
  if (e == SlotEffect::HallReverb || e == SlotEffect::ParametricEQ || e == SlotEffect::GranularDelay) return {4, 5};
  return {};
}
// A control that takes another dial's place while its mode is selected, or -1.
// Feedback FX Delay's Ring mode replaces Rate with Carrier; Console EQ Classic
// range replaces Bass freq with Bass corner.
inline int ReplacedControl(SlotEffect e, int p)
{
  if (e == SlotEffect::FeedbackFXDelay && p == uEchoRingRate) return uEchoRate;
  if (e == SlotEffect::ConsoleEQ && p == uConsoleBassLowFreq) return uConsoleBassFreq;
  return -1;
}
// Controls that the selected algorithm mode does not use.
inline bool ModeVisible(SlotEffect e, int p, int mode)
{
  if (e == SlotEffect::ConsoleEQ)
  {
    if (p == uConsoleBassLowFreq) return mode == 1;
    if (p == uConsoleBassFreq) return mode != 1;
    return true;
  }
  if (e != SlotEffect::FeedbackFXDelay) return true;
  const bool ring = mode == 3;
  if (p == uEchoRingRate) return ring;
  if (p == uEchoResonance) return mode < 2;
  if (p == uEchoRate || p == uEchoRateSync) return !ring;
  return true;
}
inline bool DualIRControl(int p)
{ return p == uIRBalance || p == uIRAlign || p == uIRPhaseInvert; }
inline bool DimmedControl(SlotEffect e, int p, bool dualIRActive)
{ return e == SlotEffect::CabinetIR && DualIRControl(p) && !dualIRActive; }
// Controls packed into the main dial grid (not header, display, detail page or mode substitute).
inline bool MainGrid(SlotEffect e, int p)
{ return !HeaderControl(p) && !DisplayControl(p) && DetailPage(e, p) == 0 && ReplacedControl(e, p) < 0; }
// Header options share one row. Keep their horizontal bounds available to
// both the editor and headless layout checks, including effect-specific moves.
struct HeaderArea { float left, right; };
inline HeaderArea HeaderBounds(SlotEffect e, int p)
{
  using namespace grid_layout;
  if (p == uEchoRateSync || p == uGranulatorFreeze) return {tempoLeft - 112.f, tempoLeft - 8.f};
  if (p == uDelayTimeChange) return {tempoLeft - 160.f, tempoLeft - 10.f};
  if (p == uVibeVoicing) return {tempoLeft - 130.f, tempoLeft - 10.f};
  // Space Tape Echo keeps its reverb selector left of Tempo sync and its tape-head Mode on the right.
  if (e == SlotEffect::SpaceTapeEcho && p == uEchoReverb) return {tempoLeft - 160.f, tempoLeft - 10.f};
  // Digital Delay's Voice shares the right side with a narrower Ping-pong.
  if (e == SlotEffect::DigitalDelay && p == uDelayPingPong) return {static_cast<float>(modeLeft), modeLeft + 76.f};
  if (p == uDigitalDelayVoice) return {modeLeft + 80.f, parameterRight};
  // Cabinet IR keeps Invert B and Length together in the options row.
  if (p == uIRPhaseInvert) return {modeLeft - 62.f, modeLeft + 32.f};
  if (p == uIRLength) return {modeLeft + 38.f, parameterRight};
  // Spring's Tank selector owns the right side; keep Stereo wet accessible
  // on the free left side instead of placing both controls on top of each other.
  if (p == uTempoSync || p == uEQMode || p == uNoiseLearn || p == uFilterDown || p == uShimmerFreeze || p == uFreezeHold
      || p == uColourHeadroom || p == uPedalLevelMatch
      || (e == SlotEffect::SpringReverb && p == uReverbStereo))
    return {tempoLeft, tempoLeft + 110.f};
  return {modeLeft, parameterRight};
}
inline bool PingPong(SlotEffect e)
{ return e == SlotEffect::DigitalDelay || e == SlotEffect::AnalogDelay || e == SlotEffect::TapeDelay || e == SlotEffect::DualDelay; }
inline bool Tempo(SlotEffect e)
{
  return IsDelay(e) || IsModulation(e) || e == SlotEffect::UniVibe || e == SlotEffect::Stutter || e == SlotEffect::Granulator
         || e == SlotEffect::RingMod;
}
// Selector changes can update the card caption, and these switches control which
// knobs are visible. The remaining slot values only affect what's drawn.
inline bool ChangesSlotLayout(int p)
{
  return IsAlgorithmMode(p) || p == uTempoSync || p == uEQMode || p == uVibeMode || p == uParamLowMode;
}
inline bool Visible(SlotEffect e, int p, bool sync = false, bool notch = false, bool vibrato = false, bool shelf = false)
{
  if (e == SlotEffect::DigitalBlack && p == uBlackMode) return false; // Saved compatibility field, one audible behavior.
  if (p == uTempoSync) return Tempo(e);
  if (p == uTempoDivision) return Tempo(e) && sync;
  if (p == uDelayPingPong) return PingPong(e);
  if (p == uReverbStereo) return IsReverb(e) && e != SlotEffect::AirPlate && e != SlotEffect::AirHall && e != SlotEffect::GalacticSpace;
  if (sync && (p == uDelayTime || p == uModRate || p == uStutterTime || p == uGranulatorActivity || p == uRingLfoRate)) return false;
  if (e == SlotEffect::ParametricEQ && ((p == uGain && notch) || (p == uParamShelfGain && !shelf))) return false;
  if (e == SlotEffect::UniVibe && p == uModMix && vibrato) return false;
  return UsesUtility(e, p);
}
// Positions run left to right across the two rows in Dials(). Enabled lives in
// the header. Main controls fill from the left; Output precedes Mix.
inline constexpr int kOutputPosition = 4;
inline int TablePosition(SlotEffect e, int p)
{
  std::span<const int> order;
  static constexpr int ToneEQOrder[]{-1, -2, -3, uToneMidFrequency, uEQOutput};
  static constexpr int CutEQOrder[]{-1, -2, -3, uEQOutput};
  static constexpr int ConsoleEQOrder[]{uConsoleTreble, uConsoleMid, uConsoleBass, uConsoleTrebleFreq, uConsoleBassFreq, uConsoleLowCut, uConsoleHighCut, uEQOutput};
  static constexpr int BoostOrder[]{uBoostGain, uBoostTilt, -1, uBoostMidGain};
  static constexpr int TubeBoostOrder[]{uTubeDrive, uBoostTilt, -1, uTubeBias, uTubeHighCut, uTubeOutput, uTubeMix};
  static constexpr int NoiseGateOrder[]{-1, -2, -3, uGateAttack, uGateHold, uGateHysteresis};
  static constexpr int SmoothCompOrder[]{-1, -2, -3, uCompAttack, uSmoothRatio, uCompDetectorCut, uCompMix};
  static constexpr int PunchCompOrder[]{-1, -2, -3, uPunchAttack, uPunchRatio, uCompDetectorCut, uCompMix};
  static constexpr int OptoCompOrder[]{-1, -2, -3, uCompAttack, uOptoRatio, uCompDetectorCut, uCompMix};
  static constexpr int ButterCompOrder[]{uButterCompress, uButterSpeed, uButterOutput, uButterMix};
  static constexpr int OutboardChannelOrder[]{uStripInput, uStripLowCut, uStripHighCut, uStripCompress, uStripSpeed, uStripSaturate, uStripOutput, uStripMix};
  static constexpr int CrusherOrder[]{uCrushDrive, uCrushBits, uCrushRate, uCrushTone, uCrushOutput, uCrushMix};
  static constexpr int LimiterOrder[]{uLimiterInput, uLimiterCeiling, uLimiterRelease, uLimiterClip};
  static constexpr int WahOrder[]{uWahPosition, uWahResonance, uWahRange, uWahCC, uWahOutput, uWahMix};
  static constexpr int ChorusOrder[]{uModRate, uModDepth, uModCharacter, uChorusDelay, uChorusSpread, uModMix};
  static constexpr int JunoChorusOrder[]{uJunoBrightness, uJunoWidth, uJunoMix};
  static constexpr int FlangerOrder[]{uModRate, uModDepth, uModFeedback, uModCharacter, uFlangerDelay, uModSpread, uModMix};
  static constexpr int PhaserOrder[]{uModRate, uModDepth, uModFeedback, uModCharacter, uModSpread, uModMix};
  static constexpr int TremoloOrder[]{uModRate, uModDepth, uModCharacter, uModSpread, uModMix};
  static constexpr int HarmonicTremoloOrder[]{uModRate, uModDepth, uModCharacter, uHarmonicCrossover, uModSpread, uModMix};
  static constexpr int VibratoOrder[]{uModRate, uModDepth, uModCharacter, uVibratoRise};
  static constexpr int RotaryOrder[]{uRotarySlow, uRotaryFast, uRotaryAccel, uRotaryDrive, uRotarySpread, uRotaryBalance, uRotaryWetOutput, uRotaryMix};
  static constexpr int UniVibeOrder[]{uModRate, uModDepth, uModCharacter, uVibeSpread, uModMix};
  static constexpr int RingModOrder[]{uRingFrequency, uRingDepth, uRingTone, uRingLfoRate, uRingSweep, uRingOutput, uRingMix};
  static constexpr int SynthFilterOrder[]{uFilterCutoff, uFilterResonance, uFilterEnvelope, uFilterSensitivity,
                                          uFilterDecay, uFilterOutput, uFilterMix};
  static constexpr int OctaverOrder[]{uOctDry, uOctSub, uOctSub2, uOctTone, uOctTrackingFilter, uOctOutput};
  static constexpr int DoublerOrder[]{uDoubleDetune, uDoubleDelay, uDoubleSpread, uDoubleHumanize, uDoubleHighCut, uDoubleOutput, uDoubleMix};
  static constexpr int TapeDelayOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uDelayCharacter, uDelayMotion, uDelayOutput, uDelayMix};
  static constexpr int DiffusedDelayOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uDelayDiffusion, uDelayMotion, uDelayOutput, uDelayMix};
  static constexpr int CosmicOrder[]{uCosmicTime, uCosmicFeedback, uCosmicTone, uCosmicWarp, uCosmicDensity, uCosmicMotion, uCosmicMix};
  static constexpr int ShimmerOrder[]{uShimmerDecay, uShimmerTone, uShimmerPitch, uShimmerAmount, uShimmerMod, uShimmerDensity, uShimmerBloom, uShimmerMix};
  static constexpr int AirHallOrder[]{uAirHallSustain, uAirHallResolution, uAirHallTone, uAirHallEarly, uAirHallPosition, uAirHallOutput, uAirHallMix};
  static constexpr int DigitalDelayOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uDelayCharacter, uDelayMotion, uDuckRelease, uDelayOutput, uDelayMix};
  static constexpr int SpaceTapeOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uDelayCharacter, uDelayMotion,
                                        uEchoSpring, uTapeEchoPan, uTapeSpringPan, uDelayOutput, uDelayMix};
  static constexpr int BBDOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uDelayCharacter, uEchoRate, uDelayMotion, uDelayOutput, uDelayMix};
  static constexpr int PitchDelayOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uEchoInterval, uEchoDetune, uEchoShiftBlend, uDelayOutput, uDelayMix};
  static constexpr int FeedbackFXOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uEchoRate, uEchoDepth, uEchoResonance, uDelayOutput, uDelayMix};
  static constexpr int PatternDelayOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uEchoWidth, uDelayOutput, uDelayMix};
  static constexpr int GranularDelayOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uGrainLength, uGrainScatter, uGrainDensity, uEchoInterval, uDelayOutput, uDelayMix};
  static constexpr int DualDelayOrder[]{uDelayTime, uDelayFeedback, uDelayTone, uDualRatio, uDualBalance, uDelayMotion, uDelayOutput, uDelayMix};
  static constexpr int ReverseDelayOrder[]{uDelayTime, uReverseFeedback, uDelayTone, uDelayOutput, uDelayMix};
  static constexpr int RoomReverbOrder[]{uReverbDecay, uReverbSize, uReverbTone, uReverbPredelay, uReverbMotion, uReverbHighPass, uRoomBassDecay, uReverbMix};
  static constexpr int PlateReverbOrder[]{uReverbDecay, uReverbSize, uReverbTone, uReverbPredelay, uReverbMotion, uReverbHighPass, uReverbDuck, uReverbMix};
  static constexpr int CloudReverbOrder[]{uReverbDecay, uReverbSize, uReverbTone, uReverbPredelay, uReverbMotion, uReverbHighPass, uReverbDuck, uReverbMix};
  static constexpr int HallReverbOrder[]{uReverbDecay, uReverbSize, uReverbTone, uReverbPredelay, uReverbMotion, uReverbHighPass, uHallBassDecay, uReverbDuck, uReverbMix};
  static constexpr int AirPlateOrder[]{uAirPlateInput, uAirPlateSustain, uAirPlateResolution, uAirPlatePredelay, uAirPlateLowCut, uAirPlateOutput, uAirPlateMix};
  static constexpr int GalacticSpaceOrder[]{uSpaceReplace, uSpaceBrightness, uSpaceDetune, uSpaceSize, uSpaceResolution, uReverbDuck, uSpaceOutput, uSpaceMix};
  static constexpr int SpringReverbOrder[]{uSpringDecay, uSpringDwell, uSpringDrip, uReverbTone, uSpringPredelay, uSpringOutput, uSpringMix};
  static constexpr int FreezeOrder[]{uFreezeWindow, uFreezeFade, uFreezeTone, uFreezeAttack, uFreezeRelease, uFreezeMix};
  static constexpr int StutterOrder[]{uStutterTime, uStutterHold, uStutterDuty, uStutterFade, uStutterMix};
  static constexpr int GranulatorOrder[]{uGranulatorPosition, uGranulatorSize, uGranulatorActivity, uGranulatorShape,
                                         uGranulatorFilter, uGranulatorRepeats, uGranulatorSpace, uGranulatorMix};
  static constexpr int LoFiTapeOrder[]{uLoFiSpeed, uLoFiDrive, uLoFiWow, uLoFiFlutter, uLoFiNoise, uLoFiWear, uLoFiOutput, uLoFiMix};
  static constexpr int UtilityOrder[]{uUtilityBalance, uUtilityStereo, uUtilityInvertL, uUtilityInvertR, uUtilityDelay, uUtilitySkew, uUtilityLevel};
  static constexpr int AutoSwellOrder[]{uSwellRise, uSwellThreshold, uSwellRelease, uSwellCurve, uSwellHold, uSwellMix};
  static constexpr int VolumePedalOrder[]{uVolumePosition, uVolumeCurve, uVolumeHeel, uVolumeToe, uVolumeSmoothing, uVolumeCC};
  static constexpr int CabinetIROrder[]{uIRInput, uIRLowCut, uIRHighCut, uIRPredelay, -1, uIRBalance, uIRAlign, uIRMix};
  switch (e)
  {
    case SlotEffect::CabinetIR: order = CabinetIROrder; break;
    case SlotEffect::ToneEQ: order = ToneEQOrder; break;
    case SlotEffect::CutEQ: order = CutEQOrder; break;
    case SlotEffect::ConsoleEQ: order = ConsoleEQOrder; break;
    case SlotEffect::Boost: order = BoostOrder; break;
    case SlotEffect::TubeBoost: order = TubeBoostOrder; break;
    case SlotEffect::NoiseGate: order = NoiseGateOrder; break;
    case SlotEffect::SmoothComp: order = SmoothCompOrder; break;
    case SlotEffect::PunchComp: order = PunchCompOrder; break;
    case SlotEffect::OptoComp: order = OptoCompOrder; break;
    case SlotEffect::ButterComp: order = ButterCompOrder; break;
    case SlotEffect::OutboardChannel: order = OutboardChannelOrder; break;
    case SlotEffect::Bitcrusher: order = CrusherOrder; break;
    case SlotEffect::Limiter: order = LimiterOrder; break;
    case SlotEffect::Wah: order = WahOrder; break;
    case SlotEffect::Chorus: order = ChorusOrder; break;
    case SlotEffect::JunoChorus: order = JunoChorusOrder; break;
    case SlotEffect::Flanger: order = FlangerOrder; break;
    case SlotEffect::Phaser: order = PhaserOrder; break;
    case SlotEffect::Tremolo: order = TremoloOrder; break;
    case SlotEffect::HarmonicTremolo: order = HarmonicTremoloOrder; break;
    case SlotEffect::Vibrato: order = VibratoOrder; break;
    case SlotEffect::Rotary: order = RotaryOrder; break;
    case SlotEffect::UniVibe: order = UniVibeOrder; break;
    case SlotEffect::RingMod: order = RingModOrder; break;
    case SlotEffect::SynthFilter: order = SynthFilterOrder; break;
    case SlotEffect::Octaver: order = OctaverOrder; break;
    case SlotEffect::Doubler: order = DoublerOrder; break;
    case SlotEffect::AnalogDelay:
    case SlotEffect::TapeDelay:
    case SlotEffect::MultiHeadDelay: order = TapeDelayOrder; break;
    case SlotEffect::DiffusedDelay: order = DiffusedDelayOrder; break;
    case SlotEffect::CosmicEcho: order = CosmicOrder; break;
    case SlotEffect::ShimmerReverb: order = ShimmerOrder; break;
    case SlotEffect::AirHall: order = AirHallOrder; break;
    case SlotEffect::DigitalDelay: order = DigitalDelayOrder; break;
    case SlotEffect::SpaceTapeEcho: order = SpaceTapeOrder; break;
    case SlotEffect::BucketBrigade: order = BBDOrder; break;
    case SlotEffect::PitchDelay: order = PitchDelayOrder; break;
    case SlotEffect::FeedbackFXDelay: order = FeedbackFXOrder; break;
    case SlotEffect::PatternDelay: order = PatternDelayOrder; break;
    case SlotEffect::GranularDelay: order = GranularDelayOrder; break;
    case SlotEffect::ParametricEQ:
      if (p == uEQOutput) return 8;
      break;
    case SlotEffect::ReverseDelay: order = ReverseDelayOrder; break;
    case SlotEffect::DualDelay: order = DualDelayOrder; break;
    case SlotEffect::RoomReverb: order = RoomReverbOrder; break;
    case SlotEffect::PlateReverb: order = PlateReverbOrder; break;
    case SlotEffect::CloudReverb: order = CloudReverbOrder; break;
    case SlotEffect::HallReverb: order = HallReverbOrder; break;
    case SlotEffect::AirPlate: order = AirPlateOrder; break;
    case SlotEffect::GalacticSpace: order = GalacticSpaceOrder; break;
    case SlotEffect::SpringReverb: order = SpringReverbOrder; break;
    case SlotEffect::Freeze: order = FreezeOrder; break;
    case SlotEffect::Stutter: order = StutterOrder; break;
    case SlotEffect::Granulator: order = GranulatorOrder; break;
    case SlotEffect::LoFiTape: order = LoFiTapeOrder; break;
    case SlotEffect::Utility: order = UtilityOrder; break;
    case SlotEffect::AutoSwell: order = AutoSwellOrder; break;
    case SlotEffect::VolumePedal: order = VolumePedalOrder; break;
    default: break;
  }
  for (size_t i = 0; i < order.size(); ++i)
    if (order[i] == p || ((order[i] == uModRate || order[i] == uDelayTime || order[i] == uStutterTime || order[i] == uGranulatorActivity
                           || order[i] == uRingLfoRate)
                          && p == uTempoDivision)) return static_cast<int>(i);

  // Shared family controls whose place differs for one module.
  if (e == SlotEffect::SpringReverb && p == uReverbTone) return 3;
  if (e == SlotEffect::ReverseDelay && p == uDelayTone) return 1;
  if (p == uModCharacter && e != SlotEffect::Flanger && e != SlotEffect::Phaser) return 2; // No feedback control.
  return kEffectParameters[p].position;
}
// Places held by the slot's own dynamics and EQ knobs rather than by module controls.
inline std::array<bool, kMaxDials> FixedPlaces(SlotEffect e)
{
  std::array<bool, kMaxDials> fixed{};
  if (e == SlotEffect::NoiseGate || e == SlotEffect::SmoothComp || e == SlotEffect::PunchComp || e == SlotEffect::OptoComp
      || e == SlotEffect::ToneEQ || e == SlotEffect::CutEQ)
    fixed[0] = fixed[1] = fixed[2] = true;
  if (e == SlotEffect::ParametricEQ) fixed[4] = fixed[6] = true;
  if (e == SlotEffect::CabinetIR) fixed[kOutputPosition] = true;
  if (e == SlotEffect::Boost || e == SlotEffect::TubeBoost) fixed[2] = true;
  return fixed;
}
// Packs the table places a module uses in any mode, so few controls never sit apart. Up to
// four places form one row, left to right (main controls, then Output, then Mix). Otherwise
// the top row stays and the bottom row fills from the left. A mode only hides controls, so it
// never moves the others. EffectPresentationTests checks every module.
inline int Position(SlotEffect e, int p)
{
  auto used = FixedPlaces(e);
  for (int q = 0; q < kUtilityControls; ++q)
    if (MainGrid(e, q))
      for (bool sync : {false, true})
        for (bool alternate : {false, true})
          if (Visible(e, q, sync, alternate, alternate, alternate)) used[TablePosition(e, q)] = true;
  const int own = TablePosition(e, p);
  const auto placesBefore = [&](int from) { return static_cast<int>(std::count(used.begin() + from, used.begin() + own, true)); };
  const int first = Dials(e).first;
  if (std::count(used.begin(), used.end(), true) <= first) return placesBefore(0);
  return own < first ? own : first + placesBefore(first);
}
// Dial place in the editor. Detail-page controls use their own table place on that
// page; a mode substitute takes the place of the control it replaces.
inline int EditorPosition(SlotEffect e, int p)
{
  if (const int replaced = ReplacedControl(e, p); replaced >= 0) return Position(e, replaced);
  return DetailPage(e, p) ? TablePosition(e, p) : Position(e, p);
}
inline const char* Label(SlotEffect e, int p, int mode = -1)
{
  // Presentation wording only: host names and saved keys stay stable.
  if (e == SlotEffect::Granulator && p == uGranulatorActivity && mode >= 0)
    return grid_granular_regular(mode) ? "Rate" : "Density";
  switch (p)
  {
    case uMultibandDepth: return "Mix";
    case uMultibandDownward: return "Down comp";
    case uMultibandUpward: return "Up comp";
    case uMultibandTime: return "Time scale";
    case uMultibandLow: return "Low gain";
    case uMultibandMid: return "Mid gain";
    case uMultibandHigh: return "High gain";
    default: break;
  }
  if (e == SlotEffect::GraphicEQ && p >= uGraphicBand1 && p <= uGraphicBand7)
    return graphic_eq::kLabels[graphic_eq::Voicing(mode)][p - uGraphicBand1];
  if (e == SlotEffect::PedalDrive && p == uPedalCharacter)
    return effect_modes::pedalCharacterNames[std::clamp(mode, 0, effect_modes::pedalCount - 1)];
  if (p == uDelayCharacter && e == SlotEffect::BucketBrigade) return "Drive";
  if (p == uDelayCharacter)
    return e == SlotEffect::DigitalDelay ? "Ducking" : e == SlotEffect::AnalogDelay ? "Age" : "Saturation";
  if (p == uModCharacter)
    return e == SlotEffect::Phaser ? "Sweep center" : e == SlotEffect::Flanger ? "Feedback sign"
           : e == SlotEffect::Tremolo ? "Pulse / feel" : e == SlotEffect::HarmonicTremolo ? "Shape"
           : e == SlotEffect::UniVibe ? "Sweep color" : "Texture";
  return kEffectParameters[p].label;
}
inline const char* Help(SlotEffect e, int p, int mode = -1)
{
  switch (p)
  {
    case uToneMidFrequency: return "Moves the Guitar EQ mid bell, or shifts the passive tone stack's center register around 800 Hz.";
    case uEQOutput: return "Final EQ level for matching bypass loudness after boosts and cuts.";
    case uToneVoicing: return "Active keeps three independent bands. Blackface, Plexi and Top Boost model passive amp tone stacks with interactive bass, mid and treble curves.";
    case uCutSlope: return "Select 6, 12, 18 or 24 dB/oct Butterworth roll-off for Low cut and High cut; 12 dB/oct keeps the original response.";
    case uBoostVoicing: return "Clean is linear level gain. JFET adds subtle warmth and smooth asymmetric saturation. Rangemaster rolls off low end and pushes upper mids with germanium grit.";
    case uBoostMidGain: return "Broad 800 Hz mid boost or cut before the next module; zero leaves the original boost unchanged.";
    case uTubeHighCut: return "Filters the saturated path after clipping; maximum bypasses this added filter.";
    case uGateAttack: return "Gate opening time; zero follows the original Natural or Tight mode timing.";
    case uGateHold: return "Time before closure; zero follows the original Natural or Tight mode hold.";
    case uGateHysteresis: return "Closing threshold below the opening threshold; higher values reduce chatter.";
    case uSmoothRatio: return "Compression ratio above the knee; 2.5:1 retains the original Smooth response.";
    case uPunchRatio: return "Compression ratio above the knee; 4:1 retains the original Punch response.";
    case uCompDetectorCut: return "Removes bass only from the compressor detector, preserving audible lows; zero is off.";
    case uStripInput: return "Level into the complete strip, independent of final Output and the parallel dry path.";
    case uLimiterInput: return "Gain before clipping and limiting; pushes the signal into the selected ceiling.";
    case uChorusDelay: return "Base delay around which chorus moves; shorter settings give tighter thickening.";
    case uJunoWidth: return "Width of the wet Juno voices; zero centers them while dry stereo remains intact.";
    case uFlangerDelay: return "Base comb delay; with Depth at zero this produces a parked flanger tone.";
    case uModSpread: return "Phase offset between left and right modulation; zero retains the original motion.";
    case uPhaserStages: return "Select four, six, eight or twelve phase stages; six retains the original phaser.";
    case uVibratoRise: return "Time for pitch modulation to develop after a new phrase; zero gives immediate vibrato.";
    case uRotaryBalance: return "Negative favors the low drum, positive the bright horn; center retains the original balance.";
    case uVibeSpread: return "Offsets the right photocell sweep for stereo movement; zero retains the original sweep.";
    case uRingShape: return "Select a sine, triangle or softened square carrier for different metallic sidebands.";
    case uOctTrackingFilter: return "Low-pass frequency in the tracking detector only; does not filter the dry or generated tone.";
    case uDoubleHumanize: return "Adds slow, independent timing and pitch variation to the double; zero retains fixed offsets.";
    case uDoubleHighCut: return "Softens only the doubled voices; maximum bypasses this added filter.";
    case uDuckRelease: return "Time for ducked echoes to recover in gaps; 150 ms retains the original recovery.";
    case uGraphicBand1: case uGraphicBand2: case uGraphicBand3: case uGraphicBand4:
    case uGraphicBand5: case uGraphicBand6: case uGraphicBand7:
      return "Boost or cut this band by up to 15 dB. Voicing sets the band frequencies.";
    case uPitchInterval: return "Fixed musical interval in semitones. +7 adds a fifth above; -12 adds an octave below. No key or scale tracking.";
    case uPitchFine: return "Fine detuning of the shifted voice, in cents. Try a few cents with a low Mix for thickness.";
    case uPitchTone: return "High cut for the shifted voice. Upward shifts also reduce source bandwidth before resampling; dry stays unfiltered.";
    case uPitchOutput: return "Final level after blending. Match bypass loudness.";
    case uPitchMix: return "Dry/shifted blend: 0% dry, 100% shifted only. Lower settings add fixed-interval harmony. The shifted voice has a short grain delay.";
    case uGraphicLevel: return "Overall level after the bands. Boost into an amp, or match bypass loudness.";
    case uGraphicVoicing: return "Band frequencies for the instrument. Guitar: octave bands from 100 Hz to 6.4 kHz. Bass: 40 Hz to 6 kHz, weighted to fundamentals and growl. Full range: 63 Hz to 16 kHz for acoustic or mixes. Changing it keeps the slider positions.";
    case uMultibandDepth: return "Dry/processed blend (OTT Depth). 0% is dry; 100% is fully processed, including Low/Mid/High gain. Output follows this blend.";
    case uMultibandDownward: return "Shared downward amount for all three bands, each reacting to its own level. 50% is about 4.5:1; 100% is 20:1. Zero turns it off. Solid lines show each band's threshold.";
    case uMultibandUpward: return "Shared upward amount for all three bands, each reacting independently below its dashed line. 50% is 2:1; 100% is 4:1. Zero turns it off. Lift is limited to 18 dB and fades out near silence.";
    case uMultibandTime: return "Scales every band's attack and release; lower values react faster and pump more.";
    case uMultibandLow: return "Low-band output gain after compression, before Mix. Does not change the detector or compression amount.";
    case uMultibandMid: return "Mid-band output gain after compression, before Mix. Does not change the detector or compression amount.";
    case uMultibandHigh: return "High-band output gain after compression, before Mix. Does not change the detector or compression amount.";
    case uMultibandOutput: return "Final level after Mix. Match bypass loudness when comparing.";
    case uMultibandLowSplit: return "Split between the low and mid bands; drag its line in the display.";
    case uMultibandHighSplit: return "Split between the mid and high bands; drag its line in the display.";
    case uMultibandThreshold: return "Shared threshold reference: mid band uses this value, low is 3 dB lower and high 10 dB lower. Upward starts 12 dB below each. Drag vertically between the split lines; double-click resets.";
    case uHarmonicCrossover: return "Where bass and treble split. Lower values move more of the guitar into the treble band.";
    case uSpringTank: return "Classic is the original diffuse spring. Dispersive follows a physical spring's chirp: in each echo the lows arrive first and the highs later, the drip of a real tank. Drip sets how strong the chirp is.";
    case uChorusVoices: return "1 voice is the classic single moving delay. 3 voices add two more delays a third of a cycle apart, at slightly different depths and delays, for a lusher, denser chorus.";
    case uDelayTimeChange: return "Glide bends pitch as Time moves, like tape. Crossfade fades to the new time over 30 ms without a pitch sweep; changes of 1 ms or less per update, such as gentle modulation, still glide.";
    case uReverseFeedback: return "Returns reversed playback into the next capture, creating repeating reversed phrases.";
    case uRoomBassDecay: case uHallBassDecay: return "Tail time below 200 Hz as a percentage of Decay. Turn down to clear bass between chords.";
    case uTapeEchoPan: return "Place tape repeats left or right without changing the feedback loop. Zero keeps the original stereo image.";
    case uTapeSpringPan: return "Place the selected reverb return independently of the echoes. Zero keeps the original stereo image.";
    case uStereoFrequency: return "Center frequency of the band that feeds the stereo reflections.";
    case uStereoBandwidth: return "Width of the selected frequency band in octaves. Raise it to include more of the guitar.";
    case uStereoWidth: return "Adjust the selected band's stereo spread. At 100% the original sides stay intact and reflections add width.";
    case uStereoDepth: return "Blend from close reflections to more distant ones without bending pitch.";
    case uStereoProtect: return "Roll off lows in the widening path to keep bass focused in the center.";
    case uStereoMix: return "Blend in the stereo effect. The mono sum stays unchanged at every setting.";
    case uReverbDuck: return "Ducks only the wet reverb while playing and restores it between phrases; zero is off.";
    case uSpringPredelay: return "Time before the spring is excited; zero retains the immediate spring response.";
    case uFreezeAttack: return "Fade-in time for the held layer, independent of the loop-seam Crossfade.";
    case uFreezeRelease: return "Fade-out time when Hold is released; the dry guitar continues unchanged.";
    case uStutterHold: return "Keeps the current slice repeating instead of refreshing it every four windows.";
    case uLoFiDrive: return "Soft saturation before the tape transport. Zero bypasses saturation exactly.";
    case uUtilityMode: return "Keep stereo, swap channels, or send the left or right input to both channels.";
    case uUtilitySkew: return "Positive delays the right channel, negative the left, in addition to Fine delay.";
    case uSwellCurve: return "Shape of the fade-in; one retains the original linear swell, higher values enter more slowly.";
    case uSwellHold: return "Time below the closing threshold before a new swell can re-arm; 40 ms retains the original hold.";
    case uSwellMix: return "Blend the swollen signal with dry guitar to retain some pick attack.";
    case uDynamicEQFrequency: return "Center of the band whose level triggers frequency-selective reduction.";
    case uDynamicEQQ: return "Width of the selected band; higher values focus on a narrower resonance.";
    case uDynamicEQThreshold: return "Detected band level above which reduction begins; tune to your input level.";
    case uDynamicEQRange: return "Maximum reduction at the band center; zero leaves the sound unchanged.";
    case uDynamicEQAttack: return "Time for reduction to build after the selected band exceeds Threshold.";
    case uDynamicEQRelease: return "Time for reduction to recover after the selected band becomes quiet.";
    case uDynamicEQOutput: return "Final module level, after the dry/wet blend. Match bypass loudness when comparing.";
    case uDynamicEQMix: return "Balance the immediate dry signal with the processed signal; zero is exactly dry at unity Output.";
    case uDynamicEQShape: return "Bell targets one frequency band. Low shelf tames bass boom and palm mutes. High shelf tames bright fizz.";
    case uTransientShaperAttack: return "Boost or soften the first milliseconds of each picked note; the rest of the note stays as it was.";
    case uTransientShaperSustain: return "Raise or reduce each note as it decays; positive values also raise background noise between notes.";
    case uTransientShaperRecovery: return "How long a note's peak is remembered. Longer values let Sustain act more strongly on slowly decaying notes.";
    case uTransientShaperSensitivity: return "How small a change in level counts as a full attack or decay; higher settings act more strongly on gentle playing.";
    case uTransientShaperOutput: return "Final module level, after the dry/wet blend. Match bypass loudness when comparing.";
    case uTransientShaperMix: return "Balance the immediate dry signal with the processed signal; zero is exactly dry at unity Output.";
    case uPedalCompSustain: return "How much the pedal evens out your playing. Level follows automatically, so typical notes stay about as loud as bypass while quiet notes and decaying tails come up.";
    case uPedalCompAttack: return "Fast clamps the pick for the classic squashed, snappy pedal sound. Slow lets about 20 ms of pick attack through before compressing, which sounds more natural.";
    case uPedalCompFocus: return "What the compressor reacts to; the tone itself stays unchanged. Toward Pick it smooths bright pick attacks and lets low notes bloom; toward Body it keeps the pick snap and evens out loud low strings. The middle is neutral.";
    case uPedalCompBlend: return "Mixes dry guitar back in. Lower settings keep the natural pick attack and dynamics, with compressed sustain underneath.";
    case uPedalCompLevel: return "Final level. Sustain already keeps typical notes near bypass loudness; use Level to match taste or drive the next module.";
    case uPedalCompPickup: return "What the detector expects, not a tone control. Single coil and Humbucker set sensitivity; Acoustic suits piezo and transducer pickups, following the note body rather than each pick spike and ignoring body boom.";

    case uIRInput: return "Gain into convolution. Changes only the wet signal; at Mix zero the original signal passes unchanged.";
    case uIRMix: return "Linear dry/wet blend. Input, Output, cuts and Pre-delay affect only the wet signal. Use 100% on a send.";
    case uIRPredelay: return "Delay before the wet response, leaving dry timing unchanged. Separates reverb from the attack; automation bends the wet pitch.";
    case uIRLowCut: return "12 dB/octave high-pass on the wet response. Removes cabinet rumble or reverb low end; 0 Hz bypasses.";
    case uIRHighCut: return "12 dB/octave low-pass on the wet response. Tames cabinet fizz or darkens reverb and textures; 20000 Hz bypasses.";
    case uIRLength: return "New files pick a length automatically. Cabinet keeps up to 8192 project samples; Long IR keeps up to 30 seconds. Set it here to override.";
    case uIRBalance: return "Blends IR A (0%) and IR B (100%); 50% mixes both equally. When IR B is empty, IR A plays at 100% unmodified.";
    case uIRPhaseInvert: return "Inverts the polarity of IR B to fix phase cancellation or shape comb filtering when blending two IRs.";
    case uIRAlign: return "Sub-millisecond causal time alignment between IR A and IR B with zero added latency. Positive delays IR B; negative delays IR A.";
    case uPedalCharacter: return effect_modes::pedalCharacterHelp[std::clamp(mode, 0, effect_modes::pedalCount - 1)];
    case uPedalStyle: return effect_modes::pedalHelp[std::clamp(mode, 0, effect_modes::pedalCount - 1)];
    case uPedalDrive: return "Gain into the pedal stages. Each style has its own filtering and gain structure; match loudness with Output.";
    case uPedalTone: return "Wet high-cut frequency after the voiced drive stages. Does not filter the clean lows restored by Low keep.";
    case uPedalBody: return "Broad bass shelf before the drive stages. Positive is fuller; negative tightens the drive. Preserved clean lows are unchanged.";
    case uPedalSplit: return "Local low-preservation frequency. Low keep at zero disables its effect; this does not change the grid's A/B split.";
    case uPedalLowKeep: return "Remove this share of the low band before distortion and restore it clean afterward. 100% preserves clean lows; the split is gentle.";
    case uPedalOutput: return "Final level after dry/wet blending, including preserved lows. Match bypass loudness before judging the drive.";
    case uPedalMix: return "Blend the complete pedal sound, including Low keep, with dry input. Output follows the blend.";
    case uPedalLevelMatch: return "Compensate the driven signal for Style and Drive. Low keep and dry retain their level; Output sets the final level.";
    case uPDistStyle: return effect_modes::pedalDistortionHelp[std::clamp(mode, 0, effect_modes::pedalDistortionCount - 1)];
    case uPDistGain: return "Distortion amount. Each style maps 0-100% to its own gain range; Level keeps typical playing near bypass loudness at 50%.";
    case uPDistTight: return "Moves the style's bass cut before clipping. Positive tightens palm mutes and low strings; negative lets more bass into the distortion. Center is the base voice.";
    case uPDistBass: return "Low shelf around 100 Hz after the distortion. Adds or removes weight without changing how hard the bass clips.";
    case uPDistMid: return "Mid boost or cut after the distortion, at Mid freq. Cut for a scooped rhythm sound, boost to cut through a band mix.";
    case uPDistMidFrequency: return "Center of the Mid control, from 200 Hz to 5 kHz. Around 500-800 Hz shapes body; 1.5-3 kHz shapes bite and presence.";
    case uPDistTreble: return "High shelf around 3 kHz after the distortion. Lower it to tame fizz into an amp capture; raise it for more pick definition.";
    case uPDistLevel: return "Final level after Mix. Match bypass loudness, or raise it to push the next module harder.";
    case uPDistMix: return "Blend the distortion with the dry input. Lower settings restore attack and note definition under heavy gain.";
    case uBlackHold: return "Adds extra hold before the automatic fade to silence. Quiet tails continue to darken while held; zero uses automatic timing.";
    case uBlackMode: return "Legacy saved setting. Dark Gate now uses one dark-tail hush behavior for both values.";
    case uBlackThreshold: return "Sets when quiet tails lose brightness and then fade to silence. Higher values darken and close earlier; set above idle noise.";
    case uBlackMix: return "Blend with the ungated signal. Lower values keep some noise and room tone in pauses.";
    case uBlackOutput: return "Final gain after dry/wet blending. Match bypass loudness before judging the effect.";
    case uColourDesk: return "Eight console voices with distinct bass, brightness and harmonic character. Desk changes fade through dry.";
    case uColourHeadroom: return "Studio uses line-level calibration. Guitar adds +12 dB pre-drive into the console colour and -12 dB post-trim so instrument-level guitar reaches the desk's sweet spot.";
    case uColourInput: return "Gain into the console colour, in real dB. More level draws out each desk's harmonics.";
    case uColourOutput: return "Wet-path output trim in real dB. Match desk loudness; Mix zero preserves the exact dry signal.";
    case uColourMix: return "Blend console colour with the original stereo signal. Both trims affect only the processed path.";
    case uStripLowCut: case uConsoleLowCut: return "Turn up to remove more bass. At zero the cut is off.";
    case uStripHighCut: case uConsoleHighCut: return "Lower to soften the highs. At 100% the cut is off.";
    case uStripCompress: return "Raises the intensity of the linked stereo compressor. Zero bypasses compression.";
    case uStripSpeed: return "Turn up to catch shorter peaks and recover faster between notes.";
    case uStripSaturate: return "Soft saturation after the compressor. Zero bypasses saturation exactly.";
    case uStripOutput: case uButterOutput: return "Final gain after dry/wet blending, in dB. Match bypass loudness before judging compression.";
    case uStripMix: case uButterMix: return "Parallel dry/wet blend. Output follows this blend. The gain-reduction meter excludes automatic gain recovery and Output.";
    case uButterStyle: return "Silk gives clean stereo leveling. Cream adds asymmetric warmth as compression deepens. Snap catches picks faster with a lighter touch of warmth.";
    case uButterSpeed: return "Turn up for faster attack and recovery. The midpoint balances pick control and sustain.";
    case uButterCompress: return "Lower the threshold and increase the ratio to even out picks and chords. At zero the compression cell is dry.";
    case uOptoRatio: return "How firmly the optical cell levels above threshold. Lower ratios stay transparent; the wide knee keeps transitions gentle.";
    case uConsoleTreble: case uConsoleMid: case uConsoleBass: return "Band boost or cut in dB on quiet signals. Louder notes add harmonics to boosted bands.";
    case uConsoleTrebleFreq: case uConsoleBassFreq: return "Corner of the broad, first-order band. Mid covers what lies between Bass freq and Treble freq.";
    case uConsoleBassRange: return "Original preserves 300-16000 Hz from earlier states. Classic provides 30-1600 Hz console bass shelf tuning.";
    case uConsoleBassLowFreq: return "Classic-range bass shelf corner from 30 Hz to 1600 Hz; also sets Mid's lower boundary.";
    case uCosmicStyle: return effect_modes::cosmicHelp[std::clamp(mode, 0, effect_modes::cosmicCount-1)];
    case uCosmicTime: return "Delay-line time scale, from 20 ms to eight seconds. The dial gives more space to long intervals. Warp spreads shorter lines below this value; Sagittarius can build up over several intervals. In Velvet Chamber, Solstice Hall and Sunken Cathedral, Time sets the room size and long settings keep a dense tail.";
    case uCosmicWarp: return "Spread the delay-line lengths: zero clusters them for echoes, higher values create uneven spacing and more reverb-like texture. Aurora Hall retains some spacing at zero. In Velvet Chamber, Solstice Hall and Sunken Cathedral, Warp separates the left and right walls and spreads the tail lengths.";
    case uCosmicFeedback: return "Longer repeats and sustain. In Sagittarius and Centaurus, Feedback also changes how quickly the sound builds up. This is not a decay time in seconds.";
    case uCosmicDensity: return "Rotate signals between the delay lines. Low values leave distinct echoes; high values build a denser stereo field. Interacts with Warp. Aurora Hall also adds diffusion inside each loop. In Velvet Chamber, Solstice Hall and Sunken Cathedral, Density blurs the wall reflections as they enter the tail.";
    case uCosmicTone: return "Wet treble cutoff. Gemini, Sagittarius, Centaurus, Great Annihilator and Lyra filter their output. The other styles damp feedback, darkening successive echoes.";
    case uCosmicMotion: return "Depth of the shared 0.3 Hz stereo modulation. More adds pitch movement and chorus. Stereo width is full and the wet low cut is fixed at 80 Hz.";
    case uCosmicMix: return "Blend the ambient echo/reverb with the original stereo signal. Zero preserves the exact dry sound.";
    case uTapeHeads: return effect_modes::tapeHeadHelp[std::clamp(mode, 0, static_cast<int>(effect_modes::tapeHeadHelp.size())-1)];
    case uDelayDiffusion: return "Smear each repeat through rotating allpass stages. Zero is a clear echo; higher values spread attacks into stereo clouds.";
    case uAirPlateInput: return "Wet send level into the plate. Zero dB sends the original level.";
    case uAirPlateSustain: return "Turn up for a longer plate tail.";
    case uAirPlateResolution: case uAirHallResolution: case uSpaceResolution:
      return "Lower the internal sample rate for a wider-spaced, darker tail.";
    case uAirPlatePredelay: return "Gap before the plate send, in milliseconds. Separates the attack without changing the tank size.";
    case uAirPlateLowCut: return "Remove bass from the plate send. Zero is off; higher values keep driven guitar from making the tank boomy.";
    case uAirHallSustain: return "Turn up for a longer hall tail.";
    case uAirHallTone: return "Brightness of the hall tail. Lower is darker and softer, higher keeps more pick detail.";
    case uAirHallEarly: return "Level of the hall's early reflections; adds a closer, more defined room around the long tail.";
    case uAirHallPosition: return "Move from close to distant early reflections. The late tail keeps its size.";
    case uSpaceReplace: return "How quickly new notes replace the existing wash. Lower settings hold a vast, cavernous decay; higher settings clear faster for clean chord changes.";
    case uSpaceBrightness: return "High-frequency sheen and damping in the space. Lower settings create a deep, dark velvet bed; higher settings open an airy, starry tail.";
    case uSpaceDetune: return "Multi-voice stereo modulation inside the bloom and tail; adds lush, chorused motion and width.";
    case uSpaceSize: return "Scales both the billowing bloom diffusers and the reverb cavern. Lower Resolution stretches reflections further.";
    case uFrequency: return "Center frequency of the bell or notch; Q sets how narrow the affected band is.";
    case uGain: return "Boost or cut the selected band. Notch mode removes this control because notch depth is fixed.";
    case uParamLowQ: return "Resonance at the low cutoff, or the shelf corner. 0.71 gives the original Butterworth cut; higher values emphasize the corner.";
    case uParamHighQ: return "Resonance at the high cutoff. 0.71 gives the original Butterworth cut; higher values emphasize the corner.";
    case uParamShelfGain: return "Boost or cut below the low shelf frequency. Low Q shapes the corner; 0 Hz bypasses the low band.";
    case uParamLowMode: return "Choose a 12 dB/octave low cut or a low shelf with adjustable gain. Frequency and Q stay in the same positions.";
    case uQ: return "Higher Q narrows the bell or notch; lower Q changes a broader part of the guitar tone.";
    case uBoostGain: return "Clean level boost before the next module. Drive a following NAM or distortion harder.";
    case uBoostTilt: return "Tilt around 800 Hz: positive is brighter/thinner, negative is darker/fuller.";
    case uFilterCutoff: return "Resting filter frequency. Envelope opens it upward; resonance emphasizes its edge.";
    case uFilterResonance: return "Emphasis around the cutoff. Higher values create a more vocal, peaky response.";
    case uFilterEnvelope: return "Maximum sweep in octaves as you play harder. Zero makes the filter static.";
    case uFilterSensitivity: return "How hard you must play to sweep fully. Raise it for quiet signals and soft picking, lower it for hot ones.";
    case uFilterDecay: return "How long the sweep takes to fall back after each note. Longer values give a slower, vowel-like close.";
    case uFilterDown: return "Sweep the cutoff down from its resting frequency instead of up.";
    case uFilterOutput: return "Final level. Band-pass and high-pass remove much of the guitar; match bypass volume here.";
    case uFilterMix: return "Balance between dry sound and filter. Partial mix keeps the low end and attack of the dry signal.";
    case uFilterMode: return "Low-pass darkens, high-pass thins, band-pass isolates a vocal band. Ladder adds a resonant four-pole drive, Notch removes a band, and Formant combines two vocal bands.";
    case uSwellRise: return "Fade-in time after the input crosses threshold; longer settings soften the pick attack.";
    case uSwellThreshold: return "Input level that triggers a swell. Set below quiet notes but above background noise.";
    case uSwellRelease: return "How quickly the swell closes after the input falls below threshold.";
    case uSpaceHeads: return "Which of the three evenly spaced tape heads play; all enabled heads feed back. Reverb only plays the selected reverb without echoes.";
    case uEchoReverb: return "Parallel reverb behind the tape. Spring keeps the original warm tank; Plate, Hall and Space use the existing reverb engines voiced to sit behind the echoes.";
    case uBBDVoice: return "Compact is dark; Chorus and Vibrato animate repeats; Clear opens the bandwidth; Driven adds grit.";
    case uPitchDelayMode: return "Forward shifts the repeats. Reverse plays shifted slices backwards. Stereo Octaves shifts the sides in opposite directions.";
    case uFeedbackFX: return "Sweep, Phaser, Tremolo and Ring change the repeats each time they circulate.";
    case uPatternFeedback: return "Repeat returns tap 4. Swell and Drum return the audible tap mix. Matrix scatters between four independent loops.";
    case uDigitalDelayVoice: return "Converter in the feedback loop. Rack samples at 12 bits and 24 kHz; Lo-fi at 8 bits and 12 kHz. Each repeat degrades further.";
    case uGrainDelayMode: return "Scatter varies where grains start. Reverse plays grains backwards. Glitch periodically repeats a small fragment. Shimmer adds an octave to every repeat, so the echoes climb and blur into a wash.";
    case uEchoSpring: return "Level of the selected reverb fed from your playing in parallel with the tape. Zero removes the reverb from the mix.";
    case uEchoRate: return e == SlotEffect::FeedbackFXDelay ? "Speed of the feedback effect. With Rate sync on, this is cycles per beat."
                                                          : "Base speed of pitch modulation. Vibrato multiplies it by four.";
    case uEchoDepth: return "How strongly the selected effect changes the echoes.";
    case uEchoResonance: return "Emphasis of Sweep or depth of the phase notches in Phaser.";
    case uEchoRateSync: return "Tie modulation speed to host tempo. Rate sets cycles per beat. The echo time has its own sync switch.";
    case uEchoInterval: return e == SlotEffect::GranularDelay ? "Shift grain playback by this many semitones. Each feedback pass can add another shift."
                                                              : "How far each shifted pass moves, in semitones. Feedback builds the next interval on the last.";
    case uEchoDetune: return "Depth of slow pitch motion on the repeats, with opposite motion in the two channels.";
    case uEchoShiftBlend: return "Blend the shifted voice with the ordinary echo, both in the repeats and in feedback.";
    case uEchoWidth: return "Scale the four tap pan settings. Zero keeps the original stereo placement.";
    case uEchoRingRate: return "Oscillator frequency for Ring mode, in hertz.";
    case uGranulatorMode: return effect_modes::granulatorHelp[std::clamp(mode, 0, effect_modes::granulatorCount - 1)];
    case uGranulatorPosition: return "Where grains start in the last four seconds of your playing. 0% reads what you just played; higher settings reach further back. With Freeze on, move it to explore the held audio.";
    case uGranulatorSize: return "Length of each grain. Short grains buzz and stutter; long ones smear notes together. Haze, Tunnel and Reverse lengthen it further.";
    case uGranulatorActivity:
      if (mode == static_cast<int>(effect_modes::GranulatorMode::PickBurst))
        return "Spacing of the three grains after a pick. Turn up for a tighter burst, from 400 ms down to 40 ms.";
      return mode >= 0 && grid_granular_regular(mode)
               ? "How often grains start, from sparse repeats to several overlapping. In this mode they start at an even rate."
               : "How many grains play, from sparse, separate grains to a dense cloud. In this mode they start at random times.";
    case uGranulatorShape: return "Grain envelope: 0% starts each grain hard and lets it fade, 50% is smooth, 100% swells in and stops, like a reversed note.";
    case uGranulatorFilter: return "Tone of the grains. Left darkens them with a low-pass down to 200 Hz, right thins them with a high-pass up to 4 kHz; center is open. Repeats records the filtered sound, so it compounds.";
    case uGranulatorRepeats: return "Record the grains back into the buffer, so the texture builds on itself. High settings sustain long; the loop never runs away.";
    case uGranulatorSpace: return "Plate reverb on the grains, longer and louder as you turn it up. The dry guitar stays dry.";
    case uGranulatorMix: return "Blend between your guitar and the grains. 100% plays only the grains.";
    case uGranulatorFreeze: return "Stop recording and keep making grains from the last four seconds. Release to record again. Freeze is not saved with rigs or scenes.";
    case uGrainLength: return "Length of each grain window in milliseconds. Density layers up to six overlapping grains without shortening them.";
    case uGrainScatter: return "Range of random grain start times. In Glitch mode it also increases the chance and length of a latch.";
    case uGrainDensity: return "Number of overlapping grains, from 2 at 0% up to 6 at 100%, constant-power normalized.";
    case uTapTime1: case uTapTime2: case uTapTime3: case uTapTime4:
      return "Tap time as a percentage of the main Time or Division. Tap 4 sets loop timing in Repeat mode.";
    case uTapLevel1: case uTapLevel2: case uTapLevel3: case uTapLevel4:
      return "Contribution from this tap. The output normalizes the active taps together.";
    case uTapPan1: case uTapPan2: case uTapPan3: case uTapPan4:
      return "Bias this tap left or right without moving the dry guitar. Width scales the pan amount.";
    case uDelayTime: return e == SlotEffect::SpaceTapeEcho ? "Tape speed sets the last head interval; the other heads are at one and two thirds of it. Lengthening Time slows the motor more gradually than shortening it speeds it up. The pitch swoops as the tape keeps moving forward."
                         : e == SlotEffect::PatternDelay ? "Base interval for the four editable taps. Each tap sets a percentage of this time."
                         : e == SlotEffect::GranularDelay ? "Nominal time into the history. Grain length, scatter and direction spread the repeats around it."
                         : e == SlotEffect::PitchDelay || e == SlotEffect::FeedbackFXDelay
                           ? "Time to the first repeat. Small changes glide; larger jumps crossfade to the new time."
                         : e == SlotEffect::MultiHeadDelay ? "Time of the last playback head. Other selected heads occur at one quarter, one half and three quarters of this interval."
                         : e == SlotEffect::ReverseDelay ? "Length of each reversed capture window; not a conventional first-echo delay."
                         : e == SlotEffect::DualDelay ? "Time of the left tap. The right tap is this value multiplied by Time ratio."
                                                      : "Time to the first repeat. Changing it while repeats sound bends their pitch, like tape.";
    case uDelayFeedback: return e == SlotEffect::SpaceTapeEcho ? "Amount returned for another repeat. Above about 75% the repeats build into self-oscillation, held in check by the tape."
                                : e == SlotEffect::BucketBrigade ? "Amount returned for another repeat. Above about 78% the repeats build into warm self-oscillation bounded by the BBD saturation."
                                                                 : "Amount returned for another repeat. Higher settings make more repeats and longer tails.";
    case uDelayTone: return "High-cut frequency of the repeats. Lower values darken echoes without dulling the dry guitar.";
    case uDelayCharacter: return e == SlotEffect::DigitalDelay ? "Ducks repeats while you play; echoes recover in the gaps."
                                  : e == SlotEffect::AnalogDelay ? "More darkening and soft saturation on each repeat."
                                  : e == SlotEffect::BucketBrigade ? "Saturation in the bucket-brigade path; higher settings compress and roughen the repeats."
                                                                : "Soft saturation on repeats. Modulation controls the tape wobble separately.";
    case uDelayMotion: return e == SlotEffect::DigitalDelay ? "Slow pitch movement of the repeats, opposite in the two channels, like a rack chorus-echo. Zero is stable."
                                                            : "Pitch movement of repeats. Zero is stable; higher values add chorus-like wobble.";
    case uDualRatio: return "Right delay time divided by left time. 0.75 gives a dotted-eighth partner to a quarter-note left delay.";
    case uDualBalance: return "Balance between the two wet taps; center keeps both at full level. Dry stereo stays unchanged.";
    case uDelayPingPong: return e == SlotEffect::DualDelay
      ? "Cross-feedback mode: feed the mono sum into the left tap, then alternate through left and right delay times."
      : "Feed the mono sum into the left tap and alternate repeats between left and right. Dry stereo stays unchanged.";
    case uReverbDecay: case uSpringDecay: case uShimmerDecay: return "Tail decay time. Higher values let notes overlap into a larger ambient wash.";
    case uReverbSize: return "Tank scale and reflection spacing. Larger settings sound more open; Decay controls how long they last.";
    case uShimmerTone: return "Above this frequency the tail decays about three times faster than Decay. Each pitch step is also darkened below it, so lower settings make the higher layers fade sooner.";
    case uReverbTone: return "Treble damping in the reverb. Lower settings make the tail darker than the dry signal.";
    case uReverbPredelay: return "Gap before the reverb starts; separates the pick attack from the tail.";
    case uReverbMotion: case uShimmerMod: return "Movement of the reverb delay lines; adds a gently shifting tail.";
    case uReverbHighPass: return "Remove bass from the reverb send to keep the tail from getting boomy.";
    case uReverbStereo: return "Stereo wet spread; off folds the reverb to center while preserving dry stereo.";
    case uModRate: return "Speed of the modulation cycle. Tempo sync substitutes a rhythmic division.";
    case uModDepth: return e == SlotEffect::Tremolo ? "How far the volume dips on each pulse."
      : e == SlotEffect::HarmonicTremolo ? "How far each band dips as bass and treble take turns."
      : "Width of the pitch, delay or filter sweep.";
    case uModFeedback: return "Return the swept signal into itself for a more resonant, pronounced effect.";
    case uModCharacter: return e == SlotEffect::Phaser ? "Raises the center of the selected phase sweep."
      : e == SlotEffect::Flanger ? "In Classic, moves feedback from positive to negative while darkening tone. In Jet + / Jet -, controls wet tone darkening independently of feedback polarity."
      : e == SlotEffect::Tremolo ? "In Auto, sharpens pulses and speeds them up with dynamics. In Optical, Triangle and Square, shapes the pulse curve at a steady rate."
      : e == SlotEffect::HarmonicTremolo ? "Rounds or squares the swap between bass and treble; zero is a smooth sine."
      : e == SlotEffect::UniVibe ? "Expands the uneven four-stage sweep for a deeper, more vocal swirl."
      : "Warmer tone and more uneven pitch movement; zero keeps a smooth sine sweep.";
    case uChorusSpread: return "Phase offset between left and right chorus voices; zero is centered, 100 is opposite motion.";
    case uTapeDrive: return "Record level into the magnetic tape path. More drive compresses the tape and adds harmonics; Output matches loudness.";
    case uTapeBump: return "Low-frequency tape head emphasis; more adds body and bass resonance. 25% is the voicing's own bump.";
    case uTapeHeadroom: return "Studio uses line-level calibration. Guitar adds +12 dB pre-drive into the tape stage and -12 dB post-trim so instrument-level guitar reaches musical tape saturation.";
    case uTapeWow: return "Slow tape speed drift. Zero is static; higher settings add gentle pitch movement without LoFi Tape Machine's heavy wobble.";
    case uTapeFlutter: return "Fast tape speed vibration. Keep it low for a subtle shimmer; raise it with Wow for a worn machine.";
    case uFlangerMode: return "Classic keeps the original linear sweep. Jet + and Jet - sweep exponentially down to 0.15 ms with decoupled positive or negative feedback and independent tone.";
    case uVibeVoicing: return "Classic keeps the original optical sweep. Shin-ei 68 uses asymmetric 1968 pole ratios with incandescent bulb and CdS photocell slew for a chewy throb.";
    case uTremoloMode: return "Auto speeds up with playing dynamics. Optical, Triangle and Square keep a steady rate with dedicated waveforms.";
    case uHarmonicTremMode: return "Classic crossfades complementary bass and treble bands. Brownface uses 2-pole phase-shifting RC filters for a sweeping crossover notch.";
    case uShiftMode: return "Wide shifts +/-2000 Hz. Fine 20 Hz scales Frequency to +/-20 Hz. Stereo Bipolar and Fine Bipolar shift left and right in opposite directions.";
    case uVibratoRetrigger: return "Gate resets Rise only after silence. Onset uses a 120 Hz detector low cut to re-trigger Rise smoothly on fresh legato attacks.";
    case uPitchMode: return "Classic balances latency and chords. Tight uses a shorter window that defers splices across pick transients. Smooth uses longer polyphonic overlaps for chords.";
    case uPunchAttack: return "Up to 1 ms catches peaks quickly. From 1 to 6 ms, hard picks progressively get more time through before compression.";
    case uCompAttack: return "How quickly compression catches a note. Slower attack lets more pick transient through.";
    case uUtilityBalance: return "Attenuate one side of existing stereo; this does not pan a mono voice into new stereo.";
    case uUtilityStereo: return "-100 folds to mono, zero preserves stereo, +100 doubles the side signal. Mono input stays mono.";
    case uUtilityInvertL: case uUtilityInvertR: return "Reverse this channel's polarity for phase alignment; not an on/off mute.";
    case uUtilityDelay: return "Delay both channels by a few milliseconds for parallel-path alignment; this is an audible offset.";
    case uSpringDwell: return "Drive the spring send harder for more excitation and soft saturation.";
    case uSpringDrip: return "Amount of spring dispersion: adds the splashy, metallic drip to attacks.";
    case uWahPosition: return "Heel-to-toe sweep. Automate it or map it to an expression controller in the host.";
    case uWahResonance: return "Higher Q makes a narrower, more pronounced wah peak.";
    case uWahRange: return "Raises both heel and toe endpoints; it changes the register, not the sweep width.";
    case uRotarySlow: case uRotaryFast: return "Target rotation speed; the drum turns at 73 percent of the horn speed.";
    case uRotarySpeed: return "Choose slow or fast target speed. Ramp time controls the transition.";
    case uRotaryAccel: return "Time constant for speed changes; larger values accelerate and slow down more gradually.";
    case uRotaryDrive: return "Soft saturation before the rotating-speaker modulation.";
    case uRotaryWetOutput: return "Trim the rotating-speaker signal before Mix. The dry signal and amount of saturation stay the same.";
    case uRotarySpread: return "Stereo separation of horn/drum motion; zero centers the wet signal.";
    case uVibeMode: return "Vibrato uses only the phase-shifted signal; chorus mode retains the selected dry/wet blend.";
    case uLimiterCeiling: return "Peak target. This zero-lookahead limiter cannot guarantee an intersample true-peak ceiling.";
    case uLimiterRelease: return "How quickly gain recovers after a loud peak; short settings can sound more aggressive.";
    case uLimiterMode: return "Limiter smooths gain with a short attack and peak hold. Clipper shapes peaks directly. Both oversample the nonlinear path.";
    case uCrushDrive: return "Gain into the quantizer, compensated after quantization. Raise it to keep quiet guitar audible at low bit depths.";
    case uCrushMode: return "Linear gives uniform steps. Companded gives quiet notes finer resolution. Vintage DAC adds a four-pole reconstruction filter.";
    case uLimiterClip: return "Soft-clips peaks from 3 dB below the ceiling before limiting, so the gain moves less on fast transients. Adds harmonics; 0% is off.";
    case uOctDry: return "Level of the original guitar alongside the generated sub-octaves.";
    case uOctSub: case uOctSub2: return "Level of this generated sub-octave. Best tracking comes from clean, single-note playing.";
    case uOctTone: return "High-cut frequency for the generated sub-octaves; the dry guitar keeps its original tone.";
    case uDoubleDetune: return "Opposite pitch offsets in cents; higher settings make a wider, more obvious double.";
    case uDoubleDelay: return "Base separation before each detuned voice; increases the double-tracked feel.";
    case uDoubleSpread: return "Spread of detuned voices; zero centers the wet pair, 100 keeps them on opposite sides.";
    case uFreezeHold: return "Capture a fresh window and sustain it. Release to stop the held layer; dry guitar remains audible.";
    case uFreezeWindow: return "Length of the held capture; short windows are more tonal, long windows retain more phrase texture.";
    case uFreezeFade: return "Overlap at the loop seam; smooths joins and shortens the repeat period by the overlap length.";
    case uFreezeTone: return "High-cut frequency of the held layer; lower values soften repeated attacks.";
    case uFreezeMix: return "Add the held layer to the dry signal. This is an additive level, not a dry/wet crossfade.";
    case uStutterTime: return "Repeat period of the captured slice; tempo sync substitutes a musical division.";
    case uStutterDuty: return "Percentage of each slice that sounds; shorter gates leave more rhythmic silence.";
    case uStutterFade: return "Fade at each gate edge; smooths clicks and can soften very short gates.";
    case uCrushBits: return "Bit depth of the quantizer; fewer bits add stronger grain and distortion.";
    case uCrushRate: return "Sample-and-hold rate, capped at the host rate. Lower settings add aliasing and stepped texture.";
    case uCrushTone: case uRingTone: case uShiftTone: case uDistTone: return "High-cut frequency of the processed signal. Lower values tame brightness and harshness.";
    case uRingFrequency: return "Carrier frequency; adds sum/difference sidebands and metallic, often inharmonic tones.";
    case uRingDepth: return "Move from the original amplitude toward full bipolar ring modulation.";
    case uVolumePosition: return "Pedal position from heel (0%) to toe (100%). A MIDI pedal on the selected CC takes over until you move this again.";
    case uVolumeCurve: return "Shape of the travel. 0 is an audio taper (-12 dB at half travel); negative values rise sooner, positive later.";
    case uVolumeHeel: return "Level with the pedal fully back; -60 dB mutes. Raise it for a lead or rhythm level switch.";
    case uVolumeToe: return "Level with the pedal fully forward.";
    case uVolumeSmoothing: return "Glide between positions. Hides the steps of a MIDI pedal; longer values give slower swells.";
    case uVolumeCC: return "MIDI controller that moves the pedal, on any channel (11 is Expression, 7 Volume, 4 Foot). Broadcasts to all matching slots; Off ignores MIDI.";
    case uVolumeInvert: return "Reverse the pedal travel (heel becomes toe) so one expression pedal can crossfade parallel lanes.";
    case uWahCC: return "MIDI controller that sweeps Position on any channel (11 is Expression, 4 Foot, 1 Mod). Broadcasts to all matching slots; Off ignores MIDI.";
    case uWahVoicing: return "Classic keeps the original bandpass wah. Crybaby adds a high-pass-biased throaty rolloff and rising toe Q. Vox opens the skirt with a warm mid-focused Q.";
    case uSwellRetrigger: return "Gate re-arms only after pausing below Threshold. Onset adds a 120 Hz detector low cut and re-swells cleanly on fresh legato attacks.";
    case uRingLfoRate: return "Speed of the LFO that sweeps the carrier frequency.";
    case uRingOutput: return "Final level. Ring modulation thins the guitar; match bypass volume here.";
    case uRingSweep: return "How far the LFO sweeps the carrier, up to two octaves either side of Frequency. Zero holds the carrier steady.";
    case uEQMode: return "Notch rejects a narrow band without a Gain control; bell boosts or cuts using Gain.";
    case uJunoMode: return "I is the slower voice, II the faster voice, I+II combines both. I+II vintage is fast, shallow and centered.";
    case uJunoBrightness: return "Treble retained in the wet voices; lower values soften the chorus.";
    case uShimmerPitch: return "Semitone interval on each pitched reverb pass. Positive climbs, negative falls.";
    case uShimmerAmount: return "Share of the tail shifted on each pass. Higher settings also bring the pitched layers forward in the wet signal.";
    case uShimmerFreeze: return "Sustain the tank and stop feeding new notes; release to return to the normal decay.";
    case uShimmerDensity: return "How densely the reverb blends its echoes. Low settings leave distinct reflections; 100% makes a smooth wash.";
    case uShimmerBloom: return "Fades each note into the reverb, over up to about 1.4 s. The dry attack stays immediate; sustained and legato notes keep the full reverb.";
    case uShiftFrequency: return "Fixed hertz offset per pass; unlike a pitch shifter, every partial moves by the same number of hertz.";
    case uShiftFeedback: return "Return shifted audio into the delay for progressively changing repeats.";
    case uShiftDelay: return "Time between shifted feedback passes; short settings smear, long settings make distinct echoes.";
    case uShiftSide: return "Lower sideband at -100, ring modulation at zero, upper sideband at +100.";
    case uShiftStereo: return "Carrier phase difference between channels; widens the shifted texture.";
    case uDistStyle: return mode >= 0 && mode < effect_modes::distortionCount ? effect_modes::distortionHelp[mode]
      : "Choose soft or hard clipping, dense fuzz, wavefolding, asymmetric diode clipping or octave-like rectification.";
    case uDistDrive: case uTubeDrive: return "Gain into the shaper; more drive compresses and adds harmonics. Match loudness with Output.";
    case uDistBias: case uTubeBias: return "Asymmetric clipping adds even harmonics and changes attack texture. The processor removes DC.";
    case uDistLowPreserve: return "Keep lows clean below this frequency, restoring them after distortion and High cut. The split is gentle; zero turns preservation off.";
    case uNoiseTrackingMode: return "Fixed uses the learned print. Follow slowly tracks steady noise up to +6 dB; learn again when its character changes.";
    case uNoiseProtectAttack: return "Briefly open faster on detected attacks. Higher settings preserve pick starts but can pass more noise bursts. Zero keeps the original response.";
    case uNoiseLearn: return "Learn while playing only the unwanted noise, then turn Learn off before playing guitar.";
    case uNoiseSensitivity: return "Raise the learned noise threshold; too much can reduce quiet sustain.";
    case uNoiseReduction: return "Maximum reduction in noisy bands. Less can retain more natural room tone and note tails.";
    case uNoiseAttack: return "Speed at which the denoiser lets new signal through; short settings preserve pick attacks.";
    case uNoiseRelease: return "Recovery toward noise reduction after notes; longer settings preserve sustain.";
    case uNoiseGateThreshold: return "Final gate detects the cleaned signal after Mix. Minimum is Off; raise carefully to avoid cutting sustain.";
    case uAIGateReduction: return "Maximum reduction in bands the gate judges to be noise. Less leaves a little room tone in pauses.";
    case uAIGateSensitivity: return "Higher closes sooner and cleans more between notes; lower protects quiet picking and long ring-outs.";
    case uAIGateMix: return "Blend between the untreated input and the gated signal.";
    case uAIGateAttackProtection: return "Preserve more of clear pick attacks while the network catches up. Higher values also let more sudden noise bursts through; zero uses only neural gain decisions.";
    case uNoiseGateRelease:
      return e == SlotEffect::AIGate
               ? "Closing time of the final gate after its hold. Short times tighten gaps; longer times fade more gently."
               : "Closing time of the final gate after its hold, independent of spectral Release. Short times tighten gaps; longer times fade more gently.";
    case uGateMode: return "Natural closes gently; Tight clamps gaps more firmly. Threshold, Release and Reduction remain independent.";
    case uTempoSync: return "Use host tempo and a rhythmic division instead of manual time/rate. Falls back to 120 BPM without host tempo.";
    case uTempoDivision: return "Musical interval at the current host tempo. Longer divisions give slower sweeps or longer repeats.";
    case uLoFiSpeed: return "Tape speed in inches per second. Slower is darker and changes transport character without retuning the guitar.";
    case uLoFiWow: return "Slow pitch drift; the green trace shows measured wow motion in cents.";
    case uLoFiFlutter: return "Fast pitch vibration; the amber trace uses the same cents scale as wow.";
    case uLoFiNoise: return "Independent stereo tape hiss, including between notes. Zero turns hiss off.";
    case uLoFiWear: return "Darker tape and irregular level dropouts. This control does not add saturation.";
    case uAirPlateOutput: case uAirHallOutput: case uSpaceOutput:
    case uDelayOutput: case uTapeOutput: case uTubeOutput: case uUtilityLevel: case uSpringOutput:
    case uWahOutput: case uOctOutput: case uDoubleOutput: case uCrushOutput: case uDistOutput: case uLoFiOutput:
      return "Final level after dry/wet blending. Match bypass loudness before judging the effect.";
    default: return "Blend dry and processed sound; higher settings make the effect more prominent. Output, when present, follows the blend.";
  }
}
inline std::string ControlTooltip(SlotEffect e, int p, int mode = -1, bool dimmed = false)
{
  std::string tip = Help(e, p, mode);
  if (dimmed && DualIRControl(p))
    tip += " Dimmed until both IR A and IR B are loaded.";
  return tip;
}
inline const char* Sound(SlotEffect e)
{
  switch (e)
  {
    case SlotEffect::PedalDrive: return "Fourteen voiced guitar and bass drives and fuzzes; Low keep restores clean lows within this slot.";
    case SlotEffect::PedalDistortion: return "Six distortion-pedal voices, from classic and British crunch to metal; Bass, Mid and Treble shape the result.";
    case SlotEffect::DynamicEQ: return "Frequency-selective compression: tame boom or bite only when the selected band gets loud.";
    case SlotEffect::TransientShaper: return "Attack shapes the pick, Sustain the decay; works at any input level.";
    case SlotEffect::PedalComp: return "Guitar sustain pedal: Sustain evens out notes, Blend keeps the pick, Pickup suits your guitar.";
    case SlotEffect::DigitalBlack: return "Dark-tail hush: bright picks pass cleanly, quiet decays lose treble before fading to silence. Simpler than Smart Gate; deliberately darkens quiet harmonics.";
    case SlotEffect::OutboardChannel: return "Low and high cuts, linked stereo compression and soft saturation.";
    case SlotEffect::ConsoleColour: return "Eight nonlinear console voices; Input drives the colour, Output matches loudness.";
    case SlotEffect::ConsoleEQ: return "Three-band console EQ with smooth low/high cuts and selectable bass corner.";
    case SlotEffect::ButterComp: return "Stereo-linked compression for guitar. Speed sets the recovery between notes and Mix brings back dry attack.";
    case SlotEffect::NAM: return "Input drives the capture; EQ and Output shape its result.";
    case SlotEffect::CabinetIR: return "Convolution for cabinets, reverbs and textures. Long IR keeps tails up to 30 seconds; Mix blends with dry.";
    case SlotEffect::NoiseGate: return "Threshold opens the gate; Release and Reduction shape the gaps.";
    case SlotEffect::NoisePrint: return "Learn the noise alone; Sensitivity and Reduction protect sustain.";
    case SlotEffect::AIGate: return "Automatic band-by-band hum and hiss reduction. Sensitivity and Reduction balance cleanup with quiet notes; no Learn step.";
    case SlotEffect::SmoothComp: return "Gentle leveling; Attack preserves pick, Makeup restores level.";
    case SlotEffect::PunchComp: return "Firmer compression; slow Attack and parallel Mix retain punch.";
    case SlotEffect::OptoComp: return "Slow program-dependent optical leveling with a two-stage release: vocals and sustained material sit steady without grabbing transients.";
    case SlotEffect::Limiter: return "Fast peak control; Ceiling and Release set grip and recovery.";
    case SlotEffect::ToneEQ: return "Bass, Mid and Treble shape the tone; the curve shows the combined response.";
    case SlotEffect::CutEQ: return "Low cut and High cut trim rumble and fizz; Presence adds bite.";
    case SlotEffect::ParametricEQ: return "Bell or notch, a resonant low cut or shelf, and a resonant high cut.";
    case SlotEffect::SynthFilter: return "Cutoff and Resonance shape tone; Envelope follows playing strength.";
    case SlotEffect::Wah: return "Position sweeps the peak; Register moves its heel and toe range.";
    case SlotEffect::Boost: return "Clean, JFET or Rangemaster boost into the next module; Tilt balances body and bite.";
    case SlotEffect::TubeBoost: return "Softer clipping with asymmetric harmonics; Output matches loudness.";
    case SlotEffect::Distortion: return "Style changes harmonics; High cut softens edges, Mix restores dry attack.";
    case SlotEffect::Tape: return "Original record/playback tape: Drive saturates, Bump adds body, and Wow/Flutter move pitch.";
    case SlotEffect::LoFiTape: return "Speed sets tone; Wow/Flutter move pitch, Wear adds dropouts.";
    case SlotEffect::AutoSwell: return "Threshold triggers the fade-in; Release closes the next gap.";
    case SlotEffect::VolumePedal: return "Position or a MIDI expression pedal sets the volume; Curve shapes the travel between Heel and Toe.";
    case SlotEffect::DigitalDelay: return "Clean or rack-style repeats; Ducking leaves room for notes, then reveals echoes.";
    case SlotEffect::AnalogDelay: return "Age darkens and saturates repeats; Modulation adds pitch drift.";
    case SlotEffect::TapeDelay: return "Saturated repeats; Modulation adds tape-like pitch wobble.";
    case SlotEffect::DualDelay: return "Two delays; Time ratio sets the second rhythm.";
    case SlotEffect::ReverseDelay: return "Plays each window backwards; Time sets its length.";
    case SlotEffect::RoomReverb: return "Short reflections for intimacy; Size changes spacing, Decay the tail.";
    case SlotEffect::PlateReverb: return "Dense, smooth tail; Pre-delay keeps the dry attack distinct.";
    case SlotEffect::CloudReverb: return "Long moving wash; Damping and Low cut keep the tail clear.";
    case SlotEffect::HallReverb: return "Wide reflection spacing and a long tail; Pre-delay adds separation.";
    case SlotEffect::AirPlate: return "Bright, quick-building pedal plate with pre-delay to leave space for the pick attack.";
    case SlotEffect::AirHall: return "Rack-style guitar hall with adjustable early-reflection level and distance.";
    case SlotEffect::GalacticSpace: return "Expansive ambient space reverb with deep stereo bloom and a wide, modulated cavern tail. Replace sets decay length and how fast new notes clear the wash.";
    case SlotEffect::CosmicEcho: return "Valhalla Supermassive-inspired; Warp spreads echoes into a wash, Density then thickens it.";
    case SlotEffect::MultiHeadDelay: return "Eight tape-head patterns; Time sets the last head.";
    case SlotEffect::SpaceTapeEcho: return "Three-head tape echo with a Spring, Plate, Hall or Space reverb fed in parallel.";
    case SlotEffect::BucketBrigade: return "Clock-dependent bandwidth, companding and five BBD voices, from dark slapback to modulated echoes.";
    case SlotEffect::PitchDelay: return "Blend normal and pitched echoes. Feedback builds new intervals on successive repeats.";
    case SlotEffect::FeedbackFXDelay: return "Send each repeat back through a filter, phaser, tremolo or ring modulator.";
    case SlotEffect::PatternDelay: return "Four taps with editable timing, level and pan. Repeat, Swell, Matrix and Drum route the taps differently.";
    case SlotEffect::GranularDelay: return "Overlapping fragments spread, reverse or stutter around the echo time.";
    case SlotEffect::Granulator: return "Turn the last four seconds into clouds, arpeggios or pick-triggered bursts. Freeze a chord to keep playing its grains.";
    case SlotEffect::DiffusedDelay: return "Repeats smear into stereo clouds as Diffusion rises.";
    case SlotEffect::SpringReverb: return "Dwell excites the spring; Drip adds splash, Damping tames treble.";
    case SlotEffect::ShimmerReverb: return "Pitch and Amount build rising/falling tails; Freeze sustains them.";
    case SlotEffect::Chorus: return "Dry plus moving delay; Depth adds detune, Spread separates voices.";
    case SlotEffect::JunoChorus: return "Mode chooses classic stereo voices or fast, centered vintage motion; Brightness softens the wet tone.";
    case SlotEffect::Flanger: return "Swept comb notches; Feedback sharpens them.";
    case SlotEffect::Phaser: return "Selectable 4, 6, 8 or 12 swept phase stages; Feedback deepens the resonant swirl.";
    case SlotEffect::Tremolo: return "Rate sets pulses, Depth sets dips; Pulse / feel adds sharper motion.";
    case SlotEffect::HarmonicTremolo: return "Bass and treble pulse in turn, the swirling brown-panel amp tremolo.";
    case SlotEffect::GraphicEQ: return "Seven fixed bands and Level, voiced for guitar, bass or full range.";
    case SlotEffect::PitchShift: return "A shifted voice for fixed-interval harmony or detuning. Mix 100% is shifted only. Moving grains can soften attacks and warble on chords; no key tracking.";
    case SlotEffect::Multiband: return "Three-band upward and downward compression; drag the display to set splits and Threshold.";
    case SlotEffect::Vibrato: return "Fully wet pitch motion; Rate and Depth set speed and excursion.";
    case SlotEffect::Rotary: return "Fast switches the rotation speed; Ramp time sets the transition.";
    case SlotEffect::UniVibe: return "Uneven phase sweep; Vibrato mode removes the dry blend.";
    case SlotEffect::Octaver: return "Sub-octave layers follow single notes; Dry retains the pick attack.";
    case SlotEffect::Doubler: return "Opposite detuning and delay suggest a second take; Spread widens it.";
    case SlotEffect::FrequencyShifter: return "Hertz offsets make metallic sidebands; Feedback shifts each repeat.";
    case SlotEffect::Freeze: return "Hold adds a captured layer; Crossfade smooths and shortens its loop.";
    case SlotEffect::Stutter: return "Window sets repeats; Gate length and Edge fade carve each pulse.";
    case SlotEffect::Bitcrusher: return "Bits add grain; Sample rate adds aliasing, High cut softens the result.";
    case SlotEffect::RingMod: return "Frequency and Depth create metallic sidebands; Mix restores dry tone.";
    case SlotEffect::StereoModule: return "Adds stereo reflections to a selected frequency band while preserving the mono sum.";
    case SlotEffect::Utility: return "Balance, Width and polarity reshape stereo; Fine delay aligns paths.";
    default: return "";
  }
}
} // namespace effect_presentation
