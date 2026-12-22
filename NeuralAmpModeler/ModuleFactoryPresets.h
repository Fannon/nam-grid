#pragma once
#include "ParameterLayout.h"
#include <initializer_list>
#include <span>

namespace module_presets
{
struct Value
{
  int control; // Slot-control index, in SlotValues order.
  double value;
};
struct Preset
{
  const char* name;
  std::initializer_list<Value> values;
};
constexpr int U(int p) { return parameter_layout::standardControls + p; }
using parameter_layout::kSlotCompThreshold;
using parameter_layout::kSlotCompRelease;
using parameter_layout::kSlotCompMakeup;

// Each module offers established starting points; delay banks include shared rhythmic roles
// voiced for each module, since changing delay types requires replacing the module. A module
// whose insertion default already is its usual starting point may have none. Settings follow published pedal-manual starting points, documented player settings and
// professional plugin presets, translated to these controls and checked with offline audio. Names
// describe the result. Values use NAM Grid units; unlisted controls use insertion defaults.
// Output and Level keep comparable sounds in a practical range. Drive, filter
// and dynamics recipes still respond to the source. Level-switch presets
// deliberately change level.
// These arrays and their order are NOT persistent identities; only applied values are saved.

// Pedal Comp's Sustain range is calibrated against a Ross-type pedal. Pickup stays as the
// player set it unless a preset is for a particular instrument.
inline const Preset pedalComp[]{
  {"Light always-on",
   {{U(uPedalCompSustain), 30.}, {U(uPedalCompAttack), 0.}, {U(uPedalCompFocus), 20.}, {U(uPedalCompBlend), 50.}}},
  // Fast attack on the pick and a fully compressed signal: the country "cluck".
  {"Snappy clean picking",
   {{U(uPedalCompSustain), 60.}, {U(uPedalCompAttack), 0.}, {U(uPedalCompFocus), -30.}, {U(uPedalCompBlend), 100.}, {U(uPedalCompLevel), 1}}},
  {"Long lead notes",
   {{U(uPedalCompSustain), 75.}, {U(uPedalCompAttack), 1.}, {U(uPedalCompFocus), -20.}, {U(uPedalCompBlend), 60.}}},
  {"Acoustic strumming",
   {{U(uPedalCompPickup), 2.}, {U(uPedalCompSustain), 35.}, {U(uPedalCompAttack), 1.}, {U(uPedalCompFocus), 30.},
    {U(uPedalCompBlend), 85.}, {U(uPedalCompLevel), -1.5}}},
  {"Parallel keys", {{U(uPedalCompSustain), 48.}, {U(uPedalCompAttack), 1.}, {U(uPedalCompFocus), 12.},
    {U(uPedalCompBlend), 38.}}},
  {"Bright funk snap", {{U(uPedalCompSustain), 52}, {U(uPedalCompAttack), 0}, {U(uPedalCompFocus), 66},
    {U(uPedalCompBlend), 78}, {U(uPedalCompLevel), -.8}}},
  {"Round synth plucks", {{U(uPedalCompSustain), 54}, {U(uPedalCompAttack), 0}, {U(uPedalCompFocus), 27},
    {U(uPedalCompBlend), 68}}},
  {"Heavy parallel rhythm", {{U(uPedalCompSustain), 85}, {U(uPedalCompAttack), 0}, {U(uPedalCompFocus), 58},
    {U(uPedalCompBlend), 42}}},
};
// Thresholds assume typical notes near -18 dBFS on these peak detectors (a DAW peak meter
// around -9 dBFS). On a guitar DI, typical notes come down by about 3-6 dB with makeup near
// bypass loudness.
inline const Preset smoothComp[]{
  {"Clean guitar leveling",
   {{kSlotCompThreshold, -22.}, {kSlotCompRelease, 150.}, {kSlotCompMakeup, 6.}, {U(uCompAttack), 8.},
    {U(uSmoothRatio), 3.5}}},
  {"Even bass notes",
   {{kSlotCompThreshold, -22.}, {kSlotCompRelease, 200.}, {kSlotCompMakeup, 5.5}, {U(uCompAttack), 15.},
    {U(uSmoothRatio), 4.}, {U(uCompDetectorCut), 110.}}},
  {"Slow chord glue", {{kSlotCompThreshold, -22.}, {kSlotCompRelease, 220.}, {kSlotCompMakeup, 2.5}, {U(uCompAttack), 40.},
    {U(uSmoothRatio), 2.}}},
  {"Fast synth leveling", {{kSlotCompThreshold, -20.}, {kSlotCompRelease, 85.}, {kSlotCompMakeup, 3.5}, {U(uCompAttack), 6.},
    {U(uSmoothRatio), 3.}}},
  {"Warm long sustain", {{kSlotCompThreshold, -28.}, {kSlotCompRelease, 420.}, {kSlotCompMakeup, 6.5}, {U(uCompAttack), 22.},
    {U(uSmoothRatio), 3.5}}},
  {"Transient-friendly bus", {{kSlotCompThreshold, -18.}, {kSlotCompRelease, 150.}, {kSlotCompMakeup, 2.}, {U(uCompAttack), 32.},
    {U(uSmoothRatio), 2.}, {U(uCompDetectorCut), 95.}}},
  {"Parallel arpeggios", {{kSlotCompThreshold, -32.}, {kSlotCompRelease, 175.}, {kSlotCompMakeup, 7.}, {U(uCompAttack), 12.},
    {U(uSmoothRatio), 5.}, {U(uCompMix), 46.}}},
  {"Pad dynamics control", {{kSlotCompThreshold, -24.}, {kSlotCompRelease, 575.}, {kSlotCompMakeup, 3.5}, {U(uCompAttack), 46.},
    {U(uSmoothRatio), 2.5}}},
};
inline const Preset punchComp[]{
  {"Tight picking",
   {{kSlotCompThreshold, -22.}, {kSlotCompRelease, 40.}, {kSlotCompMakeup, 5.5}, {U(uPunchAttack), 2.},
    {U(uPunchRatio), 3.6}, {U(uCompMix), 100.}}},
  // Heavy compression blended under the dry signal ("New York" compression).
  {"Parallel punch",
   {{kSlotCompThreshold, -28.}, {kSlotCompRelease, 100.}, {kSlotCompMakeup, 7.}, {U(uPunchAttack), 20.},
    {U(uPunchRatio), 6.}, {U(uCompMix), 50.}}},
  {"Muted rhythm accents", {{kSlotCompThreshold, -24.}, {kSlotCompRelease, 73.}, {kSlotCompMakeup, 4.5}, {U(uPunchAttack), 14.},
    {U(uPunchRatio), 4.}, {U(uCompMix), 82.}}},
  {"Bass peak control", {{kSlotCompThreshold, -20.}, {kSlotCompRelease, 155.}, {kSlotCompMakeup, 4.}, {U(uPunchAttack), 4.},
    {U(uPunchRatio), 4.}, {U(uCompDetectorCut), 100.}}},
  {"Drum snap blend", {{kSlotCompThreshold, -26.}, {kSlotCompRelease, 80.}, {kSlotCompMakeup, 6.}, {U(uPunchAttack), 10.},
    {U(uPunchRatio), 5.}, {U(uCompDetectorCut), 120.}, {U(uCompMix), 42.}}},
  {"Softened synth pluck", {{kSlotCompThreshold, -22.}, {kSlotCompRelease, 100.}, {kSlotCompMakeup, 3.5}, {U(uPunchAttack), 2.},
    {U(uPunchRatio), 3.}, {U(uCompMix), 76.}}},
  {"Held lead peaks", {{kSlotCompThreshold, -26.}, {kSlotCompRelease, 285.}, {kSlotCompMakeup, 5.}, {U(uPunchAttack), 8.},
    {U(uPunchRatio), 3.5}, {U(uCompMix), 75.}}},
  {"Short room crush", {{kSlotCompThreshold, -36.}, {kSlotCompRelease, 65.}, {kSlotCompMakeup, 10.}, {U(uPunchAttack), 6.},
    {U(uPunchRatio), 8.}, {U(uCompMix), 27.}}},
};
inline const Preset optoComp[]{
  {"Steady vocal ride",
   {{kSlotCompThreshold, -24.}, {kSlotCompRelease, 300.}, {kSlotCompMakeup, 3.}, {U(uCompAttack), 10.},
    {U(uOptoRatio), 3.}}},
  {"Slow bass leveling",
   {{kSlotCompThreshold, -22.}, {kSlotCompRelease, 420.}, {kSlotCompMakeup, 4.}, {U(uCompAttack), 14.},
    {U(uOptoRatio), 3.5}, {U(uCompDetectorCut), 90.}}},
  {"Gentle bus settle",
   {{kSlotCompThreshold, -20.}, {kSlotCompRelease, 250.}, {kSlotCompMakeup, 1.5}, {U(uCompAttack), 18.},
    {U(uOptoRatio), 2.5}, {U(uCompDetectorCut), 80.}}},
  {"Parallel pad smooth",
   {{kSlotCompThreshold, -26.}, {kSlotCompRelease, 350.}, {kSlotCompMakeup, 3.5}, {U(uCompAttack), 12.},
    {U(uOptoRatio), 4.}, {U(uCompMix), 55.}}},
  {"Long chord even-out",
   {{kSlotCompThreshold, -28.}, {kSlotCompRelease, 500.}, {kSlotCompMakeup, 5.}, {U(uCompAttack), 22.},
    {U(uOptoRatio), 3.}}},
  {"Firm optical control",
   {{kSlotCompThreshold, -18.}, {kSlotCompRelease, 200.}, {kSlotCompMakeup, 2.}, {U(uCompAttack), 8.},
    {U(uOptoRatio), 6.}, {U(uCompMix), 85.}}},
  {"Slow synth sustain",
   {{kSlotCompThreshold, -24.}, {kSlotCompRelease, 450.}, {kSlotCompMakeup, 4.}, {U(uCompAttack), 20.},
    {U(uOptoRatio), 2.5}}},
  {"Keyboard swell control",
   {{kSlotCompThreshold, -26.}, {kSlotCompRelease, 380.}, {kSlotCompMakeup, 3.}, {U(uCompAttack), 16.},
    {U(uOptoRatio), 3.5}, {U(uCompMix), 70.}}},
};
inline const Preset butterComp[]{
  {"Silk leveling", {{U(uButterCompress), 35.}, {U(uButterStyle), 0.}, {U(uButterSpeed), 45.},
    {U(uButterOutput), -.5}, {U(uButterMix), 100.}}},
  {"Cream sustain", {{U(uButterCompress), 60.}, {U(uButterStyle), 1.}, {U(uButterSpeed), 25.},
    {U(uButterOutput), 0.}, {U(uButterMix), 100.}}},
  {"Snap rhythm", {{U(uButterCompress), 55.}, {U(uButterStyle), 2.}, {U(uButterSpeed), 80.},
    {U(uButterOutput), 0.}, {U(uButterMix), 75.}}},
  {"Thick parallel", {{U(uButterCompress), 80.}, {U(uButterStyle), 1.}, {U(uButterSpeed), 35.},
    {U(uButterOutput), 0.}, {U(uButterMix), 50.}}},
  {"Silk on pads", {{U(uButterStyle), 0}, {U(uButterCompress), 30}, {U(uButterSpeed), 23}, {U(uButterMix), 78}}},
  {"Cream for bass", {{U(uButterStyle), 1}, {U(uButterCompress), 48}, {U(uButterSpeed), 42}, {U(uButterMix), 80},
    {U(uButterOutput), -1}}},
  {"Snap on plucks", {{U(uButterStyle), 2}, {U(uButterCompress), 36}, {U(uButterSpeed), 95}, {U(uButterMix), 60}}},
  {"Cream parallel keys", {{U(uButterStyle), 1}, {U(uButterCompress), 76}, {U(uButterSpeed), 30}, {U(uButterMix), 44}}},
};
// Outboard Channel sits after the amp and cab. Its Compress works relative to full scale,
// so Input lifts guitar-level signals into it; Output is measured to stay within 0.5 dB
// of bypass on a matching distorted rhythm, clean phrase or lead line. Cuts are relative:
// Low cut 8/10/13% is about 45/70/120 Hz; High cut 85/75% about 9/5.5 kHz.
inline const Preset outboardChannel[]{
  {"Tight rhythm bus", {{U(uStripInput), 3.}, {U(uStripLowCut), 10.}, {U(uStripHighCut), 85.}, {U(uStripCompress), 45.},
    {U(uStripSpeed), 35.}, {U(uStripSaturate), 20.}, {U(uStripOutput), 4.5}}},
  {"Clean parallel glue", {{U(uStripInput), 6.}, {U(uStripLowCut), 8.}, {U(uStripCompress), 60.}, {U(uStripSpeed), 60.},
    {U(uStripSaturate), 10.}, {U(uStripOutput), 1.3}, {U(uStripMix), 65.}}},
  {"Pushed lead", {{U(uStripInput), 3.}, {U(uStripLowCut), 13.}, {U(uStripHighCut), 75.}, {U(uStripCompress), 52.},
    {U(uStripSpeed), 20.}, {U(uStripSaturate), 35.}, {U(uStripOutput), 6.}}},
  {"Open arpeggios", {{U(uStripLowCut), 5.}, {U(uStripCompress), 24.}, {U(uStripSpeed), 18.},
    {U(uStripSaturate), 5.}, {U(uStripMix), 75.}, {U(uStripOutput), -1.}}},
  {"Fast pick control", {{U(uStripInput), 2.}, {U(uStripLowCut), 12.}, {U(uStripCompress), 58.},
    {U(uStripSpeed), 78.}, {U(uStripSaturate), 4.}, {U(uStripMix), 90.}, {U(uStripOutput), 5.7}}},
  {"Dark parallel crush", {{U(uStripInput), 9.}, {U(uStripLowCut), 20.}, {U(uStripHighCut), 58.},
    {U(uStripCompress), 80.}, {U(uStripSpeed), 58.}, {U(uStripSaturate), 42.}, {U(uStripMix), 69.}, {U(uStripOutput), 3.3}}},
  {"Soft synth peaks", {{U(uStripLowCut), 7}, {U(uStripHighCut), 93}, {U(uStripCompress), 36}, {U(uStripSpeed), 68},
    {U(uStripSaturate), 8}, {U(uStripMix), 75}, {U(uStripOutput), 1.5}}},
  {"Bass channel trim", {{U(uStripLowCut), 0}, {U(uStripHighCut), 67}, {U(uStripCompress), 34}, {U(uStripSpeed), 26},
    {U(uStripSaturate), 16}, {U(uStripMix), 80}, {U(uStripOutput), 1}}},
};
inline const Preset limiter[]{
  {"Rounded clipper", {{U(uLimiterMode), 1.}, {U(uLimiterInput), 6.}, {U(uLimiterCeiling), -1.},
    {U(uLimiterClip), 70.}}},
  {"Louder, controlled",
   {{U(uLimiterInput), 6.}, {U(uLimiterCeiling), -1.}, {U(uLimiterRelease), 100.}, {U(uLimiterClip), 30.}}},
  {"Transparent safety ceiling",
   {{U(uLimiterMode), 0.}, {U(uLimiterInput), 0.}, {U(uLimiterCeiling), -.5}, {U(uLimiterRelease), 120.}, {U(uLimiterClip), 0.}}},
  {"Hard peak clipper",
   {{U(uLimiterMode), 1.}, {U(uLimiterInput), 4.}, {U(uLimiterCeiling), -1.}, {U(uLimiterClip), 15.}}},
  {"Synth transient tamer",
   {{U(uLimiterMode), 0.}, {U(uLimiterInput), 3.}, {U(uLimiterCeiling), -1.5}, {U(uLimiterRelease), 45.}, {U(uLimiterClip), 40.}}},
};

// Transient Shaper compares envelopes, so presets work at any input level. Output trims
// balance the shaping on guitar and bass. Gentle note sustain blends a modest tail
// lift under the dry attack; boosts still need headroom.
inline const Preset transientShaper[]{
  {"Defined picking", {{U(uTransientShaperAttack), 5.}, {U(uTransientShaperSustain), -2.}, {U(uTransientShaperRecovery), 150.},
    {U(uTransientShaperOutput), -.5}}},
  {"Soft acoustic", {{U(uTransientShaperAttack), -6.}, {U(uTransientShaperSustain), 1.}, {U(uTransientShaperRecovery), 150.}}},
  {"Tight palm mutes", {{U(uTransientShaperAttack), 2.}, {U(uTransientShaperSustain), -8.}, {U(uTransientShaperRecovery), 120.},
    {U(uTransientShaperSensitivity), 70.}, {U(uTransientShaperOutput), 1.5}}},
  {"Gentle note sustain", {{U(uTransientShaperAttack), 0.}, {U(uTransientShaperSustain), 4.}, {U(uTransientShaperRecovery), 220.},
    {U(uTransientShaperSensitivity), 45.}, {U(uTransientShaperMix), 60.}, {U(uTransientShaperOutput), -1.}}},
  {"Shorten the room", {{U(uTransientShaperAttack), 0.}, {U(uTransientShaperSustain), -6.}, {U(uTransientShaperRecovery), 85.},
    {U(uTransientShaperMix), 75.}}},
  {"Soft synth attacks", {{U(uTransientShaperAttack), -5}, {U(uTransientShaperSustain), 1.5},
    {U(uTransientShaperRecovery), 95}, {U(uTransientShaperMix), 75}}},
  {"Short drum snaps", {{U(uTransientShaperAttack), 4}, {U(uTransientShaperSustain), -5}, {U(uTransientShaperRecovery), 62},
    {U(uTransientShaperMix), 62}}},
  {"Pad tail lift", {{U(uTransientShaperAttack), -2}, {U(uTransientShaperSustain), 4}, {U(uTransientShaperRecovery), 360},
    {U(uTransientShaperMix), 65}}},
};
// Multiband Dynamics restores Threshold and splits with each recipe. Output trims match loudness within about
// 1 dB on a guitar DI and a bass DI peaking near -6 dBFS; a hotter amp output comes out
// 2-3 dB quieter on the heavier presets until Threshold is raised.
inline const Preset multiband[]{
  {"Gentle glue", {{U(uMultibandDepth), 100.}, {U(uMultibandDownward), 30.}, {U(uMultibandUpward), 0.},
    {U(uMultibandTime), 150.}, {U(uMultibandOutput), 6.5}}},
  {"Over the top", {{U(uMultibandDepth), 100.}, {U(uMultibandDownward), 100.}, {U(uMultibandUpward), 100.},
    {U(uMultibandTime), 100.}, {U(uMultibandOutput), 10.}}},

  {"Fast and tight", {{U(uMultibandDepth), 100.}, {U(uMultibandDownward), 60.}, {U(uMultibandUpward), 0.},
    {U(uMultibandTime), 50.}, {U(uMultibandLow), -1.}, {U(uMultibandHigh), 1.}, {U(uMultibandOutput), 9.},
    {U(uMultibandLowSplit), 120.}, {U(uMultibandHighSplit), 3000.}}},
  {"Clean sparkle", {{U(uMultibandDepth), 50.}, {U(uMultibandDownward), 20.}, {U(uMultibandUpward), 70.},
    {U(uMultibandTime), 120.}, {U(uMultibandHigh), 2.}, {U(uMultibandOutput), 1.5}}},
  {"Pad detail", {{U(uMultibandDepth), 34.}, {U(uMultibandDownward), 18.}, {U(uMultibandUpward), 32.},
    {U(uMultibandTime), 225.}, {U(uMultibandOutput), 1.}}},
  {"Control low-end bursts", {{U(uMultibandDepth), 48}, {U(uMultibandDownward), 65}, {U(uMultibandUpward), 6},
    {U(uMultibandLow), 4}, {U(uMultibandLowSplit), 160}, {U(uMultibandHighSplit), 3600}}},
  {"Parallel instrument lift", {{U(uMultibandDepth), 32}, {U(uMultibandDownward), 25}, {U(uMultibandUpward), 60},
    {U(uMultibandTime), 62}}},
  {"Dark synth body", {{U(uMultibandDepth), 39}, {U(uMultibandDownward), 45}, {U(uMultibandUpward), 25},
    {U(uMultibandHigh), -3}, {U(uMultibandLow), 1.5}}},
};
inline const Preset toneEQ[]{
  // The "smile" curve: fuller lows and highs around scooped low mids.
  {"Scooped mids",
   {{parameter_layout::kSlotEQBass, 3.}, {parameter_layout::kSlotEQMid, -4.}, {U(uToneMidFrequency), 500.},
    {parameter_layout::kSlotEQTreble, 2.}}},
  {"Mid-forward lead", {{parameter_layout::kSlotEQBass, -1.5}, {parameter_layout::kSlotEQMid, 3.}, {U(uEQOutput), -.5}}},
  {"Dark jazz clean", {{parameter_layout::kSlotEQBass, 1.5}, {parameter_layout::kSlotEQTreble, -5.}}},
  {"Blackface scoop", {{U(uToneVoicing), 1.}, {parameter_layout::kSlotEQBass, 2.}, {parameter_layout::kSlotEQMid, -2.},
    {parameter_layout::kSlotEQTreble, 2.}}},
  {"Plexi crunch stack", {{U(uToneVoicing), 2.}, {parameter_layout::kSlotEQBass, -1.}, {parameter_layout::kSlotEQMid, 4.},
    {parameter_layout::kSlotEQTreble, 2.}}},
  {"Top Boost chime", {{U(uToneVoicing), 3.}, {parameter_layout::kSlotEQBass, -2.}, {parameter_layout::kSlotEQTreble, 3.}}},
  {"Round synth bass", {{parameter_layout::kSlotEQBass, 2}, {parameter_layout::kSlotEQMid, 1},
    {parameter_layout::kSlotEQTreble, -3}, {U(uToneMidFrequency), 700}, {U(uEQOutput), -1}}},
  {"Lean strummed acoustic", {{parameter_layout::kSlotEQBass, -3}, {parameter_layout::kSlotEQMid, -1},
    {parameter_layout::kSlotEQTreble, 2}, {U(uToneMidFrequency), 500}}},
};
// Console EQ's broad first-order bands colour like a desk channel: boosts add harmonics on
// louder notes, so small moves suit it. Output matches bypass loudness after an amp.
inline const Preset consoleEQ[]{
  {"Warm", {{U(uConsoleTreble), -3.}, {U(uConsoleTrebleFreq), 3000.}, {U(uConsoleBass), 2.5}, {U(uEQOutput), -2.}}},
  {"Bright and open", {{U(uConsoleTreble), 3.}, {U(uConsoleTrebleFreq), 3500.}, {U(uConsoleBass), -1.5},
    {U(uConsoleLowCut), 8.}, {U(uEQOutput), 1.5}}},
  {"Fat", {{U(uConsoleBass), 4.}, {U(uConsoleBassRange), 1.}, {U(uConsoleBassLowFreq), 180.}, {U(uConsoleMid), 1.},
    {U(uConsoleLowCut), 6.}, {U(uEQOutput), -3.}}},
  // High-gain fizz sits above about 5 kHz; a lower Treble freq also tames pick harshness.
  {"Smooth top", {{U(uConsoleTreble), -4.}, {U(uConsoleTrebleFreq), 3000.}, {U(uConsoleHighCut), 95.}}},
  // Less low end and a little presence so a guitar sits in a band mix.
  {"Lean for the mix", {{U(uConsoleBass), -4.}, {U(uConsoleBassRange), 1.}, {U(uConsoleBassLowFreq), 220.},
    {U(uConsoleTreble), 1.5}, {U(uConsoleLowCut), 10.}, {U(uEQOutput), 2.}}},
  {"Forward lead mids", {{U(uConsoleBassRange), 1.}, {U(uConsoleBassLowFreq), 220.}, {U(uConsoleBass), -2.},
    {U(uConsoleMid), 3.5}, {U(uConsoleTrebleFreq), 2450.}, {U(uConsoleTreble), -1.5}, {U(uConsoleLowCut), 6.}}},
  {"Pad air with room for bass", {{U(uConsoleBassRange), 1}, {U(uConsoleBassLowFreq), 170}, {U(uConsoleBass), -2},
    {U(uConsoleMid), -.5}, {U(uConsoleTrebleFreq), 5500}, {U(uConsoleTreble), 2}}},
  {"Boxy rhythm cleanup", {{U(uConsoleBassRange), 1}, {U(uConsoleBassLowFreq), 250}, {U(uConsoleMid), -2.5},
    {U(uConsoleTrebleFreq), 1500}, {U(uConsoleTreble), 1}, {U(uConsoleLowCut), 6}}},
  {"Warm bass and synth body", {{U(uConsoleBassRange), 1.}, {U(uConsoleBassLowFreq), 80.}, {U(uConsoleBass), 3.},
    {U(uConsoleMid), -.5}, {U(uConsoleTrebleFreq), 4500.}, {U(uConsoleTreble), -1.5}, {U(uEQOutput), -1.5}}},
};
// One recipe per voice plus studio-headroom synth/bus starting points.
inline const Preset consoleColour[]{
  {"Dark rhythm", {{U(uColourDesk), 0.}, {U(uColourInput), 3.}, {U(uColourMix), 70.}, {U(uColourOutput), -3.1}}},
  {"Rock edge", {{U(uColourDesk), 1.}, {U(uColourInput), 5.}, {U(uColourMix), 78.}, {U(uColourOutput), -2.3}}},
  {"Lush clean body", {{U(uColourDesk), 2.}, {U(uColourInput), 2.}, {U(uColourMix), 60.}, {U(uColourOutput), -2.9}}},
  {"Vibe grit in parallel", {{U(uColourDesk), 3.}, {U(uColourInput), 9.}, {U(uColourMix), 45.}, {U(uColourOutput), -4.3}}},
  {"Holo air", {{U(uColourDesk), 4.}, {U(uColourInput), 0.}, {U(uColourMix), 80.}}},
  {"Punch rhythm bus", {{U(uColourDesk), 5.}, {U(uColourInput), 4.}, {U(uColourMix), 72.}, {U(uColourOutput), -3.1}}},
  {"Steel pick detail", {{U(uColourDesk), 6.}, {U(uColourInput), 1.5}, {U(uColourMix), 65.}}},
  {"Tube lead warmth", {{U(uColourDesk), 7.}, {U(uColourInput), 6.}, {U(uColourMix), 70.}, {U(uColourOutput), -3.6}}},
  {"Studio synth sheen", {{U(uColourDesk), 4.}, {U(uColourHeadroom), 0.}, {U(uColourInput), 2.}, {U(uColourMix), 75.}, {U(uColourOutput), -1.}}},
  {"Studio bus warmth", {{U(uColourDesk), 7.}, {U(uColourHeadroom), 0.}, {U(uColourInput), 4.}, {U(uColourMix), 65.}, {U(uColourOutput), -2.}}},
};
inline const Preset cutEQ[]{
  {"Tight high gain", {{parameter_layout::kSlotEQHighPass, 110.}, {parameter_layout::kSlotEQLowPass, 7000.}}},
  {"Steep metal cuts", {{U(uCutSlope), 3.}, {parameter_layout::kSlotEQHighPass, 100.}, {parameter_layout::kSlotEQLowPass, 6500.}}},
  {"Bass cleanup", {{parameter_layout::kSlotEQHighPass, 35.}, {parameter_layout::kSlotEQLowPass, 12000.}}},
  // A narrow 300 Hz-3 kHz band with a presence peak: the telephone/AM-radio effect.
  {"Telephone band", {{parameter_layout::kSlotEQHighPass, 300.}, {parameter_layout::kSlotEQLowPass, 3000.},
    {parameter_layout::kSlotEQPresence, 3.}, {U(uEQOutput), 4.}}},
  {"Acoustic rumble cut", {{parameter_layout::kSlotEQHighPass, 75}, {U(uCutSlope), 0}}},
  {"Keys under a lead", {{parameter_layout::kSlotEQHighPass, 125}, {parameter_layout::kSlotEQLowPass, 5200},
    {U(uCutSlope), 0}}},
  {"Open synth bass", {{parameter_layout::kSlotEQHighPass, 26}, {parameter_layout::kSlotEQLowPass, 11000},
    {U(uCutSlope), 1}}},
  {"Band-limited parallel return", {{parameter_layout::kSlotEQHighPass, 250}, {parameter_layout::kSlotEQLowPass, 4800},
    {U(uCutSlope), 2}}},
};
// Graphic EQ: Voicing is part of each recipe. Lead mid boost is meant to be about 2-3 dB
// louder for solos and Tight into amp drives the next stage. Other trims are starting
// points; match bypass level for the instrument and voicing.
inline const Preset graphicEQ[]{
  {"Broad mid scoop", {{U(uGraphicVoicing), 0.}, {U(uGraphicBand3), -5.}, {U(uGraphicBand4), -5.},
    {U(uGraphicLevel), 2.}}},
  {"Lead mid boost", {{U(uGraphicVoicing), 0.}, {U(uGraphicBand1), -3.}, {U(uGraphicBand2), 0.}, {U(uGraphicBand3), 3.},
    {U(uGraphicBand4), 6.}, {U(uGraphicBand5), 3.}, {U(uGraphicBand6), 0.}, {U(uGraphicBand7), -2.}, {U(uGraphicLevel), -1.}}},
  {"Tight into amp", {{U(uGraphicVoicing), 0.}, {U(uGraphicBand1), -9.}, {U(uGraphicBand2), -4.}, {U(uGraphicBand3), 0.},
    {U(uGraphicBand4), 2.}, {U(uGraphicBand5), 3.}, {U(uGraphicBand6), 1.}, {U(uGraphicBand7), -1.}, {U(uGraphicLevel), 2.5}}},
  {"Bass clarity", {{U(uGraphicVoicing), 1.}, {U(uGraphicBand1), 2.}, {U(uGraphicBand2), 1.}, {U(uGraphicBand3), -2.},
    {U(uGraphicBand4), -3.}, {U(uGraphicBand5), 2.}, {U(uGraphicBand6), 3.}, {U(uGraphicBand7), 0.}, {U(uGraphicLevel), 1.}}},
  {"Acoustic air", {{U(uGraphicVoicing), 2.}, {U(uGraphicBand1), -3.}, {U(uGraphicBand2), -2.}, {U(uGraphicBand3), -1.},
    {U(uGraphicBand4), 0.}, {U(uGraphicBand5), 1.}, {U(uGraphicBand6), 2.}, {U(uGraphicBand7), 2.}, {U(uGraphicLevel), 1.5}}},
  {"Warm keys", {{U(uGraphicVoicing), 2.}, {U(uGraphicBand2), 1.5}, {U(uGraphicBand5), -1.},
    {U(uGraphicBand6), -2.}, {U(uGraphicBand7), -3.}}},
  {"Guitar cab fizz trim", {{U(uGraphicBand5), -1.5}, {U(uGraphicBand6), -3}, {U(uGraphicBand7), -4}}},
  {"Push a mono synth lead", {{U(uGraphicBand1), -2}, {U(uGraphicBand3), -1}, {U(uGraphicBand4), 2}, {U(uGraphicBand5), 2},
    {U(uGraphicLevel), -1}}},
};
inline const Preset darkGate[]{
  {"Hiss-softened tails", {{U(uBlackThreshold), -50.}, {U(uBlackHold), 20.}, {U(uBlackMix), 100.}, {U(uBlackOutput), 0.}}},
  {"Gentle partial hush", {{U(uBlackThreshold), -58.}, {U(uBlackHold), 60.}, {U(uBlackMix), 75.}, {U(uBlackOutput), 0.}}},
  {"Tight staccato hush", {{U(uBlackThreshold), -42.}, {U(uBlackHold), 12.}, {U(uBlackMix), 100.}, {U(uBlackOutput), 0.}}},
  {"Heavy high-gain clamp", {{U(uBlackThreshold), -34.}, {U(uBlackHold), 25.}, {U(uBlackMix), 100.}, {U(uBlackOutput), 0.}}},
};
inline const Preset parametricEQ[]{
  {"Low-mid mud cut", {{U(uFrequency), 300.}, {U(uGain), -3.}, {U(uQ), .8}, {parameter_layout::kSlotEQHighPass, 60.}}},
  {"Harshness cut", {{U(uFrequency), 3500.}, {U(uGain), -3.}, {U(uQ), 1.5}}},
  {"Narrow ring notch", {{U(uEQMode), 1.}, {U(uFrequency), 1350.}, {U(uQ), 8.}}},
  {"Low-shelf bass weight", {{U(uParamLowMode), 1.}, {parameter_layout::kSlotEQHighPass, 120.}, {U(uParamShelfGain), 3.5},
    {U(uParamLowQ), .8}, {U(uFrequency), 240.}, {U(uGain), -1.5}, {U(uQ), 1.2}}},
  {"Remove boxiness", {{U(uFrequency), 440}, {U(uGain), -3}, {U(uQ), 1.25}}},
  {"Lead presence", {{U(uFrequency), 1900}, {U(uGain), 2.5}, {U(uQ), .9}}},
  {"Reduce brittle synth highs", {{U(uFrequency), 7600}, {U(uGain), -3}, {U(uQ), 1.1}}},
  {"Hollow rhythm mids", {{U(uFrequency), 780}, {U(uGain), -3.5}, {U(uQ), .8}}},
  {"Resonant synth band", {{parameter_layout::kSlotEQHighPass, 110.}, {U(uParamLowQ), 1.2},
    {parameter_layout::kSlotEQLowPass, 4200.}, {U(uParamHighQ), 2.2}, {U(uFrequency), 950.}, {U(uGain), 2.}, {U(uQ), 1.4}}},
  {"Passive body", {{U(uParamLowMode), 1.}, {parameter_layout::kSlotEQHighPass, 300.}, {U(uParamShelfGain), 4.},
    {U(uParamLowQ), .48}, {U(uFrequency), 640.}, {U(uGain), -3.9}, {U(uQ), .55}}},
};
// Dynamic EQ thresholds are absolute, so each preset names where it sits. They were set so the
// band is cut on about a quarter to a third of played audio and rests between peaks: guitar DI
// peaking near -6 dBFS, the bundled clean capture's output, and a bass DI peaking near -6 dBFS.
inline const Preset dynamicEQ[]{
  {"Broad low-mid control", {{U(uDynamicEQFrequency), 250.}, {U(uDynamicEQQ), .7}, {U(uDynamicEQThreshold), -20.},
    {U(uDynamicEQRange), 4.5}, {U(uDynamicEQAttack), 12.}, {U(uDynamicEQRelease), 160.}}},
  {"Palm-mute control (after amp)", {{U(uDynamicEQFrequency), 140.}, {U(uDynamicEQQ), .9}, {U(uDynamicEQThreshold), -19.},
    {U(uDynamicEQRange), 6.}, {U(uDynamicEQAttack), 8.}, {U(uDynamicEQRelease), 140.}}},
  {"Tight into amp", {{U(uDynamicEQFrequency), 120.}, {U(uDynamicEQQ), .8}, {U(uDynamicEQThreshold), -27.},
    {U(uDynamicEQRange), 6.}, {U(uDynamicEQAttack), 6.}, {U(uDynamicEQRelease), 120.}}},
  {"Harsh pick tamer (after amp)", {{U(uDynamicEQFrequency), 3000.}, {U(uDynamicEQQ), 1.2}, {U(uDynamicEQThreshold), -30.},
    {U(uDynamicEQRange), 5.}, {U(uDynamicEQAttack), 1.}, {U(uDynamicEQRelease), 70.}}},
  {"Bass boom control", {{U(uDynamicEQFrequency), 90.}, {U(uDynamicEQQ), 1.}, {U(uDynamicEQThreshold), -25.},
    {U(uDynamicEQRange), 6.}, {U(uDynamicEQAttack), 10.}, {U(uDynamicEQRelease), 160.}}},
  {"Resonant synth tamer", {{U(uDynamicEQFrequency), 1800.}, {U(uDynamicEQQ), 2.2}, {U(uDynamicEQThreshold), -30.},
    {U(uDynamicEQRange), 4.}, {U(uDynamicEQAttack), 3.}, {U(uDynamicEQRelease), 100.}}},
  {"Palm-mute low shelf", {{U(uDynamicEQShape), 1.}, {U(uDynamicEQFrequency), 180.}, {U(uDynamicEQQ), .7},
    {U(uDynamicEQThreshold), -20.}, {U(uDynamicEQRange), 6.}, {U(uDynamicEQAttack), 6.}, {U(uDynamicEQRelease), 120.}}},
  {"Cab fizz high shelf", {{U(uDynamicEQShape), 2.}, {U(uDynamicEQFrequency), 3500.}, {U(uDynamicEQQ), .7},
    {U(uDynamicEQThreshold), -28.}, {U(uDynamicEQRange), 5.}, {U(uDynamicEQAttack), 2.}, {U(uDynamicEQRelease), 80.}}},
};
inline const Preset filter[]{
  {"Ladder bass", {{U(uFilterMode), 3.}, {U(uFilterCutoff), 300.}, {U(uFilterResonance), 2.5},
    {U(uFilterEnvelope), 2.}, {U(uFilterDecay), 180.}}},
  {"Vocal formant", {{U(uFilterMode), 5.}, {U(uFilterCutoff), 900.}, {U(uFilterResonance), 3.},
    {U(uFilterEnvelope), 1.5}, {U(uFilterMix), 70.}}},
  {"Moving notch", {{U(uFilterMode), 4.}, {U(uFilterCutoff), 600.}, {U(uFilterResonance), 1.},
    {U(uFilterEnvelope), 3.}}},
  {"Touch wah", {{U(uFilterCutoff), 500.}, {U(uFilterResonance), 2.}, {U(uFilterEnvelope), 2.}}},
  {"Bass envelope", {{U(uFilterCutoff), 200.}, {U(uFilterResonance), 2.5}, {U(uFilterEnvelope), 3.5}}},
  // Lower Sensitivity gives hard strums room to sweep. The blend keeps dry attack as the band-pass opens.
  {"Funk quack", {{U(uFilterMode), 2.}, {U(uFilterCutoff), 400.}, {U(uFilterResonance), 3.}, {U(uFilterEnvelope), 2.5},
    {U(uFilterSensitivity), -6.}, {U(uFilterOutput), 2.5}, {U(uFilterMix), 65}}},
  // A long Decay closes each note slowly, like a held "wow".
  {"Slow vowel", {{U(uFilterCutoff), 300.}, {U(uFilterResonance), 3.}, {U(uFilterEnvelope), 3.}, {U(uFilterDecay), 400.}}},
  // Bright at rest; each attack darkens the note and it opens again as it fades.
  {"Down sweep", {{U(uFilterCutoff), 3000.}, {U(uFilterResonance), 2.5}, {U(uFilterEnvelope), 3.}, {U(uFilterDown), 1.},
    {U(uFilterDecay), 150.}, {U(uFilterOutput), -1.5}}},
  {"High-pass funk snap", {{U(uFilterMode), 1.}, {U(uFilterCutoff), 260.}, {U(uFilterResonance), 2.2},
    {U(uFilterEnvelope), 2.4}, {U(uFilterDecay), 110.}, {U(uFilterMix), 80.}}},
  {"Static ladder synth pad", {{U(uFilterMode), 3.}, {U(uFilterCutoff), 1400.}, {U(uFilterResonance), 2.4},
    {U(uFilterEnvelope), 0.}, {U(uFilterOutput), 1.}}},
};
// A parked ("cocked") wah used as a fixed tone filter.
inline const Preset wah[]{
  {"Cocked wah, throaty", {{U(uWahPosition), 30.}, {U(uWahResonance), 2.5}, {U(uWahRange), 40.}, {U(uWahOutput), 3.}}},
  {"Cocked wah, lead bite",
   {{U(uWahPosition), 70.}, {U(uWahResonance), 3.5}, {U(uWahRange), 60.}, {U(uWahMix), 70.}, {U(uWahOutput), 3.5}}},
  {"Crybaby expression", {{U(uWahVoicing), 1.}, {U(uWahCC), 11.}, {U(uWahResonance), 3.2}, {U(uWahOutput), 4.}}},
  {"Vox vintage sweep", {{U(uWahVoicing), 2.}, {U(uWahCC), 11.}, {U(uWahResonance), 2.8}, {U(uWahOutput), 4.}}},
  {"Narrow funk treadle", {{U(uWahRange), 55.}, {U(uWahResonance), 2.8}, {U(uWahPosition), 45.}, {U(uWahOutput), 4.}}},
  {"Dark vowel lead", {{U(uWahVoicing), 1.}, {U(uWahRange), 42.}, {U(uWahResonance), 4.7}, {U(uWahPosition), 31.},
    {U(uWahMix), 70.}, {U(uWahOutput), 3.}}},
  {"Bass wah groove", {{U(uWahVoicing), 0.}, {U(uWahRange), 18.}, {U(uWahResonance), 3.2}, {U(uWahPosition), 38.},
    {U(uWahMix), 80.}, {U(uWahOutput), 2.5}}},
  {"Parallel synth vowel", {{U(uWahVoicing), 1.}, {U(uWahPosition), 56.}, {U(uWahRange), 68.}, {U(uWahResonance), 4.4},
    {U(uWahMix), 46.}, {U(uWahOutput), 2.}}},
};

inline const Preset boost[]{
  {"Tight amp push", {{U(uBoostGain), 3}, {U(uBoostTilt), 3.}, {parameter_layout::kSlotEQHighPass, 90.}}},
  {"Warm push", {{U(uBoostGain), 6.}, {U(uBoostTilt), -2.}}},
  {"Mid push", {{U(uBoostGain), 0.}, {U(uBoostMidGain), 5.}, {parameter_layout::kSlotEQHighPass, 60.}}},
  {"JFET preamp sweetening", {{U(uBoostVoicing), 1.}, {U(uBoostGain), 6.}, {U(uBoostTilt), 0.}}},
  {"Rangemaster treble push", {{U(uBoostVoicing), 2.}, {U(uBoostGain), 9.}, {U(uBoostTilt), 1.}}},
  {"Clean solo lift", {{U(uBoostGain), 4.5}, {U(uBoostTilt), 0}}},
  {"Round bass push", {{U(uBoostGain), 2}, {U(uBoostTilt), -1.8}, {U(uBoostMidGain), .5}}},
  {"Bright synth preamp", {{U(uBoostVoicing), 1}, {U(uBoostGain), 2.5}, {U(uBoostTilt), 1.5}}},
};
inline const Preset tube[]{
  {"Warm tube edge", {{U(uTubeDrive), 9.}, {U(uTubeBias), 20.}, {U(uTubeHighCut), 10000.}, {U(uTubeOutput), -5.5}}},
  {"Hot preamp grit", {{U(uTubeDrive), 18.}, {U(uTubeBias), 40.}, {parameter_layout::kSlotEQHighPass, 80.},
    {U(uTubeHighCut), 7000.}, {U(uTubeOutput), -10.5}}},
  {"Soft chord rounding", {{U(uTubeDrive), 4}, {U(uTubeBias), 12}, {U(uTubeHighCut), 9900}, {U(uTubeOutput), -3}}},
  {"Lower mid warmth", {{U(uTubeDrive), 8}, {U(uTubeBias), 26}, {U(uTubeHighCut), 5200}, {U(uTubeOutput), -6},
    {U(uTubeMix), 65}}},
  {"Pick edge in parallel", {{U(uTubeDrive), 12}, {U(uTubeBias), 25}, {U(uTubeHighCut), 7000}, {U(uTubeOutput), -4},
    {U(uTubeMix), 48}}},
  {"Thick synth bass", {{U(uTubeDrive), 8}, {U(uTubeBias), 39}, {U(uTubeHighCut), 4200}, {U(uTubeOutput), -5}}},
  {"Dark pushed lead", {{U(uTubeDrive), 15}, {U(uTubeBias), 30}, {U(uTubeHighCut), 3900}, {U(uTubeOutput), -9},
    {U(uTubeMix), 75}}},
  {"Faint asymmetric glue", {{U(uTubeDrive), 5}, {U(uTubeBias), 42}, {U(uTubeHighCut), 11000}, {U(uTubeOutput), -2},
    {U(uTubeMix), 48}}},
};
inline const Preset distortion[]{
  {"Clean lows, warm grit", {{U(uDistStyle), 0.}, {U(uDistDrive), 9.}, {U(uDistTone), 6000.},
    {U(uDistLowPreserve), 220.}, {U(uDistOutput), -1.5}, {U(uDistMix), 60.}}},
  {"Hard rhythm", {{U(uDistStyle), 1.}, {U(uDistDrive), 24.}, {U(uDistTone), 4500.}, {U(uDistOutput), -15.5}}},
  // Rectification adds the octave-up character of octave fuzz pedals.
  {"Octave-up fuzz", {{U(uDistStyle), 5.}, {U(uDistDrive), 12.}, {U(uDistTone), 5000.}, {U(uDistOutput), -2.5}}},
  // Strong bias starves the fuzz so decays break up and gate.
  {"Sputtering gated fuzz", {{U(uDistStyle), 2.}, {U(uDistDrive), 20.}, {U(uDistTone), 4000.}, {U(uDistBias), 70.},
    {U(uDistOutput), -15.}}},
  {"Parallel drum grit", {{U(uDistStyle), 1.}, {U(uDistDrive), 18.}, {U(uDistTone), 6500.},
    {U(uDistMix), 22.}, {U(uDistOutput), -4.}}},
  {"Soft clipping on synth bass", {{U(uDistStyle), 0}, {U(uDistDrive), 13}, {U(uDistTone), 6500}, {U(uDistLowPreserve), 68},
    {U(uDistMix), 72}, {U(uDistOutput), -7}}},
  {"Diode lead grind", {{U(uDistStyle), 4}, {U(uDistDrive), 21}, {U(uDistTone), 4700}, {U(uDistBias), 12},
    {U(uDistMix), 80}, {U(uDistOutput), -8}}},
  {"Folded metallic keys", {{U(uDistStyle), 3}, {U(uDistDrive), 17}, {U(uDistTone), 6400}, {U(uDistMix), 42},
    {U(uDistOutput), -4}}},
  {"Half-wave organ texture", {{U(uDistStyle), 7}, {U(uDistDrive), 13}, {U(uDistTone), 5500}, {U(uDistMix), 38},
    {U(uDistOutput), -3}}},
  {"Sine-fold accents", {{U(uDistStyle), 8}, {U(uDistDrive), 18}, {U(uDistTone), 5100}, {U(uDistMix), 30},
    {U(uDistOutput), -3}}},
  {"Rectified parallel synth", {{U(uDistStyle), 5}, {U(uDistDrive), 13}, {U(uDistTone), 5900}, {U(uDistMix), 31},
    {U(uDistOutput), -3}}},
  {"Low-gain overdrive", {{U(uDistStyle), 6}, {U(uDistDrive), 8}, {U(uDistTone), 8000}, {U(uDistMix), 68},
    {U(uDistOutput), -4}}},
};
// Level match trims the driven voice. Use Output for the final balance and amp pushes.
inline const Preset pedalDrive[]{
  // Drive low, Level high: a mid-focused push that tightens a driven amp.
  {"Screamer boost", {{U(uPedalStyle), 0.}, {U(uPedalDrive), 1.}, {U(uPedalTone), 6000.}, {U(uPedalOutput), 1.5}, {U(uPedalLevelMatch), 1.}}},
  {"Blues breakup", {{U(uPedalStyle), 7.}, {U(uPedalDrive), 14.}, {U(uPedalOutput), -.5}, {U(uPedalLevelMatch), 1.}}},
  {"Rodent distortion", {{U(uPedalStyle), 1.}, {U(uPedalDrive), 15.}, {U(uPedalTone), 4500.}, {U(uPedalOutput), 0.}, {U(uPedalLevelMatch), 1.}}},
  {"Sustaining fuzz", {{U(uPedalStyle), 4.}, {U(uPedalDrive), 18.}, {U(uPedalTone), 3500.}, {U(uPedalMix), 92.}, {U(uPedalOutput), .5}, {U(uPedalLevelMatch), 1.}}},
  {"Bass drive, clean lows",
   {{U(uPedalStyle), 2.}, {U(uPedalDrive), 15.}, {U(uPedalLowKeep), 100.}, {U(uPedalSplit), 180.}, {U(uPedalOutput), -1.}, {U(uPedalLevelMatch), 1.}}},
  {"Pick edge", {{U(uPedalStyle), 8.}, {U(uPedalDrive), 8.}, {U(uPedalTone), 7500.},
    {U(uPedalMix), 55.}, {U(uPedalOutput), .5}, {U(uPedalLevelMatch), 1.}}},
  {"Lower-gain rhythm", {{U(uPedalStyle), 0.}, {U(uPedalDrive), 14.}, {U(uPedalTone), 6350.}, {U(uPedalCharacter), 25.},
    {U(uPedalOutput), -.5}, {U(uPedalLevelMatch), 1.}, {U(uPedalMix), 90.}}},
  {"Round keys overdrive", {{U(uPedalStyle), 5.}, {U(uPedalDrive), 14.}, {U(uPedalTone), 4600.}, {U(uPedalBody), 1.5},
    {U(uPedalCharacter), 30.}, {U(uPedalOutput), -.5}, {U(uPedalLevelMatch), 1.}, {U(uPedalMix), 68.}}},
  {"Treble booster push", {{U(uPedalStyle), 6.}, {U(uPedalDrive), 12.}, {U(uPedalTone), 7800.}, {U(uPedalCharacter), 35.},
    {U(uPedalOutput), 1.5}, {U(uPedalLevelMatch), 1.}}},
  {"Mid-drive parallel drums", {{U(uPedalStyle), 2.}, {U(uPedalDrive), 24.}, {U(uPedalTone), 4900.}, {U(uPedalCharacter), 40.},
    {U(uPedalOutput), 1.}, {U(uPedalLevelMatch), 1.}, {U(uPedalMix), 38.}}},
  {"Soft sustain with clean bass", {{U(uPedalStyle), 3.}, {U(uPedalDrive), 26.}, {U(uPedalTone), 4800.}, {U(uPedalOutput), -.5}, {U(uPedalLevelMatch), 1.},
    {U(uPedalMix), 68.}, {U(uPedalLowKeep), 55.}}},
  {"Vintage face fuzz", {{U(uPedalStyle), 9.}, {U(uPedalDrive), 22.}, {U(uPedalTone), 4200.}, {U(uPedalBody), 1.5},
    {U(uPedalCharacter), -20.}, {U(uPedalOutput), 0.}, {U(uPedalLevelMatch), 1.}}},
  {"Raspy bender lead", {{U(uPedalStyle), 10.}, {U(uPedalDrive), 24.}, {U(uPedalTone), 5400.}, {U(uPedalCharacter), 30.},
    {U(uPedalOutput), 0.}, {U(uPedalLevelMatch), 1.}}},
  {"Ringing octave fuzz", {{U(uPedalStyle), 11.}, {U(uPedalDrive), 20.}, {U(uPedalTone), 5200.}, {U(uPedalCharacter), 45.},
    {U(uPedalOutput), -.5}, {U(uPedalLevelMatch), 1.}}},
  {"Velcro gated fuzz", {{U(uPedalStyle), 12.}, {U(uPedalDrive), 26.}, {U(uPedalTone), 4400.}, {U(uPedalCharacter), 35.},
    {U(uPedalOutput), 0.}, {U(uPedalLevelMatch), 1.}}},
  {"Synth sub-octave fuzz", {{U(uPedalStyle), 13.}, {U(uPedalDrive), 18.}, {U(uPedalTone), 3400.}, {U(uPedalBody), 2.},
    {U(uPedalCharacter), 40.}, {U(uPedalMix), 85.}, {U(uPedalOutput), -.5}, {U(uPedalLevelMatch), 1.}}},
};
// Levels leave a guitar DI about 1.5 dB above bypass RMS; the clipped signal's lower crest
// factor already sounds louder. Metal settings follow common scooped, tightened rhythm setups.
inline const Preset pedalDistortion[]{
  {"Classic rock distortion", {{U(uPDistStyle), 0.}, {U(uPDistGain), 45.}, {U(uPDistTreble), -2.}, {U(uPDistLevel), -1.}}},
  {"British crunch", {{U(uPDistStyle), 2.}, {U(uPDistGain), 40.}, {U(uPDistBass), 1.}, {U(uPDistLevel), .5}}},
  {"Scooped metal rhythm", {{U(uPDistStyle), 4.}, {U(uPDistGain), 70.}, {U(uPDistTight), 40.}, {U(uPDistBass), 4.},
    {U(uPDistMid), -6.}, {U(uPDistMidFrequency), 700.}, {U(uPDistLevel), -1.5}}},
  // Raw distortion with gain well above the default; Level trims the rise in loudness.
  {"Raw garage grit", {{U(uPDistStyle), 1.}, {U(uPDistGain), 70.}, {U(uPDistTreble), -1.}, {U(uPDistLevel), -3.}}},
  // Hot-rodded lead box: more gain, the mid hump pushed up, and a smooth top.
  {"Singing lead", {{U(uPDistStyle), 3.}, {U(uPDistGain), 65.}, {U(uPDistMid), 3.}, {U(uPDistMidFrequency), 1200.},
    {U(uPDistTreble), -2.}, {U(uPDistLevel), -2.}}},
  {"Parallel chainsaw", {{U(uPDistStyle), 5.}, {U(uPDistGain), 60.}, {U(uPDistTight), 45.},
    {U(uPDistMix), 32.}, {U(uPDistTreble), -3.}, {U(uPDistLevel), -3.}}},
  {"Lightly driven post amp", {{U(uPDistStyle), 0.}, {U(uPDistGain), 23}, {U(uPDistTreble), -1}, {U(uPDistLevel), -3},
    {U(uPDistMix), 56}}},
  {"Dark sustained chord", {{U(uPDistStyle), 1.}, {U(uPDistGain), 66}, {U(uPDistBass), 1}, {U(uPDistTreble), -4},
    {U(uPDistLevel), -6}, {U(uPDistMix), 82}}},
  {"Synth edge with body", {{U(uPDistStyle), 2.}, {U(uPDistGain), 45}, {U(uPDistBass), 1}, {U(uPDistMid), 2},
    {U(uPDistMidFrequency), 950}, {U(uPDistMix), 40}, {U(uPDistLevel), -3}}},
  {"Clean low string attack", {{U(uPDistStyle), 3.}, {U(uPDistGain), 39}, {U(uPDistTight), 60}, {U(uPDistMid), 1},
    {U(uPDistTreble), 2}, {U(uPDistMix), 63}, {U(uPDistLevel), -4}}},
  {"Forward octave lines", {{U(uPDistStyle), 4.}, {U(uPDistGain), 58}, {U(uPDistMid), 3}, {U(uPDistMidFrequency), 1550},
    {U(uPDistTreble), -2}, {U(uPDistLevel), -1}}},
  {"Rough parallel plucks", {{U(uPDistStyle), 5.}, {U(uPDistGain), 72}, {U(uPDistMid), -1}, {U(uPDistTreble), 2},
    {U(uPDistMix), 32}, {U(uPDistLevel), -3}}},
  {"Bass crunch, clean weight", {{U(uPDistStyle), 2.}, {U(uPDistGain), 48.}, {U(uPDistTight), 20.}, {U(uPDistBass), 3.},
    {U(uPDistMid), 1.5}, {U(uPDistTreble), -2.}, {U(uPDistMix), 55.}, {U(uPDistLevel), -2.}}},
};

// Delay levels: one loud repeat for slapback, two to four repeats for rhythmic and lead echoes.
// Synced recipes deliberately share rhythms across modules, with tone, motion and feedback
// suited to each topology. Digital crossfades tempo jumps; analog/tape keep pitch glide.
// Reverse divisions set capture windows; multi-head divisions set the LAST head.
// Dual ping-pong alternates unequal times; parallel pairs keep independent pulse trains.
// Community roles: https://www.reddit.com/r/guitarpedals/comments/1k7acuc/
// https://line6.com/support/topic/1856-dotted-8th-settings/
// Head timing: https://www.strymon.net/support/volante/
// The author's ValhallaDelay Analog Past, ChromeTape for Pads and Space 1 presets
// inform these roles, not parameter conversions: NAM Grid uses different DSP and
// does not combine ducking, saturation, diffusion and independent L/R sync in one module.
// References: https://valhalladsp.com/2019/04/16/valhalladelay-the-controls/
// https://valhalladsp.com/2019/04/16/valhalladelay-the-style-control/
inline const Preset digitalDelay[]{
  // Straight, unducked support before the more specialized rhythmic recipes.
  {"Clear quarter-note lead", {{U(uTempoSync), 1.}, {U(uTempoDivision), 5.}, {U(uDelayTimeChange), 1.},
    {U(uDelayFeedback), 32.}, {U(uDelayTone), 8000.}, {U(uDelayCharacter), 0.}, {U(uDelayMix), 25.}}},
  {"Slapback",
   {{U(uDelayTime), 110.}, {U(uDelayFeedback), 0.}, {U(uDelayTone), 8000.}, {U(uDelayCharacter), 0.},
    {U(uDelayMix), 35.}}},
  {"Dotted eighth",
   {{U(uTempoSync), 1.}, {U(uTempoDivision), 4.}, {U(uDelayTimeChange), 1.}, {U(uDelayFeedback), 35.}, {U(uDelayTone), 6000.},
    {U(uDelayCharacter), 0.}, {U(uDelayMix), 30.}}},
  // Long lead repeats that duck under played notes and bloom in the gaps.
  {"Ducked lead",
   {{U(uDelayTime), 480.}, {U(uDelayFeedback), 40.}, {U(uDelayTone), 7000.}, {U(uDelayCharacter), 60.},
    {U(uDelayMix), 30.}}},
  {"Quarter-note ping-pong",
   {{U(uTempoSync), 1.}, {U(uTempoDivision), 5.}, {U(uDelayTimeChange), 1.}, {U(uDelayPingPong), 1.}, {U(uDelayFeedback), 35.},
    {U(uDelayTone), 6000.}, {U(uDelayCharacter), 0.}, {U(uDelayMix), 30.}}},
  {"Quiet ducked support", {{U(uTempoSync), 1.}, {U(uTempoDivision), 5.}, {U(uDelayTimeChange), 1.},
    {U(uDelayFeedback), 28.}, {U(uDelayTone), 6500.}, {U(uDelayCharacter), 70.}, {U(uDuckRelease), 220.}, {U(uDelayMix), 12.}}},
  {"Clear eighth-note rhythm", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 3.0}, {U(uDelayTimeChange), 1.0}, {U(uDelayFeedback), 22.0}, {U(uDelayTone), 10000.0}, {U(uDelayCharacter), 0.0}, {U(uDelayMix), 24.0}}},
  {"Half-note space", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 7.0}, {U(uDelayTimeChange), 1.0}, {U(uDelayPingPong), 1.0}, {U(uDelayFeedback), 48.0}, {U(uDelayTone), 6500.0}, {U(uDelayCharacter), 25.0}, {U(uDelayMix), 25.0}, {U(uDuckRelease), 280.0}}},
  // Converter voices: modulated 12-bit rack repeats, and 8-bit repeats that coarsen on each pass.
  {"Modulated rack lead", {{U(uDigitalDelayVoice), 1.}, {U(uDelayTime), 325.}, {U(uDelayFeedback), 30.},
    {U(uDelayTone), 7500.}, {U(uDelayMotion), 35.}, {U(uDelayMix), 25.}}},
  {"Lo-fi echoes", {{U(uDigitalDelayVoice), 2.}, {U(uDelayTime), 380.}, {U(uDelayFeedback), 47.},
    {U(uDelayMotion), 8.}, {U(uDelayMix), 30.}}},
  {"Bright rhythmic triplets", {{U(uDigitalDelayVoice), 0}, {U(uTempoSync), 1}, {U(uTempoDivision), 2},
    {U(uDelayTimeChange), 1}, {U(uDelayFeedback), 32}, {U(uDelayTone), 8100}, {U(uDelayMix), 24}}},
  {"Dark rack ping-pong", {{U(uDigitalDelayVoice), 1}, {U(uTempoSync), 1}, {U(uTempoDivision), 3},
    {U(uDelayTimeChange), 1}, {U(uDelayPingPong), 1}, {U(uDelayMotion), 32}, {U(uDelayFeedback), 39},
    {U(uDelayTone), 4400}, {U(uDelayMix), 24}}},
};
inline const Preset analogDelay[]{
  {"Warm lead repeats", {{U(uDelayTime), 420.}, {U(uDelayFeedback), 35.}, {U(uDelayTone), 3200.}, {U(uDelayCharacter), 40.}, {U(uDelayMix), 30.}}},
  {"Dark modulated wash", {{U(uDelayTime), 600.}, {U(uDelayFeedback), 55.}, {U(uDelayTone), 2400.}, {U(uDelayCharacter), 50.}, {U(uDelayMotion), 40.}, {U(uDelayMix), 30.}}},
  // Single dark, saturated repeat, as with analog slapback pedals.
  {"Dark slapback", {{U(uDelayTime), 120.}, {U(uDelayFeedback), 5.}, {U(uDelayTone), 2800.}, {U(uDelayCharacter), 45.}, {U(uDelayMotion), 5.}, {U(uDelayMix), 40.}}},
  {"Bright dotted echoes", {{U(uTempoSync), 1.}, {U(uTempoDivision), 4.}, {U(uDelayPingPong), 1.}, {U(uDelayFeedback), 30.},
    {U(uDelayTone), 6500.}, {U(uDelayCharacter), 15.}, {U(uDelayMotion), 5.}, {U(uDelayMix), 22.}}},
  {"Warm quarter notes", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uDelayFeedback), 32.0}, {U(uDelayTone), 3800.0}, {U(uDelayCharacter), 35.0}, {U(uDelayMotion), 10.0}, {U(uDelayMix), 24.0}}},
  {"Soft eighth-note pulse", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 3.0}, {U(uDelayFeedback), 24.0}, {U(uDelayTone), 4200.0}, {U(uDelayCharacter), 25.0}, {U(uDelayMotion), 5.0}, {U(uDelayMix), 22.0}}},
  {"Dark dotted lead", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 4.0}, {U(uDelayFeedback), 40.0}, {U(uDelayTone), 3000.0}, {U(uDelayCharacter), 48.0}, {U(uDelayMotion), 14.0}, {U(uDelayMix), 28.0}}},
  {"Modulated half-note bed", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 7.0}, {U(uDelayFeedback), 52.0}, {U(uDelayTone), 2600.0}, {U(uDelayCharacter), 45.0}, {U(uDelayMotion), 32.0}, {U(uDelayMix), 27.0}}},
};
inline const Preset tapeDelay[]{
  {"Tape slapback", {{U(uDelayTime), 120.}, {U(uDelayFeedback), 5.}, {U(uDelayTone), 5500.}, {U(uDelayCharacter), 25.}, {U(uDelayMotion), 8.}, {U(uDelayMix), 35.}}},
  {"Worn tape repeats", {{U(uDelayTime), 430.}, {U(uDelayFeedback), 38.}, {U(uDelayTone), 3000.}, {U(uDelayCharacter), 55.}, {U(uDelayMotion), 35.}, {U(uDelayMix), 30.}}},
  // About one quiet 300 ms repeat: the classic rock lead echo of an EP-3.
  {"Rock lead echo", {{U(uDelayTime), 300.}, {U(uDelayFeedback), 8.}, {U(uDelayTone), 4500.}, {U(uDelayCharacter), 30.}, {U(uDelayMotion), 12.}, {U(uDelayMix), 25.}}},
  {"Clean dotted tape", {{U(uTempoSync), 1.}, {U(uTempoDivision), 4.}, {U(uDelayPingPong), 1.}, {U(uDelayFeedback), 28.},
    {U(uDelayTone), 6000.}, {U(uDelayCharacter), 12.}, {U(uDelayMotion), 5.}, {U(uDelayMix), 22.}}},
  {"Warm quarter-note tape", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uDelayFeedback), 34.0}, {U(uDelayTone), 4800.0}, {U(uDelayCharacter), 32.0}, {U(uDelayMotion), 12.0}, {U(uDelayMix), 25.0}}},
  {"Eighth-note tape bounce", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 3.0}, {U(uDelayFeedback), 25.0}, {U(uDelayTone), 5500.0}, {U(uDelayCharacter), 22.0}, {U(uDelayMotion), 6.0}, {U(uDelayMix), 24.0}}},
  {"Dotted-quarter tape drift", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 6.0}, {U(uDelayFeedback), 43.0}, {U(uDelayTone), 3800.0}, {U(uDelayCharacter), 45.0}, {U(uDelayMotion), 24.0}, {U(uDelayMix), 28.0}}},
  {"Half-note tape haze", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 7.0}, {U(uDelayFeedback), 52.0}, {U(uDelayTone), 3200.0}, {U(uDelayCharacter), 48.0}, {U(uDelayMotion), 30.0}, {U(uDelayMix), 28.0}}},
};
inline const Preset multiHead[]{
  {"Rolling three heads", {{U(uTapeHeads), 2.}, {U(uDelayTime), 600.}, {U(uDelayFeedback), 28.}, {U(uDelayMix), 28.}}},
  {"Stereo cascade", {{U(uTapeHeads), 7.}, {U(uTempoSync), 1.}, {U(uTempoDivision), 7.}, {U(uDelayFeedback), 35.}, {U(uDelayMix), 28.}}},
  {"All-head wash", {{U(uTapeHeads), 3.}, {U(uDelayTime), 850.}, {U(uDelayFeedback), 55.}, {U(uDelayTone), 3000.}, {U(uDelayCharacter), 40.}, {U(uDelayMotion), 25.}, {U(uDelayMix), 30.}}},
  {"Sparse stereo heads", {{U(uTapeHeads), 6.}, {U(uTempoSync), 1.}, {U(uTempoDivision), 5.},
    {U(uDelayFeedback), 22.}, {U(uDelayTone), 6000.}, {U(uDelayCharacter), 15.}, {U(uDelayMotion), 5.}, {U(uDelayMix), 20.}}},
  {"Eighth and quarter heads", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uTapeHeads), 1.0}, {U(uDelayFeedback), 26.0}, {U(uDelayTone), 5500.0}, {U(uDelayCharacter), 25.0}, {U(uDelayMotion), 7.0}, {U(uDelayMix), 26.0}}},
  {"Dotted and quarter heads", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uTapeHeads), 5.0}, {U(uDelayFeedback), 30.0}, {U(uDelayTone), 6000.0}, {U(uDelayCharacter), 20.0}, {U(uDelayMotion), 5.0}, {U(uDelayMix), 28.0}}},
  {"Early-pair bounce", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uTapeHeads), 4.0}, {U(uDelayFeedback), 28.0}, {U(uDelayTone), 5200.0}, {U(uDelayCharacter), 26.0}, {U(uDelayMotion), 10.0}, {U(uDelayMix), 26.0}}},
  {"Half-note head cloud", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 7.0}, {U(uTapeHeads), 3.0}, {U(uDelayFeedback), 48.0}, {U(uDelayTone), 3200.0}, {U(uDelayCharacter), 42.0}, {U(uDelayMotion), 22.0}, {U(uDelayMix), 30.0}}},
  {"Single head tape echo", {{U(uTapeHeads), 0.}, {U(uDelayTime), 380.}, {U(uDelayFeedback), 34.}, {U(uDelayTone), 4600.},
    {U(uDelayCharacter), 30.}, {U(uDelayMotion), 14.}, {U(uDelayMix), 24.}}},
};
inline const Preset reverseDelay[]{
  {"Reverse half notes", {{U(uTempoSync), 1.}, {U(uTempoDivision), 7.}, {U(uReverseFeedback), 25.}, {U(uDelayTone), 4500.}, {U(uDelayMix), 35.}}},
  // Mostly reversed playing, like a backwards-tape solo.
  {"Reversed solo", {{U(uDelayTime), 750.}, {U(uReverseFeedback), 30.}, {U(uDelayTone), 5000.}, {U(uDelayMix), 70.}}},
  {"Short reverse texture", {{U(uDelayTime), 220.}, {U(uReverseFeedback), 0.}, {U(uDelayTone), 6500.}, {U(uDelayMix), 22.}}},
  {"Eighth-note reverse flicker", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 3.0}, {U(uReverseFeedback), 8.0}, {U(uDelayTone), 6500.0}, {U(uDelayMix), 28.0}}},
  {"Quarter-note reverse bloom", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uReverseFeedback), 22.0}, {U(uDelayTone), 5500.0}, {U(uDelayMix), 38.0}}},
  {"Dotted-quarter reverse wash", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 6.0}, {U(uReverseFeedback), 50.0}, {U(uDelayTone), 3500.0}, {U(uDelayMix), 38.0}}},
  {"Reverse sixteenth sparks", {{U(uTempoSync), 1}, {U(uTempoDivision), 1}, {U(uReverseFeedback), 16},
    {U(uDelayTone), 6900}, {U(uDelayMix), 33}}},
  {"Long hand-off swell", {{U(uTempoSync), 0}, {U(uDelayTime), 940}, {U(uReverseFeedback), 29}, {U(uDelayTone), 4300},
    {U(uDelayMix), 41}}},
};
inline const Preset dualDelay[]{
  {"Quarter and dotted eighth", {{U(uTempoSync), 1.}, {U(uTempoDivision), 5.}, {U(uDualRatio), .75}, {U(uDelayFeedback), 28.}, {U(uDelayMix), 30.}}},
  {"Wide ping-pong", {{U(uDelayTime), 350.}, {U(uDualRatio), 1.5}, {U(uDelayPingPong), 1.}, {U(uDelayFeedback), 35.}, {U(uDelayMix), 28.}}},
  {"Tight stereo double", {{U(uDelayTime), 80.}, {U(uDualRatio), 1.25}, {U(uDualBalance), 50.},
    {U(uDelayFeedback), 0.}, {U(uDelayTone), 8000.}, {U(uDelayPingPong), 0.}, {U(uDelayMix), 15.}}},
  {"Eighth and dotted eighth", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 3.0}, {U(uDualRatio), 1.5}, {U(uDualBalance), 50.0}, {U(uDelayFeedback), 26.0}, {U(uDelayTone), 7500.0}, {U(uDelayPingPong), 0.0}, {U(uDelayMix), 28.0}}},
  {"Quarter and eighth", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uDualRatio), 0.5}, {U(uDualBalance), 50.0}, {U(uDelayFeedback), 25.0}, {U(uDelayTone), 7000.0}, {U(uDelayPingPong), 0.0}, {U(uDelayMix), 26.0}}},
  {"Quarter and triplet", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uDualRatio), 2. / 3.}, {U(uDualBalance), 35.0}, {U(uDelayFeedback), 28.0}, {U(uDelayTone), 6500.0}, {U(uDelayMotion), 22.0}, {U(uDelayPingPong), 0.0}, {U(uDelayMix), 27.0}}},
  {"Synced dotted ping-pong", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uDualRatio), 0.75}, {U(uDualBalance), 50.0}, {U(uDelayFeedback), 36.0}, {U(uDelayTone), 6500.0}, {U(uDelayPingPong), 1.0}, {U(uDelayMix), 28.0}}},
  {"Half and dotted quarter", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 7.0}, {U(uDualRatio), 0.75}, {U(uDualBalance), 50.0}, {U(uDelayFeedback), 44.0}, {U(uDelayTone), 5000.0}, {U(uDelayMotion), 32.0}, {U(uDelayPingPong), 0.0}, {U(uDelayMix), 28.0}}},
};
inline const Preset diffusedDelay[]{
  {"Echo into cloud", {{U(uDelayTime), 650.}, {U(uDelayFeedback), 60.}, {U(uDelayDiffusion), 85.}, {U(uDelayTone), 4500.}, {U(uDelayMotion), 25.}, {U(uDelayMix), 32.}}},
  // Oil-can echo units: short, dark repeats smeared by the oil and a wobbling disc.
  {"Oil can echo", {{U(uDelayTime), 180.}, {U(uDelayFeedback), 50.}, {U(uDelayDiffusion), 45.}, {U(uDelayTone), 2600.},
    {U(uDelayMotion), 55.}, {U(uDelayMix), 30.}}},
  {"Gentle pad echoes", {{U(uDelayTime), 550.}, {U(uDelayFeedback), 37.}, {U(uDelayDiffusion), 68.},
    {U(uDelayTone), 4500.}, {U(uDelayMotion), 15.}, {U(uDelayMix), 22.}}},
  {"Soft dotted-eighth rhythm", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 4.0}, {U(uDelayFeedback), 32.0}, {U(uDelayDiffusion), 28.0}, {U(uDelayTone), 7000.0}, {U(uDelayMotion), 6.0}, {U(uDelayMix), 25.0}}},
  {"Quarter-note echo halo", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 5.0}, {U(uDelayFeedback), 38.0}, {U(uDelayDiffusion), 48.0}, {U(uDelayTone), 6000.0}, {U(uDelayMotion), 12.0}, {U(uDelayMix), 25.0}}},
  {"Triplet echo clusters", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 2.0}, {U(uDelayFeedback), 30.0}, {U(uDelayDiffusion), 42.0}, {U(uDelayTone), 6500.0}, {U(uDelayMotion), 8.0}, {U(uDelayMix), 24.0}}},
  {"Dotted-quarter dream", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 6.0}, {U(uDelayFeedback), 52.0}, {U(uDelayDiffusion), 72.0}, {U(uDelayTone), 4500.0}, {U(uDelayMotion), 22.0}, {U(uDelayMix), 29.0}}},
  {"Half-note cloud", {{U(uTempoSync), 1.0}, {U(uTempoDivision), 7.0}, {U(uDelayFeedback), 62.0}, {U(uDelayDiffusion), 90.0}, {U(uDelayTone), 3800.0}, {U(uDelayMotion), 28.0}, {U(uDelayMix), 32.0}}},
};

inline const Preset room[]{
  {"Live room", {{U(uReverbDecay), 1.2}, {U(uReverbSize), 100.}, {U(uReverbPredelay), 12.}, {U(uReverbMix), 18.}}},
  // Short, tight ambience for dry captures and DI-like close sounds.
  {"Small amp room", {{U(uReverbDecay), .45}, {U(uReverbSize), 55.}, {U(uReverbPredelay), 3.}, {U(uReverbMix), 10.}}},
  // Early reflections without an audible tail: width and depth for dry rhythm parts.
  {"Bright ambience", {{U(uReverbDecay), .5}, {U(uReverbSize), 70.}, {U(uReverbTone), 11000.}, {U(uReverbPredelay), 0.},
    {U(uReverbHighPass), 250.}, {U(uReverbMix), 20.}}},
  {"Big live room", {{U(uReverbDecay), 1.8}, {U(uReverbSize), 160.}, {U(uReverbTone), 4500.}, {U(uReverbPredelay), 18.},
    {U(uReverbMotion), 15.}, {U(uReverbMix), 18.}}},
  {"Small drum room", {{U(uReverbDecay), .5}, {U(uReverbSize), 64}, {U(uReverbPredelay), 0}, {U(uReverbTone), 9400},
    {U(uReverbHighPass), 150}, {U(uReverbMix), 15}}},
  {"Dark close keys", {{U(uReverbDecay), .75}, {U(uReverbSize), 52}, {U(uReverbTone), 2400}, {U(uReverbHighPass), 100},
    {U(uReverbMix), 18}}},
  {"Room behind arpeggios", {{U(uReverbDecay), 1.4}, {U(uReverbSize), 108}, {U(uReverbPredelay), 34},
    {U(uReverbTone), 6500}, {U(uReverbHighPass), 190}, {U(uReverbMix), 19}}},
  {"Wide percussion ambience", {{U(uReverbDecay), .95}, {U(uReverbSize), 118}, {U(uReverbPredelay), 8},
    {U(uReverbTone), 7500}, {U(uReverbMotion), 26}, {U(uReverbMix), 19}}},
  {"Warm wood room", {{U(uReverbDecay), 1.1}, {U(uRoomBassDecay), 96.}, {U(uReverbHighPass), 72.}, {U(uReverbTone), 4200.}}},
};
inline const Preset plate[]{
  {"Long silver plate", {{U(uReverbDecay), 4.8}, {U(uReverbPredelay), 55.}, {U(uReverbHighPass), 250.},
    {U(uReverbTone), 7200.}, {U(uReverbMotion), 18.}, {U(uReverbMix), 24.}}},
  {"Short bright plate", {{U(uReverbDecay), 1.1}, {U(uReverbTone), 8000.}, {U(uReverbPredelay), 10.}, {U(uReverbMix), 14.}}},
  {"Singing lead plate", {{U(uReverbDecay), 2.8}, {U(uReverbPredelay), 35.}, {U(uReverbHighPass), 180.}, {U(uReverbDuck), 25.}, {U(uReverbMix), 22.}}},
  {"Warm rhythm plate", {{U(uReverbDecay), .8}, {U(uReverbSize), 85.}, {U(uReverbTone), 3800.}, {U(uReverbPredelay), 8.}, {U(uReverbMotion), 5.}, {U(uReverbHighPass), 180.}, {U(uReverbMix), 13.}}},
  {"Electronic drum plate", {{U(uReverbDecay), .85}, {U(uReverbSize), 74}, {U(uReverbPredelay), 4}, {U(uReverbTone), 8600},
    {U(uReverbHighPass), 160}, {U(uReverbMix), 15}}},
  {"Silky keys plate", {{U(uReverbDecay), 2.4}, {U(uReverbSize), 105}, {U(uReverbPredelay), 18}, {U(uReverbTone), 4800},
    {U(uReverbMotion), 28}, {U(uReverbMix), 22}}},
  {"Wide swells plate", {{U(uReverbDecay), 5}, {U(uReverbSize), 133}, {U(uReverbPredelay), 34}, {U(uReverbTone), 5500},
    {U(uReverbMotion), 36}, {U(uReverbHighPass), 230}, {U(uReverbMix), 33}}},
  {"Close dry-first plate", {{U(uReverbDecay), 1.15}, {U(uReverbSize), 70}, {U(uReverbPredelay), 35},
    {U(uReverbTone), 7200}, {U(uReverbHighPass), 250}, {U(uReverbMix), 13}}},
};
inline const Preset hall[]{
  {"Big dark hall", {{U(uReverbDecay), 6.}, {U(uReverbSize), 160.}, {U(uReverbTone), 3500.}, {U(uReverbPredelay), 40.}, {U(uReverbHighPass), 180.}, {U(uReverbMix), 28.}}},
  // A hall that steps back while notes play and blooms in the gaps.
  {"Ducked lead hall", {{U(uReverbDecay), 3.5}, {U(uReverbPredelay), 40.}, {U(uReverbDuck), 40.}, {U(uReverbMix), 25.}}},
  {"Small recital hall", {{U(uReverbDecay), 1.6}, {U(uReverbSize), 85.}, {U(uReverbTone), 7000.}, {U(uReverbPredelay), 18.}, {U(uReverbMotion), 8.}, {U(uReverbMix), 16.}}},
  {"Rack rhythm hall", {{U(uReverbDecay), 1.45}, {U(uReverbSize), 75}, {U(uReverbPredelay), 14}, {U(uReverbTone), 6500},
    {U(uReverbHighPass), 135}, {U(uReverbMix), 16}}},
  {"Bright synth stage", {{U(uReverbDecay), 3.15}, {U(uReverbSize), 116}, {U(uReverbTone), 8900}, {U(uReverbPredelay), 22},
    {U(uReverbMotion), 29}, {U(uReverbMix), 24}}},
  {"Muffled distant hall", {{U(uReverbDecay), 5.8}, {U(uReverbSize), 139}, {U(uReverbTone), 2250},
    {U(uReverbHighPass), 150}, {U(uReverbMix), 25}}},
  {"Late bloom for arpeggios", {{U(uReverbDecay), 3.9}, {U(uReverbSize), 107}, {U(uReverbPredelay), 75},
    {U(uReverbTone), 5600}, {U(uReverbHighPass), 200}, {U(uReverbMix), 24}}},
  {"Wide hall for swells", {{U(uReverbDecay), 8}, {U(uReverbSize), 155}, {U(uReverbTone), 6500}, {U(uReverbMotion), 45},
    {U(uReverbHighPass), 240}, {U(uReverbMix), 34}}},
  {"Long hall, tight bass", {{U(uReverbDecay), 5.}, {U(uHallBassDecay), 32.}, {U(uReverbPredelay), 32.}, {U(uReverbMix), 24.}}},
};
inline const Preset cloud[]{
  {"Chord afterglow", {{U(uReverbDecay), 5.}, {U(uReverbPredelay), 65.}, {U(uReverbHighPass), 260.},
    {U(uReverbTone), 3400.}, {U(uReverbDuck), 38.}, {U(uReverbMix), 24.}}},
  {"Long ducked cloud", {{U(uReverbDecay), 12.}, {U(uReverbSize), 180.}, {U(uReverbPredelay), 50.}, {U(uReverbHighPass), 220.}, {U(uReverbDuck), 55.}, {U(uReverbMix), 35.}}},
  {"Light moving halo", {{U(uReverbDecay), 3.}, {U(uReverbSize), 110.}, {U(uReverbTone), 7000.}, {U(uReverbPredelay), 20.}, {U(uReverbMotion), 25.}, {U(uReverbHighPass), 200.}, {U(uReverbMix), 20.}}},
  {"Percussion mist", {{U(uReverbDecay), 1.25}, {U(uReverbSize), 75.}, {U(uReverbPredelay), 26.},
    {U(uReverbHighPass), 320.}, {U(uReverbTone), 7200.}, {U(uReverbMotion), 8.}, {U(uReverbMix), 19.}}},
  {"Wide synth bed", {{U(uReverbDecay), 7.}, {U(uReverbSize), 155.}, {U(uReverbPredelay), 12.},
    {U(uReverbHighPass), 190.}, {U(uReverbTone), 5000.}, {U(uReverbMotion), 48.}, {U(uReverbMix), 38.}}},
  {"Soft synth underlay", {{U(uReverbDecay), 3.8}, {U(uReverbSize), 116}, {U(uReverbPredelay), 24}, {U(uReverbTone), 3750},
    {U(uReverbMotion), 39}, {U(uReverbMix), 32}}},
  {"Delayed swell trail", {{U(uReverbDecay), 6.9}, {U(uReverbSize), 134}, {U(uReverbPredelay), 88},
    {U(uReverbHighPass), 235}, {U(uReverbTone), 5700}, {U(uReverbMix), 38}}},
  {"Quiet parallel haze", {{U(uReverbDecay), 4.1}, {U(uReverbSize), 78}, {U(uReverbTone), 7900}, {U(uReverbMotion), 16},
    {U(uReverbMix), 13}}},
};
inline const Preset spring[]{
  {"Warm tank slap", {{U(uSpringTank), 0.}, {U(uSpringPredelay), 82.}, {U(uSpringDecay), .55}, {U(uSpringDwell), 2.},
    {U(uReverbTone), 3200.}, {U(uSpringDrip), 18.}, {U(uSpringMix), 19.}}},
  {"Small amp spring", {{U(uSpringTank), 0.}, {U(uReverbStereo), 0.}, {U(uSpringDecay), 1.2}, {U(uSpringDwell), 1.5}, {U(uSpringDrip), 35.}, {U(uSpringMix), 14.}}},
  // The Dispersive tank's chirp provides the surf "drip"; Dwell drives the tank harder.
  {"Surf drip", {{U(uSpringTank), 1.}, {U(uSpringDecay), 2.5}, {U(uSpringDwell), 7.}, {U(uSpringDrip), 90.}, {U(uReverbTone), 6500.}, {U(uSpringMix), 33.}}},
  {"Short bright splash", {{U(uSpringTank), 1.}, {U(uSpringDecay), .7}, {U(uSpringDwell), 3.}, {U(uSpringDrip), 75.}, {U(uReverbTone), 7000.}, {U(uSpringMix), 19.}}},
  {"Bright dub spring", {{U(uSpringTank), 1.}, {U(uSpringDecay), 3.5}, {U(uSpringDwell), 7.4}, {U(uSpringDrip), 48}, {U(uReverbTone), 5100},
    {U(uSpringMix), 24}}},
  {"Gentle keys spring", {{U(uSpringTank), 0.}, {U(uSpringDecay), 1.3}, {U(uSpringDwell), 2.8}, {U(uSpringDrip), 12}, {U(uReverbTone), 3900},
    {U(uSpringMix), 14}}},
  {"Wide dispersive tail", {{U(uSpringTank), 1}, {U(uSpringDecay), 3.3}, {U(uSpringDwell), 5.6}, {U(uSpringDrip), 35},
    {U(uSpringMix), 22}}},
  {"Spring behind clean lead", {{U(uSpringTank), 1.}, {U(uSpringPredelay), 26}, {U(uSpringDecay), 2.4}, {U(uSpringDwell), 5.2},
    {U(uSpringDrip), 20}, {U(uSpringMix), 16}}},
};
inline const Preset shimmer[]{
  {"Slow octave bloom", {{U(uShimmerBloom), 92.}, {U(uShimmerDecay), 14.}, {U(uShimmerTone), 7400.},
    {U(uShimmerAmount), 50.}, {U(uShimmerMod), 55.}, {U(uShimmerMix), 32.}}},
  {"Octave on the pick", {{U(uShimmerDecay), 1.4}, {U(uShimmerAmount), 87.}, {U(uShimmerMod), 6.},
    {U(uShimmerTone), 5700.}, {U(uShimmerDensity), 27.}, {U(uShimmerMix), 23.}}},
  // A prominent octave in a dense wash behind the dry note.
  {"Bright octave stack", {{U(uShimmerDecay), 5.}, {U(uShimmerTone), 8400.}, {U(uShimmerAmount), 95.},
    {U(uShimmerMod), 12.}, {U(uShimmerDensity), 100.}, {U(uShimmerBloom), 35.}, {U(uShimmerMix), 25.}}},
  // Little mixing between the lines: distinct octave steps climbing behind each note.
  {"Crystal staircase", {{U(uShimmerDecay), 4.}, {U(uShimmerTone), 10000.}, {U(uShimmerAmount), 70.},
    {U(uShimmerMod), 5.}, {U(uShimmerDensity), 10.}, {U(uShimmerMix), 24.}}},
  {"Low fifth swell", {{U(uShimmerPitch), -7.}, {U(uShimmerDecay), 6.}, {U(uShimmerAmount), 38.},
    {U(uShimmerMod), 14.}, {U(uShimmerTone), 4000.}, {U(uShimmerMix), 26.}}},
  {"Dark octave-down pad", {{U(uShimmerDecay), 8.}, {U(uShimmerPitch), -12.}, {U(uShimmerTone), 3500.},
    {U(uShimmerAmount), 30.}, {U(uShimmerMix), 30.}}},
  {"Gentle octave halo", {{U(uShimmerDecay), 4.}, {U(uShimmerPitch), 12.}, {U(uShimmerTone), 6500.}, {U(uShimmerAmount), 15.}, {U(uShimmerMod), 20.}, {U(uShimmerMix), 20.}}},
  {"Rising fifth cloud", {{U(uShimmerDecay), 10.}, {U(uShimmerPitch), 7.}, {U(uShimmerTone), 4500.}, {U(uShimmerAmount), 35.}, {U(uShimmerMod), 40.}, {U(uShimmerMix), 32.}}},
  {"Unpitched shimmer space", {{U(uShimmerAmount), 0}, {U(uShimmerDecay), 3.2}, {U(uShimmerDensity), 66},
    {U(uShimmerMod), 24}, {U(uShimmerMix), 20}}},
  {"Blooming fourth cloud", {{U(uShimmerPitch), 5.}, {U(uShimmerAmount), 36.}, {U(uShimmerBloom), 75.}, {U(uShimmerDecay), 7.5},
    {U(uShimmerTone), 4800.}, {U(uShimmerDensity), 30.}, {U(uShimmerMix), 26.}}},
  {"Bright double octave", {{U(uShimmerPitch), 24}, {U(uShimmerAmount), 13}, {U(uShimmerDecay), 4}, {U(uShimmerTone), 7200},
    {U(uShimmerDensity), 73}, {U(uShimmerMix), 21}}},
  {"Octave up behind synth", {{U(uShimmerPitch), 12}, {U(uShimmerAmount), 34}, {U(uShimmerBloom), 60},
    {U(uShimmerDecay), 7.5}, {U(uShimmerTone), 4400}, {U(uShimmerMix), 28}}},
};
inline const Preset airPlate[]{
  {"Compact guitar plate", {{U(uAirPlateSustain), 25.}, {U(uAirPlateResolution), 100.}, {U(uAirPlatePredelay), 10.},
    {U(uAirPlateLowCut), 150.}, {U(uAirPlateMix), 14.}}},
  {"Long dark plate", {{U(uAirPlateSustain), 76.}, {U(uAirPlateResolution), 50.}, {U(uAirPlatePredelay), 35.},
    {U(uAirPlateLowCut), 180.}, {U(uAirPlateMix), 22.}}},
  {"Clear lead plate", {{U(uAirPlateSustain), 42.}, {U(uAirPlateResolution), 100.}, {U(uAirPlatePredelay), 45.}, {U(uAirPlateLowCut), 220.}, {U(uAirPlateMix), 20.}}},
  {"Immediate plate sheen", {{U(uAirPlateSustain), 36.}, {U(uAirPlatePredelay), 0.},
    {U(uAirPlateLowCut), 55.}, {U(uAirPlateMix), 16.}}},
  {"Soft-focus arpeggios", {{U(uAirPlateSustain), 55.}, {U(uAirPlateResolution), 65.}, {U(uAirPlatePredelay), 8.},
    {U(uAirPlateLowCut), 95.}, {U(uAirPlateMix), 24.}}},
  {"Big bright plate", {{U(uAirPlateSustain), 84.}, {U(uAirPlatePredelay), 64.},
    {U(uAirPlateLowCut), 265.}, {U(uAirPlateMix), 27.}}},
  {"Short synth plate", {{U(uAirPlateSustain), 21}, {U(uAirPlatePredelay), 4}, {U(uAirPlateLowCut), 65},
    {U(uAirPlateMix), 16}}},
  {"Wide-spaced vintage plate", {{U(uAirPlateSustain), 62}, {U(uAirPlateResolution), 37}, {U(uAirPlatePredelay), 21},
    {U(uAirPlateLowCut), 135}, {U(uAirPlateMix), 22}}},
};
inline const Preset airHall[]{
  {"Close guitar hall", {{U(uAirHallSustain), 30.}, {U(uAirHallResolution), 100.}, {U(uAirHallTone), 65.},
    {U(uAirHallEarly), 80.}, {U(uAirHallPosition), 35.}, {U(uAirHallMix), 15.}}},
  {"Distant dark hall", {{U(uAirHallSustain), 60.}, {U(uAirHallResolution), 50.}, {U(uAirHallTone), 30.},
    {U(uAirHallEarly), 20.}, {U(uAirHallPosition), 75.}, {U(uAirHallMix), 25.}}},
  {"Near walls", {{U(uAirHallSustain), 12.}, {U(uAirHallTone), 70.}, {U(uAirHallEarly), 94.},
    {U(uAirHallPosition), 12.}, {U(uAirHallMix), 16.}}},
  {"Rack lead hall", {{U(uAirHallSustain), 57.}, {U(uAirHallTone), 72.}, {U(uAirHallEarly), 35.},
    {U(uAirHallPosition), 58.}, {U(uAirHallMix), 21.}}},
  {"Wide clean hall", {{U(uAirHallSustain), 46.}, {U(uAirHallTone), 80.}, {U(uAirHallEarly), 58.},
    {U(uAirHallPosition), 88.}, {U(uAirHallMix), 24.}}},
  {"Hall behind swells", {{U(uAirHallSustain), 86.}, {U(uAirHallResolution), 76.}, {U(uAirHallTone), 51.},
    {U(uAirHallEarly), 8.}, {U(uAirHallPosition), 70.}, {U(uAirHallMix), 36.}}},
  {"Far early reflections", {{U(uAirHallSustain), 27}, {U(uAirHallTone), 65}, {U(uAirHallEarly), 85},
    {U(uAirHallPosition), 96}, {U(uAirHallMix), 21}}},
  {"Dark keys hall", {{U(uAirHallSustain), 48}, {U(uAirHallResolution), 75}, {U(uAirHallTone), 31}, {U(uAirHallEarly), 29},
    {U(uAirHallPosition), 54}, {U(uAirHallMix), 23}}},
};
inline const Preset tape[]{
  {"Light tape rounding", {{U(uTapeDrive), 9.}, {U(uTapeBump), 15.}, {U(uTapeMix), 100.}, {U(uTapeOutput), -9.}}},
  {"Thick parallel tape", {{U(uTapeDrive), 12.}, {U(uTapeBump), 40.}, {U(uTapeMix), 50.}, {U(uTapeOutput), -4.}}},
  {"Worn cassette", {{U(uTapeDrive), 3.}, {U(uTapeBump), 35.}, {U(uTapeWow), 55.}, {U(uTapeFlutter), 30.}, {U(uTapeOutput), -1.5}}},
  {"Studio sheen", {{U(uTapeHeadroom), 0.}, {U(uTapeDrive), 5.}, {U(uTapeBump), 10.}, {U(uTapeOutput), -3.}}},
  {"Quiet two-track warmth", {{U(uTapeDrive), 4.}, {U(uTapeBump), 30.}, {U(uTapeWow), 12.}, {U(uTapeFlutter), 8.}, {U(uTapeMix), 70.}, {U(uTapeOutput), -2.}}},
  {"Dark synth rounding", {{U(uTapeHeadroom), 0.}, {U(uTapeDrive), 10.}, {U(uTapeBump), 20.}, {U(uTapeMix), 72.}, {U(uTapeOutput), -4.5}}},
  {"Wavering reel", {{U(uTapeDrive), 5}, {U(uTapeBump), 15}, {U(uTapeWow), 43}, {U(uTapeFlutter), 38}, {U(uTapeMix), 82},
    {U(uTapeOutput), -2.5}}},
  {"Low-end drum glue", {{U(uTapeHeadroom), 0.}, {U(uTapeDrive), 7.}, {U(uTapeBump), 42.}, {U(uTapeMix), 55.}, {U(uTapeOutput), -3.}}},
};
inline const Preset space[]{
  {"Deep space abyss", {{U(uSpaceReplace), 14.}, {U(uSpaceBrightness), 38.}, {U(uSpaceDetune), 48.}, {U(uSpaceSize), 88.}, {U(uSpaceMix), 36.}}},
  {"Wide starry wash", {{U(uSpaceReplace), 10.}, {U(uSpaceBrightness), 80.}, {U(uSpaceDetune), 54.}, {U(uSpaceSize), 96.},
    {U(uReverbDuck), 22.}, {U(uSpaceMix), 38.}}},
  {"Infinite pad swell", {{U(uSpaceReplace), 5.}, {U(uSpaceBrightness), 46.}, {U(uSpaceDetune), 58.},
    {U(uSpaceSize), 100.}, {U(uSpaceResolution), 90.}, {U(uSpaceMix), 54.}, {U(uSpaceOutput), .5}}},
  {"Gentle stereo orbit", {{U(uSpaceReplace), 46.}, {U(uSpaceBrightness), 56.}, {U(uSpaceDetune), 20.},
    {U(uSpaceSize), 64.}, {U(uSpaceMix), 20.}, {U(uSpaceOutput), -1.}}},
  {"Clear chord changes", {{U(uSpaceReplace), 74.}, {U(uSpaceBrightness), 68.}, {U(uSpaceDetune), 28.},
    {U(uSpaceSize), 44.}, {U(uSpaceMix), 30.}}},
  {"Detuned bloom", {{U(uSpaceReplace), 24.}, {U(uSpaceBrightness), 52.}, {U(uSpaceDetune), 86.},
    {U(uSpaceSize), 78.}, {U(uSpaceResolution), 88.}, {U(uSpaceMix), 38.}}},
  {"Vintage stretched swell", {{U(uSpaceReplace), 18.}, {U(uSpaceBrightness), 42.}, {U(uSpaceDetune), 48.},
    {U(uSpaceSize), 92.}, {U(uSpaceResolution), 45.}, {U(uSpaceMix), 42.}, {U(uSpaceOutput), .5}}},
  {"Lo-fi clock nebula", {{U(uSpaceReplace), 26.}, {U(uSpaceBrightness), 34.}, {U(uSpaceDetune), 62.},
    {U(uSpaceSize), 70.}, {U(uSpaceResolution), 28.}, {U(uSpaceMix), 40.}, {U(uSpaceOutput), .5}}},
  {"Still glass cathedral", {{U(uSpaceReplace), 32.}, {U(uSpaceBrightness), 68.}, {U(uSpaceDetune), 0.}, {U(uSpaceSize), 84.},
    {U(uSpaceMix), 32.}}},
  {"Compact dark aura", {{U(uSpaceReplace), 60.}, {U(uSpaceBrightness), 30.}, {U(uSpaceDetune), 52.}, {U(uSpaceSize), 26.},
    {U(uSpaceResolution), 70.}, {U(uSpaceMix), 34.}}},
  {"Singing space lead", {{U(uSpaceReplace), 18.}, {U(uSpaceBrightness), 58.}, {U(uSpaceDetune), 32.},
    {U(uSpaceSize), 82.}, {U(uReverbDuck), 55.}, {U(uSpaceMix), 38.}}},
  {"Ducked starry cavern", {{U(uSpaceReplace), 12.}, {U(uSpaceBrightness), 72.}, {U(uSpaceDetune), 46.},
    {U(uSpaceSize), 94.}, {U(uSpaceResolution), 88.}, {U(uReverbDuck), 65.}, {U(uSpaceMix), 48.}, {U(uSpaceOutput), .5}}},
};
// Lead with practical ambience, then demonstrate distinct mode behavior: feedback-
// damped Virgo versus clear Lyra, Centaurus versus slower Sagittarius build-up,
// and Great Annihilator echo diffusion. Decay length alone does not imply overlap.
// Cosmic Echo recipes use NAM Grid units, not normalized Valhalla preset fields.
// High Warp/Density follows Valhalla's published Controls/Modes guides:
// https://valhalladsp.com/2020/05/06/valhallasupermassive-the-controls/
// https://valhalladsp.com/2020/05/07/valhallasupermassive-the-modes/
// Velvet constellation and Dark orbit adapt the high-Warp, dense, modulated
// character of the author's own The Beauty / Dark Pleiades presets. Pleiades
// is not implemented here; these are independent Gemini/Aurora recipes.
inline const Preset cosmic[]{
  {"Velvet tracking room", {{U(uCosmicStyle), 10.}, {U(uCosmicTime), 100.}, {U(uCosmicWarp), 60.}, {U(uCosmicFeedback), 70.}, {U(uCosmicDensity), 85.}, {U(uCosmicTone), 6200.}, {U(uCosmicMotion), 8.}, {U(uCosmicMix), 17.}}},
  {"Tile room", {{U(uCosmicStyle), 10.}, {U(uCosmicTime), 45.}, {U(uCosmicWarp), 83.}, {U(uCosmicFeedback), 30.}, {U(uCosmicDensity), 75.}, {U(uCosmicTone), 11000.}, {U(uCosmicMotion), 0.}, {U(uCosmicMix), 18.}}},
  {"Solstice afterglow", {{U(uCosmicStyle), 11.}, {U(uCosmicTime), 145.}, {U(uCosmicWarp), 75.}, {U(uCosmicFeedback), 76.}, {U(uCosmicDensity), 90.}, {U(uCosmicTone), 7800.}, {U(uCosmicMotion), 23.}, {U(uCosmicMix), 22.}}},
  {"Close studio room", {{U(uCosmicStyle), 6.}, {U(uCosmicTime), 22.}, {U(uCosmicWarp), 45.}, {U(uCosmicFeedback), 57.}, {U(uCosmicDensity), 92.}, {U(uCosmicTone), 7400.}, {U(uCosmicMotion), 0.}, {U(uCosmicMix), 17.}}},
  {"Aurora studio hall", {{U(uCosmicStyle), 6.}, {U(uCosmicTime), 104.}, {U(uCosmicWarp), 72.}, {U(uCosmicFeedback), 81.}, {U(uCosmicDensity), 88.}, {U(uCosmicTone), 8000.}, {U(uCosmicMotion), 20.}, {U(uCosmicMix), 20.}}},
  {"Deep field", {{U(uCosmicStyle), 8.}, {U(uCosmicTime), 385.}, {U(uCosmicWarp), 15.}, {U(uCosmicFeedback), 88.}, {U(uCosmicDensity), 94.}, {U(uCosmicTone), 4400.}, {U(uCosmicMotion), 24.}, {U(uCosmicMix), 24.}}},
  {"Flooded nave", {{U(uCosmicStyle), 12.}, {U(uCosmicTime), 309.}, {U(uCosmicWarp), 86.}, {U(uCosmicFeedback), 65.3}, {U(uCosmicDensity), 67.5}, {U(uCosmicTone), 9000.}, {U(uCosmicMotion), 16.9}, {U(uCosmicMix), 39.4}}},
  {"Compact Gemini room", {{U(uCosmicStyle), 0.}, {U(uCosmicTime), 80.}, {U(uCosmicWarp), 65.}, {U(uCosmicFeedback), 38.}, {U(uCosmicDensity), 100.}, {U(uCosmicTone), 7500.}, {U(uCosmicMotion), 8.}, {U(uCosmicMix), 14.}}},
  {"Photon lead plate", {{U(uCosmicStyle), 9.}, {U(uCosmicTime), 100.}, {U(uCosmicWarp), 70.}, {U(uCosmicFeedback), 65.}, {U(uCosmicDensity), 90.}, {U(uCosmicTone), 9000.}, {U(uCosmicMotion), 10.}, {U(uCosmicMix), 18.}}},
  // Imported verbatim from the author's Aurora Hall Medium user preset.
  {"Aurora Hall Medium", {{U(uCosmicStyle), 6.0}, {U(uCosmicTime), 223.79993441233353}, {U(uCosmicWarp), 92.53975891179422}, {U(uCosmicFeedback), 53.12700236474072}, {U(uCosmicDensity), 50.26504676358348}, {U(uCosmicTone), 5820.088880230463}, {U(uCosmicMotion), 16.963387498747824}, {U(uCosmicMix), 18.899712527662025}}},
  {"Pointillist echoes", {{U(uCosmicStyle), 2.}, {U(uCosmicTime), 280.}, {U(uCosmicWarp), 12.}, {U(uCosmicFeedback), 48.}, {U(uCosmicDensity), 20.}, {U(uCosmicTone), 4500.}, {U(uCosmicMotion), 5.}, {U(uCosmicMix), 24.}}},
  {"Clear distant repeats", {{U(uCosmicStyle), 5.}, {U(uCosmicTime), 600.}, {U(uCosmicWarp), 0.}, {U(uCosmicFeedback), 45.}, {U(uCosmicDensity), 0.}, {U(uCosmicTone), 7000.}, {U(uCosmicMotion), 0.}, {U(uCosmicMix), 22.}}},
  {"Stereo echo groups", {{U(uCosmicStyle), 7.}, {U(uCosmicTime), 500.}, {U(uCosmicWarp), 0.}, {U(uCosmicDensity), 15.}, {U(uCosmicTone), 6500.}, {U(uCosmicMotion), 5.}, {U(uCosmicMix), 25.}}},
  {"Diffusing echo trail", {{U(uCosmicStyle), 4.}, {U(uCosmicTime), 250.}, {U(uCosmicWarp), 35.}, {U(uCosmicFeedback), 35.}, {U(uCosmicDensity), 60.}, {U(uCosmicTone), 6000.}, {U(uCosmicMotion), 10.}, {U(uCosmicMix), 22.}}},
  {"Enveloping swells", {{U(uCosmicStyle), 3.}, {U(uCosmicTime), 450.}, {U(uCosmicWarp), 72.}, {U(uCosmicFeedback), 72.}, {U(uCosmicDensity), 95.}, {U(uCosmicTone), 5000.}, {U(uCosmicMotion), 25.}, {U(uCosmicMix), 30.}}},
  {"Slow swell", {{U(uCosmicStyle), 1.}, {U(uCosmicTime), 400.}, {U(uCosmicMix), 25.}}},
};

inline const Preset chorus[]{
  // Slow and shallow: felt more than heard on clean rhythm parts.
  {"Subtle clean width", {{U(uModRate), .6}, {U(uModDepth), 20.}, {U(uChorusSpread), 80.}, {U(uModMix), 25.}}},
  {"Lush 80s chorus", {{U(uChorusVoices), 1.}, {U(uModRate), .8}, {U(uModDepth), 55.}, {U(uModMix), 50.}}},
  // A deep, single-voice pedal chorus with the depth near maximum.
  {"Deep watery chorus", {{U(uModRate), 1.1}, {U(uModDepth), 75.}, {U(uModCharacter), 20.}, {U(uChorusSpread), 50.},
    {U(uModMix), 50.}}},
  {"Space for synth bass", {{U(uModRate), .31}, {U(uModDepth), 23}, {U(uChorusSpread), 20}, {U(uModMix), 24}}},
  {"Stereo ensemble keys", {{U(uChorusVoices), 1}, {U(uModRate), .40}, {U(uModDepth), 42}, {U(uChorusSpread), 92},
    {U(uModMix), 36}}},
  {"Bright clean rhythm", {{U(uModRate), 1.05}, {U(uModDepth), 26}, {U(uModCharacter), 64}, {U(uChorusSpread), 64},
    {U(uModMix), 27}}},
  {"Slow tape-like chorus", {{U(uModRate), .20}, {U(uModDepth), 36}, {U(uModCharacter), 22}, {U(uChorusSpread), 42},
    {U(uModMix), 31}}},
  {"Fast mono shimmer", {{U(uModRate), 2.7}, {U(uModDepth), 21}, {U(uChorusSpread), 0}, {U(uModMix), 22}}},
};
inline const Preset juno[]{
  {"Wide two voices", {{U(uJunoMode), 1.}, {U(uJunoWidth), 100.}, {U(uJunoMix), 45.}}},
  {"Mode II sweep", {{U(uJunoMode), 2.}, {U(uJunoMix), 50.}}},
  {"Fast vintage shimmer", {{U(uJunoMode), 3.}, {U(uJunoMix), 50.}}},
  {"Subtle Mode I guitar", {{U(uJunoMode), 0}, {U(uJunoWidth), 65}, {U(uJunoMix), 23}}},
  {"Wide slow strings", {{U(uJunoMode), 0.}, {U(uJunoWidth), 96.}, {U(uJunoBrightness), 55.}, {U(uJunoMix), 65.}}},
  {"Narrow Mode II", {{U(uJunoMode), 2}, {U(uJunoWidth), 16}, {U(uJunoMix), 37}}},
  {"Fast layer in parallel", {{U(uJunoMode), 3.}, {U(uJunoBrightness), 50.}, {U(uJunoMix), 27.}}},
  {"Slow chorus for bass", {{U(uJunoMode), 0.}, {U(uJunoWidth), 25.}, {U(uJunoBrightness), 35.}, {U(uJunoMix), 18.}}},
};
inline const Preset flanger[]{
  {"Slow jet sweep", {{U(uModRate), .12}, {U(uModDepth), 75.}, {U(uModFeedback), 55.}, {U(uModMix), 45.}}},
  {"Light comb motion", {{U(uModRate), .4}, {U(uModDepth), 30.}, {U(uModFeedback), 15.}, {U(uFlangerDelay), 5.}, {U(uModMix), 30.}}},
  // Depth at zero parks the comb, like a flanger's filter-matrix setting.
  {"Parked metallic comb", {{U(uModDepth), 0.}, {U(uModFeedback), 60.}, {U(uFlangerDelay), 6.}, {U(uModMix), 50.}}},
  {"Deep jet sweep", {{U(uFlangerMode), 1.}, {U(uModRate), .18}, {U(uModDepth), 90.}, {U(uModFeedback), 68.}, {U(uModCharacter), 20.}, {U(uFlangerDelay), 4.}, {U(uModMix), 50.}}},
  {"Hollow jet sweep", {{U(uFlangerMode), 2.}, {U(uModRate), .24}, {U(uModDepth), 85.}, {U(uModFeedback), 62.}, {U(uModCharacter), 35.}, {U(uFlangerDelay), 3.5}, {U(uModMix), 50.}}},
  {"Short flange for keys", {{U(uModRate), .24}, {U(uModDepth), 24}, {U(uModFeedback), 32}, {U(uFlangerDelay), 3.2},
    {U(uModMix), 25}}},
  {"Slow bass comb", {{U(uModRate), .13}, {U(uModDepth), 36}, {U(uModFeedback), 48}, {U(uFlangerDelay), 3.8},
    {U(uModMix), 21}}},
  {"Wide metallic motion", {{U(uFlangerMode), 1.}, {U(uModRate), .35}, {U(uModDepth), 55.}, {U(uModFeedback), 63.},
    {U(uModSpread), 68.}, {U(uFlangerDelay), 5.5}, {U(uModMix), 39.}}},
};
inline const Preset phaser[]{
  // Four stages, no feedback and a slow rate: the subtle vintage script-pedal sweep.
  {"Slow vintage phase", {{U(uPhaserStages), 0.}, {U(uModRate), .3}, {U(uModDepth), 55.}, {U(uModFeedback), 0.}, {U(uModMix), 50.}}},
  {"Deep stereo phase", {{U(uPhaserStages), 3.}, {U(uModRate), .18}, {U(uModDepth), 75.}, {U(uModFeedback), 35.}, {U(uModSpread), 70.}, {U(uModMix), 50.}}},
  // Four stages with strong feedback: the vocal "color" setting of vintage phasers.
  {"Resonant vintage phase", {{U(uPhaserStages), 0.}, {U(uModRate), .5}, {U(uModDepth), 70.}, {U(uModFeedback), 60.},
    {U(uModCharacter), 30.}, {U(uModMix), 50.}}},
  {"Four-stage funk", {{U(uPhaserStages), 0}, {U(uModRate), 1.1}, {U(uModDepth), 54}, {U(uModFeedback), 25},
    {U(uModMix), 42}}},
  {"Low depth bass swirl", {{U(uPhaserStages), 0}, {U(uModRate), .29}, {U(uModDepth), 26}, {U(uModFeedback), 24},
    {U(uModMix), 29}}},
  {"Wide pad phase", {{U(uPhaserStages), 2}, {U(uModRate), .18}, {U(uModDepth), 49}, {U(uModFeedback), 36},
    {U(uModSpread), 74}, {U(uModMix), 41}}},
  {"Quick muted sweep", {{U(uPhaserStages), 1}, {U(uModRate), 2.1}, {U(uModDepth), 48}, {U(uModFeedback), 33},
    {U(uModMix), 33}}},
  {"Soft slow Rhodes", {{U(uPhaserStages), 0}, {U(uModRate), .36}, {U(uModDepth), 40}, {U(uModFeedback), 18},
    {U(uModSpread), 28}, {U(uModMix), 32}}},
};
inline const Preset tremolo[]{
  {"Amp tremolo", {{U(uModRate), 4.5}, {U(uModDepth), 45.}}},
  {"Hard eighth-note chop", {{U(uTempoSync), 1.}, {U(uTempoDivision), 3.}, {U(uModDepth), 100.}, {U(uModCharacter), 100.}}},
  // Opposite left/right phase turns the tremolo into a panner on a stereo rig.
  {"Stereo auto-pan", {{U(uModRate), 1.2}, {U(uModDepth), 80.}, {U(uModSpread), 100.}}},
  {"Vintage optical pulse", {{U(uTremoloMode), 1.}, {U(uModRate), 4.2}, {U(uModDepth), 65.}, {U(uModCharacter), 45.}}},
  {"Square chopper", {{U(uTremoloMode), 3.}, {U(uModRate), 6.5}, {U(uModDepth), 95.}, {U(uModCharacter), 80.}}},
  {"Soft sixteenth pulse", {{U(uTempoSync), 1}, {U(uTempoDivision), 1}, {U(uModDepth), 42}, {U(uModCharacter), 30},
    {U(uTremoloMode), 0}}},
  {"Slow stereo drift", {{U(uModRate), .4}, {U(uModDepth), 40}, {U(uModSpread), 100}, {U(uTremoloMode), 1}}},
  {"Triplet synth gate", {{U(uTempoSync), 1.}, {U(uTempoDivision), 2.}, {U(uModDepth), 84.}, {U(uModCharacter), 85.},
    {U(uTremoloMode), 3.}}},
  {"Saw-ramp synth pulse", {{U(uTempoSync), 1.}, {U(uTempoDivision), 3.}, {U(uModDepth), 75.}, {U(uModCharacter), 80.},
    {U(uTremoloMode), 2.}}},
};
// Early-1960s split-band amp tremolos filter bands near 150 and 650 Hz at about 5-7 Hz;
// one split near their geometric middle gives the same bass/treble alternation.
inline const Preset harmonicTremolo[]{
  {"Brown-panel amp", {{U(uModRate), 5.5}, {U(uModDepth), 60.}, {U(uModCharacter), 15.}, {U(uHarmonicCrossover), 400.}}},
  {"Slow swirl", {{U(uModRate), 1.8}, {U(uModDepth), 75.}, {U(uModCharacter), 0.}, {U(uHarmonicCrossover), 900.}, {U(uModSpread), 50.}}},
  {"Synced throb", {{U(uTempoSync), 1.}, {U(uTempoDivision), 3.}, {U(uModDepth), 85.}, {U(uModCharacter), 60.}, {U(uHarmonicCrossover), 500.}}},
  {"Subtle shimmer", {{U(uModRate), 7.}, {U(uModDepth), 30.}, {U(uModCharacter), 0.}, {U(uHarmonicCrossover), 1200.}}},
  {"Slow stereo pad", {{U(uModRate), 0.32}, {U(uModDepth), 46.}, {U(uModSpread), 85.},
    {U(uHarmonicCrossover), 740.}, {U(uModMix), 75.}}},
  {"Brownface 6G9 swirl", {{U(uHarmonicTremMode), 1.}, {U(uModRate), 4.8}, {U(uModDepth), 75.}, {U(uModCharacter), 20.}, {U(uHarmonicCrossover), 500.}, {U(uModMix), 100.}}},
  {"Warm wobbling keys", {{U(uHarmonicCrossover), 450}, {U(uModRate), .38}, {U(uModDepth), 43}, {U(uModSpread), 45},
    {U(uModMix), 72}}},
  {"Fast paired bands", {{U(uHarmonicCrossover), 1050}, {U(uModRate), 4.6}, {U(uModDepth), 54}, {U(uModMix), 63}}},
};
inline const Preset vibrato[]{
  {"Seasick warble", {{U(uModRate), .8}, {U(uModDepth), 45.}}},
  // Vibrato that develops over each phrase, like a held finger vibrato.
  {"Delayed lead vibrato", {{U(uModRate), 5.5}, {U(uModDepth), 18.}, {U(uVibratoRise), 700.}}},
  // Pitch-vibrato amps of the late 1950s ran near 6 Hz with an uneven, warm sweep.
  {"Vintage amp vibrato", {{U(uModRate), 6.}, {U(uModDepth), 25.}, {U(uModCharacter), 40.}}},
  {"Slow tape drift", {{U(uModRate), .35}, {U(uModDepth), 20.}, {U(uModCharacter), 80.}}},
  {"Legato rise shimmer", {{U(uVibratoRetrigger), 1.}, {U(uModRate), 5.2}, {U(uModDepth), 22.}, {U(uVibratoRise), 500.}}},
  {"Narrow finger vibrato", {{U(uModRate), 4.2}, {U(uModDepth), 12}, {U(uVibratoRise), 170}}},
  {"Slow pad wander", {{U(uModRate), .44}, {U(uModDepth), 30}, {U(uModCharacter), 23}}},
  {"Synced synth wobble", {{U(uTempoSync), 1.}, {U(uTempoDivision), 2.}, {U(uModDepth), 24.}, {U(uModCharacter), 70.}}},
};
inline const Preset vibe[]{
  {"Vibrato mode swirl", {{U(uVibeMode), 1.}, {U(uModRate), 4.5}, {U(uModDepth), 40.}, {U(uModCharacter), 50.}, {U(uModMix), 100.}}},
  {"Fast chorus churn", {{U(uModRate), 5.}, {U(uModDepth), 55.}, {U(uModCharacter), 35.}, {U(uModMix), 50.}}},
  {"Shin-ei 68 chorus", {{U(uVibeVoicing), 1.}, {U(uVibeMode), 0.}, {U(uModRate), 1.6}, {U(uModDepth), 75.}, {U(uModCharacter), 55.}, {U(uVibeSpread), 75.}, {U(uModMix), 75.}}},
  {"Throaty clean swirl", {{U(uVibeMode), 0}, {U(uModRate), .68}, {U(uModDepth), 35}, {U(uModMix), 49}}},
  {"Slow warm swirl", {{U(uVibeMode), 0.}, {U(uModRate), .34}, {U(uModDepth), 53.}, {U(uModCharacter), 22.}, {U(uVibeSpread), 65.},
    {U(uModMix), 58.}}},
  {"Tight vintage pulse", {{U(uVibeMode), 0}, {U(uVibeVoicing), 1}, {U(uModRate), 2.4}, {U(uModDepth), 48},
    {U(uModMix), 57}}},
  {"Dry-first keys swirl", {{U(uVibeMode), 0.}, {U(uModRate), 1.12}, {U(uModDepth), 46.}, {U(uModCharacter), 34.}, {U(uVibeSpread), 85.},
    {U(uModMix), 33.}}},
  {"Fast wet vibrato", {{U(uVibeVoicing), 1.}, {U(uVibeMode), 1.}, {U(uModRate), 3.8}, {U(uModDepth), 39.}, {U(uModMix), 100.}}},
};
// Leslie speeds: about 0.8 Hz chorale and 6.7 Hz tremolo for the horn.
inline const Preset rotary[]{
  {"Slow chorale", {{U(uRotarySpeed), 0.}, {U(uRotarySlow), .8}, {U(uRotaryDrive), 1.}, {U(uRotarySpread), 60.}, {U(uRotaryWetOutput), 1.}}},
  {"Fast tremolo", {{U(uRotarySpeed), 1.}, {U(uRotaryFast), 6.7}, {U(uRotaryDrive), 3.}, {U(uRotaryAccel), 1.5}, {U(uRotaryWetOutput), -1.}}},
  {"Overdriven cabinet", {{U(uRotarySpeed), 1.}, {U(uRotaryFast), 6.}, {U(uRotaryDrive), 9.}, {U(uRotaryAccel), 1.2},
    {U(uRotarySpread), 90.}, {U(uRotaryWetOutput), -6.5}}},
  // Guitar rotary cabinets turn only a drum rotor; the drum runs at 73% of Fast rate, so about 6 Hz.
  {"Drum rotor only", {{U(uRotarySpeed), 1.}, {U(uRotaryFast), 8.5}, {U(uRotaryDrive), 3.}, {U(uRotaryBalance), -100.},
    {U(uRotarySpread), 70.}, {U(uRotaryWetOutput), -.5}}},
  {"Slow guitar rotor", {{U(uRotarySpeed), 0}, {U(uRotarySlow), .65}, {U(uRotaryBalance), -14}, {U(uRotarySpread), 54},
    {U(uRotaryMix), 73}, {U(uRotaryWetOutput), 3.}}},
  {"Bass rotor shadow", {{U(uRotarySpeed), 0}, {U(uRotarySlow), .48}, {U(uRotaryBalance), -62}, {U(uRotaryDrive), 2},
    {U(uRotarySpread), 38}, {U(uRotaryMix), 56}, {U(uRotaryWetOutput), 3.5}}},
  {"Bright organ horn", {{U(uRotarySpeed), 1.}, {U(uRotaryFast), 7.6}, {U(uRotaryAccel), .65}, {U(uRotaryBalance), 55.},
    {U(uRotaryDrive), 4.5}, {U(uRotarySpread), 85.}, {U(uRotaryWetOutput), -2.5}}},
  {"Parallel rotating lead", {{U(uRotarySpeed), 1}, {U(uRotaryFast), 5.9}, {U(uRotaryBalance), 35}, {U(uRotaryDrive), 1.5},
    {U(uRotaryMix), 46}, {U(uRotaryWetOutput), 4.}}},
};

// Insertion already supplies a modest fifth harmony. These add distinct roles.
inline const Preset pitchShift[]{
  {"Fifth underneath", {{U(uPitchInterval), -7.}, {U(uPitchTone), 4200.}, {U(uPitchMix), 26.}}},
  {"Shifted fifth only", {{U(uPitchInterval), 7.}, {U(uPitchTone), 10000.}, {U(uPitchMix), 100.}}},
  {"Octave above", {{U(uPitchInterval), 12.}, {U(uPitchTone), 9000.}, {U(uPitchMix), 22.}}},
  {"Octave below", {{U(uPitchInterval), -12.}, {U(uPitchTone), 7000.}, {U(uPitchMix), 30.}}},
  {"Subtle detuned blend", {{U(uPitchInterval), 0.}, {U(uPitchFine), 8.}, {U(uPitchTone), 12000.}, {U(uPitchMix), 20.}}},
  {"Tight riff octave down", {{U(uPitchMode), 1.}, {U(uPitchInterval), -12.}, {U(uPitchTone), 8500.}, {U(uPitchMix), 40.}}},
  {"Smooth poly fifth", {{U(uPitchMode), 2.}, {U(uPitchInterval), 7.}, {U(uPitchTone), 9000.}, {U(uPitchMix), 32.}}},
  {"Smooth octave-up synth pad", {{U(uPitchMode), 2.}, {U(uPitchInterval), 12.}, {U(uPitchTone), 8500.}, {U(uPitchMix), 28.}}},
};
inline const Preset octaver[]{
  {"Octave-down blend", {{U(uOctDry), 100.}, {U(uOctSub), 85.}, {U(uOctSub2), 0.}, {U(uOctTone), 800.}, {U(uOctOutput), -3.}}},
  {"Synth bass", {{U(uOctDry), 0.}, {U(uOctSub), 100.}, {U(uOctSub2), 0.}, {U(uOctTone), 600.}, {U(uOctOutput), -.5}}},
  // Dry, one and two octaves down together, as on two-octave pedals.
  {"Two-octave blend", {{U(uOctDry), 100.}, {U(uOctSub), 60.}, {U(uOctSub2), 45.}, {U(uOctTone), 1000.}, {U(uOctOutput), -2.}}},
  {"Sub under a synth lead", {{U(uOctDry), 88.}, {U(uOctSub), 32.}, {U(uOctTone), 620.}, {U(uOctTrackingFilter), 700.}}},
  {"Dark -2 octave", {{U(uOctDry), 25.}, {U(uOctSub), 27.}, {U(uOctSub2), 53.}, {U(uOctTone), 330.}, {U(uOctTrackingFilter), 220.}, {U(uOctOutput), 2.}}},
  {"Clean low string lift", {{U(uOctDry), 100}, {U(uOctSub), 27}, {U(uOctTone), 1300}, {U(uOctOutput), -1}}},
  {"Upper sub foundation", {{U(uOctDry), 55}, {U(uOctSub), 65}, {U(uOctSub2), 15}, {U(uOctTone), 1650},
    {U(uOctOutput), -2.5}}},
  {"Dryless round synth sub", {{U(uOctDry), 0}, {U(uOctSub), 70}, {U(uOctTone), 410}, {U(uOctOutput), -1.5}}},
};
inline const Preset doubler[]{
  {"Wide loose double", {{U(uDoubleDetune), 10.}, {U(uDoubleDelay), 22.}, {U(uDoubleHumanize), 40.}, {U(uDoubleHighCut), 7000.}, {U(uDoubleMix), 32.}, {U(uDoubleOutput), 2.5}}},
  {"Tight rhythm double", {{U(uDoubleDetune), 4.}, {U(uDoubleDelay), 9.}, {U(uDoubleHumanize), 20.}, {U(uDoubleMix), 30.}, {U(uDoubleOutput), 3.}}},
  {"Thick lead double", {{U(uDoubleDetune), 15.}, {U(uDoubleDelay), 18.}, {U(uDoubleHumanize), 60.}, {U(uDoubleHighCut), 9000.},
    {U(uDoubleMix), 40.}, {U(uDoubleOutput), 3.}}},
  {"Small stereo keyboard double", {{U(uDoubleDelay), 8}, {U(uDoubleDetune), 4}, {U(uDoubleHumanize), 20},
    {U(uDoubleHighCut), 9000}, {U(uDoubleMix), 22}}},
  {"Ambient pad spread", {{U(uDoubleDelay), 20}, {U(uDoubleDetune), 8}, {U(uDoubleHumanize), 75}, {U(uDoubleHighCut), 6600},
    {U(uDoubleMix), 44}}},
  {"Dark vocal-like double", {{U(uDoubleDelay), 18}, {U(uDoubleDetune), 6}, {U(uDoubleHumanize), 45},
    {U(uDoubleHighCut), 3900}, {U(uDoubleMix), 34}}},
  {"Nearly mono rhythm layer", {{U(uDoubleDelay), 5}, {U(uDoubleDetune), 2}, {U(uDoubleHumanize), 18},
    {U(uDoubleSpread), 20}, {U(uDoubleMix), 31}}},
  {"Loose detuned wall", {{U(uDoubleDelay), 25}, {U(uDoubleDetune), 13}, {U(uDoubleHumanize), 82}, {U(uDoubleSpread), 95},
    {U(uDoubleMix), 38}}},
};
inline const Preset freeze[]{
  {"Smooth held chord", {{U(uFreezeWindow), 560}, {U(uFreezeFade), 60}, {U(uFreezeTone), 5600}, {U(uFreezeAttack), 230},
    {U(uFreezeRelease), 650}, {U(uFreezeMix), 48}}},
  {"Short tonal capture", {{U(uFreezeWindow), 85}, {U(uFreezeFade), 18}, {U(uFreezeTone), 4900}, {U(uFreezeAttack), 35},
    {U(uFreezeRelease), 220}, {U(uFreezeMix), 42}}},
  {"Dark drone hold", {{U(uFreezeWindow), 750}, {U(uFreezeFade), 82}, {U(uFreezeTone), 2200}, {U(uFreezeAttack), 340},
    {U(uFreezeRelease), 920}, {U(uFreezeMix), 55}}},
  {"Long phrase hold", {{U(uFreezeWindow), 1700}, {U(uFreezeFade), 92}, {U(uFreezeTone), 7500}, {U(uFreezeAttack), 90},
    {U(uFreezeRelease), 540}, {U(uFreezeMix), 38}}},
  {"Fast chord pickup", {{U(uFreezeWindow), 310}, {U(uFreezeFade), 33}, {U(uFreezeTone), 6500}, {U(uFreezeAttack), 14},
    {U(uFreezeRelease), 110}, {U(uFreezeMix), 45}}},
  {"Quiet sustain bed", {{U(uFreezeWindow), 660}, {U(uFreezeFade), 75}, {U(uFreezeTone), 4000}, {U(uFreezeAttack), 400},
    {U(uFreezeRelease), 875}, {U(uFreezeMix), 23}}},
  {"Bright synth texture hold", {{U(uFreezeWindow), 240}, {U(uFreezeFade), 36}, {U(uFreezeTone), 9600},
    {U(uFreezeAttack), 125}, {U(uFreezeRelease), 380}, {U(uFreezeMix), 44}}},
  {"Long fade texture", {{U(uFreezeWindow), 1300}, {U(uFreezeFade), 90}, {U(uFreezeTone), 5100}, {U(uFreezeAttack), 730},
    {U(uFreezeRelease), 1500}, {U(uFreezeMix), 59}}},
};
inline const Preset stutter[]{
  {"Sixteenth-note chops", {{U(uTempoSync), 1.}, {U(uTempoDivision), 1.}, {U(uStutterDuty), 40.}, {U(uStutterFade), 3.}, {U(uStutterMix), 75.}}},
  {"Eighth-note gate", {{U(uTempoSync), 1.}, {U(uTempoDivision), 3.}, {U(uStutterDuty), 50.}, {U(uStutterFade), 2.}, {U(uStutterMix), 100.}}},
  {"Triplet chop", {{U(uTempoSync), 1.}, {U(uTempoDivision), 2.}, {U(uStutterDuty), 65.}, {U(uStutterFade), 3.}, {U(uStutterMix), 100.}}},
  {"Micro-stutter glitch", {{U(uTempoSync), 0.}, {U(uStutterTime), 26.}, {U(uStutterDuty), 55.}, {U(uStutterFade), 2.},
    {U(uStutterMix), 70.}}},
  {"Subtle quarter-note gaps", {{U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uStutterDuty), 76}, {U(uStutterFade), 20},
    {U(uStutterMix), 38}}},
  {"Soft eighth-note flutter", {{U(uTempoSync), 1}, {U(uTempoDivision), 3}, {U(uStutterDuty), 58}, {U(uStutterFade), 18},
    {U(uStutterMix), 50}}},
  {"Dotted swing chops", {{U(uTempoSync), 1}, {U(uTempoDivision), 4}, {U(uStutterDuty), 29}, {U(uStutterFade), 9},
    {U(uStutterMix), 68}}},
  {"Triplet texture in parallel", {{U(uTempoSync), 1}, {U(uTempoDivision), 2}, {U(uStutterDuty), 71}, {U(uStutterFade), 17},
    {U(uStutterMix), 34}}},
};
// Ring Modulator: Depth 50% with the Square carrier switches the gain between 0 and 1, a hard
// tremolo; carriers below about 50 Hz roughen the note, higher ones turn chords into bells.
// Output makes up the level the sidebands lose, matching bypass.
inline const Preset ringMod[]{
  {"Square chopper", {{U(uRingShape), 2.}, {U(uRingFrequency), 6.}, {U(uRingDepth), 50.}, {U(uRingTone), 20000.}, {U(uRingMix), 100.}, {U(uRingOutput), 3.}}},
  {"Robot growl", {{U(uRingFrequency), 30.}, {U(uRingDepth), 100.}, {U(uRingTone), 5000.}, {U(uRingMix), 55.}, {U(uRingOutput), 4.5}}},
  {"Metallic bells", {{U(uRingFrequency), 660.}, {U(uRingDepth), 100.}, {U(uRingTone), 5000.}, {U(uRingMix), 35.}, {U(uRingOutput), 3.}}},
  // The LFO sweeps the carrier up and down: the swooping, sci-fi ring modulator sound.
  {"Sci-fi sweep", {{U(uRingFrequency), 300.}, {U(uRingLfoRate), .6}, {U(uRingSweep), 60.}, {U(uRingTone), 6000.}, {U(uRingMix), 50.}, {U(uRingOutput), 4.5}}},
  {"Synced warble", {{U(uTempoSync), 1.}, {U(uTempoDivision), 5.}, {U(uRingFrequency), 180.}, {U(uRingSweep), 35.},
    {U(uRingTone), 5000.}, {U(uRingMix), 45.}, {U(uRingOutput), 4.}}},
  {"Low tremolo-like movement", {{U(uRingShape), 0}, {U(uRingFrequency), 3}, {U(uRingDepth), 65}, {U(uRingTone), 6200},
    {U(uRingMix), 30}}},
  {"Dissonant synth harmony", {{U(uRingShape), 0}, {U(uRingFrequency), 92}, {U(uRingDepth), 74}, {U(uRingTone), 5900},
    {U(uRingMix), 34}}},
  {"Shortwave percussion", {{U(uRingShape), 1}, {U(uRingFrequency), 315}, {U(uRingDepth), 73}, {U(uRingTone), 3900},
    {U(uRingMix), 36}}},
};
inline const Preset crusher[]{
  {"Low-bit guitar", {{U(uCrushMode), 1.}, {U(uCrushDrive), 6.}, {U(uCrushBits), 3.},
    {U(uCrushRate), 12000.}, {U(uCrushTone), 5000.}, {U(uCrushMix), 65.}}},
  {"Vintage DAC", {{U(uCrushMode), 2.}, {U(uCrushDrive), 3.}, {U(uCrushBits), 8.},
    {U(uCrushRate), 22050.}, {U(uCrushTone), 7500.}, {U(uCrushMix), 100.}}},
  {"Broken small sampler", {{U(uCrushBits), 6.}, {U(uCrushRate), 6000.}, {U(uCrushTone), 3500.}, {U(uCrushMix), 65.}}},
  // 12 bits at 26.04 kHz, the format of classic 1980s sampling drum machines.
  {"12-bit sampler", {{U(uCrushBits), 12.}, {U(uCrushRate), 26040.}, {U(uCrushTone), 12000.}, {U(uCrushMix), 100.}}},
  {"Warm 12-bit keys", {{U(uCrushMode), 0}, {U(uCrushBits), 12}, {U(uCrushDrive), 6}, {U(uCrushRate), 22050},
    {U(uCrushTone), 5600}, {U(uCrushMix), 65}}},
  {"Glass sampler top", {{U(uCrushMode), 0}, {U(uCrushBits), 9}, {U(uCrushRate), 28000}, {U(uCrushTone), 11800},
    {U(uCrushMix), 54}}},
  {"Dull drum-machine grit", {{U(uCrushMode), 1}, {U(uCrushBits), 7}, {U(uCrushRate), 10000}, {U(uCrushTone), 4800},
    {U(uCrushMix), 43}}},
  {"Faint digital residue", {{U(uCrushMode), 0}, {U(uCrushBits), 10}, {U(uCrushRate), 14700}, {U(uCrushTone), 8200},
    {U(uCrushMix), 20}}},
};
// The LoFi Tape Machine guide's starting points.
inline const Preset lofi[]{
  {"Subtle drift", {{U(uLoFiSpeed), 15.}, {U(uLoFiWow), 10.}, {U(uLoFiFlutter), 5.}, {U(uLoFiNoise), 0.}, {U(uLoFiWear), 10.}}},
  {"Worn cassette", {{U(uLoFiSpeed), 3.75}, {U(uLoFiWow), 35.}, {U(uLoFiFlutter), 25.}, {U(uLoFiNoise), 20.}, {U(uLoFiWear), 50.}, {U(uLoFiDrive), 5.}, {U(uLoFiOutput), -1.7}}},
  {"Damaged tape", {{U(uLoFiSpeed), 1.875}, {U(uLoFiWow), 70.}, {U(uLoFiFlutter), 60.}, {U(uLoFiNoise), 35.}, {U(uLoFiWear), 90.}, {U(uLoFiDrive), 8.}, {U(uLoFiOutput), -2.}}},
  {"Clean reel colour", {{U(uLoFiSpeed), 30.}, {U(uLoFiWow), 4.}, {U(uLoFiFlutter), 6.},
    {U(uLoFiNoise), 0.}, {U(uLoFiWear), 3.}, {U(uLoFiDrive), 7.}, {U(uLoFiOutput), -2.6}}},
  {"Cassette double", {{U(uLoFiSpeed), 3.75}, {U(uLoFiWow), 52.}, {U(uLoFiFlutter), 19.},
    {U(uLoFiNoise), 0.}, {U(uLoFiWear), 27.}, {U(uLoFiDrive), 3.}, {U(uLoFiMix), 40.}, {U(uLoFiOutput), 3.}}},
  {"Driven bedroom reel", {{U(uLoFiSpeed), 7.5}, {U(uLoFiWow), 28.}, {U(uLoFiFlutter), 42.},
    {U(uLoFiNoise), 10.}, {U(uLoFiWear), 34.}, {U(uLoFiDrive), 14.}, {U(uLoFiMix), 75.}, {U(uLoFiOutput), -1.7}}},
  {"Soft mono-key wobble", {{U(uLoFiSpeed), 7.5}, {U(uLoFiWow), 24}, {U(uLoFiFlutter), 10}, {U(uLoFiNoise), 0},
    {U(uLoFiWear), 12}, {U(uLoFiDrive), 2}, {U(uLoFiMix), 74}}},
  {"Fluttering synth motion", {{U(uLoFiSpeed), 15}, {U(uLoFiWow), 3}, {U(uLoFiFlutter), 65}, {U(uLoFiNoise), 0},
    {U(uLoFiWear), 6}, {U(uLoFiDrive), 3}, {U(uLoFiMix), 72}}},
};
inline const Preset swell[]{
  {"Slow chord bloom", {{U(uSwellRise), 800.}, {U(uSwellRelease), 300.}, {U(uSwellCurve), 1.5}, {U(uSwellHold), 100.}}},
  {"Long ambient fade", {{U(uSwellRise), 1600.}, {U(uSwellRelease), 600.}, {U(uSwellCurve), 2.}, {U(uSwellHold), 150.}}},
  {"Legato chord retrigger", {{U(uSwellRetrigger), 1.}, {U(uSwellRise), 450.}, {U(uSwellThreshold), -54.},
    {U(uSwellRelease), 250.}, {U(uSwellCurve), 1.3}}},
  {"Violin-like lead", {{U(uSwellRetrigger), 1.}, {U(uSwellRise), 270.}, {U(uSwellRelease), 140.}, {U(uSwellCurve), 1.5}, {U(uSwellHold), 75.}}},
  {"Round synth pluck", {{U(uSwellRise), 52.}, {U(uSwellThreshold), -54.}, {U(uSwellRelease), 105.}, {U(uSwellCurve), .7},
    {U(uSwellHold), 52.}}},
  {"Fast fade on clean chords", {{U(uSwellRise), 140}, {U(uSwellRelease), 180}, {U(uSwellCurve), 1.4}, {U(uSwellHold), 80}}},
  {"Bowed keys pad", {{U(uSwellRise), 650}, {U(uSwellRelease), 350}, {U(uSwellCurve), 1.65}, {U(uSwellMix), 85}}},
  {"Swell underneath dry", {{U(uSwellRise), 1100}, {U(uSwellRelease), 500}, {U(uSwellCurve), 1.6}, {U(uSwellMix), 42}}},
};
inline const Preset stereoModule[]{
  {"Close cab", {{U(uStereoFrequency), 1600.}, {U(uStereoDepth), 5.}, {U(uStereoMix), 36.}}},
  {"Wide clean chords", {{U(uStereoFrequency), 2100.}, {U(uStereoBandwidth), 3.5}, {U(uStereoWidth), 130.}, {U(uStereoDepth), 65.}}},
  {"Pick shimmer", {{U(uStereoFrequency), 4200.}, {U(uStereoBandwidth), 1.25}, {U(uStereoDepth), 22.}, {U(uStereoMix), 70.}}},
  {"Tight rhythm", {{U(uStereoFrequency), 1300.}, {U(uStereoProtect), 320.}, {U(uStereoDepth), 12.}, {U(uStereoWidth), 115.}}},
  {"Bass overtones", {{U(uStereoFrequency), 850.}, {U(uStereoProtect), 250.}, {U(uStereoDepth), 25.}, {U(uStereoMix), 60.}}},
  {"Distant lead", {{U(uStereoFrequency), 1800.}, {U(uStereoBandwidth), 3.}, {U(uStereoDepth), 100.}, {U(uStereoMix), 72.}}},
  {"Acoustic air", {{U(uStereoFrequency), 6500.}, {U(uStereoDepth), 55.}, {U(uStereoMix), 65.}}},
  {"Narrow stereo mids", {{U(uStereoFrequency), 700.}, {U(uStereoBandwidth), 2.5}, {U(uStereoWidth), 0.}, {U(uStereoMix), 80.}}},
};
// Volume Pedal: insertion is a muting swell pedal with an audio taper on CC 11.
inline const Preset volumePedal[]{
  // Heel at rhythm level, toe 4 dB louder for solos; Curve -100 spreads the boost over the travel.
  {"Rhythm to lead boost", {{U(uVolumeHeel), 0.}, {U(uVolumeToe), 4.}, {U(uVolumeCurve), -100.}, {U(uVolumeSmoothing), 30.}}},
  // A later rise and long glide for violin-like swells.
  {"Slow swells", {{U(uVolumeCurve), 40.}, {U(uVolumeSmoothing), 150.}}},
  // Linear amplitude, for controllers whose pedal already has a volume taper.
  {"Linear pedal", {{U(uVolumeCurve), -50.}}},
  // Reversed travel for single-pedal parallel A/B crossfades.
  {"Inverted crossfade", {{U(uVolumeInvert), 1.}, {U(uVolumeCurve), -25.}, {U(uVolumeSmoothing), 25.}}},
  {"Fine band-level trim", {{U(uVolumeHeel), -4}, {U(uVolumeToe), 0}, {U(uVolumeCurve), 0}, {U(uVolumeSmoothing), 20}}},
  {"Quiet to full slow fade", {{U(uVolumeHeel), -24}, {U(uVolumeToe), 0}, {U(uVolumeCurve), 18}, {U(uVolumeSmoothing), 160}}},
  {"Mod-wheel synth swell", {{U(uVolumeCC), 1.}, {U(uVolumeCurve), 20.}, {U(uVolumeSmoothing), 40.}}},
  {"Soft heel dynamics", {{U(uVolumeHeel), -12}, {U(uVolumeToe), 0}, {U(uVolumeCurve), -35}, {U(uVolumeSmoothing), 92}}},
};
// A small shift against a short delay makes notches that keep moving one way (barberpole);
// a larger shift inside long feedback moves each repeat further from the played pitch.
inline const Preset frequencyShifter[]{
  {"Barberpole sweep", {{U(uShiftMode), 1.}, {U(uShiftFrequency), -100.}, {U(uShiftFeedback), 35.}, {U(uShiftDelay), 1.}, {U(uShiftMix), 50.}}},
  {"Spiraling echoes", {{U(uShiftFrequency), 30.}, {U(uShiftFeedback), 60.}, {U(uShiftDelay), 375.}, {U(uShiftTone), 5000.},
    {U(uShiftMix), 30.}}},
  {"Subtle stereo detune", {{U(uShiftMode), 3.}, {U(uShiftFrequency), 80.}, {U(uShiftFeedback), 0.}, {U(uShiftDelay), 1.}, {U(uShiftMix), 50.}}},
  {"Subtle negative drift", {{U(uShiftMode), 1.}, {U(uShiftFrequency), -350.}, {U(uShiftFeedback), 10.}, {U(uShiftTone), 6500.}, {U(uShiftMix), 20.}}},
  {"Metallic synth bells", {{U(uShiftFrequency), 78}, {U(uShiftSide), 15}, {U(uShiftFeedback), 18}, {U(uShiftTone), 5200},
    {U(uShiftMix), 34}}},
  {"Slow downshift ladder", {{U(uShiftFrequency), -11}, {U(uShiftDelay), 210}, {U(uShiftFeedback), 55},
    {U(uShiftTone), 4500}, {U(uShiftMix), 31}}},
  {"Low sideband transformer", {{U(uShiftFrequency), 26}, {U(uShiftSide), -100}, {U(uShiftFeedback), 0}, {U(uShiftMix), 57}}},
  {"Rising ping trail", {{U(uShiftFrequency), 19}, {U(uShiftDelay), 330}, {U(uShiftFeedback), 48}, {U(uShiftTone), 7500},
    {U(uShiftMix), 37}}},
  {"Counter-spiraling stereo", {{U(uShiftMode), 2.}, {U(uShiftFrequency), 24.}, {U(uShiftDelay), 260.}, {U(uShiftFeedback), 52.},
    {U(uShiftStereo), 80.}, {U(uShiftTone), 6200.}, {U(uShiftMix), 32.}}},
};

inline const Preset spaceTapeEcho[]{
  {"Slap and spring", {{U(uSpaceHeads), 0}, {U(uDelayTime), 280}, {U(uDelayFeedback), 17},
    {U(uDelayMotion), 7}, {U(uDelayCharacter), 12}, {U(uEchoSpring), 36}, {U(uDelayMix), 19}}},
  {"Three-head dub", {{U(uSpaceHeads), 6}, {U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uDelayFeedback), 54},
    {U(uDelayMotion), 12}, {U(uDelayCharacter), 35}, {U(uEchoSpring), 24}, {U(uDelayMix), 31}}},
  {"Clean long head", {{U(uSpaceHeads), 2}, {U(uDelayTime), 320}, {U(uDelayFeedback), 24}, {U(uDelayTone), 9000},
    {U(uDelayMotion), 8}, {U(uDelayCharacter), 5}, {U(uEchoSpring), 0}}},
  {"Dark spring wash", {{U(uSpaceHeads), 6}, {U(uDelayTime), 260}, {U(uDelayFeedback), 50}, {U(uDelayTone), 3200},
    {U(uDelayMotion), 45}, {U(uDelayCharacter), 40}, {U(uEchoSpring), 40}, {U(uDelayMix), 30}}},
  // Just past the self-oscillation point: repeats keep building; lower Feedback to let them fall.
  {"Runaway dub", {{U(uSpaceHeads), 4}, {U(uDelayTime), 380}, {U(uDelayFeedback), 78}, {U(uDelayTone), 3800},
    {U(uDelayMotion), 30}, {U(uDelayCharacter), 45}, {U(uEchoSpring), 25}, {U(uDelayMix), 28}}},
  {"Short and long heads", {{U(uSpaceHeads), 4}, {U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uDelayFeedback), 25},
    {U(uDelayTone), 7200}, {U(uDelayMotion), 8}, {U(uDelayCharacter), 12}, {U(uEchoSpring), 8}, {U(uDelayMix), 23}}},
  {"Worn twin-head trail", {{U(uSpaceHeads), 5}, {U(uTempoSync), 1}, {U(uTempoDivision), 6}, {U(uDelayFeedback), 57},
    {U(uDelayTone), 3600}, {U(uDelayMotion), 48}, {U(uDelayCharacter), 52}, {U(uEchoSpring), 32}, {U(uDelayMix), 30}}},
  {"Dotted eighth lead", {{U(uSpaceHeads), 2}, {U(uTempoSync), 1}, {U(uTempoDivision), 4},
    {U(uDelayFeedback), 33}, {U(uDelayTone), 6300}, {U(uDelayMotion), 10},
    {U(uDelayCharacter), 24}, {U(uEchoSpring), 12}, {U(uDelayMix), 24}}},
  {"Spring without tape repeats", {{U(uSpaceHeads), 7}, {U(uEchoSpring), 55}, {U(uDelayMix), 25}}},
  {"Mono vintage knock", {{U(uSpaceHeads), 1}, {U(uDelayTime), 248}, {U(uDelayFeedback), 28}, {U(uDelayTone), 3800},
    {U(uDelayMotion), 22}, {U(uDelayCharacter), 39}, {U(uEchoSpring), 16}, {U(uDelayMix), 24}}},
  {"Loose long tape bed", {{U(uSpaceHeads), 6}, {U(uDelayTime), 710}, {U(uDelayFeedback), 64}, {U(uDelayTone), 4400},
    {U(uDelayMotion), 26}, {U(uDelayCharacter), 31}, {U(uEchoSpring), 19}, {U(uDelayMix), 31}}},
  {"Sparse quarter-note reply", {{U(uSpaceHeads), 3}, {U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uDelayFeedback), 34},
    {U(uDelayTone), 6000}, {U(uDelayCharacter), 22}, {U(uDelayMotion), 10}, {U(uDelayMix), 22}}},
  {"Split slap and spring", {{U(uSpaceHeads), 0.}, {U(uDelayTime), 315.}, {U(uDelayFeedback), 18.},
    {U(uEchoSpring), 48.}, {U(uTapeEchoPan), -66.}, {U(uTapeSpringPan), 72.}, {U(uDelayMix), 22.}}},
  {"Bright plate slap", {{U(uEchoReverb), 1.}, {U(uSpaceHeads), 0.}, {U(uDelayTime), 300.}, {U(uDelayFeedback), 15.},
    {U(uDelayTone), 7000.}, {U(uDelayMotion), 6.}, {U(uDelayCharacter), 10.}, {U(uEchoSpring), 30.}, {U(uDelayMix), 20.}}},
  {"Hall spaced echoes", {{U(uEchoReverb), 2.}, {U(uSpaceHeads), 4.}, {U(uDelayTime), 450.}, {U(uDelayFeedback), 30.},
    {U(uDelayTone), 6000.}, {U(uDelayMotion), 10.}, {U(uDelayCharacter), 18.}, {U(uEchoSpring), 30.}, {U(uDelayMix), 23.}}},
  {"Space reverb only", {{U(uEchoReverb), 3.}, {U(uSpaceHeads), 7.}, {U(uEchoSpring), 50.}, {U(uDelayMix), 27.}}},
};
inline const Preset bucketBrigade[]{
  {"Compact slap", {{U(uBBDVoice), 0}, {U(uDelayTime), 123}, {U(uDelayMotion), 0}, {U(uDelayFeedback), 18}, {U(uDelayMix), 18}}},
  {"Chorused dotted eighth", {{U(uBBDVoice), 1}, {U(uTempoSync), 1}, {U(uTempoDivision), 4}, {U(uDelayMotion), 38}}},
  {"Vibrato trails", {{U(uBBDVoice), 2}, {U(uDelayTime), 455}, {U(uEchoRate), .95}, {U(uDelayFeedback), 48}, {U(uDelayMotion), 23}}},
  {"Clear analog lead", {{U(uBBDVoice), 3}, {U(uDelayTime), 292}, {U(uDelayMotion), 7}, {U(uDelayTone), 8200}}},
  {"Driven repeats", {{U(uBBDVoice), 4}, {U(uDelayTime), 360}, {U(uDelayFeedback), 54}, {U(uDelayCharacter), 65}}},
  {"Short chorus double", {{U(uBBDVoice), 1}, {U(uDelayTime), 26}, {U(uDelayFeedback), 6}, {U(uDelayTone), 7800},
    {U(uDelayCharacter), 10}, {U(uEchoRate), .95}, {U(uDelayMotion), 57}, {U(uDelayMix), 24}}},
  {"Warm bass bounce", {{U(uBBDVoice), 0}, {U(uTempoSync), 1}, {U(uTempoDivision), 3}, {U(uDelayFeedback), 23},
    {U(uDelayTone), 4000}, {U(uDelayMix), 14}}},
  {"Grainy drum throw", {{U(uBBDVoice), 4}, {U(uDelayTime), 275}, {U(uDelayFeedback), 45}, {U(uDelayCharacter), 67},
    {U(uDelayTone), 4500}, {U(uDelayMix), 34}}},
};
inline const Preset pitchDelay[]{
  {"Octave halo", {{U(uPitchDelayMode), 0}, {U(uEchoInterval), 12}, {U(uEchoShiftBlend), 24},
    {U(uEchoDetune), 6}, {U(uDelayFeedback), 55}, {U(uTempoSync), 1}, {U(uTempoDivision), 5}}},
  {"Climbing fifths", {{U(uEchoInterval), 7}, {U(uEchoShiftBlend), 80}, {U(uDelayTime), 320}, {U(uDelayFeedback), 44}}},
  {"Backwards octave", {{U(uPitchDelayMode), 1}, {U(uEchoInterval), -12}, {U(uEchoShiftBlend), 75},
    {U(uDelayTime), 540}, {U(uDelayMix), 33}}},
  {"Wide octaves", {{U(uPitchDelayMode), 2}, {U(uEchoInterval), 12}, {U(uEchoShiftBlend), 46}, {U(uEchoDetune), 8}, {U(uDelayTone), 5400}}},
  {"Descending fourths", {{U(uPitchDelayMode), 0}, {U(uEchoInterval), -5}, {U(uEchoShiftBlend), 70},
    {U(uTempoSync), 1}, {U(uTempoDivision), 4}, {U(uDelayFeedback), 40}, {U(uDelayTone), 6000}, {U(uDelayMix), 28}}},
  {"Detuned double", {{U(uPitchDelayMode), 0}, {U(uEchoInterval), 0}, {U(uEchoDetune), 14},
    {U(uDelayTime), 24}, {U(uDelayFeedback), 0}, {U(uDelayTone), 9500}, {U(uDelayMix), 23}}},
  {"Octave down on plucks", {{U(uPitchDelayMode), 0}, {U(uEchoInterval), -12}, {U(uEchoShiftBlend), 66},
    {U(uDelayTime), 295}, {U(uDelayFeedback), 37}, {U(uDelayTone), 4800}, {U(uDelayMix), 29}}},
  {"Shimmering parallel steps", {{U(uPitchDelayMode), 2}, {U(uEchoInterval), 7}, {U(uEchoDetune), 10},
    {U(uEchoShiftBlend), 57}, {U(uTempoSync), 1}, {U(uTempoDivision), 4}, {U(uDelayFeedback), 47}, {U(uDelayMix), 29}}},
  {"Fifths in a reverse tail", {{U(uPitchDelayMode), 1}, {U(uEchoInterval), 7}, {U(uEchoShiftBlend), 72},
    {U(uDelayTime), 550}, {U(uDelayFeedback), 30}, {U(uDelayTone), 4700}, {U(uDelayMix), 35}}},
  {"Soft detuned keys", {{U(uPitchDelayMode), 0}, {U(uEchoInterval), 0}, {U(uEchoDetune), 10}, {U(uEchoShiftBlend), 35},
    {U(uDelayTime), 86}, {U(uDelayFeedback), 18}, {U(uDelayMix), 30}}},
  {"Descending rhythm run", {{U(uPitchDelayMode), 0}, {U(uEchoInterval), -5}, {U(uEchoShiftBlend), 56}, {U(uTempoSync), 1},
    {U(uTempoDivision), 3}, {U(uDelayFeedback), 50}, {U(uDelayMix), 31}}},
  {"Upper duet echoes", {{U(uPitchDelayMode), 2}, {U(uEchoInterval), 12}, {U(uEchoDetune), 5}, {U(uEchoShiftBlend), 46},
    {U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uDelayFeedback), 29}, {U(uDelayMix), 23}}},
};
inline const Preset feedbackFXDelay[]{
  {"Swept dotted echoes", {{U(uFeedbackFX), 0}, {U(uTempoSync), 1}, {U(uTempoDivision), 4},
    {U(uEchoRateSync), 1}, {U(uEchoRate), .25}, {U(uEchoDepth), 65}}},
  {"Slow phaser trail", {{U(uFeedbackFX), 1}, {U(uEchoRate), .26}, {U(uEchoDepth), 72},
    {U(uEchoResonance), 50}, {U(uDelayFeedback), 54}}},
  {"Pulsing quarter notes", {{U(uFeedbackFX), 2}, {U(uTempoSync), 1}, {U(uTempoDivision), 5},
    {U(uEchoRateSync), 1}, {U(uEchoRate), 2}, {U(uEchoDepth), 80}, {U(uDelayFeedback), 57}}},
  {"Metallic fragments", {{U(uFeedbackFX), 3}, {U(uEchoRingRate), 140}, {U(uEchoDepth), 64}, {U(uDelayTone), 5700}}},
  {"Tremolo slap", {{U(uFeedbackFX), 2}, {U(uDelayTime), 105}, {U(uDelayFeedback), 22},
    {U(uEchoRate), 4.2}, {U(uEchoDepth), 55}, {U(uDelayTone), 6500}, {U(uDelayMix), 26}}},
  {"Low ring flutter", {{U(uFeedbackFX), 3}, {U(uEchoRingRate), 22}, {U(uEchoDepth), 38},
    {U(uDelayTime), 275}, {U(uDelayFeedback), 42}, {U(uDelayTone), 4600}, {U(uDelayMix), 25}}},
  {"Vowel repeats behind keys", {{U(uFeedbackFX), 0}, {U(uDelayTime), 430}, {U(uEchoRate), .34}, {U(uEchoDepth), 63},
    {U(uEchoResonance), 41}, {U(uDelayFeedback), 48}, {U(uDelayTone), 5800}, {U(uDelayMix), 28}}},
  {"Tight moving drum repeats", {{U(uFeedbackFX), 2}, {U(uTempoSync), 1}, {U(uTempoDivision), 1}, {U(uEchoRate), .66},
    {U(uEchoDepth), 56}, {U(uDelayFeedback), 35}, {U(uDelayTone), 7800}, {U(uDelayMix), 25}}},
};
inline const Preset patternDelay[]{
  {"Even stereo heads", {{U(uPatternFeedback), 0}, {U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uTapLevel2), 60}}},
  {"Accelerating taps", {{U(uPatternFeedback), 0}, {U(uTapTime1), 28}, {U(uTapTime2), 63},
    {U(uTapTime3), 86}, {U(uTapTime4), 100}, {U(uTapLevel1), 58}}},
  {"Spreading swell", {{U(uPatternFeedback), 1}, {U(uDelayTime), 700}, {U(uTapTime1), 27},
    {U(uTapTime2), 49}, {U(uTapTime3), 78}, {U(uDelayFeedback), 68}}},
  {"Four-line halo", {{U(uPatternFeedback), 2}, {U(uDelayTime), 650}, {U(uTapTime1), 28},
    {U(uTapTime2), 43}, {U(uTapTime3), 69}, {U(uDelayFeedback), 76}, {U(uDelayMix), 35}}},
  {"Drum echo", {{U(uPatternFeedback), 3}, {U(uDelayTime), 295}, {U(uDelayTone), 4800},
    {U(uTapLevel2), 0}, {U(uDelayFeedback), 53}, {U(uEchoWidth), 35}}},
  {"Dotted-eighth reply", {{U(uPatternFeedback), 0}, {U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uDelayFeedback), 22},
    {U(uTapLevel1), 0}, {U(uTapLevel2), 0}, {U(uTapTime3), 75}, {U(uTapPan3), -70},
    {U(uTapTime4), 100}, {U(uTapLevel4), 65}, {U(uTapPan4), 70}, {U(uDelayMix), 24}}},
  {"Two dry-first replies", {{U(uTapTime1), 25}, {U(uTapTime2), 70}, {U(uTapLevel1), 85}, {U(uTapLevel2), 55},
    {U(uTapLevel3), 0}, {U(uTapLevel4), 0}, {U(uDelayTime), 430}, {U(uDelayMix), 25}}},
  {"Crossing syncopation", {{U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uTapTime1), 29}, {U(uTapTime2), 53},
    {U(uTapTime3), 78}, {U(uTapTime4), 100}, {U(uTapPan1), -76}, {U(uTapPan2), 60}, {U(uTapPan3), -49}, {U(uTapPan4), 80},
    {U(uDelayFeedback), 34}, {U(uDelayMix), 31}}},
};
inline const Preset granularDelay[]{
  {"Scattered chords", {{U(uGrainDelayMode), 0}, {U(uGrainLength), 105}, {U(uGrainScatter), 60},
    {U(uGrainDensity), 78}, {U(uDelayFeedback), 48}}},
  {"Reverse shards", {{U(uGrainDelayMode), 1}, {U(uGrainLength), 150}, {U(uEchoInterval), 7},
    {U(uDelayTime), 530}, {U(uDelayMix), 35}}},
  {"Broken repeats", {{U(uGrainDelayMode), 2}, {U(uGrainLength), 58},
    {U(uGrainScatter), 78}, {U(uDelayFeedback), 52}, {U(uDelayMix), 35}}},
  {"Subtle grain double", {{U(uGrainDelayMode), 0}, {U(uDelayTime), 82}, {U(uGrainLength), 36},
    {U(uGrainDensity), 76}, {U(uGrainScatter), 22}, {U(uDelayFeedback), 8}, {U(uDelayTone), 9000}, {U(uDelayMix), 18}}},
  {"Quarter-note reverse swells", {{U(uGrainDelayMode), 1}, {U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uGrainLength), 225},
    {U(uGrainDensity), 28}, {U(uGrainScatter), 14}, {U(uDelayFeedback), 43}, {U(uDelayTone), 5200}, {U(uDelayMix), 31}}},
  {"Low-octave stutter", {{U(uGrainDelayMode), 2}, {U(uTempoSync), 1}, {U(uTempoDivision), 3}, {U(uEchoInterval), -12},
    {U(uGrainLength), 62}, {U(uGrainDensity), 68}, {U(uGrainScatter), 85}, {U(uDelayFeedback), 38}, {U(uDelayMix), 32}}},
  {"Shimmer trails", {{U(uGrainDelayMode), 3}, {U(uDelayTime), 460}, {U(uGrainLength), 180}, {U(uGrainDensity), 40},
    {U(uGrainScatter), 25}, {U(uDelayFeedback), 62}, {U(uDelayTone), 6500}, {U(uDelayMix), 32}}},
  {"Quarter-note shimmer wash", {{U(uGrainDelayMode), 3}, {U(uTempoSync), 1}, {U(uTempoDivision), 5}, {U(uGrainLength), 260},
    {U(uGrainDensity), 30}, {U(uGrainScatter), 12}, {U(uDelayFeedback), 72}, {U(uDelayTone), 5200}, {U(uDelayMix), 30}}},
  {"Short grain clusters", {{U(uGrainDelayMode), 0}, {U(uGrainLength), 36}, {U(uGrainScatter), 22}, {U(uGrainDensity), 46},
    {U(uTempoSync), 1}, {U(uTempoDivision), 3}, {U(uDelayFeedback), 31}, {U(uDelayMix), 26}}},
  {"Broken sixteenth groove", {{U(uGrainDelayMode), 2}, {U(uGrainLength), 48}, {U(uGrainDensity), 52},
    {U(uGrainScatter), 64}, {U(uTempoSync), 1}, {U(uTempoDivision), 1}, {U(uDelayFeedback), 36}, {U(uDelayMix), 29}}},
  {"Octave-up glass", {{U(uGrainDelayMode), 3}, {U(uGrainLength), 95}, {U(uGrainDensity), 65},
    {U(uDelayTime), 420}, {U(uDelayFeedback), 47}, {U(uDelayMix), 34}}},
  {"Reverse chord underlay", {{U(uGrainDelayMode), 1}, {U(uGrainLength), 146}, {U(uGrainDensity), 68},
    {U(uGrainScatter), 32}, {U(uTempoSync), 1}, {U(uTempoDivision), 6}, {U(uDelayFeedback), 42}, {U(uDelayMix), 34}}},
};
// Granulator presets: one starting point per mode, voiced on picked notes and chords.
// Mode values follow effect_modes::GranulatorMode.
inline const Preset granulator[]{
  {"Grain cloud", {{U(uGranulatorMode), 0}, {U(uGranulatorActivity), 60}, {U(uGranulatorSize), 160},
    {U(uGranulatorSpace), 30}, {U(uGranulatorMix), 40}}},
  {"Ambient haze", {{U(uGranulatorMode), 1}, {U(uGranulatorActivity), 75}, {U(uGranulatorSize), 320},
    {U(uGranulatorShape), 65}, {U(uGranulatorRepeats), 45}, {U(uGranulatorSpace), 60}, {U(uGranulatorMix), 45}}},
  {"Octave shimmer", {{U(uGranulatorMode), 2}, {U(uGranulatorActivity), 65}, {U(uGranulatorSize), 240},
    {U(uGranulatorShape), 70}, {U(uGranulatorFilter), 15}, {U(uGranulatorRepeats), 40}, {U(uGranulatorSpace), 55}, {U(uGranulatorMix), 35}}},
  {"Low drone tunnel", {{U(uGranulatorMode), 3}, {U(uGranulatorActivity), 70}, {U(uGranulatorSize), 400},
    {U(uGranulatorShape), 60}, {U(uGranulatorRepeats), 55}, {U(uGranulatorSpace), 45}, {U(uGranulatorMix), 40}}},
  {"Phrase mosaic", {{U(uGranulatorMode), 4}, {U(uGranulatorPosition), 25}, {U(uGranulatorActivity), 45},
    {U(uGranulatorSize), 220}, {U(uGranulatorRepeats), 25}, {U(uGranulatorSpace), 35}, {U(uGranulatorMix), 45}}},
  {"Reverse swells", {{U(uGranulatorMode), 5}, {U(uGranulatorActivity), 40}, {U(uGranulatorSize), 380},
    {U(uGranulatorShape), 80}, {U(uGranulatorRepeats), 30}, {U(uGranulatorSpace), 40}, {U(uGranulatorMix), 45}}},
  {"Rhythmic blocks", {{U(uGranulatorMode), 6}, {U(uGranulatorPosition), 0}, {U(uGranulatorActivity), 55},
    {U(uGranulatorSize), 120}, {U(uGranulatorShape), 15}, {U(uGranulatorSpace), 15}, {U(uGranulatorMix), 45}}},
  {"Glitch interrupt", {{U(uGranulatorMode), 7}, {U(uGranulatorActivity), 60}, {U(uGranulatorSize), 90},
    {U(uGranulatorShape), 25}, {U(uGranulatorFilter), 10}, {U(uGranulatorSpace), 20}, {U(uGranulatorMix), 50}}},
  {"Fifths arpeggio", {{U(uGranulatorMode), 8}, {U(uGranulatorPosition), 0}, {U(uTempoSync), 1}, {U(uTempoDivision), 3},
    {U(uGranulatorSize), 140}, {U(uGranulatorShape), 30}, {U(uGranulatorRepeats), 30}, {U(uGranulatorSpace), 35}, {U(uGranulatorMix), 40}}},
  {"Dark frozen bed", {{U(uGranulatorMode), 1}, {U(uGranulatorActivity), 85}, {U(uGranulatorSize), 500},
    {U(uGranulatorShape), 55}, {U(uGranulatorFilter), -45}, {U(uGranulatorRepeats), 60}, {U(uGranulatorSpace), 70}, {U(uGranulatorMix), 50}}},
  {"Pick triplet", {{U(uGranulatorMode), 9}, {U(uGranulatorPosition), 0}, {U(uGranulatorSize), 80},
    {U(uTempoSync), 1}, {U(uTempoDivision), 2}, {U(uGranulatorShape), 15}, {U(uGranulatorRepeats), 0},
    {U(uGranulatorSpace), 8}, {U(uGranulatorMix), 48}}},
  {"Frozen chord keys", {{U(uGranulatorMode), 9}, {U(uGranulatorPosition), 8}, {U(uGranulatorSize), 240},
    {U(uGranulatorActivity), 65}, {U(uGranulatorShape), 45}, {U(uGranulatorFilter), -18},
    {U(uGranulatorRepeats), 0}, {U(uGranulatorSpace), 38}, {U(uGranulatorMix), 65}}},
  {"Close double", {{U(uGranulatorMode), 0}, {U(uGranulatorPosition), 0}, {U(uGranulatorSize), 25},
    {U(uGranulatorActivity), 52}, {U(uGranulatorFilter), -25}, {U(uGranulatorRepeats), 0},
    {U(uGranulatorSpace), 0}, {U(uGranulatorMix), 15}}},
  {"Reverse pickup", {{U(uGranulatorMode), 5}, {U(uTempoSync), 1}, {U(uTempoDivision), 3},
    {U(uGranulatorPosition), 0}, {U(uGranulatorSize), 145}, {U(uGranulatorShape), 94},
    {U(uGranulatorRepeats), 0}, {U(uGranulatorSpace), 12}, {U(uGranulatorMix), 40}}},
  {"Half-time staircase", {{U(uGranulatorMode), 8}, {U(uTempoSync), 1}, {U(uTempoDivision), 7},
    {U(uGranulatorPosition), 2}, {U(uGranulatorSize), 460}, {U(uGranulatorShape), 76},
    {U(uGranulatorRepeats), 18}, {U(uGranulatorSpace), 52}, {U(uGranulatorMix), 55}}},
  {"Broken sixteenths", {{U(uGranulatorMode), 7}, {U(uTempoSync), 1}, {U(uTempoDivision), 1},
    {U(uGranulatorPosition), 4}, {U(uGranulatorSize), 42}, {U(uGranulatorShape), 10},
    {U(uGranulatorFilter), 18}, {U(uGranulatorRepeats), 12}, {U(uGranulatorSpace), 0}, {U(uGranulatorMix), 60}}},
};

inline std::span<const Preset> For(SlotEffect effect)
{
  switch (effect)
  {
    case SlotEffect::DynamicEQ: return dynamicEQ;
    case SlotEffect::TransientShaper: return transientShaper;
    case SlotEffect::Multiband: return multiband;
    case SlotEffect::GraphicEQ: return graphicEQ;
    case SlotEffect::PedalComp: return pedalComp;
    case SlotEffect::SmoothComp: return smoothComp;
    case SlotEffect::PunchComp: return punchComp;
    case SlotEffect::OptoComp: return optoComp;
    case SlotEffect::ButterComp: return butterComp;
    case SlotEffect::OutboardChannel: return outboardChannel;
    case SlotEffect::Limiter: return limiter;
    case SlotEffect::SpaceTapeEcho: return spaceTapeEcho;
    case SlotEffect::BucketBrigade: return bucketBrigade;
    case SlotEffect::PitchDelay: return pitchDelay;
    case SlotEffect::FeedbackFXDelay: return feedbackFXDelay;
    case SlotEffect::PatternDelay: return patternDelay;
    case SlotEffect::GranularDelay: return granularDelay;
    case SlotEffect::DigitalBlack: return darkGate;
    case SlotEffect::DigitalDelay: return digitalDelay;
    case SlotEffect::ToneEQ: return toneEQ;
    case SlotEffect::CutEQ: return cutEQ;
    case SlotEffect::ParametricEQ: return parametricEQ;
    case SlotEffect::Boost: return boost;
    case SlotEffect::SynthFilter: return filter;
    case SlotEffect::AutoSwell: return swell;
    case SlotEffect::StereoModule: return stereoModule;
    case SlotEffect::VolumePedal: return volumePedal;
    case SlotEffect::AnalogDelay: return analogDelay;
    case SlotEffect::TapeDelay: return tapeDelay;
    case SlotEffect::MultiHeadDelay: return multiHead;
    case SlotEffect::ReverseDelay: return reverseDelay;
    case SlotEffect::DualDelay: return dualDelay;
    case SlotEffect::DiffusedDelay: return diffusedDelay;
    case SlotEffect::RoomReverb: return room;
    case SlotEffect::PlateReverb: return plate;
    case SlotEffect::CloudReverb: return cloud;
    case SlotEffect::HallReverb: return hall;
    case SlotEffect::SpringReverb: return spring;
    case SlotEffect::ShimmerReverb: return shimmer;
    case SlotEffect::AirPlate: return airPlate;
    case SlotEffect::AirHall: return airHall;
    case SlotEffect::Tape: return tape;
    case SlotEffect::GalacticSpace: return space;
    case SlotEffect::CosmicEcho: return cosmic;
    case SlotEffect::Chorus: return chorus;
    case SlotEffect::JunoChorus: return juno;
    case SlotEffect::Flanger: return flanger;
    case SlotEffect::Phaser: return phaser;
    case SlotEffect::Tremolo: return tremolo;
    case SlotEffect::HarmonicTremolo: return harmonicTremolo;
    case SlotEffect::Vibrato: return vibrato;
    case SlotEffect::UniVibe: return vibe;
    case SlotEffect::Rotary: return rotary;
    case SlotEffect::Wah: return wah;
    case SlotEffect::PitchShift: return pitchShift;
    case SlotEffect::Octaver: return octaver;
    case SlotEffect::Doubler: return doubler;
    case SlotEffect::Freeze: return freeze;
    case SlotEffect::Stutter: return stutter;
    case SlotEffect::RingMod: return ringMod;
    case SlotEffect::ConsoleEQ: return consoleEQ;
    case SlotEffect::ConsoleColour: return consoleColour;
    case SlotEffect::Granulator: return granulator;
    case SlotEffect::Bitcrusher: return crusher;
    case SlotEffect::TubeBoost: return tube;
    case SlotEffect::Distortion: return distortion;
    case SlotEffect::PedalDrive: return pedalDrive;
    case SlotEffect::PedalDistortion: return pedalDistortion;
    case SlotEffect::LoFiTape: return lofi;
    case SlotEffect::FrequencyShifter: return frequencyShifter;
    default: return {};
  }
}
} // namespace module_presets
