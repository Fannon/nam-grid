#pragma once
#include "EffectPreview.h"
#include "ModuleCatalog.h"
#include "SlotDefaults.h"
#include <algorithm>
#include <cstring>
#include <string_view>

void TestEffectPresentation()
{
  assert(std::string_view(SlotEffectName(SlotEffect::DigitalBlack)) == "Digital Black Gate");
  assert(!effect_presentation::Visible(SlotEffect::DigitalBlack, uBlackMode));
  {
    const std::array order{uButterCompress, uButterSpeed, uButterOutput, uButterMix};
    for (int i = 0; i < int(order.size()); ++i)
      assert(effect_presentation::Position(SlotEffect::ButterComp, order[i]) == i);
  }
  for (int mode = 0; mode < 4; ++mode)
    assert(effect_presentation::ModeVisible(SlotEffect::FeedbackFXDelay, uEchoResonance, mode) == (mode < 2));
  assert(effect_presentation::HeaderControl(uDynamicEQShape));
  assert(effect_presentation::HeaderControl(uConsoleBassRange));
  assert(effect_presentation::HeaderControl(uToneVoicing));
  assert(effect_presentation::HeaderControl(uCutSlope));
  assert(effect_presentation::HeaderControl(uBoostVoicing));
  assert(effect_presentation::HeaderControl(uVolumeInvert));
  assert(effect_presentation::HeaderControl(uWahVoicing));
  assert(effect_presentation::HeaderControl(uSwellRetrigger));
  assert(effect_presentation::HeaderControl(uTapeHeadroom));
  assert(effect_presentation::HeaderControl(uColourHeadroom));
  for (int p : {uFlangerMode, uVibeVoicing, uTremoloMode, uHarmonicTremMode, uShiftMode, uVibratoRetrigger, uPitchMode})
    assert(effect_presentation::HeaderControl(p));
  assert(SlotDefaultValues(SlotEffect::Tape)[17 + uTapeHeadroom] == 1.);
  assert(SlotDefaultValues(SlotEffect::ConsoleColour)[17 + uColourHeadroom] == 1.);
  assert(effect_presentation::Position(SlotEffect::DualDelay, uDelayMotion) == 5);
  assert(effect_presentation::Position(SlotEffect::Wah, uWahCC) == 3);
  assert(effect_presentation::Position(SlotEffect::RoomReverb, uRoomBassDecay) == 6);
  for (auto e : {SlotEffect::SpaceTapeEcho, SlotEffect::HallReverb, SlotEffect::ParametricEQ, SlotEffect::GranularDelay})
  {
    const auto grid = effect_presentation::Dials(e);
    assert(effect_presentation::DetailPages(e) == 1);
    assert(grid.first == (e == SlotEffect::SpaceTapeEcho ? 5 : 4) && grid.second == 5);
    for (int i = 0; i < grid.first + grid.second; ++i)
    {
      assert(grid.Width(i) - 8.f >= 94.f);
      assert(grid.Left(i) >= grid_layout::parameterLeft && grid.Left(i) + grid.Width(i) <= grid_layout::parameterRight);
      const int top = grid_layout::knobTop + (i < grid.first ? 0 : grid_layout::knobRowPitch);
      assert(grid.Y(i) == top + grid_layout::knobCenter);
    }
  }
  assert(effect_presentation::Position(SlotEffect::SpaceTapeEcho, uTapeEchoPan) == 6);
  assert(effect_presentation::Position(SlotEffect::SpaceTapeEcho, uTapeSpringPan) == 7);
  assert(effect_presentation::HeaderControl(uEchoReverb));
  assert(SlotDefaultValues(SlotEffect::SpaceTapeEcho)[17 + uEchoReverb] == 0.);
  assert(std::strcmp(effect_presentation::Label(SlotEffect::SpaceTapeEcho, uEchoSpring), "Reverb") == 0);
  assert(std::strcmp(effect_presentation::Label(SlotEffect::SpaceTapeEcho, uTapeSpringPan), "Reverb pan") == 0);
  assert(std::strcmp(effect_presentation::ChoiceDescription(uEchoReverb, 0), "") != 0);
  assert(effect_presentation::Position(SlotEffect::ParametricEQ, uEQOutput) == 8);
  assert(effect_presentation::ReplacedControl(SlotEffect::ConsoleEQ, uConsoleBassLowFreq) == uConsoleBassFreq);
  assert(effect_presentation::ModeVisible(SlotEffect::ConsoleEQ, uConsoleBassFreq, 0)
         && !effect_presentation::ModeVisible(SlotEffect::ConsoleEQ, uConsoleBassLowFreq, 0));
  assert(!effect_presentation::ModeVisible(SlotEffect::ConsoleEQ, uConsoleBassFreq, 1)
         && effect_presentation::ModeVisible(SlotEffect::ConsoleEQ, uConsoleBassLowFreq, 1));
  for (int p = 0; p < kUtilityControls; ++p)
  {
    const auto choices = EffectChoices(p);
    for (size_t i = 0; i < choices.size(); ++i)
    {
      assert(std::strlen(choices[i]) > 0);
      for (size_t j = 0; j < i; ++j) assert(std::strcmp(choices[i], choices[j]) != 0);
      if (p == uDistStyle)
        assert(std::strlen(effect_presentation::Help(SlotEffect::Distortion, p, static_cast<int>(i))) > 12);
    }
  }
  // Check every offered effect, including conditional modes, against actual
  // editor positions, including per-effect overrides for shared parameters.
  for (const auto& group : nam_library::kModuleGroups)
    for (auto effect : group.effects)
      for (bool sync : {false, true})
        for (bool alternate : {false, true})
        {
          assert(std::strlen(effect_presentation::Sound(effect)) > 12);
          const auto defaults = SlotDefaultValues(effect);
          for (int p = 0; p < kUtilityControls; ++p)
            assert(defaults[17+p] >= kEffectParameters[p].minimum && defaults[17+p] <= kEffectParameters[p].maximum);
          const auto grid = effect_presentation::Dials(effect);
          const int capacity = grid.first + grid.second;
          auto occupied = effect_presentation::FixedPlaces(effect);
          int output = -1, mix = -1;
          for (int p = 0; p < kUtilityControls; ++p)
          {
            if (!effect_presentation::Visible(effect, p, sync, alternate, alternate, alternate)) continue;
            assert(std::strlen(effect_presentation::Help(effect, p)) > 12);
            assert(std::strlen(effect_presentation::Label(effect, p)) > 0);
            if (effect_presentation::HeaderControl(p))
            {
              const auto bounds = effect_presentation::HeaderBounds(effect, p);
              assert(bounds.left < bounds.right);
              for (int q = 0; q < p; ++q)
                if (effect_presentation::HeaderControl(q)
                    && effect_presentation::Visible(effect, q, sync, alternate, alternate, alternate))
                {
                  const auto other = effect_presentation::HeaderBounds(effect, q);
                  if (bounds.left < other.right && other.left < bounds.right)
                    std::cerr << "Header overlap: effect=" << static_cast<int>(effect)
                              << " controls=" << kEffectParameters[p].name << " / " << kEffectParameters[q].name << '\n';
                  assert(bounds.left >= other.right || other.left >= bounds.right);
                }
              continue;
            }
            if (!effect_presentation::MainGrid(effect, p)) continue; // Display drags, detail pages and mode substitutes.
            const int position = effect_presentation::Position(effect, p);
            if (position < 0 || position >= capacity || occupied[position])
              std::cerr << "Control overlap: effect=" << static_cast<int>(effect) << " parameter="
                        << kEffectParameters[p].name << " position=" << position
                        << " sync=" << sync << " alternate=" << alternate << '\n';
            assert(position >= 0 && position < capacity && !occupied[position]);
            occupied[position] = true;
            const std::string_view name = kEffectParameters[p].name;
            const auto endsWith = [&](std::string_view suffix) {
              return name.size() > suffix.size() && name.substr(name.size() - suffix.size()) == suffix;
            };
            if (endsWith(" Output")) output = position;
            if (endsWith(" Mix")) mix = position;
          }
          if (output >= 0 && mix >= 0) assert(output < mix); // Mix is the last module control.
          if (IsDelay(effect) || IsReverb(effect) || effect == SlotEffect::ShimmerReverb || effect == SlotEffect::CosmicEcho)
          {
            assert(mix >= 0);
            assert(std::none_of(occupied.begin() + mix + 1, occupied.end(), [](bool used) { return used; }));
            if (output >= 0) assert(output == mix - 1);
          }
          // Both rows fill from the left without gaps (a mode may hide one control), and a
          // module with up to four controls uses only the top row.
          if (alternate) continue;
          for (int position = 1; position < capacity; ++position)
            if (position != grid.first && occupied[position] && !occupied[position - 1])
              std::cerr << "Gap: effect=" << static_cast<int>(effect) << " position=" << position - 1 << '\n';
          for (int position = 1; position < capacity; ++position)
            assert(position == grid.first || !occupied[position] || occupied[position - 1]);
          if (std::count(occupied.begin(), occupied.end(), true) <= grid.first)
            assert(std::none_of(occupied.begin() + grid.first, occupied.end(), [](bool used) { return used; }));
        }
  // Mode selectors and saved options live in the header, never in the knob grid.
  {
    const auto effect = SlotEffect::CabinetIR;
    auto occupied = effect_presentation::FixedPlaces(effect);
    for (int p : {uIRInput, uIRMix, uIRPredelay, uIRLowCut, uIRHighCut, uIRLength, uIRBalance, uIRPhaseInvert, uIRAlign})
    {
      assert(effect_presentation::Visible(effect, p));
      assert(std::strlen(effect_presentation::Help(effect, p)) > 12);
      if (effect_presentation::HeaderControl(p)) continue;
      const int position = effect_presentation::Position(effect, p);
      assert(!occupied[position]);
      occupied[position] = true;
    }
    assert(effect_presentation::Position(effect, uIRInput) == 0);
    assert(effect_presentation::Position(effect, uIRBalance) == 5);
    assert(effect_presentation::Position(effect, uIRAlign) == 6);
    assert(effect_presentation::Position(effect, uIRMix) == 7);
    assert(effect_presentation::HeaderControl(uIRPhaseInvert));
    assert(effect_presentation::HeaderControl(uIRLength));
    for (int p : {uIRBalance, uIRAlign, uIRPhaseInvert})
    {
      assert(effect_presentation::DualIRControl(p));
      assert(effect_presentation::DimmedControl(effect, p, false));
      assert(!effect_presentation::DimmedControl(effect, p, true));
      const auto inactiveTip = effect_presentation::ControlTooltip(effect, p, -1, true);
      const auto activeTip = effect_presentation::ControlTooltip(effect, p, -1, false);
      assert(inactiveTip.find("IR B") != std::string::npos);
      assert(inactiveTip.size() > activeTip.size());
    }
    for (int p : {uIRInput, uIRMix, uIRPredelay, uIRLowCut, uIRHighCut, uIRLength})
    {
      assert(!effect_presentation::DualIRControl(p));
      assert(!effect_presentation::DimmedControl(effect, p, false));
      assert(!effect_presentation::DimmedControl(effect, p, true));
    }
  }
  for (int p = 0; p < kUtilityControls; ++p)
    if (IsAlgorithmMode(p)) assert(effect_presentation::HeaderControl(p));
  assert(effect_presentation::Position(SlotEffect::ConsoleColour, uColourInput) == 0);
  assert(effect_presentation::Position(SlotEffect::ConsoleColour, uColourOutput) == 1); // Input, Output, Mix: one row.
  assert(effect_presentation::Position(SlotEffect::ConsoleColour, uColourMix) == 2);
  assert(effect_presentation::Position(SlotEffect::JunoChorus, uJunoMix) == 2);
  assert(effect_presentation::Position(SlotEffect::Bitcrusher, uCrushOutput) == 4); // The bottom row packs left.
  assert(effect_presentation::Position(SlotEffect::Bitcrusher, uCrushMix) == 5);
  assert(effect_presentation::Position(SlotEffect::Chorus, uModCharacter) == 2);
  assert(effect_presentation::Position(SlotEffect::Phaser, uModCharacter) == 3);
  assert(!effect_presentation::Visible(SlotEffect::ReverseDelay, uDelayPingPong));
  assert(effect_presentation::Visible(SlotEffect::DualDelay, uDelayPingPong));
  assert(!effect_presentation::Visible(SlotEffect::UniVibe, uModMix, false, false, true));
  assert(!effect_presentation::Visible(SlotEffect::ParametricEQ, uGain, false, true));
  assert(!effect_presentation::Visible(SlotEffect::ParametricEQ, uParamShelfGain));
  assert(effect_presentation::Visible(SlotEffect::ParametricEQ, uParamShelfGain, false, false, false, true));
  assert(effect_presentation::Position(SlotEffect::ParametricEQ, uParamLowQ) == 5);
  assert(effect_presentation::Position(SlotEffect::ParametricEQ, uParamHighQ) == 7);
  assert(std::strcmp(effect_presentation::Label(SlotEffect::DigitalDelay, uDelayCharacter), "Ducking") == 0);
  assert(std::strcmp(effect_presentation::Label(SlotEffect::TapeDelay, uDelayCharacter), "Saturation") == 0);
  for (int style = 0; style < effect_modes::pedalCount; ++style)
  {
    assert(std::strcmp(effect_presentation::Label(SlotEffect::PedalDrive, uPedalCharacter, style),
                       effect_modes::pedalCharacterNames[style]) == 0);
    assert(std::strlen(effect_presentation::Help(SlotEffect::PedalDrive, uPedalCharacter, style)) > 25);
  }
  assert(effect_presentation::Position(SlotEffect::PedalDrive, uPedalCharacter) == 3);
  assert(effect_presentation::Position(SlotEffect::PedalDrive, uPedalMix) == 7);
  for (const auto [control, place] : {std::pair{uSpaceReplace, 0}, {uSpaceBrightness, 1}, {uSpaceDetune, 2}, {uSpaceSize, 3},
                                      {uSpaceResolution, 4}, {uReverbDuck, 5}, {uSpaceOutput, 6}, {uSpaceMix, 7}})
    assert(effect_presentation::Position(SlotEffect::GalacticSpace, control) == place);
  // Pedal Distortion: Gain and the three tone controls on top; Level, Tight, Mid freq and Mix below.
  for (const auto [control, place] : {std::pair{uPDistGain, 0}, {uPDistBass, 1}, {uPDistMid, 2}, {uPDistTreble, 3},
                                      {uPDistLevel, 4}, {uPDistTight, 5}, {uPDistMidFrequency, 6}, {uPDistMix, 7}})
    assert(effect_presentation::Position(SlotEffect::PedalDistortion, control) == place);
  assert(effect_presentation::HeaderControl(uPDistStyle));
  for (int style = 0; style < effect_modes::pedalDistortionCount; ++style)
    assert(std::strlen(effect_presentation::Help(SlotEffect::PedalDistortion, uPDistStyle, style)) > 25);
  UtilityControls c; c.delay = {400., 50., 5000., 0., 100.}; c.dual = {.75, 50.};
  const auto repeats = effect_preview::Delay(SlotEffect::DualDelay, c, 48000.);
  assert(repeats.count >= 4);
  assert(std::abs(repeats.taps[0].seconds - .4) < 1.e-12 && repeats.taps[0].left == 1.);
  assert(std::abs(repeats.taps[1].seconds - .3) < 1.e-12 && repeats.taps[1].right == 1.);
  c.pingPong = true;
  const auto ping = effect_preview::Delay(SlotEffect::DualDelay, c, 48000.);
  assert(std::abs(ping.taps[0].seconds - .4) < 1.e-12 && ping.taps[0].right == 0.);
  assert(std::abs(ping.taps[1].seconds - .7) < 1.e-12 && ping.taps[1].left == 0. && ping.taps[1].right == .5);
  c.delay[2] = 800.;
  const auto dark = effect_preview::Delay(SlotEffect::DualDelay, c, 48000.);
  assert(dark.taps[0].treble < ping.taps[0].treble && dark.taps[1].treble < dark.taps[0].treble);
  c.sync = true; c.tempo = 120.; c.division = 5;
  assert(std::abs(effect_preview::DelaySeconds(c) - .5) < 1.e-12);
  assert(std::abs(effect_preview::CapturePeriod(SlotEffect::Freeze, 500., 20.) - .48) < 1.e-12);
  assert(std::abs(effect_preview::CapturePeriod(SlotEffect::Stutter, 125., 5.) - .125) < 1.e-12);
}
