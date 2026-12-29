#pragma once
#include "IControls.h"
#include "ITextEntryControl.h"
#include "ModuleMenu.h"
#include "GridLayout.h"
#include "EQResponse.h"
#include "EQSignalSpectrum.h"
#include "LevelReadout.h"
#include "UserPaths.h"
#include "EffectPreview.h"
#include "ToneMapAnalyzer.h"
#include <chrono>

#define PLUG() static_cast<PLUG_CLASS_NAME*>(GetDelegate())

using namespace iplug;
using namespace igraphics;

namespace grid_ui
{
const IColor background = COLOR_BLACK;
const IColor surface(255, 23, 26, 30), border(255, 78, 85, 95), muted(255, 183, 190, 200);
// The accent marks selection and interaction outside modules. It is a neutral near-white so it
// never reads as a module's colour; hues belong to the module palette below.
const IColor accent(255, 240, 243, 247), text(255, 232, 235, 239);
// In tune: the tuner's green for within +/-3 cents.
const IColor tuneColor(255, 113, 199, 178);
const IColor editorBackground(255, 14, 16, 19);
// Stable semantic palette. Future effects already have reserved colors.
const IColor ampColor(255, 238, 164, 90), cabColor(255, 109, 174, 255), pedalColor(255, 135, 216, 107);
const IColor compColor(255, 216, 196, 156), gateColor(255, 205, 210, 216), eqColor(255, 229, 140, 182);
const IColor boostColor(255, 238, 126, 95), modulationColor(255, 168, 153, 245);
const IColor delayColor(255, 104, 206, 232), reverbColor(255, 199, 143, 237), neutralColor(255, 170, 179, 192);
const IColor creativeColor(255, 235, 137, 219), volumeColor(255, 205, 210, 216);
// Give everyday 2-4 dB compression more space while retaining room for heavy reduction.
inline constexpr float compressionReductionRange = 16.f;
const IColor reductionOverflowColor(255, 255, 112, 96);
struct NodeTone
{
  IColor first, second;
  const char* label;
};
inline NodeTone Tone(SlotEffect effect, nam_library::Gear gear)
{
  if (effect == SlotEffect::NoiseGate || effect == SlotEffect::NoisePrint || effect == SlotEffect::AIGate
      || effect == SlotEffect::DigitalBlack)
    return {gateColor, gateColor, "Gate"};
  if (effect == SlotEffect::SmoothComp || effect == SlotEffect::PunchComp || effect == SlotEffect::OptoComp || effect == SlotEffect::Limiter || IsOutboardCompressor(effect)
      || effect == SlotEffect::PedalComp || effect == SlotEffect::TransientShaper || effect == SlotEffect::Multiband)
    return {compColor, compColor, "Compressor"};
  if (effect == SlotEffect::ToneEQ || effect == SlotEffect::CutEQ || effect == SlotEffect::ParametricEQ || effect == SlotEffect::ConsoleEQ
      || effect == SlotEffect::DynamicEQ || effect == SlotEffect::GraphicEQ)
    return {eqColor, eqColor, "EQ"};
  if (effect == SlotEffect::Boost || effect == SlotEffect::TubeBoost)
    return {boostColor, boostColor, "Boost"};
  if (effect == SlotEffect::Distortion || effect == SlotEffect::PedalDrive || effect == SlotEffect::PedalDistortion
      || effect == SlotEffect::ConsoleColour)
    return {boostColor, boostColor, "Distortion"};
  if (IsDelay(effect))
    return {delayColor, delayColor, "Delay"};
  if (effect == SlotEffect::CosmicEcho)
    return {delayColor, reverbColor, "Echo / Reverb"};
  if (IsReverb(effect) || effect == SlotEffect::ShimmerReverb)
    return {reverbColor, reverbColor, "Reverb"};
  if (IsModulation(effect) || effect == SlotEffect::SynthFilter || effect == SlotEffect::Wah
      || effect == SlotEffect::Rotary || effect == SlotEffect::UniVibe || effect == SlotEffect::RingMod
      || effect == SlotEffect::JunoChorus)
    return {modulationColor, modulationColor, "Modulation"};
  if (effect == SlotEffect::FrequencyShifter)
    return {modulationColor, modulationColor, "Pitch"};
  if (effect == SlotEffect::PitchShift || effect == SlotEffect::Octaver || effect == SlotEffect::Doubler)
    return {modulationColor, modulationColor, "Pitch"};
  if (effect == SlotEffect::Freeze || effect == SlotEffect::Stutter || effect == SlotEffect::LoFiTape || effect == SlotEffect::Granulator)
    return {creativeColor, creativeColor, "Creative"};
  if (effect == SlotEffect::Bitcrusher)
    return {boostColor, boostColor, "Texture"};
  if (effect == SlotEffect::AutoSwell || effect == SlotEffect::VolumePedal)
    return {volumeColor, volumeColor, "Volume"};
  if (effect == SlotEffect::Tape)
    return {boostColor, boostColor, "Tape"};
  if (effect == SlotEffect::Utility || effect == SlotEffect::StereoModule)
    return {neutralColor, neutralColor, "Utility"};
  if (effect == SlotEffect::CabinetIR)
    return {cabColor, cabColor, "WAV / IR"};
  switch (gear)
  {
    case nam_library::Gear::AmpHead: return {ampColor, ampColor, "Amp Head"};
    case nam_library::Gear::AmpCab: return {ampColor, cabColor, "Amp + Cab"};
    case nam_library::Gear::Cabinet: return {cabColor, cabColor, "Cabinet"};
    case nam_library::Gear::Pedal: return {pedalColor, pedalColor, "Pedal"};
    case nam_library::Gear::Spaces: return {reverbColor, reverbColor, "Spaces"};
    case nam_library::Gear::Outboard: return {neutralColor, neutralColor, "Outboard"};
    default: return {neutralColor, neutralColor, "NAM"};
  }
}
inline void Gradient(IGraphics& g, const IRECT& r, IColor first, IColor second, float opacity, float radius = 3.f)
{
  const auto pattern = IPattern::CreateLinearGradient(
    r.L, r.T, r.R, r.T, {{first.WithOpacity(opacity), 0.f}, {second.WithOpacity(opacity), 1.f}});
  g.PathRoundRect(r, radius);
  g.PathFill(pattern);
}

// Lift a hue toward white without draining its colour, unlike a plain interpolation
// to white that turns every selected tile into the same grey.
inline IColor Brighten(IColor color, float amount)
{
  return IColor::LinearInterpolateBetween(color, COLOR_WHITE, std::clamp(amount, 0.f, 1.f));
}

inline IText Text(float size = 14.f, IColor color = text, EAlign align = EAlign::Near)
{ return IText(size, color, "Roboto-Regular", align); }
// Measure in the active font and remove whole UTF-8 code points when shortening.
inline void FittedText(IGraphics& g, const IText& style, std::string label, const IRECT& bounds)
{
  IRECT measured;
  g.MeasureText(style, label.c_str(), measured);
  if (measured.W() > bounds.W())
  {
    do
    {
      if (label.empty()) break;
      size_t end = label.size() - 1;
      while (end > 0 && (static_cast<unsigned char>(label[end]) & 0xc0) == 0x80) --end;
      label.resize(end);
      g.MeasureText(style, (label + "...").c_str(), measured);
    } while (measured.W() > bounds.W());
    label += "...";
  }
  g.DrawText(style, label.c_str(), bounds);
}
// Up to two lines, vertically centred: line one breaks after the last space, '-' or '_'
// that fits (filenames often have no spaces), and line two ends in "..." if still too long.
inline void TwoLineText(IGraphics& g, const IText& style, const std::string& label, const IRECT& bounds)
{
  IRECT measured;
  g.MeasureText(style, label.c_str(), measured);
  if (measured.W() <= bounds.W()) { g.DrawText(style, label.c_str(), bounds); return; }
  size_t fit = 0, breakAt = 0;
  for (size_t end = 1; end <= label.size(); ++end)
  {
    if (end < label.size() && (static_cast<unsigned char>(label[end]) & 0xc0) == 0x80) continue; // Whole UTF-8 characters.
    g.MeasureText(style, label.substr(0, end).c_str(), measured);
    if (measured.W() > bounds.W()) break;
    fit = end;
    const char last = label[end - 1];
    if (last == ' ' || last == '-' || last == '_') breakAt = end;
  }
  const size_t split = breakAt > fit / 2 ? breakAt : fit;
  auto first = label.substr(0, split), second = label.substr(split);
  while (!first.empty() && first.back() == ' ') first.pop_back();
  while (!second.empty() && second.front() == ' ') second.erase(second.begin());
  const float line = bounds.H() * .5f;
  g.DrawText(style, first.c_str(), IRECT(bounds.L, bounds.T, bounds.R, bounds.T + line));
  FittedText(g, style, second, IRECT(bounds.L, bounds.T + line, bounds.R, bounds.B));
}
inline IVStyle Style()
{
  return DEFAULT_STYLE.WithLabelText(Text(14.f, muted, EAlign::Center))
    .WithValueText(Text(14.f, text, EAlign::Center))
    .WithDrawShadows(false)
    .WithEmboss(false)
    .WithRoundness(.15f)
    .WithShadowOffset(0)
    .WithFrameThickness(1.f)
    .WithColor(kBG, COLOR_TRANSPARENT)
    .WithColor(kFG, surface)
    .WithColor(kPR, border)
    .WithColor(kFR, border)
    .WithColor(kHL, border)
    .WithColor(kX1, text);
}
// One hue per modulation source, shared by the matrix, knob rings and grid cards.
inline IColor SourceColor(int source)
{
  switch (grid_performance::SourceKind(source))
  {
    case grid_performance::SourceLFO: return modulationColor;
    case grid_performance::SourceEnvelope: return ampColor;
    case grid_performance::SourceSequencer: return delayColor;
    case grid_performance::SourceNone: return muted;
    default: return accent; // Macros
  }
}
inline std::string SourceName(const PLUG_CLASS_NAME& plugin, int source)
{
  using namespace grid_performance;
  return SourceLabel(source, source >= SourceMacro1 && source <= SourceMacro4
                               ? plugin.GetMacroName(source - SourceMacro1) : std::string{});
}
inline void ShowNotice(IGraphics* ui, const char* title, const char* message)
{
  ui->ShowMessageBox(message, title, kMB_OK);
}
// Shared external drop helper for main-surface controls (cards, editor, knobs, buttons, plots).
// Ignores drops while a full-page modal overlay (browser, settings, modulation) is open.
inline void HandleControlDrop(IControl* control, const std::vector<std::string>& paths, std::optional<size_t> slot)
{
  auto* ui = control ? control->GetUI() : nullptr;
  if (!ui || paths.empty()) return;
  for (int tag : {kCtrlTagLibraryBrowser, kCtrlTagSettingsBox, kCtrlTagPerformance, kCtrlTagModulePresetName})
    if (auto* overlay = ui->GetControlWithTag(tag); overlay && !overlay->IsHidden()) return;
  auto* plug = static_cast<PLUG_CLASS_NAME*>(control->GetDelegate());
  const auto err = plug->HandleFileDrop(paths, slot);
  if (!err.empty()) ShowNotice(ui, paths.size() > 1 ? "Drop files" : "Drop file", err.c_str());
}
inline void HandleControlDropSingle(IControl* control, const char* str, std::optional<size_t> slot)
{
  if (str && *str) HandleControlDrop(control, {str}, slot);
}
inline void HandleControlDropMultiple(IControl* control, const std::vector<const char*>& paths, std::optional<size_t> slot)
{
  std::vector<std::string> list;
  list.reserve(paths.size());
  for (const char* p : paths) if (p && *p) list.emplace_back(p);
  HandleControlDrop(control, list, slot);
}
class Knob : public IVKnobControl
{
public:
  Knob(const IRECT& r, int parameter, const char* label, bool compact = false, int slot = -1)
  : IVKnobControl(r, parameter, label,
                  (compact ? Style().WithWidgetFrac(.82f).WithLabelText(Text(15.f, muted, EAlign::Center))
                           : Style()).WithValueText(Text(14.f, text, EAlign::Center).WithVAlign(EVAlign::Bottom)), true, false)
  , mSlot(slot)
  , mDestination(grid_modulation::DestinationOf(parameter))
  {
  }
  // The title belongs to the knob: hovering it shows the control's explanation, and
  // dragging from it turns the knob (iPlug2 only hit-tests the dial and value).
  bool IsHit(float x, float y) const override
  { return IVKnobControl::IsHit(x, y) || (!IsDisabled() && GetLabelBounds().Contains(x, y)); }
  // A text cursor makes the existing editable value below the knob discoverable.
  void OnDrop(const char* str) override { HandleControlDropSingle(this, str, mSlot >= 0 ? std::optional<size_t>(mSlot) : std::nullopt); }
  void OnDropMultiple(const std::vector<const char*>& paths) override { HandleControlDropMultiple(this, paths, mSlot >= 0 ? std::optional<size_t>(mSlot) : std::nullopt); }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    IVKnobControl::OnMouseOver(x, y, mod);
    GetUI()->SetMouseCursor(GetValueBounds().Contains(x, y) ? ECursor::IBEAM : ECursor::ARROW);
  }
  void OnMouseOut() override
  {
    IVKnobControl::OnMouseOut();
    GetUI()->SetMouseCursor();
  }
  // Right-click: assign a source to this knob (VST3 hosts add their own entries).
  void CreateContextMenu(IPopupMenu& menu) override
  {
    using namespace grid_performance;
    if (mDestination.first < 0) return;
    mMenuSources.clear();
    for (int source : sourceMenuOrder)
      if (source != SourceNone)
      {
        mMenuSources.push_back(source);
        menu.AddItem((std::string("Modulate with ") + SourceName(*PLUG(), source)).c_str());
      }
    if (Ring().rows)
    {
      menu.AddSeparator();
      menu.AddItem("Remove modulation");
    }
  }
  void OnContextSelection(int item) override
  {
    using namespace grid_performance;
    if (item >= 0 && item < static_cast<int>(mMenuSources.size()))
    {
      if (PLUG()->AddModulation(mMenuSources[item], mDestination.first, mDestination.second) < 0)
        ShowNotice(GetUI(), "Modulation", "All eight modulation rows are in use. Clear a row on the Modulation page.");
    }
    else if (item == SourceCount)
    {
      const auto v = PLUG()->PerformanceValues();
      for (int row = 0; row < rows; ++row)
        if (static_cast<int>(v[RowParam(row, RowSlot)]) == mDestination.first
            && static_cast<int>(v[RowParam(row, RowDestination)]) == mDestination.second && v[RowParam(row, RowSource)] > 0.)
          PLUG()->ClearModulationRow(row);
    }
    SetDirty(false);
  }
  // Alt/Option-drag adjusts the depth of the knob's first modulation row instead of its value.
  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    mDepthRow = -1;
    if (mod.A && mDestination.first >= 0)
    {
      const auto v = PLUG()->PerformanceValues();
      for (int row = 0; row < grid_performance::rows && mDepthRow < 0; ++row)
        if (grid_performance::RowActive(v, row) && static_cast<int>(v[grid_performance::RowParam(row, grid_performance::RowSlot)]) == mDestination.first
            && static_cast<int>(v[grid_performance::RowParam(row, grid_performance::RowDestination)]) == mDestination.second)
          mDepthRow = row;
      if (mDepthRow >= 0) return;
    }
    IVKnobControl::OnMouseDown(x, y, mod);
  }
  void OnMouseDrag(float x, float y, float dX, float dY, const IMouseMod& mod) override
  {
    if (mDepthRow < 0) { IVKnobControl::OnMouseDrag(x, y, dX, dY, mod); return; }
    const int param = PerformanceParam(grid_performance::RowParam(mDepthRow, grid_performance::RowDepth));
    const double depth = GetDelegate()->GetParam(param)->Value() - dY * (mod.S ? .05 : .5);
    PLUG()->SetParameterFromUI(param, std::clamp(depth, -100., 100.));
    SetDirty(false);
  }
  void OnMouseUp(float x, float y, const IMouseMod& mod) override
  {
    if (mDepthRow < 0) IVKnobControl::OnMouseUp(x, y, mod);
    mDepthRow = -1;
  }
  bool IsDirty() override
  {
    // Rings follow their sources while modulation runs, and any row edit.
    if (!IsHidden() && mDestination.first >= 0)
    {
      const auto ring = Ring();
      if (ring.rows != mLastRing.rows || ring.low != mLastRing.low || ring.high != mLastRing.high
          || (ring.showLive && ring.live != mLastRing.live))
      {
        mLastRing = ring;
        SetDirty(false);
      }
    }
    return IVKnobControl::IsDirty();
  }
  void OnMouseDblClick(float x, float y, const IMouseMod& mod) override
  {
    if (mSlot < 0) { IVKnobControl::OnMouseDblClick(x, y, mod); return; }
    const auto indices = SlotParamIndices(mSlot);
    const auto defaults = SlotDefaultValues(PLUG()->GetSlotEffect(mSlot));
    for (size_t i = 0; i < indices.size(); ++i)
      if (indices[i] == GetParamIdx())
      {
        SetValue(GetParam()->ToNormalized(defaults[i]));
        SetDirty(true);
        return;
      }
  }
  void DrawLabel(IGraphics& g) override
  {
    if (mSlot < 0) { IVKnobControl::DrawLabel(g); return; }
    if (mLabelBounds.H() && mStyle.showLabel)
    {
      auto label = mStyle.labelText;
      label.mFGColor = Tone(PLUG()->GetSlotEffect(mSlot), PLUG()->GetSlotGear(mSlot)).first;
      g.DrawText(label, GetLabelStr(), mLabelBounds, &mBlend);
    }
  }
  void DrawHandle(IGraphics& g, const IRECT& r) override { g.FillCircle(surface, r.MW(), r.MH(), r.W() * .5f, &mBlend); }
  void DrawIndicatorTrack(IGraphics& g, float angle, float cx, float cy, float radius) override
  {
    g.DrawArc(border, cx, cy, radius, -135.f, 135.f, &mBlend, 2.f);
    const int control = parameter_layout::UtilityControl(GetParamIdx());
    const bool centered = control == uPedalCharacter || control == uPedalCompFocus || control == uPDistTight
                          || control == uGranulatorFilter;
    g.DrawArc(muted, cx, cy, radius, centered ? std::min(0.f, angle) : -135.f,
              centered ? std::max(0.f, angle) : angle, &mBlend, 2.f);
    // Modulation ring: the reach of every row on this knob, plus a dot at the live value.
    const auto ring = Ring();
    if (!ring.rows) return;
    const auto at = [&](double offset) {
      return mAngle1 + (mAngle2 - mAngle1) * static_cast<float>(std::clamp(GetValue() + offset, 0., 1.));
    };
    const auto color = SourceColor(ring.source);
    const float outer = radius + 4.f;
    g.DrawArc(color.WithOpacity(.4f), cx, cy, outer, mAngle1, mAngle2, &mBlend, 1.f);
    g.DrawArc(color, cx, cy, outer, at(ring.low), std::max(at(ring.high), at(ring.low) + 1.f), &mBlend, 3.f);
    if (ring.showLive)
    {
      const float a = DegToRad(at(ring.live) - 90.f);
      g.FillCircle(text, cx + outer * std::cos(a), cy + outer * std::sin(a), 2.5f, &mBlend);
    }
  }
  void DrawPointer(IGraphics& g, float angle, float cx, float cy, float radius) override
  { g.DrawRadialLine(text, cx, cy, angle, radius * .55f, radius * .9f, &mBlend, 2.f); }
  void SetDimmed(bool dimmed)
  {
    if (mDimmed == dimmed) return;
    mDimmed = dimmed;
    mBlend.mWeight = mDimmed ? .5f : 1.f;
    SetDirty(false);
  }
  bool IsDimmed() const { return mDimmed; }
private:
  grid_modulation::Ring Ring()
  {
    if (mDestination.first < 0) return {};
    return grid_modulation::DestinationRing(PLUG()->PerformanceValues(), PLUG()->ModulationMonitor(), mDestination.first,
                                            mDestination.second);
  }
  int mSlot;
  std::vector<int> mMenuSources;
  std::pair<int, int> mDestination;
  int mDepthRow = -1;
  bool mDimmed = false;
  grid_modulation::Ring mLastRing;
};
// Small vector icons share the browser glyph's 16 px footprint and stroke weight.
enum class Icon { None, Browse, Settings, Tuner, Modulation, New, Save, Folder, Close, Undo, Redo };
inline void DrawIcon(IGraphics& g, Icon icon, float x, float y, IColor ink)
{
  const auto line = [&](float l, float t, float r, float b) { g.DrawLine(ink, x + l, y + t, x + r, y + b, nullptr, 1.3f); };
  switch (icon)
  {
    case Icon::Browse:
      g.DrawRoundRect(ink, IRECT(x - 8, y - 6, x + 8, y + 6), 1.5f);
      line(-3, -6, -3, 6); line(0, -2, 5, -2); line(0, 2, 5, 2);
      break;
    case Icon::Settings:
      for (int i = 0; i < 8; ++i)
      {
        const float angle = i * 3.14159265f / 4.f;
        line(5.5f * std::cos(angle), 5.5f * std::sin(angle), 8.f * std::cos(angle), 8.f * std::sin(angle));
      }
      g.DrawCircle(ink, x, y, 5.5f, nullptr, 1.3f);
      g.DrawCircle(ink, x, y, 2.f, nullptr, 1.3f);
      break;
    case Icon::Tuner:
      line(-5, -7, -5, 0); line(-5, 0, 0, 4); line(0, 4, 5, 0); line(5, 0, 5, -7); line(0, 4, 0, 8);
      break;
    case Icon::Modulation:
      for (int i = 0; i < 20; ++i)
        line(-8.f + .8f * i, -5.f * std::sin(i * 3.14159265f / 10.f),
             -8.f + .8f * (i + 1), -5.f * std::sin((i + 1) * 3.14159265f / 10.f));
      break;
    case Icon::New:
      line(-6, -8, 2, -8); line(2, -8, 6, -4); line(6, -4, 6, 8); line(6, 8, -6, 8); line(-6, 8, -6, -8);
      line(2, -8, 2, -4); line(2, -4, 6, -4); line(-3, 2, 3, 2); line(0, -1, 0, 5);
      break;
    case Icon::Save:
      line(-7, -7, 4, -7); line(4, -7, 7, -4); line(7, -4, 7, 7); line(7, 7, -7, 7); line(-7, 7, -7, -7);
      g.DrawRect(ink, IRECT(x - 3, y - 7, x + 3, y - 2), nullptr, 1.3f);
      g.DrawRect(ink, IRECT(x - 4, y + 2, x + 4, y + 7), nullptr, 1.3f);
      break;
    case Icon::Folder:
      line(-8, -5, -2, -5); line(-2, -5, 0, -3); line(0, -3, 8, -3);
      line(8, -3, 8, 6); line(8, 6, -8, 6); line(-8, 6, -8, -5);
      break;
    case Icon::Close:
      line(-4, -4, 4, 4); line(-4, 4, 4, -4);
      break;
    case Icon::Undo:
      line(-6, -2, 2, -2); line(2, -2, 6, 1); line(6, 1, 6, 5); line(6, 5, 1, 5);
      line(-6, -2, -2, -6); line(-6, -2, -2, 2);
      break;
    case Icon::Redo:
      line(6, -2, -2, -2); line(-2, -2, -6, 1); line(-6, 1, -6, 5); line(-6, 5, -1, 5);
      line(6, -2, 2, -6); line(6, -2, 2, 2);
      break;
    default: break;
  }
}
inline void IconLabel(IGraphics& g, Icon icon, const char* label, const IRECT& bounds, const IText& style, bool iconOnly = false)
{
  if (icon == Icon::None) { FittedText(g, style, label, bounds); return; }
  if (iconOnly) { DrawIcon(g, icon, bounds.MW(), bounds.MH(), style.mFGColor); return; }
  IRECT measured;
  g.MeasureText(style, label, measured);
  const float width = std::min(bounds.W(), measured.W() + 24.f);
  const float left = style.mAlign == EAlign::Center ? bounds.MW() - width * .5f : bounds.L;
  DrawIcon(g, icon, left + 8.f, bounds.MH(), style.mFGColor);
  // Up to the full bounds: a box exactly as wide as the measured text clips at fractional window scales.
  FittedText(g, style.WithAlign(EAlign::Near), label, IRECT(left + 24.f, bounds.T, bounds.R, bounds.B));
}
inline void DrawEditorBackground(IGraphics& g, const IRECT& bounds)
{
  g.FillRect(editorBackground, bounds);
  g.DrawLine(border.WithOpacity(.7f), bounds.L, bounds.T, bounds.R, bounds.T);
}
inline void VisualizationBackground(IGraphics& g, const IRECT& bounds)
{
  g.FillRoundRect(background, bounds, 3.f);
}
class DropBackground : public IPanelControl
{
public:
  DropBackground(const IRECT& bounds, const IColor& color) : IPanelControl(bounds, color) { SetIgnoreMouse(false); }
  void OnDrop(const char* str) override { HandleControlDropSingle(this, str, std::nullopt); }
  void OnDropMultiple(const std::vector<const char*>& paths) override { HandleControlDropMultiple(this, paths, std::nullopt); }
};
class EditorBackground : public IControl
{
public:
  explicit EditorBackground(const IRECT& bounds) : IControl(bounds) { SetIgnoreMouse(true); }
  void Draw(IGraphics& g) override { DrawEditorBackground(g, mRECT); }
};
class Button : public IVButtonControl
{
public:
  Button(const IRECT& r, IActionFunction action, const char* label, Icon icon = Icon::None, bool iconOnly = false,
         IColor ink = text)
  : IVButtonControl(r, action, label, Style().WithLabelText(Text(14.f, ink, EAlign::Center)))
  , mIcon(icon), mIconOnly(iconOnly), mInk(ink)
  {
  }
  // iPlug2 releases a pressed button only at the end of a click animation; these actions run
  // directly, so release it on mouse-up instead of leaving it drawn pressed.
  void OnMouseUp(float x, float y, const IMouseMod& mod) override
  {
    IVButtonControl::OnMouseUp(x, y, mod);
    SetValue(0.);
    SetDirty(false);
  }
  void OnDrop(const char* str) override { HandleControlDropSingle(this, str, std::nullopt); }
  void OnDropMultiple(const std::vector<const char*>& paths) override { HandleControlDropMultiple(this, paths, std::nullopt); }
  void Draw(IGraphics& g) override { DrawBox(g, mRECT.GetHPadded(-6.f)); }
protected:
  // The box tabs, scene buttons and selectors share: 3 px corners on the full bounds, so
  // every header box has the same height, outline and text baseline.
  void DrawBox(IGraphics& g, const IRECT& labelBounds)
  {
    g.FillRoundRect(GetValue() > .5 ? IColor(255, 49, 53, 59) : surface, mRECT, 3.f);
    g.DrawRoundRect(mMouseIsOver && !IsDisabled() ? muted : border, mRECT, 3.f);
    IconLabel(g, mIcon, GetLabelStr(), labelBounds, Text(14.f, IsDisabled() ? muted : mInk, EAlign::Center), mIconOnly);
  }
private:
  Icon mIcon;
  bool mIconOnly;
  IColor mInk;
};
class DropdownButton : public IControl
{
public:
  DropdownButton(const IRECT& r, std::function<void(IPopupMenu&)> populate,
                 std::function<void(int)> onChoose, const char* label)
  : IControl(r), mPopulate(std::move(populate)), mOnChoose(std::move(onChoose)), mLabel(label ? label : "")
  {}
  void SetLabelStr(const char* label)
  {
    const std::string next = label ? label : "";
    if (mLabel == next) return;
    mLabel = next;
    SetDirty(false);
  }
  const char* GetLabelStr() const { return mLabel.c_str(); }
  void Draw(IGraphics& g) override
  {
    g.FillRoundRect(surface, mRECT, 3.f);
    g.DrawRoundRect(mMouseIsOver && !IsDisabled() ? muted : border, mRECT, 3.f);
    FittedText(g, Text(14.f, IsDisabled() ? muted : text, EAlign::Center), mLabel,
               IRECT(mRECT.L + 8.f, mRECT.T, mRECT.R - 22.f, mRECT.B));
    g.DrawLine(muted, mRECT.R - 14.f, mRECT.MH() - 2.f, mRECT.R - 10.f, mRECT.MH() + 2.f);
    g.DrawLine(muted, mRECT.R - 10.f, mRECT.MH() + 2.f, mRECT.R - 6.f, mRECT.MH() - 2.f);
  }
  void OnMouseDown(float, float, const IMouseMod& mod) override
  {
    if (!mod.L || IsDisabled() || !GetUI()) return;
    mMenu.Clear();
    if (mPopulate) mPopulate(mMenu);
    if (mMenu.NItems() > 0) GetUI()->CreatePopupMenu(*this, mMenu, mRECT);
  }
  void OnPopupMenuSelection(IPopupMenu* menu, int) override
  {
    if (const auto* item = menu ? menu->GetChosenItem() : nullptr)
      if (mOnChoose) mOnChoose(item->GetTag());
  }
private:
  std::function<void(IPopupMenu&)> mPopulate;
  std::function<void(int)> mOnChoose;
  std::string mLabel;
  IPopupMenu mMenu;
};
class HintLabel : public ITextControl
{
public:
  HintLabel(const IRECT& r, const char* label, const IText& style, const char* hint, Icon icon = Icon::None)
  : ITextControl(r, label, style)
  , mIcon(icon)
  {
    SetIgnoreMouse(false);
    SetTooltip(hint);
  }
  void Draw(IGraphics& g) override
  {
    if (mIcon == Icon::None) ITextControl::Draw(g);
    else IconLabel(g, mIcon, GetStr(), mRECT, mText);
  }
private:
  Icon mIcon;
};
// The module's primary mode/type selector (Pedal Drive style, Cosmic Echo topology,
// filter mode and so on), or empty when the module has none. Binary switches such as
// Notch or Vibrato stay in the parameter row and are not repeated here.
inline std::string SlotModeName(const PLUG_CLASS_NAME& plug, int slot)
{
  if (!plug.GetSlotPath(slot).empty()) return {}; // Captures and IRs show their file name.
  const auto effect = plug.GetSlotEffect(slot);
  const auto flag = [&](int p) { return plug.GetParam(SlotUtilityParam(slot, p))->Bool(); };
  for (int p = 0; p < kUtilityControls; ++p)
  {
    const auto choices = EffectChoices(p);
    if (choices.empty() || p == uTempoDivision || !IsAlgorithmMode(p)) continue;
    if (!effect_presentation::Visible(effect, p, flag(uTempoSync), flag(uEQMode), flag(uVibeMode), flag(uParamLowMode)))
      continue;
    const int value = plug.GetParam(SlotUtilityParam(slot, p))->Int();
    if (value < 0 || value >= static_cast<int>(choices.size())) continue;
    return choices[value];
  }
  return {};
}

class ModuleButton : public Button
{
public:
  using Button::Button;
  void SetModeStr(const char* mode)
  {
    if (mMode == mode) return;
    mMode = mode ? mode : "";
    SetDirty(false);
  }
  void Draw(IGraphics& g) override
  {
    const auto area = IRECT(mRECT.L, mRECT.T, mRECT.R - 16, mRECT.B);
    // Name first, then the mode as a smaller muted suffix, and only when the whole
    // pairing fits: a long name can never push the mode outside the header.
    if (!mMode.empty())
    {
      const auto style = Text(17.f);
      IRECT name;
      g.MeasureText(style, GetLabelStr(), name);
      const auto suffix = std::string("  \u00b7  ") + mMode;
      IRECT mode;
      g.MeasureText(Text(12.f, muted), suffix.c_str(), mode);
      if (name.W() + mode.W() <= area.W())
      {
        FittedText(g, style, GetLabelStr(), IRECT(area.L, area.T, area.L + name.W() + 1.f, area.B));
        FittedText(g, Text(12.f, muted), suffix,
                   IRECT(area.L + name.W(), area.T, area.L + name.W() + mode.W() + 1.f, area.B));
        const float arrowY = mRECT.MH();
        g.DrawLine(muted, mRECT.R - 11, arrowY - 2, mRECT.R - 7, arrowY + 2);
        g.DrawLine(muted, mRECT.R - 7, arrowY + 2, mRECT.R - 3, arrowY - 2);
        return;
      }
    }
    FittedText(g, Text(17.f), GetLabelStr(), area);
    g.DrawLine(muted, mRECT.R - 11, mRECT.MH() - 2, mRECT.R - 7, mRECT.MH() + 2);
    g.DrawLine(muted, mRECT.R - 7, mRECT.MH() + 2, mRECT.R - 3, mRECT.MH() - 2);
  }

private:
  std::string mMode;
};
// Browser star: an outline when unrated, filled yellow, orange or red as it is cycled.
inline void DrawBrowserStar(IGraphics& g, float cx, float cy, float radius, int level)
{
  static const IColor colors[] = {muted, IColor(255, 246, 206, 74),
                                  IColor(255, 244, 148, 56), IColor(255, 232, 82, 74)};
  const int index = level >= 1 && level <= nam_library::kStarLevels ? level : 0;
  g.PathClear();
  for (int point = 0; point < 10; ++point)
  {
    const float angle = -1.5707963f + point * 0.62831853f; // Start at the top point.
    const float r = point % 2 == 0 ? radius : radius * .44f;
    const float x = cx + r * std::cos(angle), y = cy + r * std::sin(angle);
    if (point == 0) g.PathMoveTo(x, y);
    else g.PathLineTo(x, y);
  }
  g.PathClose();
  if (index) g.PathFill(colors[index]);
  else g.PathStroke(colors[0].WithOpacity(.7f), 1.2f);
}
class BrowserButton : public Button
{
public:
  using Button::Button;
  void Draw(IGraphics& g) override
  {
    Button::Draw(g);
    DrawIcon(g, Icon::Browse, mRECT.MW(), mRECT.MH(), muted);
  }
};
class StarButton : public Button
{
public:
  using Button::Button;
  void SetLevel(int level)
  {
    if (mLevel != level) { mLevel = level; SetDirty(false); }
  }
  void Draw(IGraphics& g) override
  {
    Button::Draw(g);
    DrawBrowserStar(g, mRECT.MW(), mRECT.MH(), 7.f, mLevel);
  }
private:
  int mLevel = 0;
};
// The selected side is the editor's browse target. The dot shows file status.
class IRSideButton : public Button
{
public:
  enum class Status { Empty, Loaded, Missing };
  IRSideButton(const IRECT& r, const char* label, IActionFunction click, std::function<void()> menu)
  : Button(r, std::move(click), label)
  , mMenuAction(std::move(menu))
  {
  }
  void SetSideState(bool selected, Status status)
  {
    if (mSelected == selected && mStatus == status) return;
    mSelected = selected; mStatus = status;
    SetDirty(false);
  }
  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    if (mod.R) { if (mMenuAction) mMenuAction(); return; }
    Button::OnMouseDown(x, y, mod);
  }
  void Draw(IGraphics& g) override
  {
    g.FillRoundRect(mSelected ? accent.WithOpacity(.16f) : surface, mRECT, 3.f);
    const auto outline = mSelected ? accent : mMouseIsOver ? muted : border;
    g.DrawRoundRect(outline, mRECT, 3.f);
    g.DrawText(Text(13.f, mSelected ? accent : text, EAlign::Center), GetLabelStr(),
               IRECT(mRECT.L + 3.f, mRECT.T, mRECT.R - 10.f, mRECT.B));
    if (mStatus == Status::Loaded)
      g.FillCircle(cabColor, mRECT.R - 7.f, mRECT.MH(), 2.5f);
    else
      g.DrawCircle(mStatus == Status::Missing ? IColor(255, 238, 147, 122) : muted,
                   mRECT.R - 7.f, mRECT.MH(), 2.5f);
  }
private:
  std::function<void()> mMenuAction;
  bool mSelected = false;
  Status mStatus = Status::Empty;
};
inline float CategoryBadges(IGraphics& g, SlotEffect effect, nam_library::Gear gear, const IRECT& r,
                            float font, bool right = false, const char* overrideLabel = nullptr, float opacity = 1.f,
                            bool draw = true, bool longIR = false)
{
  const auto tone = Tone(effect, gear);
  std::array<std::pair<const char*, IColor>, 2> badges{{{tone.label, tone.first}, {"", tone.second}}};
  int count = 1;
  if (overrideLabel) badges[0] = {overrideLabel, muted};
  else if (effect == SlotEffect::CabinetIR && longIR)
    badges[0] = {"Long IR", reverbColor};
  else if (effect == SlotEffect::CabinetIR || (effect == SlotEffect::NAM && gear == nam_library::Gear::Cabinet))
    badges[0] = {"Cab", cabColor};
  else if (effect == SlotEffect::NAM)
  {
    if (gear == nam_library::Gear::AmpCab) { badges[0] = {"Amp", ampColor}; badges[1] = {"Cab", cabColor}; count = 2; }
    else if (gear == nam_library::Gear::AmpHead) badges[0] = {"Amp", ampColor};
    else if (gear == nam_library::Gear::Unknown) badges[0] = {"Capture", neutralColor};
  }
  std::array<float, 2> widths{};
  float total = 0.;
  for (int i = 0; i < count; ++i)
  {
    IRECT measured; g.MeasureText(Text(font), badges[i].first, measured);
    widths[i] = measured.W() + 12.f; total += widths[i] + (i ? 5.f : 0.f);
  }
  float x = right ? r.R - total : r.L;
  const float left = x;
  for (int i = 0; i < count; ++i)
  {
    const IRECT box(x, r.T, x + widths[i], r.B);
    if (draw)
    {
      g.FillRoundRect(badges[i].second.WithOpacity(.10f * opacity), box, 3.f);
      g.DrawRoundRect(badges[i].second.WithOpacity(.55f * opacity), box, 3.f);
      g.DrawText(Text(font, badges[i].second.WithOpacity(opacity), EAlign::Center), badges[i].first, box);
    }
    x = box.R + 5.f;
  }
  return right ? left : x - 5.f;
}
// Flow controls share numeric entry below the dial and double-click reset.
class FlowKnob : public Knob
{
public:
  using Knob::Knob;
};

// The label has no parameter binding: text entry accepts names and never emits
// a macro value or automation gesture while renaming.
class MacroLabel : public IControl
{
public:
  MacroLabel(const IRECT& r, int macro, bool compact = false)
  : IControl(r), mMacro(macro), mFont(compact ? 15.f : 14.f)
  {
    SetTextEntryLength(32);
    SetTooltip("Double-click to name this macro. Names are saved with the rig; clear the name to restore Macro 1–4.");
  }
  void Draw(IGraphics& g) override
  {
    const bool assigned = PLUG()->IsMacroAssigned(mMacro);
    FittedText(g, Text(mFont, assigned ? accent : muted.WithOpacity(.5f), EAlign::Center),
               PLUG()->GetMacroName(mMacro), mRECT);
  }
  void OnMouseDblClick(float, float, const IMouseMod&) override
  {
    auto entryText = Text(mFont, text, EAlign::Center);
    entryText.mTextEntryBGColor = surface;
    entryText.mTextEntryFGColor = text;
    GetUI()->CreateTextEntry(*this, entryText, mRECT.GetPadded(2.f), PLUG()->GetMacroName(mMacro).c_str());
  }
  void OnTextEntryCompletion(const char* name, int) override { PLUG()->SetMacroName(mMacro, name); }
  bool IsDirty() override
  {
    if (!IsHidden())
    {
      const auto name = PLUG()->GetMacroName(mMacro);
      const bool assigned = PLUG()->IsMacroAssigned(mMacro);
      if (name != mLastName || assigned != mLastAssigned)
      {
        mLastName = name; mLastAssigned = assigned; SetDirty(false);
      }
    }
    return IControl::IsDirty();
  }
private:
  int mMacro;
  float mFont;
  std::string mLastName;
  bool mLastAssigned = false;
};

class MacroKnob : public FlowKnob
{
public:
  MacroKnob(const IRECT& r, int macro, bool compact = false)
  : FlowKnob(r, PerformanceParam(grid_performance::macros[macro]), grid_performance::parameters[grid_performance::macros[macro]].label, compact)
  , mMacro(macro)
  {
    SetTooltip("Macro: a manual or host-automated source. Assign it on the Modulation page or by right-clicking a module knob. Unassigned macros are dimmed.");
  }
  IRECT NameBounds() const { return IRECT(mRECT.L + 2, mLabelBounds.T, mRECT.R - 2, mLabelBounds.B); }
  void Draw(IGraphics& g) override
  {
    mBlend.mWeight = PLUG()->IsMacroAssigned(mMacro) ? 1.f : .5f;
    FlowKnob::Draw(g);
  }
  void DrawLabel(IGraphics&) override {} // Drawn and edited by its separate MacroLabel.
  bool IsDirty() override
  {
    if (!IsHidden())
    {
      const bool assigned = PLUG()->IsMacroAssigned(mMacro);
      if (assigned != mLastAssigned) { mLastAssigned = assigned; SetDirty(false); }
    }
    return FlowKnob::IsDirty();
  }
private:
  int mMacro;
  bool mLastAssigned = false;
};

inline IRECT ControlBounds(int position, grid_layout::DialGrid grid = {})
{
  const float left = grid.Left(position);
  const float top = grid_layout::knobTop + grid.Row(position) * grid_layout::knobRowPitch;
  return IRECT(left + 4.f, top, left + grid.Width(position) - 4.f, top + grid_layout::knobBottom - grid_layout::knobTop);
}
// The box of a switch or choice in the dial grid, centred on the dial height of the knobs.
inline IRECT KnobAlignedBox(const IRECT& bounds)
{
  const float centre = bounds.T + grid_layout::knobCenter;
  return IRECT(bounds.L + 12, centre - grid_layout::knobBoxHalfHeight, bounds.R - 12, centre + grid_layout::knobBoxHalfHeight);
}
inline IRECT HeaderControlBounds(SlotEffect effect, int control)
{
  const auto area = effect_presentation::HeaderBounds(effect, control);
  return IRECT(area.left, grid_layout::optionsTop, area.right, grid_layout::optionsBottom);
}

class Toggle : public IVToggleControl
{
public:
  // A selector shows only its label and lights up while on, like a selected tab.
  Toggle(const IRECT& r, int param, const char* label = "", bool selector = false, Icon icon = Icon::None)
  : IVToggleControl(r, param, label, Style(), "OFF", "ON")
  , mLabel(label)
  , mSelector(selector)
  , mIcon(icon)
  {
  }
  void SetDimmed(bool dimmed)
  {
    if (mDimmed == dimmed) return;
    mDimmed = dimmed;
    mBlend.mWeight = mDimmed ? .5f : 1.f;
    SetDirty(false);
  }
  void OnDrop(const char* str) override { HandleControlDropSingle(this, str, std::nullopt); }
  void OnDropMultiple(const std::vector<const char*>& paths) override { HandleControlDropMultiple(this, paths, std::nullopt); }
  bool IsDimmed() const { return mDimmed; }
  void Draw(IGraphics& g) override
  {
    const bool tall = mRECT.H() > 60.f;
    if (tall)
    {
      const int slot = SlotControlOwner(GetParamIdx());
      const auto labelColor = slot < 0 ? muted : Tone(PLUG()->GetSlotEffect(slot), PLUG()->GetSlotGear(slot)).first;
      g.DrawText(Text(15.f, labelColor, EAlign::Center), mLabel.c_str(), mRECT.GetFromTop(14), &mBlend);
    }
    const auto button = tall ? KnobAlignedBox(mRECT) : mRECT;
    const bool on = GetValue() >= .5;
    if (mSelector)
    {
      g.FillRoundRect(on ? accent.WithOpacity(.18f) : surface, button, 3.f, &mBlend);
      g.DrawRoundRect(on ? accent : mMouseIsOver ? muted : border, button, 3.f, &mBlend);
      IconLabel(g, mIcon, mLabel.c_str(), button.GetHPadded(-6.f), Text(14.f, on ? accent : text, EAlign::Center));
      return;
    }
    g.FillRoundRect(on ? IColor(255, 49, 53, 59) : surface, button, 3.f, &mBlend);
    g.DrawRoundRect(on ? muted : border, button, 3.f, &mBlend);
    const int control = parameter_layout::UtilityControl(GetParamIdx());
    const std::string caption = !tall && control == uEQMode ? on ? "Band: Notch" : "Band: Bell"
      : control == uPedalCompAttack ? on ? "Slow" : "Fast"
      : !tall && !mLabel.empty() ? mLabel + (on ? ": ON" : ": OFF") : on ? "ON" : "OFF";
    g.DrawText(Text(13.f, text, EAlign::Center), caption.c_str(), button, &mBlend);
  }
  bool IsHit(float x, float y) const override { return mRECT.Contains(x, y); }

private:
  std::string mLabel;
  bool mSelector = false;
  bool mDimmed = false;
  Icon mIcon;
};

// A slot ID that doubles as its enable switch: filled in the module's hue while the
// module runs, outlined and dimmed while it is bypassed. The grid card and the module
// header share it, so the ID itself is the one bypass control.
inline void DrawSlotIdSwitch(IGraphics& g, const IRECT& pill, const char* id, float size, IColor color,
                             bool enabled, bool hover, bool selected = false)
{
  const float radius = .5f * pill.H();
  if (enabled)
  {
    g.FillRoundRect(color.WithOpacity(hover ? .3f : selected ? .24f : .18f), pill, radius);
    g.DrawRoundRect(color.WithOpacity(hover ? 1.f : .75f), pill, radius, nullptr, 1.2f);
  }
  else
  {
    if (hover) g.FillRoundRect(color.WithOpacity(.08f), pill, radius);
    g.DrawRoundRect(hover ? muted : border, pill, radius, nullptr, 1.2f);
  }
  const auto ink = enabled ? (selected || hover ? Brighten(color, .3f) : color) : hover ? muted : IColor::LinearInterpolateBetween(border, muted, .5f);
  g.DrawText(Text(size, ink, EAlign::Center), id, pill);
}
// Width of the switch around an ID drawn at `size`.
inline float SlotIdSwitchWidth(IGraphics& g, const char* id, float size)
{
  IRECT text; g.MeasureText(Text(size), id, text);
  return text.W() + .9f * size;
}

// The module header's enable switch: the slot ID, as on the grid card.
class EnableButton : public IVToggleControl
{
public:
  EnableButton(const IRECT& bounds, int parameter)
  : IVToggleControl(bounds, parameter, "Enabled", Style(), "OFF", "ON")
  {
    SetTooltip("Click the slot ID to enable or bypass this module, as on its grid card; automatable by your DAW.");
  }
  bool IsHit(float x, float y) const override { return mRECT.Contains(x, y); }
  void Draw(IGraphics& g) override
  {
    const int slot = SlotControlOwner(GetParamIdx());
    const auto color = Tone(PLUG()->GetSlotEffect(slot), PLUG()->GetSlotGear(slot)).first;
    auto id = GridSlotName(static_cast<size_t>(slot));
    id.erase(std::remove(id.begin(), id.end(), ' '), id.end());
    DrawSlotIdSwitch(g, mRECT.GetVPadded(-1.f), id.c_str(), kHeaderIdSize, color, GetValue() >= .5, mMouseIsOver);
  }
  static constexpr float kHeaderIdSize = 18.f;
};

inline void DisableTunerFromUI(IGraphics* ui)
{
  auto* button = ui->GetControlWithTag(kCtrlTagTunerButton);
  auto* delegate = button->GetDelegate();
  delegate->BeginInformHostOfParamChangeFromUI(kTunerActive);
  delegate->SendParameterValueFromUI(kTunerActive, 0.);
  button->SetValue(0.);
  button->SetDirty(false);
  delegate->EndInformHostOfParamChangeFromUI(kTunerActive);
}

class Choice : public IControl
{
public:
  Choice(const IRECT& bounds, int parameter, int control, const char* label = "")
  : IControl(bounds, parameter), mControl(control), mLabel(label) {}
  void Draw(IGraphics& g) override
  {
    const bool tall = mRECT.H() > 60.f;
    if (tall)
    {
      const int slot = SlotControlOwner(GetParamIdx());
      const auto color = Tone(PLUG()->GetSlotEffect(slot), PLUG()->GetSlotGear(slot)).first;
      g.DrawText(Text(15.f, color, EAlign::Center), mLabel.c_str(), mRECT.GetFromTop(14));
    }
    const auto box = Box();
    const bool dropdown = effect_presentation::ChoiceDropdown(mControl);
    WDL_String label; GetParam()->GetDisplay(GetValue(), true, label);
    const std::string caption = tall || mLabel.empty() ? std::string(label.Get()) : mLabel + ": " + label.Get();
    g.FillRoundRect(surface, box, 3.f); g.DrawRoundRect(mMouseIsOver ? muted : border, box, 3.f);
    FittedText(g, Text(13.f, text, EAlign::Center), caption, IRECT(box.L + 5, box.T, box.R - (dropdown ? 20 : 5), box.B));
    if (dropdown)
    {
      g.DrawLine(muted, box.R - 14, box.MH() - 2, box.R - 10, box.MH() + 2);
      g.DrawLine(muted, box.R - 10, box.MH() + 2, box.R - 6, box.MH() - 2);
    }
  }
  void OnMouseDown(float, float, const IMouseMod& mod) override
  {
    if (!mod.L) return;
    const int value = static_cast<int>(GetParam()->FromNormalized(GetValue()));
    if (!effect_presentation::ChoiceDropdown(mControl))
    {
      const int next = value >= GetParam()->GetMax() ? static_cast<int>(GetParam()->GetMin()) : value + 1;
      SetValueFromUserInput(GetParam()->ToNormalized(next));
      return;
    }
    mMenu.Clear();
    const auto choices = EffectChoices(mControl);
    for (size_t i = 0; i < choices.size(); ++i)
    {
      const int option = static_cast<int>(GetParam()->GetMin()) + static_cast<int>(i);
      std::string caption = choices[i];
      const char* description = effect_presentation::ChoiceDescription(mControl, option);
      if (*description) caption += std::string(" - ") + description;
      mMenu.AddItem(new IPopupMenu::Item(caption.c_str(), option == value ? IPopupMenu::Item::kChecked : 0, option));
    }
    GetUI()->CreatePopupMenu(*this, mMenu, Box());
  }
  void OnPopupMenuSelection(IPopupMenu* menu, int) override
  {
    if (const auto* item = menu ? menu->GetChosenItem() : nullptr)
      if (item->GetTag() != static_cast<int>(GetParam()->FromNormalized(GetValue())))
        SetValueFromUserInput(GetParam()->ToNormalized(item->GetTag()));
  }
private:
  IRECT Box() const
  { return mRECT.H() > 60.f ? KnobAlignedBox(mRECT) : mRECT; }
  int mControl;
  std::string mLabel;
  IPopupMenu mMenu;
};

// One peak scale for the grid IN/OUT and every module meter: -60 to +6 dBFS. The line marks
// 0 dBFS; level above it draws red, and a clip lamp keeps the overs red for a while.
inline constexpr double kMeterFloorDB = -60., kMeterCeilingDB = 6., kClipHoldSeconds = 2.;
inline float MeterY(const IRECT& r, double level)
{
  const double db = 20. * std::log10(std::max(1.e-8, level));
  return r.B - r.H() * static_cast<float>(std::clamp((db - kMeterFloorDB) / (kMeterCeilingDB - kMeterFloorDB), 0., 1.));
}
inline void DrawMeterBar(IGraphics& g, const IRECT& r, double level, IColor fill, bool clipped)
{
  g.FillRect(surface, r); // Opaque track covers wiring drawn behind it.
  g.DrawRect(border, r);
  const float zero = MeterY(r, 1.), y = MeterY(r, level);
  g.FillRect(fill, IRECT(r.L, std::max(y, zero), r.R, r.B));
  if (clipped) g.FillRect(COLOR_RED, IRECT(r.L, r.T, r.R, zero));
  else if (y < zero) g.FillRect(COLOR_RED, IRECT(r.L, y, r.R, zero));
  g.DrawLine(text.WithOpacity(.8f), r.L - 1.f, zero, r.R + 1.f, zero);
}
class FlowMeter : public IControl
{
public:
  FlowMeter(const IRECT& bar, const IRECT& readout, int point)
  : IControl(IRECT(std::min(bar.L - 16.f, readout.L), bar.T - 6.f, std::max(bar.R + 16.f, readout.R), readout.B))
  , mBar(bar), mReadout(readout), mPoint(point)
  {
    SetTooltip("Click the meter to inspect the signal here. Click the red clip cap at the top to clear a clip indicator. "
               "Stereo peak meter from -60 to +6 dBFS with -12, -6 and 0 dBFS marks.");
  }
  IRECT ClipCapHitRect() const { return IRECT(mBar.L - 4.f, mBar.T - 8.f, mBar.R + 4.f, mBar.T + 4.f); }
  bool IsHit(float x, float y) const override
  { return mBar.GetPadded(4.f).Contains(x, y) || mReadout.Contains(x, y) || ClipCapHitRect().Contains(x, y); }
  void OnMouseDown(float x, float y, const IMouseMod&) override
  {
    // Reserve the top clip cap for clearing the clip latch so clicking the meter bar or readout
    // always opens Signal Monitor even during continuous clipping.
    if ((mClipLatched || Now() < mClipUntil) && ClipCapHitRect().Contains(x, y))
    {
      mClipLatched = false;
      mClipUntil = 0.;
      SetDirty(false);
      return;
    }
    PLUG()->ShowSignalMonitor(mPoint);
  }
  void OnMsgFromDelegate(int message, int size, const void* data) override
  {
    using Packet = iplug::ISenderData<1, std::pair<float, float>>;
    if (message == 0 && data && size == sizeof(Packet))
    {
      const auto& values = static_cast<const Packet*>(data)->vals[0];
      mLevels[0].Receive(0., values.first); mLevels[1].Receive(0., values.second);
      if (std::max(values.first, values.second) >= 1.f)
      {
        mClipUntil = Now() + kClipHoldSeconds;
        mClipLatched = true;
      }
      SetDirty(false);
    }
  }
  bool IsDirty() override
  {
    const double now = Now();
    for (auto& level : mLevels) level.Tick(std::max(0., now - mTick), false);
    mTick = now;
    if (mLevels[0].peak > 0. || mLevels[1].peak > 0. || now < mClipUntil + .1) SetDirty(false);
    return IControl::IsDirty();
  }
  void Draw(IGraphics& g) override
  {
    const bool clipped = mClipLatched || Now() < mClipUntil;
    const float width = (mBar.W() - 1.f) * .5f;
    for (int channel = 0; channel < 2; ++channel)
    {
      const float left = mBar.L + channel * (width + 1.f);
      DrawMeterBar(g, IRECT(left, mBar.T, left + width, mBar.B), mLevels[channel].peak, muted, clipped);
    }
    // Sticky clip LED cap above the meter bar; click cap to clear.
    const IRECT cap(mBar.L, mBar.T - 4.f, mBar.R, mBar.T - 1.f);
    g.FillRect(clipped ? COLOR_RED : border.WithOpacity(.35f), cap);

    // Subtle -12 / -6 / 0 dB ticks with non-overlapping 0 and -12 labels tucked clear of wiring.
    const bool labelsRight = mPoint < 0;
    const auto yAtDb = [&](double db) {
      const float frac = static_cast<float>(std::clamp((db - kMeterFloorDB) / (kMeterCeilingDB - kMeterFloorDB), 0., 1.));
      return mBar.B - mBar.H() * frac;
    };
    const auto tickStyle = Text(8.f, muted.WithOpacity(.72f), labelsRight ? EAlign::Near : EAlign::Far);
    for (const auto& [db, label] : {std::pair{0., "0"}, std::pair{-6., ""}, std::pair{-12., "-12"}})
    {
      const float ty = yAtDb(db);
      const float tx0 = labelsRight ? mBar.R + 1.f : mBar.L - 3.f;
      const float tx1 = labelsRight ? mBar.R + 3.f : mBar.L - 1.f;
      g.DrawLine(db == 0. ? text.WithOpacity(.75f) : muted.WithOpacity(.5f), tx0, ty, tx1, ty, nullptr, 1.f);
      if (label[0])
      {
        const IRECT lblRect = labelsRight
          ? IRECT(mBar.R + 3.5f, ty - 4.5f, mBar.R + 16.f, ty + 4.5f)
          : IRECT(mBar.L - 16.f, ty - 4.5f, mBar.L - 3.5f, ty + 4.5f);
        g.DrawText(tickStyle, label, lblRect);
      }
    }

    g.FillRect(background, mReadout);
    const double peak = std::max(mLevels[0].peak, mLevels[1].peak);
    WDL_String held;
    if (peak < 3.16227766e-5) held.Set("-inf");
    else held.SetFormatted(40, "%.1f", 20. * std::log10(peak));
    g.DrawText(Text(14.f, clipped ? COLOR_RED : text, EAlign::Center), held.Get(), mReadout);
  }
private:
  static double Now() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
  int mPoint;
  IRECT mBar, mReadout;
  std::array<LevelReadout, 2> mLevels;
  double mTick = Now(), mClipUntil = 0.;
  bool mClipLatched = false;
};
class SlotMeterTap : public IControl
{
public:
  SlotMeterTap(const IRECT& r, int point, bool input = false) : IControl(r), mPoint(point)
  { SetTooltip(input ? "Click to inspect the signal before this slot in Signal Monitor."
                     : "Click the output meter to inspect the stereo signal after this slot, including when empty or bypassed."); }
  void OnMouseDown(float, float, const IMouseMod&) override { PLUG()->ShowSignalMonitor(mPoint); }
  void Draw(IGraphics&) override {} // The slot card draws the meter beneath this hit target.
private:
  int mPoint;
};

class Editor : public IContainerBase
{
public:
  Editor(const IRECT& r, std::function<void(IGraphics&)> draw, std::optional<size_t> slot = std::nullopt)
  : IContainerBase(r)
  , mDraw(std::move(draw))
  , mSlot(slot)
  {
  }
  void Draw(IGraphics& g) override { mDraw(g); }
  void OnDrop(const char* str) override { HandleControlDropSingle(this, str, mSlot); }
  void OnDropMultiple(const std::vector<const char*>& paths) override { HandleControlDropMultiple(this, paths, mSlot); }

private:
  std::function<void(IGraphics&)> mDraw;
  std::optional<size_t> mSlot;
};

// The selected module's input and output levels, drawn in the visualization footer: RMS bar
// over the last 0.4 s, held peak tick (1.5 s, then 12 dB/second), red above 0 dBFS and for
// 2 s after an over. Values read RMS / peak in dB; Gain is the RMS change.
struct ModuleLevels
{
  static double Now()
  { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
  // The same peaks the slot's card meters receive.
  void Push(double inputPeak, double outputPeak)
  {
    const double now = Now();
    Advance(now);
    mPeaks[0].Receive(0., inputPeak); mPeaks[1].Receive(0., outputPeak);
    if (inputPeak >= 1.) mClipUntil[0] = now + kClipHoldSeconds;
    if (outputPeak >= 1.) mClipUntil[1] = now + kClipHoldSeconds;
  }
  void Advance(double now)
  {
    const double elapsed = std::max(0., now - mTick);
    mTick = now;
    for (auto& peak : mPeaks)
      if (peak.peak > 0.) peak.Tick(elapsed, false);
  }
  bool Moving() const { return mPeaks[0].peak > 0. || mPeaks[1].peak > 0.; }
  double Peak(int index) const { return mPeaks[index].peak; }
  bool Clipped(int index) const { return Now() < mClipUntil[index]; }
private:
  std::array<LevelReadout, 2> mPeaks;
  std::array<double, 2> mClipUntil{};
  double mTick = 0.;
};

// Compact enough to share the visualization footer with the module's own hint text.
// The caller passes the plot's inner bounds, so the meters share the chart's margins.
inline void DrawModuleLevels(IGraphics& g, const IRECT& r, const LevelComparison& levels,
                             const ModuleLevels& state, IColor ink)
{
  // Each readout sits by its own bar; a wider gap separates the IN and OUT groups.
  const float y = r.MH(), labelWidth = 24.f, valueWidth = 66.f, groupGap = 18.f, gainWidth = 64.f;
  const float barWidth = std::max(34.f, (r.W() - gainWidth) * .5f - labelWidth - 3.f - valueWidth - groupGap);
  float x = r.L;
  const auto meter = [&](const char* label, const LevelComparison::Side& side, int index) {
    g.DrawText(Text(12.f, muted), label, IRECT(x, r.T, x + labelWidth, r.B));
    const IRECT track(x + labelWidth, y - 3.f, x + labelWidth + barWidth, y + 3.f);
    const auto at = [&](double db) {
      return track.L + track.W() * static_cast<float>(std::clamp((db - kMeterFloorDB) / (kMeterCeilingDB - kMeterFloorDB), 0., 1.));
    };
    const auto dB = [](double level) { return 20. * std::log10(std::max(level, 1.e-6)); };
    const float zero = at(0.);
    const double peak = state.Peak(index);
    const bool clipped = state.Clipped(index);
    g.FillRect(surface, track);
    if (levels.valid) g.FillRect(ink.WithOpacity(.75f), IRECT(track.L, track.T, std::min(zero, at(side.rmsDB)), track.B));
    if (clipped || peak > 1.) g.FillRect(COLOR_RED, IRECT(zero, track.T, clipped ? track.R : at(dB(peak)), track.B));
    for (double markDb : {-12., -6.})
      g.DrawLine(border.WithOpacity(.65f), at(markDb), track.T - 1.f, at(markDb), track.B + 1.f);
    g.DrawLine(text.WithOpacity(.8f), zero, track.T - 1.f, zero, track.B + 1.f);
    if (peak > 0.) g.DrawLine(text, at(dB(peak)), track.T - 2.f, at(dB(peak)), track.B + 2.f, nullptr, 1.5f);
    WDL_String value;
    if (levels.valid && peak > 0.) value.SetFormatted(32, "%.1f/%.1f", side.rmsDB, dB(peak));
    else if (peak > 0.) value.SetFormatted(32, "-/%.1f", dB(peak));
    else value.Set("-");
    g.DrawText(Text(12.f, clipped ? COLOR_RED : text, EAlign::Far), value.Get(),
               IRECT(track.R + 3.f, r.T, track.R + 3.f + valueWidth, r.B));
    x = track.R + 3.f + valueWidth + groupGap;
  };
  meter("IN", levels.input, 0);
  meter("OUT", levels.output, 1);
  WDL_String gain;
  if (levels.valid) gain.SetFormatted(48, "Gain %+.1f", levels.GainDB());
  else gain.Set("Gain -");
  g.DrawText(Text(12.f, muted, EAlign::Far), gain.Get(), IRECT(x, r.T, r.R, r.B));
}

// The logo: the grid's four rows (Pre, lanes A and B, Post) as a rig in module category colours;
// grey cells are empty slots. docs/public/logo.svg draws the same pattern; keep both in step.
class Logo : public IControl
{
public:
  explicit Logo(const IRECT& r) : IControl(r) { mIgnoreMouse = true; }
  void Draw(IGraphics& g) override
  {
    const IColor empty = border.WithOpacity(.55f);
    const std::array<IColor, 16> cells{ampColor, cabColor, empty, boostColor,
                                       modulationColor, delayColor, reverbColor, empty,
                                       empty, pedalColor, empty, creativeColor,
                                       eqColor, empty, delayColor, accent};
    // The SVG proportions: 13-unit cells on a 16-unit pitch with 3-unit corners, 61 units across.
    const float unit = std::min(mRECT.W(), mRECT.H()) / 61.f;
    for (int i = 0; i < 16; ++i)
    {
      const float x = mRECT.L + unit * 16.f * (i % 4), y = mRECT.T + unit * 16.f * (i / 4);
      g.FillRoundRect(cells[i], IRECT(x, y, x + 13.f * unit, y + 13.f * unit), 3.f * unit);
    }
  }
};
// Decorative wiring stays behind the cards; no bitmaps, shadows or animated routing.
class Wiring : public IControl
{
public:
  Wiring(const IRECT& r)
  : IControl(r, PerformanceParam(grid_performance::LaneMode))
  { mIgnoreMouse = true; }
  void Draw(IGraphics& g) override
  {
    using namespace grid_layout;
    const auto wire = [&](float x1, float y1, float x2, float y2) { g.DrawLine(border, x1, y1, x2, y2); };
    // Connectors meet card centres; returns run through the middle of the gap between rows.
    const auto centre = [](int row) { return cardTop + rowPitch * row + cardHeight * .5f; };
    const auto gap = [](int row) { return cardTop + rowPitch * row + (cardHeight + rowPitch) * .5f; };
    for (int row = 0; row < 4; ++row)
      for (int col = 0; col < 3; ++col)
      {
        const float x = cardLeft + cardWidth + columnPitch * col;
        wire(x, centre(row), x + cardGap, centre(row));
      }
    // IN and OUT reach their knobs, passing behind the stereo meters.
    wire(inCenterX + 24, centre(0), cardLeft, centre(0));
    wire(gridRight, centre(3), sideCenterX - 24, centre(3));
    if (PLUG()->GetParam(PerformanceParam(grid_performance::LaneMode))->Int() == grid_performance::Sequential)
    {
      for (int row = 0; row < 3; ++row)
      {
        wire(gridRight, centre(row), returnRight, centre(row));
        wire(returnRight, centre(row), returnRight, gap(row));
        wire(returnRight, gap(row), returnLeft, gap(row));
        wire(returnLeft, gap(row), returnLeft, centre(row + 1));
        wire(returnLeft, centre(row + 1), cardLeft, centre(row + 1));
      }
      return;
    }
    // Parallel: Pre feeds both lanes on the left; the lanes merge to Post on a second return.
    constexpr int mergeRight = returnRight + 2;
    wire(gridRight, centre(0), returnRight, centre(0));
    wire(returnRight, centre(0), returnRight, gap(0));
    wire(returnRight, gap(0), returnLeft, gap(0));
    wire(returnLeft, gap(0), returnLeft, centre(2));
    wire(returnLeft, centre(1), cardLeft, centre(1));
    wire(returnLeft, centre(2), cardLeft, centre(2));
    wire(gridRight, centre(1), mergeRight, centre(1));
    wire(mergeRight, centre(1), mergeRight, gap(2));
    wire(gridRight, centre(2), mergeRight, centre(2));
    wire(mergeRight, gap(2), returnLeft, gap(2));
    wire(returnLeft, gap(2), returnLeft, centre(3));
    wire(returnLeft, centre(3), cardLeft, centre(3));
  }
};
} // namespace grid_ui

#include "EffectPlot.h"
#include "ModulationDisplay.h"
#include "EffectSetupDisplay.h"
#include "EffectSpaceDisplay.h"
#include "EffectDriveDisplay.h"
#include "ModulePresets.h"

// A selectable card with an independently clipped module editor below the grid.
// Multiband Dynamics display: log frequency across, band level -72 to 0 dBFS down.
namespace multiband_view
{
inline constexpr double kFloor = -72.;
inline IRECT Plot() { return IRECT(grid_layout::visualizationLeft + 12, grid_layout::plotTop, grid_layout::visualizationRight - 12, grid_layout::plotBottom); }
inline double Upper(double rate) { return std::min(20000., .49 * (rate > 0. ? rate : 48000.)); }
inline float X(const IRECT& p, double hz, double upper)
{ return p.L + p.W() * static_cast<float>(std::log(std::clamp(hz, 20., upper) / 20.) / std::log(upper / 20.)); }
inline double Hz(const IRECT& p, float x, double upper)
{ return 20. * std::pow(upper / 20., static_cast<double>(std::clamp((x - p.L) / p.W(), 0.f, 1.f))); }
inline float Y(const IRECT& p, double db) { return p.T + p.H() * static_cast<float>(std::clamp(db, kFloor, 0.) / kFloor); }
inline double DB(const IRECT& p, float y) { return kFloor * std::clamp((y - p.T) / p.H(), 0.f, 1.f); }
} // namespace multiband_view
// Drags in the Multiband display: near a split line it moves that split, elsewhere
// vertically it sets Threshold. Each drag is one host gesture on that parameter.
class MultibandHandles : public IControl
{
public:
  MultibandHandles(int slot)
  : IControl(multiband_view::Plot(), {SlotUtilityParam(slot, uMultibandLowSplit), SlotUtilityParam(slot, uMultibandHighSplit),
                                      SlotUtilityParam(slot, uMultibandThreshold)})
  , mSlot(slot)
  {
    SetTooltip("Drag a vertical line to move that band split. Drag anywhere else up or down to set Threshold. Double-click resets.");
  }
  void Draw(IGraphics&) override {}
  bool IsHit(float x, float y) const override
  { return Plug().GetShowVisualizations() && Plug().GetSlotEffect(mSlot) == SlotEffect::Multiband && mRECT.Contains(x, y); }
  int GetValIdxForPos(float x, float) const override
  {
    const double upper = multiband_view::Upper(Plug().GetSampleRate());
    for (int split = 0; split < 2; ++split)
      if (std::abs(x - multiband_view::X(mRECT, GetParam(split)->Value(), upper)) <= 8.f) return split;
    return 2;
  }
  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    if (mod.R) return;
    mTarget = GetValIdxForPos(x, y);
    mStartY = y; mStartThreshold = GetParam(2)->Value();
    if (mTarget < 2) Set(x, y); // A split jumps to the line under the pointer; Threshold moves relative.
  }
  void OnMouseDrag(float x, float y, float, float, const IMouseMod& mod) override { if (!mod.R) Set(x, y); }
  void OnMouseDblClick(float x, float y, const IMouseMod&) override
  {
    const int target = GetValIdxForPos(x, y);
    SetValue(GetParam(target)->GetDefault(true), target);
    SetDirty(true, target);
  }
private:
  PLUG_CLASS_NAME& Plug() const { return *static_cast<PLUG_CLASS_NAME*>(const_cast<MultibandHandles*>(this)->GetDelegate()); }
  void Set(float x, float y)
  {
    if (mTarget < 0) return;
    const auto* param = GetParam(mTarget);
    const double upper = multiband_view::Upper(PLUG()->GetSampleRate());
    const double value = mTarget < 2 ? multiband_view::Hz(mRECT, x, upper)
                                     : mStartThreshold + (y - mStartY) / (mRECT.H() - 50.f) * multiband_view::kFloor;
    SetValue(param->ToNormalized(std::clamp(value, param->GetMin(), param->GetMax())), mTarget);
    SetDirty(true, mTarget);
  }
  int mSlot, mTarget = -1;
  float mStartY = 0.f;
  double mStartThreshold = 0.;
};
// The handles edit the same parameters as the three control pages. The
// overlay owns only UI selection and groups each changed dial into one host gesture.
class PatternTapHandles : public IControl
{
public:
  PatternTapHandles(int slot, const std::array<IControl*, kUtilityControls>& knobs)
  : IControl(ControlArea()), mSlot(slot), mKnobs(knobs)
  {
    SetTooltip("Drag a tap left/right for time and up/down for level. Choose a tap by number to edit its pan below. Double-click a handle to reset.");
  }
  ~PatternTapHandles() override { EndGesture(); }

  void Show(bool visible)
  {
    if (!visible && !IsHidden()) EndGesture();
    if (IsHidden() == visible) Hide(!visible);
  }

  bool IsHit(float x, float y) const override
  {
    return Plug().GetShowVisualizations() && Plug().GetSelectedSlot() == mSlot
        && Plug().GetSlotEffect(mSlot) == SlotEffect::PatternDelay && mRECT.Contains(x, y);
  }

  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    if (mDrag != Drag::None && !g.ControlIsCaptured(this)) EndGesture();
    const auto chart = pattern_view::Taps(pattern_view::Plot());
    const auto drawTap = [&](int tap) {
      const auto [x, y] = Position(tap, chart);
      const bool active = tap == mSelected;
      if (active) g.FillCircle(delayColor.WithOpacity(.18f), x, y, 11.f);
      g.FillCircle(surface, x, y, 7.5f);
      g.DrawCircle(active ? delayColor : border, x, y, 7.5f, nullptr, 1.25f);
      WDL_String label;
      label.SetFormatted(8, "%d", tap + 1);
      g.DrawText(Text(10.f, text, EAlign::Center), label.Get(), IRECT(x - 8.f, y - 8.f, x + 8.f, y + 8.f));
    };
    for (int tap = 0; tap < 4; ++tap)
    {
      if (tap != mSelected) drawTap(tap);
      const auto button = SelectArea(tap);
      WDL_String label;
      label.SetFormatted(8, "%d", tap + 1);
      g.FillRoundRect(tap == mSelected ? delayColor.WithOpacity(.16f) : surface, button, 3.f);
      g.DrawRoundRect(tap == mSelected ? delayColor : border, button, 3.f);
      g.DrawText(Text(12.f, text, EAlign::Center), label.Get(), button);
    }
    drawTap(mSelected);
    const auto pan = PanArea();
    const double value = Value(uTapPan1 + mSelected);
    const float x = pattern_view::X(pan, .005 * (value + 100.));
    const auto row = pattern_view::Controls(pattern_view::Plot());
    WDL_String details;
    const double time = Value(uTempoSync) >= .5 ? 1000. * grid_tempo::Seconds(PLUG()->GetTempo(), static_cast<int>(Value(uTempoDivision)))
                                               : Value(uDelayTime);
    details.SetFormatted(48, "%.0f ms  ·  %.0f%%", time * .01 * Value(uTapTime1 + mSelected),
                         Value(uTapLevel1 + mSelected));
    g.DrawText(Text(12.f, muted), details.Get(), IRECT(row.L + 120.f, row.T, pan.L - 38.f, row.B));
    g.DrawText(Text(11.f, muted, EAlign::Center), "L", IRECT(pan.L - 21.f, pan.T, pan.L - 7.f, pan.B));
    g.DrawText(Text(11.f, muted, EAlign::Center), "R", IRECT(pan.R + 7.f, pan.T, pan.R + 21.f, pan.B));
    g.DrawLine(border, pan.L, pan.MH(), pan.R, pan.MH(), nullptr, 1.4f);
    g.DrawLine(muted, pan.MW(), pan.MH() - 4.f, pan.MW(), pan.MH() + 4.f);
    g.FillCircle(delayColor, x, pan.MH(), 4.5f);
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    if (mod.R || mDrag != Drag::None) return;
    for (int tap = 0; tap < 4; ++tap)
      if (SelectArea(tap).Contains(x, y))
      {
        mSelected = tap;
        SetDirty(false);
        return;
      }
    if (PanArea().GetPadded(6.f).Contains(x, y))
    {
      mTouch = mod.touchID;
      mDrag = Drag::Pan;
      SetPan(x);
      return;
    }
    if (const int tap = HitTap(x, y); tap >= 0)
    {
      mSelected = tap;
      mTouch = mod.touchID;
      mDrag = Drag::TimeAndLevel;
      mStartX = x; mStartY = y;
      mTime = Value(uTapTime1 + tap); mLevel = Value(uTapLevel1 + tap);
      SetDirty(false);
    }
  }

  void OnMouseDrag(float x, float y, float, float, const IMouseMod& mod) override
  {
    if (mod.touchID != mTouch || mod.R) return;
    if (mDrag == Drag::Pan) SetPan(x);
    if (mDrag == Drag::TimeAndLevel)
    {
      const auto area = grid_ui::pattern_view::Taps(grid_ui::pattern_view::Plot());
      Set(uTapTime1 + mSelected, mTime + 100. * (x - mStartX) / area.W(), mGestures[0]);
      Set(uTapLevel1 + mSelected, mLevel - 100. * (y - mStartY) / area.H(), mGestures[1]);
    }
  }

  void OnMouseUp(float, float, const IMouseMod& mod) override
  { if (mod.touchID == mTouch) EndGesture(); }

  void OnTouchCancelled(float, float, const IMouseMod& mod) override
  { if (mod.touchID == mTouch) EndGesture(); }

  void OnMouseDblClick(float x, float y, const IMouseMod& mod) override
  {
    if (mod.R) return;
    EndGesture();
    if (PanArea().GetPadded(6.f).Contains(x, y))
      Reset(uTapPan1 + mSelected, mGestures[0]);
    else if (const int tap = HitTap(x, y); tap >= 0)
    {
      mSelected = tap;
      Reset(uTapTime1 + tap, mGestures[0]);
      Reset(uTapLevel1 + tap, mGestures[1]);
    }
    EndGesture();
  }

private:
  enum class Drag { None, Pan, TimeAndLevel };

  static IRECT ControlArea()
  {
    const auto plot = grid_ui::pattern_view::Plot();
    return {plot.L, plot.T, plot.R, grid_ui::pattern_view::Controls(plot).B};
  }
  static IRECT SelectArea(int tap)
  {
    const auto row = grid_ui::pattern_view::Controls(grid_ui::pattern_view::Plot());
    const float x = row.L + tap * 29.f;
    return {x, row.T + 1.f, x + 25.f, row.B - 1.f};
  }
  static IRECT PanArea()
  {
    const auto row = grid_ui::pattern_view::Controls(grid_ui::pattern_view::Plot());
    return {row.MW() + 30.f, row.T, row.R - 24.f, row.B};
  }

  PLUG_CLASS_NAME& Plug() const { return *static_cast<PLUG_CLASS_NAME*>(const_cast<PatternTapHandles*>(this)->GetDelegate()); }
  double Value(int p) const { return Plug().GetParam(SlotUtilityParam(mSlot, p))->Value(); }
  std::pair<float, float> Position(int tap, const IRECT& area) const
  {
    using namespace grid_ui::pattern_view;
    return {X(area, .01 * Value(uTapTime1 + tap)), Y(area, .01 * Value(uTapLevel1 + tap))};
  }
  int HitTap(float x, float y) const
  {
    const auto area = grid_ui::pattern_view::Taps(grid_ui::pattern_view::Plot());
    int closest = -1;
    float distance = 13.f * 13.f;
    // The selected tap wins ties, with the numbered buttons available when taps coincide.
    for (int i = 0; i < 4; ++i)
    {
      const int tap = (mSelected + i) % 4;
      const auto [tx, ty] = Position(tap, area);
      const float squared = (x - tx) * (x - tx) + (y - ty) * (y - ty);
      if (squared < distance) { distance = squared; closest = tap; }
    }
    return closest;
  }

  void Set(int p, double physical, int& gesture)
  {
    auto* knob = mKnobs[p];
    const int id = knob->GetParamIdx();
    const auto* parameter = knob->GetParam();
    const double constrained = parameter->Constrain(physical);
    if (constrained == parameter->Value()) return;
    if (gesture < 0)
    {
      gesture = id;
      GetDelegate()->BeginInformHostOfParamChangeFromUI(id);
    }
    knob->SetValue(parameter->ToNormalized(constrained));
    knob->SetDirty(true); // Same parameter and host notification as a drag on the knob.
    SetDirty(false);
  }
  void Reset(int p, int& gesture) { Set(p, mKnobs[p]->GetParam()->GetDefault(), gesture); }
  void SetPan(float x)
  {
    const auto area = PanArea();
    Set(uTapPan1 + mSelected, -100. + 200. * (x - area.L) / area.W(), mGestures[0]);
  }
  void EndGesture()
  {
    for (auto& id : mGestures)
      if (id >= 0)
      {
        GetDelegate()->EndInformHostOfParamChangeFromUI(id);
        id = -1;
      }
    mDrag = Drag::None;
  }

  int mSlot, mSelected = 0;
  const std::array<IControl*, kUtilityControls>& mKnobs;
  Drag mDrag = Drag::None;
  ITouchID mTouch = 0;
  std::array<int, 2> mGestures{-1, -1};
  float mStartX = 0.f, mStartY = 0.f;
  double mTime = 0., mLevel = 0.;
};

// Direct plot dragging handles for EQ, Compressor, Gate and Drive graphs.
// Uses PatternTapHandles' lazy per-parameter host gesture pattern, captures the dragged
// handle & parameter IDs on mouse-down so handles never switch mid-gesture, overrides
// Hide() so hidden containers never leak gestures, returns false from IsHit() away from
// visible affordances so PlotHelp stays intact, and resets to SlotDefaultValues(effect) on double-click.
class PlotDragHandles : public IControl
{
public:
  explicit PlotDragHandles(int slot)
  : IControl(FullPlotArea()), mSlot(slot)
  {
  }
  ~PlotDragHandles() override { EndGesture(); }

  void Hide(bool hide) override
  {
    if (hide) EndGesture();
    IControl::Hide(hide);
  }

  void Show(bool visible)
  {
    if (!visible) EndGesture();
    if (IsHidden() == visible) IControl::Hide(!visible);
  }

  bool IsDirty() override
  {
    if (mDragActive && GetUI() && !GetUI()->ControlIsCaptured(this)) EndGesture();
    return IControl::IsDirty();
  }

  bool IsHit(float x, float y) const override
  {
    if (!Plug().GetShowVisualizations() || Plug().GetSelectedSlot() != static_cast<size_t>(mSlot)) return false;
    if (mDragActive) return true;
    const auto handles = CollectHandles();
    return HitHandle(handles, x, y) >= 0;
  }

  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    if (mDragActive && !g.ControlIsCaptured(this)) EndGesture();
    if (!Plug().GetShowVisualizations() || Plug().GetSelectedSlot() != static_cast<size_t>(mSlot)) return;
    const auto handles = CollectHandles(mDragActive ? mDragFrozenRange : 0.f);
    if (handles.empty()) return;
    const auto color = Tone(Plug().GetSlotEffect(mSlot), Plug().GetSlotGear(mSlot)).first;
    int activeIdx = -1;
    for (int i = 0; i < static_cast<int>(handles.size()); ++i)
    {
      const auto& h = handles[static_cast<size_t>(i)];
      const bool active = mDragActive && h.xSlotVal == mActiveHandle.xSlotVal && h.ySlotVal == mActiveHandle.ySlotVal
                       && h.kind == mActiveHandle.kind;
      if (active) activeIdx = i;
      const bool hovered = !mDragActive && i == mHoverIdx;
      if (h.kind == HandleKind::HLine)
      {
        const IRECT tab = HLineTabRect(h);
        if (active || hovered)
          g.DrawLine(active ? accent : color.WithOpacity(.85f), h.area.L, h.y, h.area.R, h.y, nullptr, 1.5f);
        g.FillRoundRect(active ? accent : hovered ? surface : surface.WithOpacity(.85f), tab, 3.f);
        g.DrawRoundRect(active ? accent : hovered ? color : color.WithOpacity(.65f), tab, 3.f);
        g.DrawLine(active ? background : color, tab.L + 4.f, h.y, tab.R - 4.f, h.y, nullptr, 1.2f);
      }
      else if (h.kind == HandleKind::VLine)
      {
        const IRECT tab = VLineTabRect(h);
        if (active || hovered)
          g.DrawLine(active ? accent : color.WithOpacity(.85f), h.x, h.area.T, h.x, h.area.B, nullptr, 1.3f);
        g.FillRoundRect(active ? accent : hovered ? surface : surface.WithOpacity(.85f), tab, 3.f);
        g.DrawRoundRect(active ? accent : hovered ? color : color.WithOpacity(.65f), tab, 3.f);
        g.DrawLine(active ? background : color, h.x, tab.T + 4.f, h.x, tab.B - 4.f, nullptr, 1.2f);
      }
      else
      {
        const float r = active ? 6.f : hovered ? 5.5f : 4.5f;
        if (active || hovered) g.FillCircle(color.WithOpacity(.22f), h.x, h.y, r + 4.5f);
        g.FillCircle(active ? Brighten(color, .35f) : surface, h.x, h.y, r);
        g.DrawCircle(active ? accent : hovered ? Brighten(color, .25f) : color, h.x, h.y, r, nullptr, active ? 1.8f : 1.3f);
      }
    }
    // Live readout badge while dragging a handle.
    if (mDragActive)
    {
      const auto& h = activeIdx >= 0 ? handles[static_cast<size_t>(activeIdx)] : mActiveHandle;
      std::string readout = mActiveHandle.label;
      if (mActiveHandle.xSlotVal >= 0)
      {
        WDL_String s;
        Plug().GetParam(ParamForSlotVal(mActiveHandle.xSlotVal))->GetDisplayWithLabel(s);
        readout += "  "; readout += s.Get();
      }
      if (mActiveHandle.ySlotVal >= 0)
      {
        WDL_String s;
        Plug().GetParam(ParamForSlotVal(mActiveHandle.ySlotVal))->GetDisplayWithLabel(s);
        readout += "  "; readout += s.Get();
      }
      IRECT m;
      g.MeasureText(Text(11.f, text), readout.c_str(), m);
      const float pw = std::ceil(m.W()) + 12.f, ph = 18.f;
      const float bx = std::clamp(h.x - pw * .5f, h.area.L + 2.f, h.area.R - pw - 2.f);
      float by = h.y - ph - 10.f;
      if (by < h.area.T + 2.f) by = h.y + 10.f;
      const IRECT pill(bx, by, bx + pw, by + ph);
      g.FillRoundRect(IColor(235, 16, 19, 23), pill, 3.f);
      g.DrawRoundRect(accent.WithOpacity(.65f), pill, 3.f);
      g.DrawText(Text(11.f, text, EAlign::Center), readout.c_str(), pill);
    }
  }

  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    IControl::OnMouseOver(x, y, mod);
    if (mDragActive) return;
    const auto handles = CollectHandles();
    const int hit = HitHandle(handles, x, y);
    if (hit != mHoverIdx)
    {
      mHoverIdx = hit;
      if (hit >= 0)
      {
        std::string tip = std::string("Drag ") + handles[static_cast<size_t>(hit)].label;
        if (handles[static_cast<size_t>(hit)].wheelSlotVal >= 0) tip += " (wheel adjusts Q)";
        tip += ". Double-click resets.";
        SetTooltip(tip.c_str());
      }
      SetDirty(false);
    }
  }
  void OnMouseOut() override
  {
    IControl::OnMouseOut();
    if (mHoverIdx >= 0) { mHoverIdx = -1; SetDirty(false); }
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    if (mod.R || mDragActive) return;
    const auto handles = CollectHandles();
    const int hit = HitHandle(handles, x, y);
    if (hit < 0) return;
    // Capture handle and parameter bindings on mouse-down so dragging never switches params mid-gesture.
    mActiveHandle = handles[static_cast<size_t>(hit)];
    mDragActive = true;
    mDragEffect = Plug().GetSlotEffect(mSlot);
    mHoverIdx = hit;
    mTouch = mod.touchID;
    mStartX = x; mStartY = y;
    mGrabOffsetX = mActiveHandle.x - x;
    mGrabOffsetY = mActiveHandle.y - y;
    mDragFrozenRange = mActiveHandle.yRange;
    mStartValX = mActiveHandle.xSlotVal >= 0 ? Plug().GetParam(ParamForSlotVal(mActiveHandle.xSlotVal))->Value() : 0.;
    mStartValY = mActiveHandle.ySlotVal >= 0 ? Plug().GetParam(ParamForSlotVal(mActiveHandle.ySlotVal))->Value() : 0.;
    SetDirty(false);
  }

  void OnMouseDrag(float x, float y, float, float, const IMouseMod& mod) override
  {
    if (mod.touchID != mTouch || mod.R || !mDragActive) return;
    if (Plug().GetSlotEffect(mSlot) != mDragEffect) { EndGesture(); return; }
    const auto& h = mActiveHandle;
    const float tx = x + mGrabOffsetX;
    const float ty = y + mGrabOffsetY;
    if (h.xSlotVal >= 0)
    {
      double val = mStartValX;
      if (h.xMode == MapMode::LogFreq)
      {
        const double frac = static_cast<double>(std::clamp((tx - h.area.L) / std::max(1.f, h.area.W()), 0.f, 1.f));
        val = 20. * std::pow(h.upperHz / 20., frac);
      }
      else if (h.xMode == MapMode::ConsoleLowCut)
      {
        const double frac = static_cast<double>(std::clamp((tx - h.area.L) / std::max(1.f, h.area.W()), 0.f, 1.f));
        const double hz = 20. * std::pow(h.upperHz / 20., frac);
        val = 100. * std::log(std::clamp(hz, 22., 704.) / 22.) / std::log(32.);
      }
      else if (h.xMode == MapMode::ConsoleHighCut)
      {
        const double frac = static_cast<double>(std::clamp((tx - h.area.L) / std::max(1.f, h.area.W()), 0.f, 1.f));
        const double hz = 20. * std::pow(h.upperHz / 20., frac);
        val = 100. * std::log(std::clamp(hz, 850., 17850.) / 850.) / std::log(21.);
      }
      else if (h.xMode == MapMode::LinearDb)
        val = h.xMin + (h.xMax - h.xMin) * static_cast<double>((tx - h.area.L) / std::max(1.f, h.area.W()));
      else
        val = mStartValX + (x - mStartX) / std::max(1.f, h.area.W()) * (h.xMax - h.xMin);
      SetSlotVal(h.xSlotVal, val, mGestures[0]);
    }
    if (h.ySlotVal >= 0)
    {
      double val = mStartValY;
      // Do not clamp frac to [0, 1] before Constrain so drags can reach parameter values beyond the current auto-scaled axis.
      const double fracY = static_cast<double>((ty - h.area.T) / std::max(1.f, h.area.H()));
      if (h.yMode == MapMode::LinearDb)
        val = h.yMax - (h.yMax - h.yMin) * fracY;
      else if (h.yMode == MapMode::NegLinearDb)
        val = -(h.yMax - (h.yMax - h.yMin) * fracY);
      else if (h.yMode == MapMode::Normalized70)
      {
        const double norm = std::clamp(((h.area.B - ty) / std::max(1.f, h.area.H()) - 0.15) / 0.70, 0., 1.);
        val = Plug().GetParam(ParamForSlotVal(h.ySlotVal))->FromNormalized(norm);
      }
      else
      {
        const double span = h.yMax - h.yMin;
        val = mStartValY - (y - mStartY) / std::max(1.f, h.area.H()) * span;
      }
      SetSlotVal(h.ySlotVal, val, mGestures[1]);
    }
  }

  void OnMouseUp(float, float, const IMouseMod& mod) override
  { if (mod.touchID == mTouch) EndGesture(); }

  void OnTouchCancelled(float, float, const IMouseMod& mod) override
  { if (mod.touchID == mTouch) EndGesture(); }

  void OnMouseDblClick(float x, float y, const IMouseMod& mod) override
  {
    if (mod.R) return;
    EndGesture();
    const auto handles = CollectHandles();
    const int hit = HitHandle(handles, x, y);
    if (hit < 0) return;
    const auto& h = handles[static_cast<size_t>(hit)];
    const auto defaults = SlotDefaultValues(Plug().GetSlotEffect(mSlot));
    if (h.xSlotVal >= 0) SetSlotVal(h.xSlotVal, defaults[static_cast<size_t>(h.xSlotVal)], mGestures[0]);
    if (h.ySlotVal >= 0) SetSlotVal(h.ySlotVal, defaults[static_cast<size_t>(h.ySlotVal)], mGestures[1]);
    if (h.wheelSlotVal >= 0) SetSlotVal(h.wheelSlotVal, defaults[static_cast<size_t>(h.wheelSlotVal)], mGestures[2]);
    EndGesture();
  }

  void OnMouseWheel(float x, float y, const IMouseMod&, float delta) override
  {
    if (std::abs(delta) < 1e-4f) return;
    const auto handles = CollectHandles();
    const int hit = HitHandle(handles, x, y);
    if (hit < 0) return;
    const auto& h = handles[static_cast<size_t>(hit)];
    if (h.wheelSlotVal < 0) return;
    const int id = ParamForSlotVal(h.wheelSlotVal);
    const auto* param = Plug().GetParam(id);
    const double cur = param->Value();
    const double factor = std::pow(1.12, std::clamp(static_cast<double>(delta), -3., 3.));
    const double next = param->Constrain(cur * factor);
    if (next == cur) return;
    int gId = -1;
    SetSlotVal(h.wheelSlotVal, next, gId);
    if (gId >= 0) GetDelegate()->EndInformHostOfParamChangeFromUI(gId);
  }

private:
  enum class HandleKind { Node, HLine, VLine };
  enum class MapMode { Relative, LogFreq, LinearDb, NegLinearDb, ConsoleLowCut, ConsoleHighCut, Normalized70 };
  struct Handle
  {
    HandleKind kind = HandleKind::Node;
    const char* label = "";
    IRECT area;
    float x = 0.f, y = 0.f;
    int xSlotVal = -1, ySlotVal = -1, wheelSlotVal = -1;
    MapMode xMode = MapMode::Relative, yMode = MapMode::Relative;
    double xMin = 0., xMax = 1., yMin = 0., yMax = 1., upperHz = 20000.;
    float yRange = 0.f;
  };

  static IRECT FullPlotArea()
  {
    return IRECT(grid_layout::visualizationLeft + 12, grid_layout::plotTop,
                 grid_layout::visualizationRight - 12, grid_layout::chartBottom);
  }
  static IRECT HLineTabRect(const Handle& h)
  {
    const float tabX = h.area.R - 14.f;
    return IRECT(tabX - 10.f, h.y - 5.f, tabX + 10.f, h.y + 5.f);
  }
  static IRECT VLineTabRect(const Handle& h)
  {
    const float tabY = h.area.T + 14.f;
    return IRECT(h.x - 5.f, tabY - 9.f, h.x + 5.f, tabY + 9.f);
  }
  PLUG_CLASS_NAME& Plug() const { return *static_cast<PLUG_CLASS_NAME*>(const_cast<PlotDragHandles*>(this)->GetDelegate()); }
  int ParamForSlotVal(int slotVal) const
  {
    return slotVal < parameter_layout::standardControls
      ? SlotParam(mSlot, slotVal)
      : SlotUtilityParam(mSlot, slotVal - parameter_layout::standardControls);
  }
  static constexpr int U(int u) { return parameter_layout::standardControls + u; }
  double Val(int slotVal) const { return Plug().GetParam(ParamForSlotVal(slotVal))->Value(); }

  void SetSlotVal(int slotVal, double physical, int& gesture)
  {
    const int id = ParamForSlotVal(slotVal);
    if (gesture >= 0 && gesture != id) return; // Never write a different param under an open gesture.
    const auto* parameter = Plug().GetParam(id);
    const double constrained = parameter->Constrain(physical);
    if (constrained == parameter->Value()) return;
    if (gesture < 0)
    {
      gesture = id;
      GetDelegate()->BeginInformHostOfParamChangeFromUI(id);
    }
    const double norm = parameter->ToNormalized(constrained);
    GetDelegate()->SendParameterValueFromUI(id, norm);
    Plug().SendParameterValueFromDelegate(id, norm, true);
    SetDirty(false);
  }

  void EndGesture()
  {
    for (auto& id : mGestures)
      if (id >= 0)
      {
        GetDelegate()->EndInformHostOfParamChangeFromUI(id);
        id = -1;
      }
    mDragActive = false;
    mDragFrozenRange = 0.f;
  }

  static int HitHandle(const std::vector<Handle>& handles, float x, float y)
  {
    int best = -1;
    float bestDist = 1e9f;
    for (int i = 0; i < static_cast<int>(handles.size()); ++i)
    {
      const auto& h = handles[static_cast<size_t>(i)];
      float d = 1e9f;
      if (h.kind == HandleKind::Node)
      {
        d = std::hypot(x - h.x, y - h.y);
        if (d > 10.f) continue;
      }
      else if (h.kind == HandleKind::HLine)
      {
        // Hit the visible handle tab (or a narrow strip beside it) so PlotHelp stays clear across the chart.
        const IRECT hitBox = HLineTabRect(h).GetPadded(6.f);
        if (!hitBox.Contains(x, y)) continue;
        d = std::abs(y - h.y);
      }
      else
      {
        const IRECT hitBox = VLineTabRect(h).GetPadded(6.f);
        if (!hitBox.Contains(x, y)) continue;
        d = std::abs(x - h.x);
      }
      if (d < bestDist) { bestDist = d; best = i; }
    }
    return best;
  }

  std::vector<Handle> CollectHandles(float frozenRange = 0.f) const
  {
    using namespace parameter_layout;
    std::vector<Handle> out;
    const auto effect = Plug().GetSlotEffect(mSlot);
    const IRECT plot(grid_layout::visualizationLeft + 12, grid_layout::plotTop,
                     grid_layout::visualizationRight - 12,
                     effect_presentation::KeepsFooter(effect) ? grid_layout::plotBottom : grid_layout::chartBottom);
    const double rate = Plug().GetSampleRate() > 0. ? Plug().GetSampleRate() : 48000.;
    const double upper = std::min(20000., .49 * rate);
    const auto freqX = [&](const IRECT& r, double hz) {
      return r.L + r.W() * static_cast<float>(std::log(std::clamp(hz, 20., upper) / 20.) / std::log(upper / 20.));
    };
    const auto dbY = [](const IRECT& r, double db, double lo, double hi) {
      return r.B - r.H() * static_cast<float>(std::clamp((db - lo) / (hi - lo), 0., 1.));
    };

    if (effect == SlotEffect::ParametricEQ)
    {
      const bool notch = Val(U(uEQMode)) >= .5;
      const bool lowShelf = Val(U(uParamLowMode)) >= .5;
      const double gain = Val(U(uGain)), shelf = Val(U(uParamShelfGain)), outDb = Val(U(uEQOutput));
      float range = frozenRange > 0.f ? frozenRange : 12.f;
      if (frozenRange <= 0.f)
      {
        const double peakDb = std::max(std::abs(gain) + std::abs(outDb), lowShelf ? std::abs(gain) + std::abs(shelf) + std::abs(outDb) : 0.);
        range = std::clamp(static_cast<float>(6. * std::ceil(std::max(12., peakDb) / 6.)), 12.f, 36.f);
      }
      const double freq = std::min(Val(U(uFrequency)), .4 * rate);
      out.push_back({HandleKind::Node, notch ? "Notch" : "Bell", plot,
                     freqX(plot, freq), dbY(plot, notch ? outDb : (gain + outDb), -range, range),
                     U(uFrequency), notch ? -1 : U(uGain), U(uQ),
                     MapMode::LogFreq, MapMode::LinearDb, 20., upper, -range - outDb, range - outDb, upper, range});
      if (lowShelf)
      {
        const double shelfHz = std::clamp(Val(kSlotEQHighPass), 20., std::min(300., .4 * rate));
        out.push_back({HandleKind::Node, "Low shelf", plot,
                       freqX(plot, shelfHz), dbY(plot, shelf + outDb, -range, range),
                       kSlotEQHighPass, U(uParamShelfGain), U(uParamLowQ),
                       MapMode::LogFreq, MapMode::LinearDb, 20., upper, -range - outDb, range - outDb, upper, range});
      }
      else if (Val(kSlotEQHighPass) > 20.)
        out.push_back({HandleKind::VLine, "Low cut", plot, freqX(plot, Val(kSlotEQHighPass)), plot.MH(),
                       kSlotEQHighPass, -1, -1, MapMode::LogFreq, MapMode::Relative, 20., upper, 0., 1., upper, range});
      if (Val(kSlotEQLowPass) < upper * .98)
        out.push_back({HandleKind::VLine, "High cut", plot, freqX(plot, Val(kSlotEQLowPass)), plot.MH(),
                       kSlotEQLowPass, -1, -1, MapMode::LogFreq, MapMode::Relative, 20., upper, 0., 1., upper, range});
    }
    else if (effect == SlotEffect::ToneEQ)
    {
      const double bass = Val(kSlotEQBass), mid = Val(kSlotEQMid), treble = Val(kSlotEQTreble), outDb = Val(U(uEQOutput));
      const double midHz = std::min(Val(U(uToneMidFrequency)), .4 * rate);
      float range = frozenRange > 0.f ? frozenRange
        : std::clamp(static_cast<float>(6. * std::ceil(std::max({12., std::abs(bass + outDb), std::abs(mid + outDb), std::abs(treble + outDb)}) / 6.)), 12.f, 36.f);
      // Frequencies match EQResponse.h (150 Hz bass, midFrequency mid, 3000 Hz treble).
      out.push_back({HandleKind::Node, "Bass", plot, freqX(plot, 150.), dbY(plot, bass + outDb, -range, range),
                     -1, kSlotEQBass, -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -range - outDb, range - outDb, upper, range});
      out.push_back({HandleKind::Node, "Mid", plot, freqX(plot, midHz), dbY(plot, mid + outDb, -range, range),
                     U(uToneMidFrequency), kSlotEQMid, -1, MapMode::LogFreq, MapMode::LinearDb, 20., upper, -range - outDb, range - outDb, upper, range});
      out.push_back({HandleKind::Node, "Treble", plot, freqX(plot, 3000.), dbY(plot, treble + outDb, -range, range),
                     -1, kSlotEQTreble, -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -range - outDb, range - outDb, upper, range});
    }
    else if (effect == SlotEffect::CutEQ)
    {
      const double pres = Val(kSlotEQPresence), outDb = Val(U(uEQOutput));
      const float range = frozenRange > 0.f ? frozenRange
        : std::clamp(static_cast<float>(6. * std::ceil(std::max(12., std::abs(pres + outDb)) / 6.)), 12.f, 36.f);
      out.push_back({HandleKind::VLine, "Low cut", plot, freqX(plot, std::max(20., Val(kSlotEQHighPass))), plot.MH(),
                     kSlotEQHighPass, -1, -1, MapMode::LogFreq, MapMode::Relative, 20., upper, 0., 1., upper, range});
      out.push_back({HandleKind::VLine, "High cut", plot, freqX(plot, std::min(upper, Val(kSlotEQLowPass))), plot.MH(),
                     kSlotEQLowPass, -1, -1, MapMode::LogFreq, MapMode::Relative, 20., upper, 0., 1., upper, range});
      out.push_back({HandleKind::Node, "Presence", plot, freqX(plot, 3500.), dbY(plot, pres + outDb, -range, range),
                     -1, kSlotEQPresence, -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -range - outDb, range - outDb, upper, range});
    }
    else if (effect == SlotEffect::ConsoleEQ)
    {
      const double outDb = Val(U(uEQOutput));
      const double bassHz = Val(U(uConsoleBassRange)) >= .5 ? Val(U(uConsoleBassLowFreq)) : Val(U(uConsoleBassFreq));
      const double trebleHz = Val(U(uConsoleTrebleFreq));
      const double bass = Val(U(uConsoleBass)), mid = Val(U(uConsoleMid)), treble = Val(U(uConsoleTreble));
      const float range = frozenRange > 0.f ? frozenRange
        : std::clamp(static_cast<float>(6. * std::ceil(std::max({12., std::abs(bass + outDb), std::abs(mid + outDb), std::abs(treble + outDb)}) / 6.)), 12.f, 36.f);
      const int bassFreqParam = Val(U(uConsoleBassRange)) >= .5 ? U(uConsoleBassLowFreq) : U(uConsoleBassFreq);
      out.push_back({HandleKind::Node, "Bass", plot, freqX(plot, bassHz), dbY(plot, bass + outDb, -range, range),
                     bassFreqParam, U(uConsoleBass), -1, MapMode::LogFreq, MapMode::LinearDb, 20., upper, -range - outDb, range - outDb, upper, range});
      out.push_back({HandleKind::Node, "Mid", plot, freqX(plot, 1000.), dbY(plot, mid + outDb, -range, range),
                     -1, U(uConsoleMid), -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -range - outDb, range - outDb, upper, range});
      out.push_back({HandleKind::Node, "Treble", plot, freqX(plot, trebleHz), dbY(plot, treble + outDb, -range, range),
                     U(uConsoleTrebleFreq), U(uConsoleTreble), -1, MapMode::LogFreq, MapMode::LinearDb, 20., upper, -range - outDb, range - outDb, upper, range});
      // Console EQ cut params are 0..100%; map through ChannelStrip's exact cutoff curves (22*32^p, 850*21^p).
      const double lcHz = 22. * std::pow(32., std::clamp(Val(U(uConsoleLowCut)) * .01, 0., 1.));
      const double hcHz = 850. * std::pow(21., std::clamp(Val(U(uConsoleHighCut)) * .01, 0., 1.));
      out.push_back({HandleKind::VLine, "Low cut", plot, freqX(plot, lcHz), plot.MH(),
                     U(uConsoleLowCut), -1, -1, MapMode::ConsoleLowCut, MapMode::Relative, 0., 100., 0., 1., upper, range});
      out.push_back({HandleKind::VLine, "High cut", plot, freqX(plot, hcHz), plot.MH(),
                     U(uConsoleHighCut), -1, -1, MapMode::ConsoleHighCut, MapMode::Relative, 0., 100., 0., 1., upper, range});
    }
    else if (effect == SlotEffect::DynamicEQ)
    {
      const double outDb = Val(U(uDynamicEQOutput)), rangeDb = Val(U(uDynamicEQRange));
      const double low = frozenRange > 0.f ? -double(frozenRange) : std::min(-6., 6. * std::floor((outDb - rangeDb) / 6.));
      const double high = std::max(3., 6. * std::ceil((outDb + 3.) / 6.));
      const float saveRange = static_cast<float>(-low);
      const double center = std::min(Val(U(uDynamicEQFrequency)), .4 * rate);
      out.push_back({HandleKind::Node, "Dynamic band", plot,
                     freqX(plot, center), dbY(plot, outDb - rangeDb, low, high),
                     U(uDynamicEQFrequency), U(uDynamicEQRange), U(uDynamicEQQ),
                     MapMode::LogFreq, MapMode::NegLinearDb, 20., upper, low - outDb, high - outDb, upper, saveRange});
      const float threshY = plot.T + plot.H() * static_cast<float>(std::clamp(-Val(U(uDynamicEQThreshold)) / 72., 0., 1.));
      out.push_back({HandleKind::HLine, "Threshold", plot, plot.MW(), threshY,
                     -1, U(uDynamicEQThreshold), -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -72., 0., upper, saveRange});
    }
    else if (effect == SlotEffect::GraphicEQ)
    {
      const int voicing = graphic_eq::Voicing(Val(U(uGraphicVoicing)));
      const double levelDb = Val(U(uGraphicLevel));
      float range = frozenRange > 0.f ? frozenRange : 18.f;
      if (frozenRange <= 0.f)
      {
        double maxAbs = 18.;
        for (int b = 0; b < graphic_eq::kBands; ++b)
          maxAbs = std::max(maxAbs, std::abs(Val(U(uGraphicBand1 + b)) + levelDb));
        range = std::clamp(static_cast<float>(6. * std::ceil(maxAbs / 6.)), 18.f, 36.f);
      }
      for (int b = 0; b < graphic_eq::kBands; ++b)
      {
        const double hz = graphic_eq::kCentres[voicing][b];
        if (hz >= upper) continue;
        const double gDb = Val(U(uGraphicBand1 + b));
        out.push_back({HandleKind::Node, "Band", plot,
                       freqX(plot, hz), dbY(plot, gDb + levelDb, -range, range),
                       -1, U(uGraphicBand1 + b), -1,
                       MapMode::Relative, MapMode::LinearDb, 0., 1., -range - levelDb, range - levelDb, upper, range});
      }
    }
    else if (effect == SlotEffect::SmoothComp || effect == SlotEffect::PunchComp || effect == SlotEffect::OptoComp)
    {
      const IRECT transfer(plot.L, plot.T + 14.f, plot.MW() - 8.f, plot.B);
      const IRECT history(plot.MW() + 8.f, plot.T + 14.f, plot.R, plot.B);
      const double thresh = Val(kSlotCompThreshold), makeup = Val(kSlotCompMakeup);
      const double mix = Val(U(uCompMix)) * .01;
      const double ratio = Val(U(effect == SlotEffect::PunchComp ? uPunchRatio : effect == SlotEffect::OptoComp ? uOptoRatio : uSmoothRatio));
      const double red = SlotDynamics::SteadyToneReductionDB(effect, thresh, thresh, ratio);
      const double outAtThresh = thresh + 20. * std::log10(std::max(1e-9, 1. - mix + mix * std::pow(10., (makeup - red) * .05)));
      const float tx = transfer.L + transfer.W() * static_cast<float>(std::clamp(1. + thresh / 60., 0., 1.));
      const float ty = dbY(transfer, outAtThresh, -60., 18.);
      out.push_back({HandleKind::Node, "Threshold / Makeup", transfer, tx, ty,
                     kSlotCompThreshold, kSlotCompMakeup, -1,
                     MapMode::LinearDb, MapMode::Relative, -60., 0., -60., 18., upper, 0.f});
      const float hy = history.T + history.H() * static_cast<float>(std::clamp(-thresh / 60., 0., 1.));
      out.push_back({HandleKind::HLine, "Threshold", history, history.MW(), hy,
                     -1, kSlotCompThreshold, -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -60., 0., upper, 0.f});
    }
    else if (effect == SlotEffect::Limiter)
    {
      const IRECT history(plot.L, plot.T + 17.f, plot.R, plot.B);
      const double ceilDb = Val(U(uLimiterCeiling));
      const float cy = history.T + history.H() * static_cast<float>(std::clamp(-ceilDb / 60., 0., 1.));
      out.push_back({HandleKind::HLine, "Ceiling", history, history.MW(), cy,
                     -1, U(uLimiterCeiling), -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -60., 0., upper, 0.f});
    }
    else if (effect == SlotEffect::PedalComp)
    {
      const IRECT transfer(plot.L, plot.T + 14.f, plot.MW() - 8.f, plot.B);
      const double sustain = Val(U(uPedalCompSustain)), level = Val(U(uPedalCompLevel)), blend = Val(U(uPedalCompBlend)) * .01;
      const int pickup = static_cast<int>(Val(U(uPedalCompPickup)));
      const double wet = std::pow(10., (grid_pedal_comp::OutputDB(-24., sustain, pickup) - (-24.)) * .05);
      const double outAt24 = -24. + level + 20. * std::log10(std::max(1.e-9, 1. - blend + blend * wet));
      out.push_back({HandleKind::Node, "Sustain", transfer,
                     transfer.L + transfer.W() * 0.6f, dbY(transfer, outAt24, -60., 18.),
                     -1, U(uPedalCompSustain), -1, MapMode::Relative, MapMode::Relative, 0., 1., 0., 100., upper, 0.f});
    }
    else if (effect == SlotEffect::ButterComp)
    {
      const IRECT transfer(plot.L, plot.T + 14.f, plot.MW() - 8.f, plot.B);
      const double amt = Val(U(uButterCompress)) * .01, mix = Val(U(uButterMix)) * .01, outDb = Val(U(uButterOutput));
      const double outAt24 = ButterComp::SteadyOutputDB(-24., amt, mix, outDb);
      out.push_back({HandleKind::Node, "Compress", transfer,
                     transfer.L + transfer.W() * 0.6f, dbY(transfer, outAt24, -60., 18.),
                     -1, U(uButterCompress), -1, MapMode::Relative, MapMode::Relative, 0., 1., 0., 100., upper, 0.f});
    }
    else if (effect == SlotEffect::NoiseGate)
    {
      const IRECT transfer(plot.L, plot.T + 14.f, plot.MW() - 8.f, plot.B);
      const IRECT history(plot.MW() + 8.f, plot.T + 14.f, plot.R, plot.B);
      const double thresh = Val(kSlotGateThreshold);
      const float tx = transfer.L + transfer.W() * static_cast<float>(std::clamp(1. + thresh / 100., 0., 1.));
      const float ty = dbY(transfer, thresh, -100., 0.);
      out.push_back({HandleKind::Node, "Threshold", transfer, tx, ty,
                     kSlotGateThreshold, -1, -1, MapMode::LinearDb, MapMode::Relative, -100., 0., 0., 1., upper, 0.f});
      const float hy = history.T + history.H() * static_cast<float>(std::clamp(-thresh / 100., 0., 1.));
      out.push_back({HandleKind::HLine, "Threshold", history, history.MW(), hy,
                     -1, kSlotGateThreshold, -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -100., 0., upper, 0.f});
    }
    else if (effect == SlotEffect::NoisePrint || effect == SlotEffect::AIGate)
    {
      const IRECT history(plot.L, plot.T + 14.f, plot.R, plot.B);
      const double thresh = Val(U(uNoiseGateThreshold));
      const float hy = history.T + history.H() * static_cast<float>(std::clamp(-thresh / 100., 0., 1.));
      out.push_back({HandleKind::HLine, "Gate threshold", history, history.MW(), hy,
                     -1, U(uNoiseGateThreshold), -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -100., 0., upper, 0.f});
    }
    else if (effect == SlotEffect::DigitalBlack)
    {
      const float top = plot.T + 14.f;
      const IRECT history(plot.L + (plot.B - top) + 12.f, top, plot.R, plot.B);
      const double thresh = Val(U(uBlackThreshold));
      const float hy = history.T + history.H() * static_cast<float>(std::clamp(-thresh / 90., 0., 1.));
      out.push_back({HandleKind::HLine, "Threshold", history, history.MW(), hy,
                     -1, U(uBlackThreshold), -1, MapMode::Relative, MapMode::LinearDb, 0., 1., -90., 0., upper, 0.f});
    }
    else if (effect == SlotEffect::Distortion || effect == SlotEffect::TubeBoost || effect == SlotEffect::Boost
             || effect == SlotEffect::ConsoleColour || effect == SlotEffect::Tape
             || effect == SlotEffect::PedalDrive || effect == SlotEffect::PedalDistortion)
    {
      // Tape pitch uses only the right panel; keep the left-panel Drive handle available.
      const IRECT shape(plot.L, plot.T, plot.MW() - 8.f, plot.B);
      const int driveParam = effect == SlotEffect::Distortion ? U(uDistDrive)
        : effect == SlotEffect::TubeBoost ? U(uTubeDrive)
        : effect == SlotEffect::Boost ? U(uBoostGain)
        : effect == SlotEffect::ConsoleColour ? U(uColourInput)
        : effect == SlotEffect::Tape ? U(uTapeDrive)
        : effect == SlotEffect::PedalDrive ? U(uPedalDrive)
        : U(uPDistGain);
      const auto* p = Plug().GetParam(ParamForSlotVal(driveParam));
      const double norm = p->ToNormalized(p->Value());
      const float hx = shape.L + shape.W() * 0.75f;
      const float hy = shape.B - shape.H() * static_cast<float>(0.15 + 0.7 * norm);
      out.push_back({HandleKind::Node, "Drive", shape, hx, hy,
                     -1, driveParam, -1, MapMode::Relative, MapMode::Normalized70,
                     0., 1., p->GetMin(), p->GetMax(), upper, 0.f});
    }
    return out;
  }

  int mSlot;
  bool mDragActive = false;
  SlotEffect mDragEffect = SlotEffect::NAM;
  Handle mActiveHandle;
  int mHoverIdx = -1;
  ITouchID mTouch = 0;
  std::array<int, 3> mGestures{-1, -1, -1};
  float mStartX = 0.f, mStartY = 0.f, mGrabOffsetX = 0.f, mGrabOffsetY = 0.f, mDragFrozenRange = 0.f;
  double mStartValX = 0., mStartValY = 0.;
};

inline void DrawSignalMonitorView(IGraphics& g, const IRECT& plot, IColor color, double rate, double now,
  const signal_monitor::Meter& mMonitor, const signal_monitor::History& mMonitorHistory,
  const signal_monitor::SpectrumView& mMonitorSpectrum, double mMonitorTime, double mSpectrumTime)
{
    using namespace grid_ui;
    using namespace signal_monitor;
    const bool live=now-mMonitorTime<.5;
    WDL_String text;

    // Spectrum: live curve, faint long-term average and its resonance markers.
    PlotTitle(g,plot,color,"Spectrum");
    PlotDetail(g,plot,"The louder channel at each frequency, so opposite-polarity stereo cannot cancel. "
                      "Faint line: 6-second average while playing. Markers: the most prominent persistent narrow peaks, "
                      "often resonances, shown after a few seconds of playing. A single repeated note also marks its own harmonics.");
    PlotFrequencyAxis(g,plot,SpectrumUpper(rate),"-72 / 0 dBFS");
    const auto sx=[&](size_t i){return plot.L+plot.W()*static_cast<float>(i)/(spectrumPoints-1);};
    const auto sy=[&](float db){return plot.B-plot.H()*std::clamp((db-spectrumFloor)/-spectrumFloor,0.f,1.f);};
    for (float db : {-12.f,-24.f,-48.f,-60.f}) g.DrawLine(border.WithOpacity(.25f),plot.L,sy(db),plot.R,sy(db));
    if (now-mSpectrumTime<.5)
    {
      const auto& spectrum=mMonitorSpectrum.live;
      g.PathMoveTo(plot.L,plot.B);
      for (size_t i=0;i<spectrumPoints;++i) g.PathLineTo(sx(i),sy(spectrum[i]));
      g.PathLineTo(plot.R,plot.B); g.PathClose(); g.PathFill(IPattern(color.WithOpacity(.22f)));
      g.PathMoveTo(sx(0),sy(spectrum[0]));
      for (size_t i=1;i<spectrumPoints;++i) g.PathLineTo(sx(i),sy(spectrum[i]));
      g.PathStroke(IPattern(color),1.2f);
    }
    if (mMonitorSpectrum.Settled())
    {
      const auto& average=mMonitorSpectrum.average;
      g.PathClear(); g.PathMoveTo(sx(0),sy(average[0]));
      for (size_t i=1;i<spectrumPoints;++i) g.PathLineTo(sx(i),sy(average[i]));
      g.PathStroke(IPattern(muted.WithOpacity(.55f)),1.f);
      std::array<Resonance,3> peaks{};
      for (size_t k=0,n=FindResonances(average,rate,peaks);k<n;++k)
      {
        const float x=sx(peaks[k].point),y=std::max(plot.T+18.f,sy(peaks[k].db)-4.f);
        g.FillTriangle(ampColor,x-4.f,y-7.f,x+4.f,y-7.f,x,y);
        const double hz=PointHz(peaks[k].point,rate);
        if (hz<1000.) text.SetFormatted(16,"%.0f",hz); else text.SetFormatted(16,"%.1fk",hz/1000.);
        g.DrawText(Text(11.f,ampColor,EAlign::Center),text.Get(),IRECT(x-20.f,y-20.f,x+20.f,y-8.f));
      }
    }

    // Left: vertical L/R meters, then the level history on the same -60..+6 dBFS scale.
    const float left=grid_layout::parameterLeft,right=grid_layout::parameterRight,top=546.f,bottom=700.f;
    const std::array<IRECT,2> bars{IRECT(left+30.f,top,left+44.f,bottom),IRECT(left+56.f,top,left+70.f,bottom)};
    for (double db : {6.,0.,-12.,-24.,-36.,-48.,-60.})
    {
      const float y=MeterY(bars[0],std::pow(10.,db/20.));
      text.SetFormatted(8,"%+.0f",db);
      g.DrawText(Text(10.f,muted,EAlign::Far),db==0.?"0":text.Get(),IRECT(left,y-6.f,left+26.f,y+6.f));
    }
    for (int ch=0;ch<2;++ch)
    {
      const IRECT& bar=bars[ch];
      const auto ink=ch?ampColor:color;
      const double peak=live?mMonitor.peak[ch]:0.,rms=live?mMonitor.RMS(ch):0.,hold=mMonitor.hold[ch];
      const float zero=MeterY(bar,1.);
      g.FillRect(surface,bar); g.DrawRect(border,bar);
      if (hold>=1.) g.FillRect(COLOR_RED,IRECT(bar.L,bar.T,bar.R,zero));
      if (rms>0.) g.FillRect(ink.WithOpacity(.55f),IRECT(bar.L,std::max(zero,MeterY(bar,rms)),bar.R,bar.B));
      if (hold>0.) g.DrawLine(muted,bar.L,MeterY(bar,hold),bar.R,MeterY(bar,hold),nullptr,1.f);
      if (peak>0.) g.DrawLine(peak>=1.?COLOR_RED:ink,bar.L,MeterY(bar,peak),bar.R,MeterY(bar,peak),nullptr,2.f);
      g.DrawLine(muted.WithOpacity(.8f),bar.L-1.f,zero,bar.R+1.f,zero);
      if (hold>1.e-6) text.SetFormatted(16,"%.1f",Meter::DB(hold)); else text.Set("-");
      g.DrawText(Text(10.f,hold>=1.?COLOR_RED:muted,EAlign::Center),text.Get(),IRECT(bar.MW()-13.f,524.f,bar.MW()+13.f,538.f));
      g.DrawText(Text(11.f,ink,EAlign::Center),ch?"R":"L",IRECT(bar.L-4.f,702.f,bar.R+4.f,716.f));
    }

    const IRECT history(left+96.f,top,right,bottom);
    g.FillRect(surface,history); g.DrawRect(border,history);
    for (double db : {-12.,-24.,-36.,-48.})
    {
      const float y=MeterY(history,std::pow(10.,db/20.));
      g.DrawLine(border.WithOpacity(.35f),history.L,y,history.R,y);
    }
    const float zero=MeterY(history,1.),columnWidth=history.W()/History::columns;
    g.DrawLine(muted.WithOpacity(.5f),history.L,zero,history.R,zero);
    const size_t partial = mMonitorHistory.frames > 0. ? 1 : 0;
    const size_t shown = std::min(History::columns, mMonitorHistory.count + partial);
    const auto columnAt = [&](size_t age) {
      return age < partial ? mMonitorHistory.Current() : mMonitorHistory.Ago(age - partial);
    };
    // Fill the stepped envelope once. Separate translucent bars leave seams at fractional zoom.
    g.PathClear();
    g.PathMoveTo(history.R, history.B);
    for (size_t age = 0; age < shown; ++age)
    {
      const float x = history.R - columnWidth * age;
      const float y = std::max(zero, MeterY(history, columnAt(age).rms));
      g.PathLineTo(x, y);
      g.PathLineTo(x - columnWidth, y);
    }
    g.PathLineTo(history.R - shown * columnWidth, history.B);
    g.PathClose();
    g.PathFill(IPattern(color.WithOpacity(.35f)));
    g.PathClear();
    float previousY = history.B;
    bool clipped = false;
    for (size_t age=0;age<shown;++age)
    {
      const auto column=columnAt(age);
      const float x=history.R-columnWidth*(age+.5f);
      const float y=column.peak>0.f?MeterY(history,column.peak):history.B;
      if (!age) g.PathMoveTo(x,y);
      else
      {
        if ((column.peak>=1.f) != clipped)
        {
          g.PathStroke(IPattern(clipped?COLOR_RED:color),1.2f);
          g.PathMoveTo(x+columnWidth,previousY);
        }
        g.PathLineTo(x,y);
      }
      clipped=column.peak>=1.f;
      previousY=y;
    }
    g.PathStroke(IPattern(clipped?COLOR_RED:color),1.2f);
    for (size_t age=0;age<shown;++age)
    {
      const auto column=columnAt(age);
      const float x1=history.R-columnWidth*age,x0=x1-columnWidth;
      if (column.peak>=1.f) g.FillRect(COLOR_RED,IRECT(x0-.5f,history.T-6.f,x1+.5f,history.T-1.f));
      if (column.resumed) g.DrawLine(muted.WithOpacity(.5f),x0,history.T,x0,history.B);
    }
    g.DrawText(Text(10.f,muted),"-20 s",IRECT(history.L,702.f,history.L+40.f,716.f));
    g.DrawText(Text(10.f,muted,EAlign::Far),"now",IRECT(history.R-40.f,702.f,history.R,716.f));

    // Readouts above the history: correlation bar and headroom to the held peak.
    const IRECT readout(history.L,522.f,history.R,538.f),correlation(history.L+34.f,526.f,history.L+124.f,534.f);
    g.DrawText(Text(11.f,muted),"Corr",IRECT(history.L,readout.T,history.L+32.f,readout.B));
    g.FillRect(surface,correlation); g.DrawRect(border,correlation);
    g.DrawLine(muted,correlation.MW(),correlation.T-2.f,correlation.MW(),correlation.B+2.f);
    const double r=live?mMonitor.Correlation():0.;
    if (live)
    {
      const float x=correlation.MW()+correlation.W()*.5f*static_cast<float>(r);
      g.FillRect(r<0.?ampColor:color,IRECT(std::min(x,correlation.MW()),correlation.T,std::max(x,correlation.MW()),correlation.B));
    }
    text.SetFormatted(16,"%+.2f",r);
    g.DrawText(Text(11.f,muted),text.Get(),IRECT(correlation.R+6.f,readout.T,correlation.R+50.f,readout.B));
    const double held=std::max(mMonitor.hold[0],mMonitor.hold[1]);
    if (held>1.e-6) text.SetFormatted(32,"Headroom %.1f dB",-Meter::DB(held)); else text.Set("Headroom -");
    g.DrawText(Text(11.f,held>=1.?COLOR_RED:muted,EAlign::Far),text.Get(),readout);

    PlotRegionDetail(g,IRECT(left,520.f,left+80.f,716.f),
      "Left and right: sample peak (line), 300 ms RMS (fill) and held peak (tick and value) from -60 to +6 dBFS. "
      "Red: a sample reached 0 dBFS. Sample peaks, not true peak. Held peaks reset when monitoring resumes after a pause.");
    PlotRegionDetail(g,IRECT(history.L,history.T-8.f,history.R,716.f),
      "Last 20 seconds while monitoring: peak line over RMS fill, louder channel. Red marks along the top: "
      "samples at or above 0 dBFS. A faint vertical line marks where monitoring resumed.");
    PlotRegionDetail(g,readout,
      "Correlation over 300 ms: +1 matching channels, 0 unrelated, -1 opposite polarity. "
      "Headroom: distance from the highest held peak to 0 dBFS; negative is over full scale.");
}

class NAMGridSignalMonitorControl : public IContainerBase
{
public:
  explicit NAMGridSignalMonitorControl(const IRECT& r) : IContainerBase(r) {}
  void Reset(int point)
  {
    mPoint = point; mMonitor.Reset(); mMonitorHistory.Reset(); mMonitorSpectrum.Reset();
    mMonitorTime = mSpectrumTime = -1.; mWasLive = false; SetDirty(false);
  }
  bool IsDirty() override
  {
    if (!IsHidden() && mWasLive && grid_ui::ModuleLevels::Now() - mMonitorTime >= .5)
    { mWasLive = false; SetDirty(false); }
    return IContainerBase::IsDirty();
  }
  void OnAttached() override
  {
    AddChildControl(new grid_ui::Button(IRECT(grid_layout::visualizationLeft - 74, 488, grid_layout::visualizationLeft - 14, 512), [this](IControl*) {
      PLUG()->CloseSignalMonitor();
    }, "Close"));
    mPlotHelp = new grid_ui::PlotHelp(IRECT(grid_layout::visualizationLeft + 12, grid_layout::plotTitleTop,
      grid_layout::visualizationRight - 12, grid_layout::plotFooterBottom));
    AddChildControl(mPlotHelp, kCtrlTagSignalMonitorPlotHelp);
  }
  void OnMsgFromDelegate(int, int size, const void* data) override
  {
    using Message = iplug::ISenderData<1, signal_monitor::Packet>;
    if (IsHidden() || !data || size != sizeof(Message)) return;
    const auto& packet = static_cast<const Message*>(data)->vals[0];
    if (packet.point != mPoint || packet.generation != PLUG()->MonitorGeneration()) return;
    const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
    const double now = grid_ui::ModuleLevels::Now();
    if (now - mMonitorTime > .5) { mMonitor.Reset(); mMonitorHistory.Resume(); }
    mMonitor.Receive(packet.meter, rate); mMonitorHistory.Receive(packet.meter, rate); mMonitorTime = now; mWasLive = true;
    if (packet.hasWindow)
    {
      const auto louder = signal_monitor::AnalyzeWindow(packet.window, rate);
      mMonitorSpectrum.Receive(louder, now - mSpectrumTime < .5, now - mSpectrumTime); mSpectrumTime = now;
    }
    SetDirty(false);
  }
  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    g.FillRect(editorBackground, mRECT);
    WDL_String title;
    if (mPoint == -1) title.Set("Signal Monitor | Input");
    else if (mPoint == 16) title.Set("Signal Monitor | Output");
    else title.SetFormatted(64, "Signal Monitor | After %s %d", mPoint < 4 ? "Pre" : mPoint < 8 ? "A" : mPoint < 12 ? "B" : "Post", mPoint % 4 + 1);
    g.DrawText(Text(16.f, accent), title.Get(), IRECT(12, 488, 480, 512));
    mPlotHelp->Begin();
    DrawSignalMonitorView(g, multiband_view::Plot(), accent, PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.,
      ModuleLevels::Now(), mMonitor, mMonitorHistory, mMonitorSpectrum, mMonitorTime, mSpectrumTime);
    mPlotHelp->End(g);
  }
private:
  int mPoint = -3;
  grid_ui::PlotHelp* mPlotHelp = nullptr;
  signal_monitor::Meter mMonitor;
  signal_monitor::History mMonitorHistory;
  signal_monitor::SpectrumView mMonitorSpectrum;
  double mMonitorTime = -1., mSpectrumTime = -1.;
  bool mWasLive = false;
};

// A dedicated naming panel leaves room for long names and makes saving explicit.
// The framework text editor owns focus, Unicode, selection and host-key suppression.
class NAMModulePresetNameControl : public IControl
{
public:
  explicit NAMModulePresetNameControl(const IRECT& bounds) : IControl(bounds) { Hide(true); }
  void Open(IControl& owner, const char* name)
  {
    mOwner = &owner;
    Hide(false);
    auto style = grid_ui::Text(16.f);
    style.mTextEntryBGColor = grid_ui::surface;
    style.mTextEntryFGColor = grid_ui::text;
#ifdef OS_WIN
    // Native EDIT focus tells hosts such as Bitwig that A/Space belong to a
    // text field, before their shortcut processing can consume those keys.
    GetUI()->RemoveTextEntryControl();
#endif
    GetUI()->CreateTextEntry(owner, style, IRECT(kLeft + 28, 566, kRight - 28, 598), name);
    GetUI()->SetAllControlsDirty();
  }
  void Close()
  {
    if (IsHidden()) return;
#ifdef OS_WIN
    GetUI()->AttachTextEntryControl();
#endif
    Hide(true);
    GetUI()->SetAllControlsDirty();
  }
  bool IsDirty() override
  {
    if (!IsHidden())
    {
      auto* entry = GetUI()->GetTextEntryControl();
      const bool editing = GetUI()->IsInPlatformTextEntry() || (entry && entry->EditInProgress());
      if (!editing || GetUI()->GetControlInTextEntry() != mOwner)
        Close();
    }
    return IControl::IsDirty();
  }
  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    g.FillRect(IColor(180, 0, 0, 0), mRECT);
    g.FillRoundRect(editorBackground, IRECT(kLeft, 492, kRight, 654), 8.f);
    g.DrawRoundRect(border, IRECT(kLeft, 492, kRight, 654), 8.f);
    g.DrawText(Text(20.f), "Save module preset", IRECT(kLeft + 24, 508, kRight - 24, 538));
    g.DrawText(Text(13.f, muted), "Name", IRECT(kLeft + 24, 540, kRight - 24, 562));
    g.FillRoundRect(surface, IRECT(kLeft + 24, 562, kRight - 24, 602), 4.f);
    g.DrawRoundRect(accent, IRECT(kLeft + 24, 562, kRight - 24, 602), 4.f);
    g.DrawText(Text(13.f, muted), "Enter to save  /  Esc to cancel", IRECT(kLeft + 24, 612, kRight - 24, 638));
  }
private:
  // Centred over the module editor.
  static constexpr float kLeft = grid_layout::width / 2 - 290.f, kRight = grid_layout::width / 2 + 290.f;
  IControl* mOwner = nullptr;
};

class NAMGridSlotControl : public IControl
{
public:
  NAMGridSlotControl(const IRECT& bounds, size_t slot)
  : IControl(bounds.GetHPadded(8.f))
  , mCardBounds(bounds)
  , mSlot(slot)
  {
    SetTextEntryLength(128);
  }
  ~NAMGridSlotControl() override
  {
    if (sDrop.ui && sDrop.ui == GetUI()) sDrop = {};
    mLifetime.reset();
  }
  void OnDrop(const char* str) override { grid_ui::HandleControlDropSingle(this, str, mSlot); }
  void OnDropMultiple(const std::vector<const char*>& paths) override { grid_ui::HandleControlDropMultiple(this, paths, mSlot); }

  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    const bool selected = PLUG()->GetSelectedSlot() == mSlot;
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    const auto path = PLUG()->GetSlotPath(mSlot);
    const bool empty = path.empty() && effect == SlotEffect::NAM;
    const bool enabled = !empty && GetDelegate()->GetParam(SlotActiveParam(mSlot))->Bool();
    const auto tone = Tone(effect, PLUG()->GetSlotGear(mSlot));
    const bool occupied = !empty;
    g.FillRoundRect(enabled ? surface : IColor(255, 13, 15, 18), mCardBounds, grid_layout::cardCornerRadius);
    if (occupied)
      Gradient(g, mCardBounds.GetPadded(-1.f), tone.first, tone.second,
               enabled ? selected ? .18f : .1f : selected ? .025f : .012f, grid_layout::cardCornerRadius);
    auto first = occupied ? (enabled ? tone.first : IColor::LinearInterpolateBetween(border, tone.first, .12f)) : border;
    auto second = occupied ? (enabled ? tone.second : IColor::LinearInterpolateBetween(border, tone.second, .12f)) : border;
    if (selected)
    {
      first = Brighten(first, occupied ? enabled ? .25f : .1f : .5f);
      second = Brighten(second, occupied ? enabled ? .25f : .1f : .5f);
    }
    const auto outline = IPattern::CreateLinearGradient(mCardBounds.L, 0, mCardBounds.R, 0, {{first, 0.f}, {second, 1.f}});
    g.PathRoundRect(mCardBounds, grid_layout::cardCornerRadius); g.PathStroke(outline, selected ? 2.f : occupied ? 1.5f : 1.f);
    auto slotName = GridSlotName(mSlot);
    slotName.erase(std::remove(slotName.begin(), slotName.end(), ' '), slotName.end());
    // The tile ID carries the module's own hue, matching the module panel header below.
    const auto idColor = !occupied ? muted
                         : !enabled ? IColor::LinearInterpolateBetween(border, tone.first, .15f)
                         : selected ? Brighten(tone.first, .3f) : tone.first;
    // Header row: the ID, which is also the bypass switch, with its category badges. The
    // rest of the row selects and drags; the name button below opens the browser.
    float badgesLeft;
    if (empty)
    {
      IRECT idText; g.MeasureText(Text(16.f), slotName.c_str(), idText);
      g.DrawText(Text(16.f, idColor), slotName.c_str(),
                 IRECT(mCardBounds.L + 12, mCardBounds.T + 6, mCardBounds.L + 14 + idText.W(), mCardBounds.T + 26));
      badgesLeft = mCardBounds.L + 22 + idText.W();
    }
    else
    {
      const IRECT idSwitch(mCardBounds.L + 7, mCardBounds.T + 5, mCardBounds.L + 7 + SlotIdSwitchWidth(g, slotName.c_str(), 15.f), mCardBounds.T + 27);
      DrawSlotIdSwitch(g, idSwitch, slotName.c_str(), 15.f, tone.first, enabled, mIdHover, selected);
      badgesLeft = idSwitch.R + 7;
      const auto pathB = effect == SlotEffect::CabinetIR ? PLUG()->GetSlotIR2Path(mSlot) : std::string{};
      const bool missing = effect == SlotEffect::CabinetIR
        ? ((!path.empty() && !PLUG()->IsSlotIR1Loaded(mSlot)) || (!pathB.empty() && !PLUG()->IsSlotIR2Loaded(mSlot)))
        : (!path.empty() && !PLUG()->IsSlotLoaded(mSlot));
      CategoryBadges(g, effect, PLUG()->GetSlotGear(mSlot),
                     IRECT(badgesLeft, mCardBounds.T + 7, mCardBounds.R - 24, mCardBounds.T + 25), 12.f, false,
                     missing ? "Missing file" : nullptr, enabled ? 1.f : .4f, true, LongIR());
    }
    // One dot per source modulating this card, at the top right.
    float dotX = mCardBounds.R - 14.f;
    for (int source = grid_performance::SourceLFO; source < grid_performance::SourceCount; ++source)
      if (ModulationSources() & (1u << source))
      {
        g.FillCircle(SourceColor(source), dotX, mCardBounds.T + 12.f, 3.f);
        dotX -= 9.f;
      }
    const auto pathB = effect == SlotEffect::CabinetIR ? PLUG()->GetSlotIR2Path(mSlot) : std::string{};
    const auto label = empty          ? std::string("+ Add module")
                       : path.empty() ? (pathB.empty() ? std::string(SlotEffectDisplayName(effect))
                                                       : nam_library::PathText(std::filesystem::u8path(pathB).stem()))
                                      : nam_library::PathText(std::filesystem::u8path(path).stem());
    const auto button = NameButton();
    g.FillRoundRect(mNameHover ? IColor(255, 44, 48, 55) : background.WithOpacity(.35f), button, 3.f);
    g.DrawRoundRect(mNameHover ? muted : border.WithOpacity(.8f), button, 3.f);
    const auto nameArea = IRECT(button.L + 8, button.T + 4, button.R - 26, button.B - 4);
    const auto mode = empty ? std::string{}
      : (effect == SlotEffect::CabinetIR && !path.empty() && !pathB.empty())
        ? ("+ " + nam_library::PathText(std::filesystem::u8path(pathB).stem()))
        : SlotModeName(*PLUG(), static_cast<int>(mSlot));
    if (!mode.empty())
    {
      // Mode selectors get their own muted line, so the module name keeps body size
      // and the pair always fits the cell instead of competing for one line.
      FittedText(g, Text(13.f, enabled ? text : IColor(255, 113, 119, 130)), label,
                 IRECT(nameArea.L, nameArea.T, nameArea.R, nameArea.T + 18.f));
      FittedText(g, Text(11.5f, muted), mode, IRECT(nameArea.L, nameArea.T + 17.f, nameArea.R, nameArea.B));
    }
    else
      // Captures and IRs often have long names: they get two lines before an ellipsis.
      TwoLineText(g, Text(13.f, empty ? muted : enabled ? text : IColor(255, 113, 119, 130)), label, nameArea);
    const float iconX = button.R - 15, iconY = button.MH(); // Same library icon as the editor's browser button.
    g.DrawRoundRect(muted, IRECT(iconX - 7, iconY - 5, iconX + 7, iconY + 5), 1.5f);
    g.DrawLine(muted, iconX - 3, iconY - 5, iconX - 3, iconY + 5);
    g.DrawLine(muted, iconX, iconY - 2, iconX + 4, iconY - 2);
    g.DrawLine(muted, iconX, iconY + 2, iconX + 4, iconY + 2);
    if (enabled && PLUG()->IsSlotLoaded(mSlot))
    {
      DrawMeterBar(g, IRECT(mCardBounds.L - 8, mCardBounds.T + 5, mCardBounds.L - 4, mCardBounds.B - 5), mMeter.input,
                   tone.first, Now() < mInputClip);
    }
    // Keep the monitor target visible even for an empty or bypassed slot.
    const bool metering = enabled && PLUG()->IsSlotLoaded(mSlot);
    DrawMeterBar(g, IRECT(mCardBounds.R + 4, mCardBounds.T + 5, mCardBounds.R + 8, mCardBounds.B - 5),
                 metering ? mMeter.output : 0., metering ? tone.first : border, metering && Now() < mOutputClip);
    DrawDrop(g);
  }
  void LayoutHeader(IGraphics& g, bool draw)
  {
    using namespace grid_ui;
    auto slotName = GridSlotName(mSlot);
    slotName.erase(std::remove(slotName.begin(), slotName.end(), ' '), slotName.end());
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    const auto path = PLUG()->GetSlotPath(mSlot);
    const bool empty = path.empty() && effect == SlotEffect::NAM;
    const auto tone = Tone(effect, PLUG()->GetSlotGear(mSlot));
    // An occupied slot's ID is its enable switch; the badges follow it at its own width,
    // so long IDs such as Post4 never crowd them.
    float nameLeft;
    if (empty)
    {
      const auto idFont = Text(20.f, tone.first);
      IRECT idText; g.MeasureText(idFont, slotName.c_str(), idText);
      const float idRight = grid_layout::parameterLeft + idText.W();
      if (draw) g.DrawText(idFont, slotName.c_str(), IRECT(grid_layout::parameterLeft, grid_layout::moduleHeaderTop, idRight + 2.f, grid_layout::moduleHeaderBottom));
      nameLeft = idRight + 12.f;
    }
    else
    {
      const float idLeft = grid_layout::parameterLeft - 4.f;
      const IRECT enabledBounds(idLeft, grid_layout::moduleHeaderTop,
                                idLeft + SlotIdSwitchWidth(g, slotName.c_str(), EnableButton::kHeaderIdSize), grid_layout::moduleHeaderBottom);
      if (mEnabled->GetRECT() != enabledBounds) mEnabled->SetTargetAndDrawRECTs(enabledBounds);
      const float badgesRight = CategoryBadges(g, effect, PLUG()->GetSlotGear(mSlot),
        IRECT(enabledBounds.R + 8.f, grid_layout::moduleHeaderTop, 260, grid_layout::moduleHeaderBottom), 13.f, false, nullptr, 1.f, draw, LongIR());
      nameLeft = badgesRight + 12.f;
    }
    // Built-in modules show their preset menu between the name and the browse button.
    // Its caption names the factory or user preset the controls still match.
    float nameRight = grid_layout::moduleBrowseX - 26;
    if (mStarButton)
    {
      const auto starKey = PLUG()->GetSlotStarKey(mSlot, mEditIRB);
      const bool showStar = !empty && !starKey.empty();
      if (showStar)
      {
        const IRECT starBounds(nameRight - 24.f, grid_layout::moduleHeaderTop, nameRight, grid_layout::moduleHeaderBottom);
        if (mStarButton->GetRECT() != starBounds) mStarButton->SetTargetAndDrawRECTs(starBounds);
        mStarButton->SetLevel(PLUG()->GetLibraryStar(starKey));
        nameRight = starBounds.L - 6.f;
      }
      if (!draw) mStarButton->Hide(!showStar);
    }
    if (mPresetButton && !empty && HasModulePresets(effect))
    {
      const IRECT presetBounds(nameRight - 104.f, grid_layout::moduleHeaderTop, nameRight, grid_layout::moduleHeaderBottom);
      if (mPresetButton->GetRECT() != presetBounds) mPresetButton->SetTargetAndDrawRECTs(presetBounds);
      if (!draw || mPresetLabelDirty || effect != mPresetLabelEffect)
      {
        const auto caption = MatchingPresetName(effect);
        const char* label = caption.empty() ? "Presets" : caption.c_str();
        if (std::strcmp(mPresetButton->GetLabelStr(), label) != 0) mPresetButton->SetLabelStr(label);
        mPresetLabelDirty = false;
        mPresetLabelEffect = effect;
      }
      nameRight = presetBounds.L - 6.f;
    }
    const IRECT nameBounds(nameLeft, grid_layout::moduleHeaderTop, nameRight, grid_layout::moduleHeaderBottom);
    if (mModelButton->GetRECT() != nameBounds) mModelButton->SetTargetAndDrawRECTs(nameBounds);
  }
  // The module description is the name's hover help, keeping the editor free of explanatory text.
  void UpdateModuleTooltip(IGraphics& g)
  {
    using namespace grid_ui;
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    const auto path = PLUG()->GetSlotPath(mSlot);
    const bool empty = path.empty() && effect == SlotEffect::NAM;
    const int distortionStyle = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uDistStyle))->Int();
    const auto hint = std::string(effect == SlotEffect::Distortion ? effect_presentation::Help(effect, uDistStyle, distortionStyle)
          : effect == SlotEffect::PedalDrive ? effect_presentation::Help(effect, uPedalStyle,
              GetDelegate()->GetParam(SlotUtilityParam(mSlot, uPedalStyle))->Int())
          : effect == SlotEffect::PedalDistortion ? effect_presentation::Help(effect, uPDistStyle,
              GetDelegate()->GetParam(SlotUtilityParam(mSlot, uPDistStyle))->Int())
          : effect == SlotEffect::Granulator ? effect_presentation::Help(effect, uGranulatorMode,
              GetDelegate()->GetParam(SlotUtilityParam(mSlot, uGranulatorMode))->Int())
                                         : effect_presentation::Sound(effect));
    const auto tooltip = empty ? std::string("Choose a module.") : hint
      + (effect == SlotEffect::CabinetIR ? (mEditIRB ? " Click to browse IR B." : " Click to browse IR A.")
                                         : " Click to choose or replace the module.");
    if (tooltip != mModelButton->GetTooltip())
    {
      mModelButton->SetTooltip(tooltip.c_str());
      g.UpdateTooltips(); // Refresh native tracking rectangles on macOS as well.
    }
  }
  void DrawEditor(IGraphics& g)
  {
    using namespace grid_ui;
    LayoutHeader(g, true);
    if (mTooltipDirty)
    {
      UpdateModuleTooltip(g);
      mTooltipDirty = false;
    }
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    const bool empty = PLUG()->GetSlotPath(mSlot).empty() && effect == SlotEffect::NAM;
    const auto tone = Tone(effect, PLUG()->GetSlotGear(mSlot));
    const bool visualization = HasVisualization() && PLUG()->GetShowVisualizations();
    if (mPlotHelp->IsHidden() == visualization) mPlotHelp->Hide(!visualization);
    mPatternTapHandles->Show(visualization && effect == SlotEffect::PatternDelay);
    if (mPlotDragHandles) mPlotDragHandles->Show(visualization && effect != SlotEffect::PatternDelay && effect != SlotEffect::Multiband);
    mPlotHelp->Begin();
    if (visualization)
    {
      DrawVisualization(g);
      // The selected module's own input and output sit in the visualization footer.
      if (!empty)
        DrawModuleLevels(g, IRECT(grid_layout::visualizationLeft + 12, grid_layout::plotMetersTop, grid_layout::visualizationRight - 12, grid_layout::plotMetersBottom),
                         mLevels, mModuleLevels, tone.first);
    }
    mPlotHelp->End(g);
  }
  void RedrawEditor()
  {
    mPresetLabelDirty = true;
    mTooltipDirty = true;
    if (mEditor && !mEditor->IsHidden()) mEditor->SetDirty(false);
  }
  bool IsHit(float x, float y) const override { return mCardBounds.Contains(x, y); }
  // The occupied card's ID switch, from the current slot rather than the last Draw, so a
  // click right after a rig or module change (before the next paint) still reaches it.
  IRECT IdSwitch()
  {
    auto* ui = GetUI();
    if (!ui || !Occupied(mSlot)) return IRECT();
    auto id = GridSlotName(mSlot);
    id.erase(std::remove(id.begin(), id.end(), ' '), id.end());
    return IRECT(mCardBounds.L + 7, mCardBounds.T + 5, mCardBounds.L + 7 + grid_ui::SlotIdSwitchWidth(*ui, id.c_str(), 15.f), mCardBounds.T + 27);
  }

  // The header row (ID and bypass) only selects. The name and badges below open the
  // browser on release, unless the press became a drag to another tile.
  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    PLUG()->SelectSlot(mSlot);
    mPressX = x; mPressY = y; mDragging = mPressBrowse = mPressDrag = false;
    if (mod.R)
      ShowEditMenu();
    else if (IdSwitch().GetPadded(3.f).Contains(x, y))
    {
      auto* param = GetDelegate()->GetParam(SlotActiveParam(mSlot));
      const double value = param->Bool() ? 0. : 1.;
      GetDelegate()->BeginInformHostOfParamChangeFromUI(SlotActiveParam(mSlot));
      GetDelegate()->SendParameterValueFromUI(SlotActiveParam(mSlot), value);
      GetDelegate()->EndInformHostOfParamChangeFromUI(SlotActiveParam(mSlot));
      mEnabled->SetValueFromDelegate(value);
      SetDirty(false);
    }
    else
    {
      mPressBrowse = NameButton().Contains(x, y);
      mPressDrag = Occupied(mSlot);
    }
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    const bool hover = NameButton().Contains(x, y);
    if (hover != mNameHover) { mNameHover = hover; SetDirty(false); }
    const bool idHover = IdSwitch().GetPadded(3.f).Contains(x, y);
    if (idHover != mIdHover) { mIdHover = idHover; SetDirty(false); }
    IControl::OnMouseOver(x, y, mod);
  }
  void OnMouseOut() override
  {
    if (mNameHover || mIdHover) { mNameHover = mIdHover = false; SetDirty(false); }
    IControl::OnMouseOut();
  }
  void OnMouseDrag(float x, float y, float, float, const IMouseMod& mod) override
  {
    if (!mPressDrag || (!mDragging && std::hypot(x - mPressX, y - mPressY) < 5.f)) return;
    mDragging = true;
    UpdateDrop(x, y, mod);
  }
  void OnMouseUp(float x, float y, const IMouseMod& mod) override
  {
    const bool browse = mPressBrowse && !mDragging;
    if (mDragging)
    {
      UpdateDrop(x, y, mod); // Modifiers pressed or released since the last move still count.
      const auto drop = sDrop;
      sDrop = {}; DirtySlots();
      if (drop.target >= 0)
      {
        const auto error = PLUG()->EditSlot(mSlot, static_cast<size_t>(drop.target), drop.mode);
        if (error.empty()) PLUG()->SelectSlot(static_cast<size_t>(drop.target));
        ShowError(error);
      }
    }
    mDragging = mPressBrowse = mPressDrag = false;
    if (browse) OpenBrowser();
  }

  void OnMouseDblClick(float, float, const IMouseMod&) override
  {
    PLUG()->SelectSlot(mSlot);
    OpenBrowser();
  }

  bool IsDirty() override
  {
    if (const auto sources = ModulationSources(); sources != mModulationSources)
    {
      mModulationSources = sources;
      SetDirty(false);
    }
    const bool enabled = GetDelegate()->GetParam(SlotActiveParam(mSlot))->Bool(), loaded = PLUG()->IsSlotLoaded(mSlot);
    if (enabled != mLastEnabled || loaded != mLastLoaded)
    {
      mLastEnabled = enabled; mLastLoaded = loaded;
      SetDirty(false);
      if (mEditor && PLUG()->GetSelectedSlot() == mSlot) mEditor->SetDirty(false);
    }
    if (!enabled || !loaded)
    { mMeter = {}; mInputClip = mOutputClip = 0.; }
    const bool sync = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uTempoSync))->Bool();
    if (sync != mLastSync)
    {
      mLastSync = sync;
      Refresh();
    }
    const double now = Now(), dt = std::max(0., now - mTick);
    mTick = now;
    mModuleLevels.Advance(now);
    if (PLUG()->GetSlotEffect(mSlot) == SlotEffect::NoisePrint && mEditor
        && PLUG()->GetSelectedSlot() == mSlot && !mEditor->IsHidden())
    {
      const bool learning = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uNoiseLearn))->Bool();
      if (learning || learning != mLastNoiseLearn)
      {
        mLastNoiseLearn = learning;
        mPresetLabelDirty = true;
        mEditor->SetDirty(false);
      }
    }
    const bool moving = mMeter.input > 1.e-4f || mMeter.output > 1.e-4f || mMeter.reduction > .05f
                        || now < mInputClip + .1 || now < mOutputClip + .1;
    const float decay = static_cast<float>(std::exp(-dt / .3));
    mMeter.input *= decay;
    mMeter.output *= decay;
    mMeter.reduction *= decay;
    if (moving)
    {
      SetDirty(false);
      if (mEditor && PLUG()->GetSelectedSlot() == mSlot)
        mEditor->SetDirty(false);
    }
    else if (mModuleLevels.Moving() && mEditor && PLUG()->GetSelectedSlot() == mSlot)
      mEditor->SetDirty(false);
    return IControl::IsDirty();
  }

  void OnAttached() override
  {
    mEditor = new grid_ui::Editor(IRECT(0, grid_layout::editorTop, grid_layout::visualizationRight, grid_layout::visualizationBottom), [this](IGraphics& g) { DrawEditor(g); }, mSlot);
    GetUI()->AttachControl(mEditor);
    mPlotHelp = new grid_ui::PlotHelp(IRECT(grid_layout::visualizationLeft + 12, grid_layout::plotTitleTop,
      grid_layout::visualizationRight - 12, grid_layout::plotFooterBottom));
    mEditor->AddChildControl(mPlotHelp, kCtrlTagPlotHelpBase + static_cast<int>(mSlot));
    // Controls live in a shared bottom editor; each slot keeps its original automation bindings.
    // Inactive editors are hidden, so switching selection never changes parameter ownership.
    mModelButton = new grid_ui::ModuleButton(IRECT(92, grid_layout::moduleHeaderTop, 372, grid_layout::moduleHeaderBottom), [this](IControl*) {
      if (PLUG()->GetSlotEffect(mSlot) == SlotEffect::CabinetIR) OpenBrowser();
      else ShowMenu();
    }, "Choose module...");
    mEditor->AddChildControl(mModelButton);
    mBrowserButton = new grid_ui::BrowserButton(IRECT(grid_layout::moduleBrowseX - 16, grid_layout::moduleHeaderTop, grid_layout::moduleBrowseX + 16, grid_layout::moduleHeaderBottom), [this](IControl*) { OpenBrowser(); }, "");
    mBrowserButton->SetTooltip("Browse this module's category or file folder. The current item is selected.");
    mEditor->AddChildControl(mBrowserButton);
    mStarButton = new grid_ui::StarButton(IRECT(grid_layout::moduleBrowseX - 50, grid_layout::moduleHeaderTop, grid_layout::moduleBrowseX - 26, grid_layout::moduleHeaderBottom), [this](IControl*) {
      const auto key = PLUG()->GetSlotStarKey(mSlot, mEditIRB);
      if (key.empty()) return;
      if (!PLUG()->CycleLibraryStar(key, PLUG()->GetSlotStarName(mSlot, mEditIRB)) && GetUI())
        grid_ui::ShowNotice(GetUI(), "Favorites", "Unable to save favorites.json (damaged or read-only?); this star lasts until NAM Grid closes.");
      mStarButton->SetLevel(PLUG()->GetLibraryStar(key));
    }, "");
    mStarButton->SetTooltip("Click to star or cycle the star colour for this module, capture or IR (saved in favorites.json).");
    mEditor->AddChildControl(mStarButton);
    mStepButtons[0] = new grid_ui::Button(IRECT(grid_layout::modulePreviousX - 12, grid_layout::moduleHeaderTop, grid_layout::modulePreviousX + 12, grid_layout::moduleHeaderBottom), [this](IControl*) { Step(-1); }, "<");
    mStepButtons[1] = new grid_ui::Button(IRECT(grid_layout::moduleNextX - 12, grid_layout::moduleHeaderTop, grid_layout::moduleNextX + 12, grid_layout::moduleHeaderBottom), [this](IControl*) { Step(1); }, ">");
    for (auto* button : mStepButtons) mEditor->AddChildControl(button);
    for (int side = 0; side < 2; ++side)
    {
      const auto x = side == 0 ? grid_layout::modulePreviousX : grid_layout::moduleNextX;
      mIRSides[side] = new grid_ui::IRSideButton(
        IRECT(x - 14, grid_layout::moduleHeaderTop, x + 14, grid_layout::moduleHeaderBottom), side ? "B" : "A",
        [this, side](IControl*) { mEditIRB = side == 1; Refresh(); },
        [this, side]() { ShowIRMenu(side == 1); });
      mEditor->AddChildControl(mIRSides[side]);
    }
    mPresetButton = new grid_ui::Button(IRECT(grid_layout::moduleBrowseX - 130, grid_layout::moduleHeaderTop, grid_layout::moduleBrowseX - 26, grid_layout::moduleHeaderBottom), [this](IControl*) { ShowPresetMenu(); }, "Presets");
    mPresetButton->SetTooltip("Factory and your own presets for this module. Choosing one sets this module's controls and leaves the rest of the rig unchanged. Save current as... adds your own.");
    mEditor->AddChildControl(mPresetButton);
    mQualityButton = new grid_ui::Button(IRECT(grid_layout::qualityLeft, grid_layout::optionsTop, grid_layout::parameterRight, grid_layout::optionsBottom), [this](IControl*) {
      PLUG()->ToggleSlotQuality(mSlot); Refresh();
    }, "Quality: A2");
    mQualityButton->SetTooltip("Click to switch between full A2 and lower-CPU A2 Lite for this capture.");
    mEditor->AddChildControl(mQualityButton);
    // Wah's quick setup: the envelope row that turns a parked wah into an auto-wah.
    mAutoWah = new grid_ui::Button(IRECT(grid_layout::tempoLeft, grid_layout::optionsTop, grid_layout::tempoLeft + 110.f, grid_layout::optionsBottom),
                                   [this](IControl*) { AssignAutoWah(); }, "Auto");
    mAutoWah->SetTooltip("Assign Env 1 to Wah Position at +25%, so playing sweeps the wah. Shape the envelope on the "
                         "Modulation page; turn the assignment off there (or right-click Position) to park it again.");
    mEditor->AddChildControl(mAutoWah);
    mDelayPageButton = new grid_ui::Button(IRECT(grid_layout::parameterLeft, grid_layout::optionsTop,
      grid_layout::parameterLeft + 122, grid_layout::optionsBottom), [this](IControl*) {
        mDelayPage = (mDelayPage + 1) % effect_presentation::DetailPages(PLUG()->GetSlotEffect(mSlot));
        Refresh();
      }, "Main");
    mDelayPageButton->SetTooltip("Switch between main and detailed module controls.");
    mEditor->AddChildControl(mDelayPageButton);
    mEnabled = new grid_ui::EnableButton(IRECT(0, grid_layout::moduleHeaderTop, 28, grid_layout::moduleHeaderBottom), SlotActiveParam(mSlot));
    mEditor->AddChildControl(mEnabled);
    // Levels live in the visualization footer, so the dials keep the full editor width.
    mNAMKnobs[0] = new grid_ui::Knob(grid_ui::ControlBounds(0), SlotInputParam(mSlot), "Input", true, mSlot);
    // Gain staging stays in the left column: Input on top, Output below it.
    mNAMKnobs[1] = new grid_ui::Knob(grid_ui::ControlBounds(4), SlotTrimParam(mSlot), "Output", true, mSlot);
    mNAMKnobs[0]->SetTooltip("Level into the capture; higher values drive it harder.");
    mNAMKnobs[1]->SetTooltip("Level after the capture and its EQ. Match bypass loudness when comparing captures.");
    for (auto* knob : mNAMKnobs)
      mEditor->AddChildControl(knob);
    const char* labels[] = {"Threshold", "Release", "Reduction", "Threshold", "Release", "Makeup"};
    for (int i = 0; i < 6; ++i)
    {
      mFXKnobs[i] = new grid_ui::Knob(grid_ui::ControlBounds(i % 3), SlotDynamicsParam(mSlot, i), labels[i], true, mSlot);
      mEditor->AddChildControl(mFXKnobs[i]);
      mFXKnobs[i]->SetTooltip(i == 0 ? "Input level that opens the gate; set above noise and below quiet notes."
        : i == 1 ? "Gate closing time; longer values preserve note tails."
        : i == 2 ? "Maximum attenuation when the gate closes; less reduction keeps natural room tone."
        : i == 3 ? "Level above which compression reduces dynamics."
        : i == 4 ? "Gain recovery time after a loud note."
                 : "Level compensation after compression; compare with bypass at similar loudness.");
    }
    const char* eqLabels[] = {"Bass", "Mid", "Treble", "Low cut", "High cut", "Presence", "Output"};
    for (int i = 0; i < 7; ++i)
    {
      mEQKnobs[i] = new grid_ui::Knob(grid_ui::ControlBounds(i == 6 ? effect_presentation::kOutputPosition : i % 3), SlotEQParam(mSlot, i), eqLabels[i], true, mSlot);
      mEditor->AddChildControl(mEQKnobs[i]);
      static constexpr const char* eqHelp[] = {
        "150 Hz shelf: more or less low-end weight.",
        "Broad 800 Hz bell: pushes the guitar forward or scoops it.",
        "3 kHz shelf: more brightness or a smoother top.",
        "Removes rumble and boom below this frequency; 0 is off.",
        "Removes fizz above this frequency; 20000 is open.",
        "3.5 kHz shelf for bite or smoothness.",
        "Wet level after convolution, Pre-delay and cuts. Leaves the dry signal unchanged; match IR loudness before adjusting Mix."};
      mEQKnobs[i]->SetTooltip(eqHelp[i]);
    }
    for (int i = 0; i < kUtilityControls; ++i)
    {
      const auto& p = kEffectParameters[i];
      if (i == uTempoSync)
        mUtilityKnobs[i] = new grid_ui::Toggle(grid_ui::HeaderControlBounds(PLUG()->GetSlotEffect(mSlot), i), SlotUtilityParam(mSlot, i), "Tempo sync");
      else if (i == uEQMode)
        mUtilityKnobs[i] = new grid_ui::Toggle(grid_ui::HeaderControlBounds(PLUG()->GetSlotEffect(mSlot), i), SlotUtilityParam(mSlot, i), "Band");
      else if (i == uDelayTimeChange) // Digital Delay's right-hand option is Ping-pong.
        mUtilityKnobs[i] = new grid_ui::Choice(grid_ui::HeaderControlBounds(PLUG()->GetSlotEffect(mSlot), i),
                                             SlotUtilityParam(mSlot, i), i, p.label);
      else if (!EffectChoices(i).empty())
        mUtilityKnobs[i] = new grid_ui::Choice(effect_presentation::HeaderControl(i) ? grid_ui::HeaderControlBounds(PLUG()->GetSlotEffect(mSlot), i)
                                                                                 : grid_ui::ControlBounds(p.position),
                                             SlotUtilityParam(mSlot, i), i, p.label);
      else if (effect_presentation::HeaderControl(i))
        mUtilityKnobs[i] = new grid_ui::Toggle(grid_ui::HeaderControlBounds(PLUG()->GetSlotEffect(mSlot), i), SlotUtilityParam(mSlot, i), p.label);
      else if (EffectChoices(i).empty() && p.minimum == 0. && p.maximum == 1. && p.step == 1.)
        mUtilityKnobs[i] = new grid_ui::Toggle(grid_ui::ControlBounds(p.position), SlotUtilityParam(mSlot, i), p.label);
      else
        mUtilityKnobs[i] = new grid_ui::Knob(grid_ui::ControlBounds(p.position), SlotUtilityParam(mSlot, i), p.label, true, mSlot);
      mEditor->AddChildControl(mUtilityKnobs[i]);
    }
    mBandHandles = new MultibandHandles(static_cast<int>(mSlot));
    mEditor->AddChildControl(mBandHandles);
    mPatternTapHandles = new PatternTapHandles(static_cast<int>(mSlot), mUtilityKnobs);
    mEditor->AddChildControl(mPatternTapHandles);
    mPatternTapHandles->Hide(true);
    mPlotDragHandles = new PlotDragHandles(static_cast<int>(mSlot));
    mEditor->AddChildControl(mPlotDragHandles);
    mPlotDragHandles->Hide(true);
    SetTooltip("Click the ID row to select; click the name button to browse. Drag onto another tile to swap; "
               "Shift-drag replaces, Alt-drag duplicates. Right-click for Clear / Copy / Move / Swap. Click the slot ID to bypass or enable.");
    Refresh();
  }

  void OnMsgFromDelegate(int message, int size, const void* data) override
  {
    if (message == 0 && data && size == sizeof(iplug::ISenderData<1, grid_eq_signal::Window>))
    {
      if (!ShowsSignalSpectrum(PLUG()->GetSlotEffect(mSlot))) return;
      if (PLUG()->GetSlotEffect(mSlot) == SlotEffect::CabinetIR
          && GetDelegate()->GetParam(SlotUtilityParam(mSlot, uIRLength))->Bool())
        return; // Long IR shows a time-domain envelope, not a frequency spectrum.
      const auto& window = static_cast<const iplug::ISenderData<1, grid_eq_signal::Window>*>(data)->vals[0];
      if (PLUG()->GetSlotEffect(mSlot) == SlotEffect::Utility)
      {
        std::copy(window.samples.end() - grid_eq_signal::scopeSize, window.samples.end(), mScopeLeft.begin());
        std::copy(window.right.end() - grid_eq_signal::scopeSize, window.right.end(), mScopeRight.begin());
        mSpectrumTime = Now();
        if (mEditor && PLUG()->GetSelectedSlot() == mSlot) mEditor->SetDirty(false);
        return; // The stereo scope does not display a frequency spectrum.
      }
      const auto analyzed = signal_monitor::AnalyzeWindow(window,
        PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.);
      // Instant rise, gentle fall: transients stay visible without flicker.
      const bool fresh = Now() - mSpectrumTime < .5;
      for (size_t i = 0; i < mSpectrum.size(); ++i)
        mSpectrum[i] = fresh ? std::max(analyzed[i], .65f * mSpectrum[i] + .35f * analyzed[i]) : analyzed[i];
      mSpectrumTime = Now();
      if (mEditor && PLUG()->GetSelectedSlot() == mSlot) mEditor->SetDirty(false);
      return;
    }
    if (message == 0 && data && size == sizeof(iplug::ISenderData<1, LoFiTapeHistory>))
    {
      if (PLUG()->GetSlotEffect(mSlot) == SlotEffect::LoFiTape)
      {
        mLoFiHistory = static_cast<const iplug::ISenderData<1, LoFiTapeHistory>*>(data)->vals[0];
        if (mEditor && PLUG()->GetSelectedSlot() == mSlot) mEditor->SetDirty(false);
      }
      return;
    }
    if (message == 0 && data && size == sizeof(iplug::ISenderData<1, SlotMeterData>))
    {
      const auto& meter = static_cast<const iplug::ISenderData<1, SlotMeterData>*>(data)->vals[0];
      mLevels.Receive(meter.inputEnergy, meter.outputEnergy, meter.input, meter.output, meter.frames,
                      PLUG()->GetSampleRate());
      mModuleLevels.Push(meter.input, meter.output);
      mMeter.input = std::max(mMeter.input, meter.input);
      mMeter.output = std::max(mMeter.output, meter.output);
      mMeter.reduction = std::max(mMeter.reduction, meter.reduction);
      mMeter.filterCutoff = meter.filterCutoff; mMeter.filterQ = meter.filterQ;
      mMeter.bandGain = meter.bandGain; mMeter.bandLevel = meter.bandLevel;
      mMeter.pedalPosition = meter.pedalPosition; mMeter.pedalGain = meter.pedalGain;
      const auto monitoredEffect = PLUG()->GetSlotEffect(mSlot);
      mReductionNow = meter.reduction;
      mInputHistory[mReductionWrite] = meter.input;
      mCleanHistory[mReductionWrite] = meter.cleaned;
      mReductionHistory[mReductionWrite] = meter.reduction;
      mCeilingHistory[mReductionWrite] = monitoredEffect == SlotEffect::Limiter && meter.ceilingCrossed;
      const bool compressor=monitoredEffect==SlotEffect::SmoothComp || monitoredEffect==SlotEffect::PunchComp || monitoredEffect==SlotEffect::OptoComp;
      mOutputHistory[mReductionWrite] = compressor ? meter.beforeMakeup : meter.output;
      mReductionWrite = (mReductionWrite + 1) % mInputHistory.size();
      if (mEditor && PLUG()->GetSelectedSlot() == mSlot && HasVisualization() && PLUG()->GetShowVisualizations())
        mEditor->SetDirty(false);
      if (meter.input >= 1.f)
        mInputClip = Now() + grid_ui::kClipHoldSeconds;
      if (meter.output >= 1.f)
        mOutputClip = Now() + grid_ui::kClipHoldSeconds;
      SetDirty(false);
    }
    else
      Refresh();
  }

  void OnPopupMenuSelection(IPopupMenu* menu, int) override
  {
    if (!menu)
      return;
    auto* item = menu->GetChosenItem();
    if (!item)
      return;
    // A quick-menu choice is final, like Apply: keep what the slot holds now and close an
    // open browser first, so its Cancel or Apply cannot replace this choice afterwards.
    if (auto* browser = GetUI()->GetControlWithTag(kCtrlTagLibraryBrowser); browser && !browser->IsHidden())
    {
      PLUG()->EndSlotPreview(true);
      browser->Hide(true);
    }
    if (item->GetTag() == -10)
    {
      WDL_String file, directory;
      directory.Set(PLUG()->GetSlotPath(mSlot).c_str());
      directory.remove_filepart();
      GetUI()->PromptForFile(
        file, directory, EFileAction::Open, "nam", [this, alive = std::weak_ptr<void>(mLifetime)](const WDL_String& chosen, const WDL_String&) {
          const auto guard = alive.lock();
          if (!guard) return;
          if (chosen.GetLength())
            Load(chosen.Get());
        });
    }
    else if (item->GetTag() == -11)
      PLUG()->ClearSlot(mSlot);
    else if (item->GetTag() == -13)
      PLUG()->SetCaptureFilter({});
    else if (item->GetTag() == -14)
      PLUG()->RescanCaptureFolder();
    else if (item->GetTag() == -15)
      PLUG()->ToggleSlotQuality(mSlot);
    else if (item->GetTag() == -17 || item->GetTag() == -18)
      PLUG()->OpenLibraryBrowser(nam_library::BrowserContext::Cell,
        item->GetTag() == -17 ? nam_library::FileKind::NAM : nam_library::FileKind::IR, mSlot);
    else if (item->GetTag() == -12)
    {
      WDL_String file, directory;
      directory.Set(PLUG()->GetSlotPath(mSlot).c_str());
      directory.remove_filepart();
      GetUI()->PromptForFile(
        file, directory, EFileAction::Open, "wav", [this, alive = std::weak_ptr<void>(mLifetime)](const WDL_String& chosen, const WDL_String&) {
          const auto guard = alive.lock();
          if (!guard) return;
          if (chosen.GetLength())
            ShowError(PLUG()->LoadSlotIR(mSlot, chosen.Get()));
        });
    }
    else if (item->GetTag() <= -21 && item->GetTag() >= -20 - static_cast<int>(SlotEffect::Last)
             && IsValidSlotEffect(static_cast<SlotEffect>(-item->GetTag() - 20)))
      PLUG()->SetSlotEffect(mSlot, static_cast<SlotEffect>(-item->GetTag() - 20));
    else if (item->GetTag() <= kPresetTag && item->GetTag() > kPresetTag - 64)
    {
      PLUG()->ApplyModulePreset(mSlot, kPresetTag - item->GetTag());
      Refresh(); // A preset can switch Tempo sync, which shows Division instead of Time.
    }
    else if (item->GetTag() <= kUserPresetTag && item->GetTag() > kUserPresetTag - static_cast<int>(mUserPresets.size())
             && mUserPresetsEffect == PLUG()->GetSlotEffect(mSlot))
    {
      PLUG()->ApplyUserModulePreset(mSlot, mUserPresets[kUserPresetTag - item->GetTag()]);
      Refresh();
    }
    else if (item->GetTag() == kSavePresetTag)
      SaveUserPreset();
    else if (item->GetTag() == kShowPresetsTag)
    {
      const auto folder = PLUG()->GetModulePresetFolder(PLUG()->GetSlotEffect(mSlot));
      std::error_code error;
      std::filesystem::create_directories(folder, error);
      WDL_String path(nam_library::PathText(folder).c_str());
      GetUI()->RevealPathInExplorerOrFinder(path, false);
    }
    else if (item->GetTag() == kBrowseIRSideTag)
    {
      mEditIRB = mIRMenuB;
      Refresh();
      OpenBrowser();
    }
    else if (item->GetTag() == kOpenIRSideFileTag)
    {
      WDL_String file, directory;
      const auto a = PLUG()->GetSlotPath(mSlot), b = PLUG()->GetSlotIR2Path(mSlot);
      directory.Set((mIRMenuB ? (b.empty() ? a : b) : (a.empty() ? b : a)).c_str());
      directory.remove_filepart();
      GetUI()->PromptForFile(
        file, directory, EFileAction::Open, "wav", [this, sideB = mIRMenuB, alive = std::weak_ptr<void>(mLifetime)](const WDL_String& chosen, const WDL_String&) {
          const auto guard = alive.lock();
          if (!guard) return;
          if (chosen.GetLength())
          {
            mEditIRB = sideB;
            ShowError(sideB ? PLUG()->LoadSlotIR2(mSlot, chosen.Get()) : PLUG()->LoadSlotIR(mSlot, chosen.Get()));
            Refresh();
          }
        });
    }
    else if (item->GetTag() == kClearIRSideTag)
    {
      ShowError(mIRMenuB ? PLUG()->ClearSlotIR2(mSlot) : PLUG()->LoadSlotIR(mSlot, ""));
      Refresh();
    }
    else if (item->GetTag() <= -1000 && item->GetTag() > -1048)
    {
      const int action = -item->GetTag() - 1000;
      ShowError(PLUG()->EditSlot(mSlot, action % 16, static_cast<SlotEditMode>(action / 16)));
    }
    else if (mMenuLibrary && item->GetTag() >= 0 && static_cast<size_t>(item->GetTag()) < mMenuLibrary->captures.size())
      Load(nam_library::PathText(mMenuLibrary->captures[item->GetTag()].path));
  }

private:
  void DrawTapeTransport(IGraphics& g)
  {
    using namespace grid_ui;
    const IRECT bounds(grid_layout::visualizationLeft, grid_layout::visualizationTop, grid_layout::visualizationRight, grid_layout::visualizationBottom);
    VisualizationBackground(g, bounds);
    const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
    const bool enabled = GetDelegate()->GetParam(SlotActiveParam(mSlot))->Bool();
    const double mix = value(uLoFiMix) * .01;
    const double speed = value(uLoFiSpeed) / 7.5, wear = value(uLoFiWear) * .01;
    const double cutoffHz = std::clamp(7200. * std::pow(speed, .7) * (1. - .7 * wear), 900., 18000.);
    const float opacity = enabled ? static_cast<float>(.3 + .7 * mix) : .25f;
    const auto& history = mLoFiHistory;
    const IRECT plot(grid_layout::visualizationLeft + 12, grid_layout::plotTop, bounds.R - 12, grid_layout::chartBottom);
    WDL_String title;
    if (!enabled) title.Set("BYPASSED");
    else if (mix == 0.) title.Set("DRY");
    else title.SetFormatted(80, "%s | BW %.1fk Hz | Wear %.0f%%",
                            history.sequence == 0 ? "PREVIEW" : "PITCH MOTION", cutoffHz / 1000., wear * 100.);
    PlotTitle(g, plot, Tone(SlotEffect::LoFiTape, {}).first, title.Get());
    PlotDetail(g, plot, "Head pitch motion (+/-60 cents). Speed and Wear set tape bandwidth and dropouts.");
    const int marks = PlotTimeMarks(g, plot, [&](double t) { return plot.R - plot.W() * static_cast<float>(t / 2.56); });
    PlotFooter(g, plot, "Speed & Wear shape bandwidth", marks ? "" : "2.56 s");
    const double transport = std::sqrt(speed);
    const double wowPct = value(uLoFiWow) * .01, flutterPct = value(uLoFiFlutter) * .01;
    const auto trace = [&](const char* name, const auto& values, const IColor& color, float center, bool isFlutter) {
      g.DrawText(Text(13.f, color.WithOpacity(opacity)), name, IRECT(plot.L, center - 34.f, plot.R - 140.f, center - 18.f));
      const float start = plot.L, end = plot.R, height = std::min(16.f, plot.H() * .11f);
      g.DrawLine(border.WithOpacity(.5f), start, center, end, center);
      float previous = center;
      double peak = 0.;
      const bool idle = history.sequence == 0;
      const float drawOpacity = idle ? opacity * .5f : opacity;
      for (int i = 0; i < LoFiTapeHistory::points; ++i)
      {
        double cents = values[(history.next + i) % LoFiTapeHistory::points];
        if (idle)
        {
          const double t = 2.56 * i / (LoFiTapeHistory::points - 1);
          if (!isFlutter)
            cents = 1200. * std::log2(std::clamp(1. - .005 * wowPct * .85 * 2. * grid_fx::pi * (.43 * transport)
                    * std::cos(2. * grid_fx::pi * .43 * transport * t), .25, 4.));
          else
            cents = 1200. * std::log2(std::clamp(1. - .00035 * flutterPct * 2. * grid_fx::pi * (6.7 * transport)
                    * (.8 * std::cos(2. * grid_fx::pi * 6.7 * transport * t)
                       + .4 * std::cos(4. * grid_fx::pi * 6.7 * transport * t)), .25, 4.));
        }
        peak = std::max(peak, std::abs(cents));
        const float y = center - static_cast<float>(std::clamp(cents / 60., -1., 1.)) * height;
        const float x = start + (end - start) * i / (LoFiTapeHistory::points - 1);
        if (i) g.DrawLine(color.WithOpacity(drawOpacity), x - (end - start) / (LoFiTapeHistory::points - 1), previous, x, y, nullptr, 1.4f);
        previous = y;
      }
      WDL_String amount; amount.SetFormatted(32, "%.1f ct", peak);
      g.DrawText(Text(13.f, color.WithOpacity(opacity), EAlign::Far), amount.Get(), IRECT(plot.R - 134.f, center - 34.f, plot.R, center - 18.f));
    };
    trace("WOW", history.wow, Tone(SlotEffect::LoFiTape, {}).first, plot.T + plot.H() * .34f, false);
    trace("FLUTTER", history.flutter, ampColor, plot.T + plot.H() * .82f, true);
  }

  // Pedal Drive: the style's own shaping of a test tone on the left, its voicing on the right.
  // The voices are stateful, so a waveform preview is honest where a static clip curve is not.
  void DrawPedalDrive(IGraphics& g, const IRECT& plot, IColor color)
  {
    using namespace grid_ui;
    PlotDetail(g, plot, "Left: loud and quiet test tones through the pedal; right: tone shaping. Gray is input, colour is processed.");
    const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
    const int style = std::clamp(static_cast<int>(value(uPedalStyle)), 0, effect_modes::pedalCount - 1);
    const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
    const std::array<double, 11> key{rate, value(uPedalStyle), value(uPedalDrive), value(uPedalTone),
      value(uPedalBody), value(uPedalSplit), value(uPedalLowKeep), value(uPedalOutput), value(uPedalMix),
      value(uPedalCharacter), value(uPedalLevelMatch)};
    PlotFrequency(g, IRECT(plot.MW() + 8.f, plot.T, plot.R, plot.B), 20., std::min(20000., .49 * rate));
    PlotFooter(g, plot, "Body / high cut / low keep", "20 Hz - 20k");
    // Audio meters repaint continuously; regenerate synthetic curves only when their
    // controls, sample rate or graphics scale change. The live meters draw afterward.
    if (key == mPedalPreviewKey && g.CheckLayer(mPedalPreview))
    {
      g.DrawLayer(mPedalPreview);
      return;
    }
    const IRECT bounds(grid_layout::visualizationLeft, grid_layout::visualizationTop, grid_layout::visualizationRight, grid_layout::visualizationBottom);
    g.StartLayer(this, bounds);
    VisualizationBackground(g, bounds);
    const double driveDb = value(uPedalDrive), characterValue = value(uPedalCharacter);
    const double level = value(uPedalLevelMatch) > 0. ? grid_pedal::LevelMatchGain(style, driveDb) : 1.;
    const double body = value(uPedalBody), highCut = value(uPedalTone), split = value(uPedalSplit);
    const double keep = value(uPedalLowKeep) * .01, mix = value(uPedalMix) * .01;
    const double output = std::pow(10., value(uPedalOutput) * .05);
    PlotTitle(g, plot, color, "Pedal response | loud / quiet input");
    const IRECT shape(plot.L, plot.T, plot.MW() - 8.f, plot.B), tone(plot.MW() + 8.f, plot.T, plot.R, plot.B);

    // Up to two periods of a 220 Hz test tone through the selected voice, at a loud and a quiet
    // input. The pair shows what the knobs cannot: how far the pedal cleans up with playing
    // level. The quiet input stays faint, the loud input grey for reference.
    constexpr double hz = 220.;
    const int samples = std::min(1024, std::max(64, static_cast<int>(rate / hz * 2.)));
    const int warm = samples / 2;
    grid_pedal::Coefficients coefficients; coefficients.Reset(rate);
    const double gain = std::pow(10., driveDb * .05);
    struct Render
    {
      std::array<float, 1024> input{}, shaped{};
      float peak = 1.f;
    };
    const auto render = [&](double amplitude) {
      Render result;
      grid_pedal::Character voicing; voicing.Reset(characterValue * .01);
      grid_pedal::Voice voice;
      result.peak = static_cast<float>(std::abs(amplitude));
      for (int i = 0; i < warm + samples; ++i)
      {
        const double x = amplitude * std::sin(2. * grid_pedal::pi * hz * i / rate);
        const double y = level * voice.Tick(x, style, gain, std::sqrt(gain), driveDb / 36., voicing, coefficients);
        if (i < warm) continue;
        result.input[i - warm] = static_cast<float>(x);
        result.shaped[i - warm] = static_cast<float>(y);
        result.peak = std::max(result.peak, std::abs(static_cast<float>(y)));
      }
      return result;
    };
    const auto loud = render(.5), quiet = render(.125);
    const float scale = std::max(loud.peak, quiet.peak);
    const IRECT scope(shape.L, shape.T + 18.f, shape.R, shape.B);
    g.DrawText(Text(11.f, muted), "Shape at -6 and -18 dBFS", IRECT(shape.L, shape.T, shape.R, shape.T + 14));
    const auto yAt = [&](float v) { return scope.MH() - std::clamp(v / scale, -1.f, 1.f) * scope.H() * .5f; };
    g.DrawLine(border.WithOpacity(.6f), scope.L, scope.MH(), scope.R, scope.MH());
    PlotSamples(g, scope, samples, [&](int i) { return yAt(loud.input[i]); }, muted.WithOpacity(.28f), 1.f);
    PlotSamples(g, scope, samples, [&](int i) { return yAt(loud.shaped[i]); }, color, 2.f);
    PlotSamples(g, scope, samples, [&](int i) { return yAt(quiet.shaped[i]); }, color.WithOpacity(.45f), 1.5f);

    // Right: Body, High cut, the Low keep band, then Mix and Output, at small signal.
    // Body, the 5 Hz DC blocker and High cut run at the 4x oversampled rate in SlotPedalDrive;
    // the Low keep split runs at the host rate. Evaluating each one at its own rate keeps the
    // curve within a tenth of a dB of the real filters, including near 20 kHz.
    const double pi = 3.14159265358979323846, upper = std::min(20000., .49 * rate);
    const double oversampled = 4. * rate;
    const auto pole = [&](double hzValue, double fs) { return std::exp(-2. * pi * std::min(hzValue, .4 * fs) / fs); };
    const auto lowPass = [&](double poleValue, double hzValue, double fs) {
      const std::complex<double> z = std::polar(1., -2. * pi * hzValue / fs);
      return (1. - poleValue) / (1. - poleValue * z);
    };
    const double bodyPole = pole(250., oversampled), dcPole = pole(5., oversampled);
    const double cutPole = std::exp(-2. * pi * std::min(highCut, .4 * rate) / oversampled);
    const double splitPole = pole(split, rate), bodyGain = std::pow(10., body * .05) - 1.;
    const auto magnitude = [&](double hzValue) {
      const auto lowBand = lowPass(splitPole, hzValue, rate);
      const std::complex<double> z = std::polar(1., -2. * pi * hzValue / oversampled);
      const auto dc = (1. - z) / (1. - dcPole * z);
      // Small-signal post-shaping curve excludes LevelMatchGain (which compensates the voice's
      // nonlinear +Drive gain already shown in the left waveform scope).
      const auto driven = (1. + bodyGain * lowPass(bodyPole, hzValue, oversampled))
                          * lowPass(cutPole, hzValue, oversampled) * dc;
      return std::abs(1. - mix + mix * (driven * (1. - keep * lowBand) + keep * lowBand)) * output;
    };
    const auto xFor = [&](double hzValue) { return tone.L + tone.W() * static_cast<float>(std::log(hzValue / 20.) / std::log(upper / 20.)); };
    const auto yFor = [&](double db) { return tone.B - tone.H() * static_cast<float>((std::clamp(db, -18., 18.) + 18.) / 36.); };
    for (double guide : {100., 1000., 10000.})
      if (guide < upper) g.DrawLine(border.WithOpacity(.35f), xFor(guide), tone.T, xFor(guide), tone.B);
    g.DrawLine(border, tone.L, yFor(0.), tone.R, yFor(0.));
    g.DrawText(Text(10.f, muted), "+18", IRECT(tone.L + 2.f, tone.T, tone.L + 28.f, tone.T + 11.f));
    g.DrawText(Text(10.f, muted), "-18", IRECT(tone.L + 2.f, tone.B - 11.f, tone.L + 28.f, tone.B));
    if (keep > 0.)
    {
      g.FillRect(ampColor.WithOpacity(.08f + .12f * static_cast<float>(keep)),
                 IRECT(tone.L, tone.T, xFor(split), tone.B));
      g.DrawLine(ampColor.WithOpacity(.7f), xFor(split), tone.T, xFor(split), tone.B);
    }
    PlotCurve(g, tone, [&](double x) {
      return 20. * std::log10(std::max(1.e-9, magnitude(20. * std::pow(upper / 20., x))));
    }, -18., 18., color);
    mPedalPreview = g.EndLayer();
    mPedalPreviewKey = key;
    g.DrawLayer(mPedalPreview);
  }

  // Pedal Distortion: loud and quiet test tones through the selected voice, and the
  // shared Bass/Mid/Treble EQ with Mix and Level at small signal.
  void DrawPedalDistortion(IGraphics& g, const IRECT& plot, IColor color)
  {
    using namespace grid_ui;
    namespace pd = grid_pedal_distortion;
    PlotDetail(g, plot, "Left: loud and quiet test tones through the pedal; right: Bass, Mid and Treble. Gray is input, colour is processed.");
    const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
    const int style = std::clamp(static_cast<int>(value(uPDistStyle)), 0, pd::styleCount - 1);
    const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
    const std::array<double, 10> key{rate, value(uPDistStyle), value(uPDistGain), value(uPDistTight), value(uPDistBass),
      value(uPDistMid), value(uPDistMidFrequency), value(uPDistTreble), value(uPDistLevel), value(uPDistMix)};
    const double upper = std::min(20000., .49 * rate);
    PlotFrequency(g, IRECT(plot.MW() + 8.f, plot.T, plot.R, plot.B), 20., upper);
    PlotFooter(g, plot, "Bass / mid / treble", "20 Hz - 20k");
    if (key == mPedalDistortionPreviewKey && g.CheckLayer(mPedalDistortionPreview))
    {
      g.DrawLayer(mPedalDistortionPreview);
      return;
    }
    const IRECT bounds(grid_layout::visualizationLeft, grid_layout::visualizationTop, grid_layout::visualizationRight, grid_layout::visualizationBottom);
    g.StartLayer(this, bounds);
    VisualizationBackground(g, bounds);
    PlotTitle(g, plot, color, "Pedal response | loud / quiet input");
    const IRECT shape(plot.L, plot.T, plot.MW() - 8.f, plot.B), tone(plot.MW() + 8.f, plot.T, plot.R, plot.B);
    // The voice runs at the host rate here; the audio path runs it oversampled.
    constexpr double hz = 220.;
    const int samples = std::min(1024, std::max(64, static_cast<int>(rate / hz * 2.)));
    const int warm = static_cast<int>(rate * .05);
    const double gain = pd::GainFor(style, value(uPDistGain));
    struct Render { std::array<float, 1024> input{}, shaped{}; float peak = 1.e-6f; };
    const auto render = [&](double amplitude) {
      Render result;
      pd::Voice voice;
      voice.Configure(style, rate, value(uPDistTight) * .01);
      for (int i = 0; i < warm + samples; ++i)
      {
        const double x = amplitude * std::sin(2. * pd::pi * hz * i / rate);
        const double y = voice.Tick(x, gain);
        if (i < warm) continue;
        result.input[i - warm] = static_cast<float>(x);
        result.shaped[i - warm] = static_cast<float>(y);
        result.peak = std::max(result.peak, std::abs(static_cast<float>(y)));
      }
      return result;
    };
    const auto loud = render(.25), quiet = render(.03);
    const float scale = std::max(loud.peak, quiet.peak);
    const float inputScale = .25f;
    const IRECT scope(shape.L, shape.T + 18.f, shape.R, shape.B);
    g.DrawText(Text(11.f, muted), "Shape at -12 and -30 dBFS", IRECT(shape.L, shape.T, shape.R, shape.T + 14));
    const auto yAt = [&](float v, float s) { return scope.MH() - std::clamp(v / s, -1.f, 1.f) * scope.H() * .5f; };
    g.DrawLine(border.WithOpacity(.6f), scope.L, scope.MH(), scope.R, scope.MH());
    PlotSamples(g, scope, samples, [&](int i) { return yAt(loud.input[i], inputScale); }, muted.WithOpacity(.28f), 1.f);
    PlotSamples(g, scope, samples, [&](int i) { return yAt(loud.shaped[i], scale); }, color, 2.f);
    PlotSamples(g, scope, samples, [&](int i) { return yAt(quiet.shaped[i], scale); }, color.WithOpacity(.45f), 1.5f);

    const double mix = value(uPDistMix) * .01, level = std::pow(10., value(uPDistLevel) * .05);
    const auto magnitude = [&](double f) {
      const auto eq = SlotPedalDistortion::EQResponse(f, rate, value(uPDistBass), value(uPDistMid), value(uPDistMidFrequency), value(uPDistTreble));
      return std::abs(1. - mix + mix * eq) * level;
    };
    const auto xFor = [&](double f) { return tone.L + tone.W() * static_cast<float>(std::log(f / 20.) / std::log(upper / 20.)); };
    const auto yFor = [&](double db) { return tone.B - tone.H() * static_cast<float>((std::clamp(db, -18., 18.) + 18.) / 36.); };
    for (double guide : {100., 1000., 10000.})
      if (guide < upper) g.DrawLine(border.WithOpacity(.35f), xFor(guide), tone.T, xFor(guide), tone.B);
    g.DrawLine(border, tone.L, yFor(0.), tone.R, yFor(0.));
    const double midHz = value(uPDistMidFrequency);
    g.DrawLine(ampColor.WithOpacity(.5f), xFor(midHz), tone.T, xFor(midHz), tone.B);
    g.DrawText(Text(10.f, muted), "+18", IRECT(tone.L + 2.f, tone.T, tone.L + 28.f, tone.T + 11.f));
    g.DrawText(Text(10.f, muted), "-18", IRECT(tone.L + 2.f, tone.B - 11.f, tone.L + 28.f, tone.B));
    PlotCurve(g, tone, [&](double x) {
      return 20. * std::log10(std::max(1.e-9, magnitude(20. * std::pow(upper / 20., x))));
    }, -18., 18., color);
    mPedalDistortionPreview = g.EndLayer();
    mPedalDistortionPreviewKey = key;
    g.DrawLayer(mPedalDistortionPreview);
  }

  bool HasVisualization()
  {
    if (!PLUG()->GetShowVisualizations()) return false;
    const auto e = PLUG()->GetSlotEffect(mSlot);
    if (e == SlotEffect::CabinetIR)
      return !PLUG()->GetSlotPath(mSlot).empty() || !PLUG()->GetSlotIR2Path(mSlot).empty();
    return e != SlotEffect::NAM || !PLUG()->GetSlotPath(mSlot).empty();
  }
  void DrawVisualization(IGraphics& g)
  {
    using namespace grid_ui;
    if (PLUG()->GetSlotEffect(mSlot) == SlotEffect::LoFiTape)
    {
      DrawTapeTransport(g);
      return;
    }
    const IRECT box(grid_layout::visualizationLeft, grid_layout::visualizationTop, grid_layout::visualizationRight, grid_layout::visualizationBottom);
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    const IRECT plot(grid_layout::visualizationLeft + 12, grid_layout::plotTop, box.R - 12,
                     effect_presentation::KeepsFooter(effect) ? grid_layout::plotBottom : grid_layout::chartBottom);
    VisualizationBackground(g, box);
    const auto color = Tone(effect, PLUG()->GetSlotGear(mSlot)).first;
    const auto levels = [&](float floorDB, const IRECT& area) {
      for (int i = 0; i <= 3; ++i)
      {
        const float y = area.T + area.H() * i / 3.f;
        g.DrawLine(border.WithOpacity(.4f), area.L, y, area.R, y);
      }
      const auto trace = [&](const auto& history, IColor traceColor, float width) {
        const auto y = [&](size_t index) {
          const float level = history[(mReductionWrite + index) % history.size()];
          return area.T + area.H() * std::clamp(20.f * std::log10(std::max(level, 1.e-6f))/floorDB, 0.f, 1.f);
        };
        g.PathClear();
        g.PathMoveTo(area.L, y(0));
        for (size_t i = 1; i < history.size(); ++i)
          g.PathLineTo(area.L + area.W() * i / (history.size() - 1), y(i));
        g.PathStroke(IPattern(traceColor), width);
      };
      trace(mInputHistory, muted.WithOpacity(.85f), 1.f);
      if (effect == SlotEffect::NoisePrint || effect == SlotEffect::AIGate) trace(mCleanHistory, ampColor, 1.f);
      trace(mOutputHistory, color, 1.5f);
    };
    if (effect == SlotEffect::NAM)
      DrawNAM(g, plot, color);
    else if (effect == SlotEffect::OutboardChannel)
      DrawOutboardChannel(g, plot, color);
    else if (effect == SlotEffect::DynamicEQ)
    {
      // The digital response matches the independent Bell or Shelf filter, wet/dry blend and Output.
      const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
      const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
      const double upper = std::min(20000., .49 * rate), center = std::min(value(uDynamicEQFrequency), .4 * rate);
      const double q = std::clamp(value(uDynamicEQQ), .2, 12.), mix = value(uDynamicEQMix) * .01;
      const double outDb = value(uDynamicEQOutput);
      const double thresholdDb = value(uDynamicEQThreshold);
      const int shape = std::clamp(static_cast<int>(value(uDynamicEQShape)), 0, 2);
      const double low = std::min(-6., 6. * std::floor((outDb - value(uDynamicEQRange)) / 6.));
      const double high = std::max(3., 6. * std::ceil((outDb + 3.) / 6.));
      const auto curve = [&](double gain) {
        return [=](double x) {
          const double hz = 20. * std::pow(upper / 20., x);
          const auto wet = grid_peaking::DynamicResponse(hz, center, q, gain, rate, shape);
          return outDb + 20. * std::log10(std::max(1.e-9, std::abs(1. + mix * (wet - 1.))));
        };
      };
      WDL_String caption;
      caption.SetFormatted(64, "Dynamic EQ | %s | cut %.1f dB", kDynamicEQShapes[shape], mReductionNow);
      PlotTitle(g, plot, color, caption.Get());
      PlotDetail(g, plot, "Faint: cut at full Range | bright: live cut | dashed amber: detector threshold (dBFS)");
      WDL_String scale; scale.SetFormatted(32, "Curve %.0f / %+.0f dB", low, high);
      PlotFrequencyAxis(g, plot, upper, scale.Get());
      WDL_String tick;
      tick.SetFormatted(16, "%+.0f", high);
      g.DrawText(Text(11.f, color), tick.Get(), IRECT(plot.L + 2.f, plot.T, plot.L + 40.f, plot.T + 12.f));
      tick.SetFormatted(16, "%.0f", low);
      g.DrawText(Text(11.f, color), tick.Get(), IRECT(plot.L + 2.f, plot.B - 12.f, plot.L + 40.f, plot.B));
      DrawSignalSpectrum(g, plot);
      // Detector threshold on the -72..0 dBFS spectrum scale.
      const float threshY = plot.T + plot.H() * static_cast<float>(std::clamp(-thresholdDb / 72., 0., 1.));
      for (float tx = plot.L; tx < plot.R; tx += 8.f)
        g.DrawLine(ampColor.WithOpacity(.55f), tx, threshY, std::min(tx + 4.f, plot.R), threshY);
      PlotCurve(g, plot, curve(std::pow(10., -value(uDynamicEQRange) * .05)), low, high, color.WithOpacity(.35f), 1.f);
      const double liveGain = mix > 0. ? std::clamp((std::pow(10., -mReductionNow * .05) - (1. - mix)) / mix,
                                                 std::pow(10., -value(uDynamicEQRange) * .05), 1.) : 1.;
      const auto liveFn = curve(liveGain);
      PlotCurve(g, plot, liveFn, low, high, color);
      std::array<float, 129> dynDb{};
      for (int i = 0; i < 129; ++i) dynDb[i] = static_cast<float>(liveFn(i / 128.));
      PlotFrequencyCurve(g, dynDb.data(), 129);
    }
    else if (effect == SlotEffect::Multiband)
      DrawMultiband(g, plot, color);
    else if (effect == SlotEffect::GraphicEQ)
    {
      const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
      const int voicing = graphic_eq::Voicing(value(uGraphicVoicing));
      std::array<double, graphic_eq::kBands + 2> gains{};
      for (int p = uGraphicBand1; p <= uGraphicLevel; ++p) gains[p - uGraphicBand1] = value(p);
      const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
      const double upper = std::min(20000., .49 * rate);
      std::array<double, graphic_eq::kBands + 4> graphicKey{rate, static_cast<double>(voicing)};
      for (size_t i = 0; i < gains.size(); ++i) graphicKey[2 + i] = gains[i];
      if (graphicKey != mGraphicKey)
      {
        mGraphicKey = graphicKey;
        for (size_t i = 0; i < mGraphicCurve.size(); ++i)
        {
          const double hz = 20. * std::pow(upper / 20., static_cast<double>(i) / 384.);
          mGraphicCurve[i] = static_cast<float>(20. * std::log10(std::max(1.e-9, graphic_eq::Magnitude(hz, voicing, gains, rate))));
        }
      }
      float range = 18.f;
      for (float db : mGraphicCurve)
        if (db > -36.f) range = std::max(range, std::min(36.f, 6.f * std::ceil(std::abs(db) / 6.f)));
      WDL_String caption; caption.SetFormatted(64, "Graphic EQ | %s voicing", kGraphicVoicings[voicing]);
      PlotTitle(g, plot, color, caption.Get());
      PlotDetail(g, plot, "Curve, band centres and live output spectrum");
      WDL_String scale; scale.SetFormatted(32, "Curve -%.0f / +%.0f dB", range, range);
      PlotFrequencyAxis(g, plot, upper, scale.Get());
      WDL_String tick;
      tick.SetFormatted(16, "+%.0f", range);
      g.DrawText(Text(11.f, color), tick.Get(), IRECT(plot.L + 2.f, plot.T, plot.L + 40.f, plot.T + 12.f));
      tick.SetFormatted(16, "-%.0f", range);
      g.DrawText(Text(11.f, color), tick.Get(), IRECT(plot.L + 2.f, plot.B - 12.f, plot.L + 40.f, plot.B));
      DrawSignalSpectrum(g, plot);
      PlotCurve(g, plot, [&](double x) {
        return static_cast<double>(mGraphicCurve[static_cast<size_t>(std::lround(x * 384.))]);
      }, -range, range, color);
      PlotFrequencyCurve(g, mGraphicCurve.data(), std::min<size_t>(384, mGraphicCurve.size()));
      const double levelDb = gains[graphic_eq::kBands];
      for (int b = 0; b < graphic_eq::kBands; ++b)
      {
        const double hz = graphic_eq::kCentres[voicing][b];
        if (hz >= upper) continue;
        const float x = plot.L + plot.W() * static_cast<float>(std::log(hz / 20.) / std::log(upper / 20.));
        const float y = plot.T + plot.H() * static_cast<float>((range - std::clamp(gains[b] + levelDb, -double(range), double(range))) / (2. * range));
        g.FillCircle(color, x, y, 3.5f);
      }
    }
    else if (effect == SlotEffect::TransientShaper)
    {
      const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
      const double attack = value(uTransientShaperAttack), sustain = value(uTransientShaperSustain);
      const double recovery = value(uTransientShaperRecovery), sensitivity = value(uTransientShaperSensitivity);
      const double output = value(uTransientShaperOutput), mix = value(uTransientShaperMix);
      WDL_String caption;
      caption.SetFormatted(80, "Transient Shaper | Atk %+.0f dB | Sus %+.0f dB", attack, sustain);
      PlotTitle(g, plot, color, caption.Get());
      const IRECT sketch(plot.L, plot.T, plot.MW() - 8.f, plot.B), history(plot.MW() + 8.f, plot.T, plot.R, plot.B);
      PlotGrid(g, sketch);

      // Run the real SlotTransientShaper DSP over a synthetic 360 ms plucked note (cached per parameter tuple).
      const std::array<double, 6> tsKey{attack, sustain, recovery, sensitivity, output, mix};
      if (tsKey != mTransientKey)
      {
        mTransientKey = tsKey;
        constexpr double simRate = 24000.;
        constexpr int totalSamples = 8640; // 360 ms
        constexpr int bins = static_cast<int>(std::tuple_size_v<decltype(mTransientDry)>);
        constexpr int step = totalSamples / bins;
        std::vector<double> dry(totalSamples, 0.), wet(totalSamples, 0.);
        constexpr double twoPi = 6.283185307179586;
        for (int i = 0; i < totalSamples; ++i)
        {
          const double t = static_cast<double>(i) / simRate;
          // 2.5 ms crisp pick transient + natural plucked string decay.
          const double env = (t < .0025 ? (t / .0025) : std::exp(-(t - .0025) / .105)) * 0.55;
          const double tone = 0.68 * std::sin(twoPi * 220. * t)
                            + 0.22 * std::sin(twoPi * 440. * t)
                            + 0.10 * std::sin(twoPi * 660. * t);
          dry[static_cast<size_t>(i)] = env * tone;
          wet[static_cast<size_t>(i)] = dry[static_cast<size_t>(i)];
        }
        SlotTransientShaper shaper;
        shaper.Reset(simRate);
        UtilityControls uc;
        uc.transientShaper = {attack, sustain, recovery, sensitivity, output, mix};
        // Settle control smoothing with silence before the note arrives.
        std::vector<double> pre(256, 0.);
        shaper.Process(pre.data(), nullptr, 256, uc);
        shaper.Process(wet.data(), nullptr, totalSamples, uc);
        for (int b = 0; b < bins; ++b)
        {
          const int i0 = (b * totalSamples) / bins;
          const int i1 = ((b + 1) * totalSamples) / bins;
          double dPeak = 0., wPeak = 0.;
          for (int k = i0; k < i1; ++k)
          {
            const size_t idx = static_cast<size_t>(k);
            dPeak = std::max(dPeak, std::abs(dry[idx]));
            wPeak = std::max(wPeak, std::abs(wet[idx]));
          }
          mTransientDry[static_cast<size_t>(b)] = static_cast<float>(dPeak / 0.55);
          mTransientWet[static_cast<size_t>(b)] = static_cast<float>(wPeak / 0.55);
        }
      }
      float maxEnv = 1.8f;
      for (size_t i = 0; i < mTransientDry.size(); ++i)
        maxEnv = std::max({maxEnv, mTransientDry[i] * 1.06f, mTransientWet[i] * 1.06f});
      const auto envY = [&](float v) {
        return sketch.B - sketch.H() * std::clamp(v / maxEnv, 0.f, 1.f);
      };
      // Shade before/after contour delta using the same X grid as the dry/wet strokes.
      const size_t nBins = mTransientDry.size();
      const auto binX = [&](size_t i) {
        return sketch.L + sketch.W() * static_cast<float>(i) / static_cast<float>(nBins - 1);
      };
      for (size_t i = 0; i + 1 < nBins; ++i)
      {
        const float x0 = binX(i), x1 = binX(i + 1);
        const float yDry = envY(mTransientDry[i]), yWet = envY(mTransientWet[i]);
        if (std::abs(yDry - yWet) > 0.5f)
        {
          const IColor shade = (mTransientWet[i] >= mTransientDry[i] ? tuneColor : ampColor).WithOpacity(.28f);
          g.FillRect(shade, IRECT(x0, std::min(yDry, yWet), x1 + .5f, std::max(yDry, yWet)));
        }
      }
      const auto strokeBins = [&](const std::array<float, 128>& bins, IColor ink, float width) {
        g.PathClear();
        for (size_t i = 0; i < bins.size(); ++i)
        {
          const float x = binX(i), y = envY(bins[i]);
          if (i == 0) g.PathMoveTo(x, y); else g.PathLineTo(x, y);
        }
        g.PathStroke(ink, width);
      };
      strokeBins(mTransientDry, muted.WithOpacity(.6f), 1.1f);
      strokeBins(mTransientWet, color, 1.6f);

      // Right: live input/output history with green boost & amber cut shading.
      const float floor = -60.f;
      for (size_t i = 0; i < mInputHistory.size(); ++i)
      {
        const size_t at = (mReductionWrite + i) % mInputHistory.size();
        const float inDb = 20.f * std::log10(std::max(mInputHistory[at], 1.e-6f));
        const float outDb = 20.f * std::log10(std::max(mOutputHistory[at], 1.e-6f));
        if (inDb <= floor && outDb <= floor) continue;
        const float x0 = history.L + history.W() * static_cast<float>(i) / static_cast<float>(mInputHistory.size());
        const float x1 = history.L + history.W() * static_cast<float>(i + 1) / static_cast<float>(mInputHistory.size());
        const float yIn = history.T + history.H() * std::clamp(inDb / floor, 0.f, 1.f);
        const float yOut = history.T + history.H() * std::clamp(outDb / floor, 0.f, 1.f);
        const IColor shade = (outDb >= inDb ? tuneColor : ampColor).WithOpacity(.22f);
        g.FillRect(shade, IRECT(x0, std::min(yIn, yOut), x1 + .5f, std::max(yIn, yOut)));
      }
      levels(floor, history);
      PlotDetail(g, plot, "Left: measured SlotTransientShaper contour on a plucked note (grey dry, colour shaped, green boost, amber cut). Right: live IN/OUT.");
      PlotFooter(g, plot, "DSP contour | green boost, amber cut", "Live 0..-60 dB");
    }
    else if (effect == SlotEffect::PedalComp)
    {
      // Settled steady-tone curve: Sustain, Pickup, Blend and Level all move it. Release
      // depends on how long notes were compressed, which the history on the right shows.
      const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
      const double sustain = value(uPedalCompSustain), blend = value(uPedalCompBlend) * .01;
      const double outputDB = value(uPedalCompLevel);
      const int pickup = static_cast<int>(value(uPedalCompPickup));
      WDL_String caption;
      caption.SetFormatted(64, "GR %.1f dB", mReductionNow);
      PlotTitle(g, plot, color, caption.Get());
      const IRECT reductionBar(plot.L, plot.T + 4.f, plot.R, plot.T + 8.f);
      const IRECT transfer(plot.L, plot.T + 14.f, plot.MW() - 8.f, plot.B), history(plot.MW() + 8.f, plot.T + 14.f, plot.R, plot.B);
      g.FillRect(surface, reductionBar);
      g.FillRect(ampColor.WithOpacity(.8f), IRECT(reductionBar.L, reductionBar.T,
        reductionBar.L + reductionBar.W() * std::clamp(mReductionNow / compressionReductionRange, 0.f, 1.f), reductionBar.B));
      if (mReductionNow > compressionReductionRange)
        g.FillTriangle(reductionOverflowColor, reductionBar.R, reductionBar.MH(),
          reductionBar.R - 5.f, reductionBar.T - 3.f, reductionBar.R - 5.f, reductionBar.B + 3.f);
      const float floor = -60.f;
      PlotGrid(g, transfer);
      PlotCurve(g, transfer, [&](double x) { return floor * (1. - x); }, floor, 18., muted.WithOpacity(.5f), 1.f);
      const auto response = [&](double input) {
        const double wet = std::pow(10., (grid_pedal_comp::OutputDB(input, sustain, pickup) - input) * .05);
        return input + outputDB + 20. * std::log10(std::max(1.e-9, 1. - blend + blend * wet));
      };
      PlotCurve(g, transfer, [&](double x) { return response(floor * (1. - x)); }, floor, 18., color);
      const float inputDB = 20.f * std::log10(std::max(mMeter.input, 1.e-6f));
      if (inputDB > floor)
      {
        const float px = transfer.L + transfer.W() * std::clamp(1.f - inputDB / floor, 0.f, 1.f);
        const float py = transfer.B - transfer.H() * static_cast<float>(std::clamp((response(inputDB) - floor) / (18. - floor), 0., 1.));
        g.FillCircle(text, px, py, 3.f);
      }
      PlotDetail(g, plot, "Dot: live input on the settled curve for a mid-range tone; Body / Pick shifts it for low and bright notes. Gray: input; colour: output. Amber bar: gain reduction; red tip: beyond 16 dB.");
      PlotFooter(g, plot, "IN -60..0 / OUT -60..+18 | GR 0..16 dB", "Live 0..-60");
      levels(floor, history);
    }
    else if (IsOutboardCompressor(effect) || IsAirDynamics(effect))
    {
      WDL_String caption;
      if (effect == SlotEffect::DigitalBlack)
      {
        if (mReductionNow >= 119.5f) caption.Set("Attenuation: closed, silent");
        else caption.SetFormatted(80, "Attenuation %.1f dB", mReductionNow);
        PlotTitle(g, plot, color, caption.Get());
        const IRECT reductionBar(plot.L, plot.T + 4.f, plot.R, plot.T + 8.f);
        g.FillRect(surface, reductionBar);
        g.FillRect(ampColor, IRECT(reductionBar.L, reductionBar.T,
          reductionBar.L + reductionBar.W() * std::clamp(mReductionNow / 24.f, 0.f, 1.f), reductionBar.B));
        if (mReductionNow > 24.f)
          g.FillTriangle(reductionOverflowColor, reductionBar.R, reductionBar.MH(),
            reductionBar.R - 5.f, reductionBar.T - 3.f, reductionBar.R - 5.f, reductionBar.B + 3.f);
        const float floorDB = -90.f;
        const float top = plot.T + 14.f;
        const IRECT scatter(plot.L, top, plot.L + (plot.B - top), plot.B), history(scatter.R + 12.f, top, plot.R, plot.B);
        DrawTransferScatter(g, scatter, color, floorDB);
        DrawMeasuredDrop(g, history, 24.f,
          static_cast<float>(GetDelegate()->GetParam(SlotUtilityParam(mSlot, uBlackOutput))->Value()));
        levels(floorDB, history);
        const double threshold = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uBlackThreshold))->Value();
        const auto histY = [&](double db) { return history.T + history.H() * static_cast<float>(std::clamp(-db / 90., 0., 1.)); };
        // Shade the 6 dB hysteresis closing window below Threshold.
        g.FillRect(ampColor.WithOpacity(.12f), IRECT(history.L, histY(threshold), history.R, histY(threshold - 6.)));
        const float y = histY(threshold);
        for (float x = history.L; x < history.R; x += 8.f) g.DrawLine(ampColor, x, y, std::min(x + 4.f, history.R), y);
        const float x = scatter.L + scatter.W() * static_cast<float>(std::clamp(1. + threshold / 90., 0., 1.));
        for (float py = scatter.T; py < scatter.B; py += 8.f) g.DrawLine(ampColor, x, py, x, std::min(py + 4.f, scatter.B));
        PlotDetail(g, plot, "GR before trim | IN > OUT, then history; dashed: Threshold; band: -6 dB hysteresis.");
        PlotFooter(g, plot, "0 / -90 dB | GR bar 0 - 24 dB", "Older > now");
        return;
      }
      // Butter Comp: exact static soft-knee curve on left + live GR history on right.
      const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
      const int butterStyle = std::clamp(static_cast<int>(value(uButterStyle)), 0, 2);
      const char* butterNames[]{"Silk", "Cream", "Snap"};
      caption.SetFormatted(80, "Butter Comp | %s | GR %.1f dB", butterNames[butterStyle], mReductionNow);
      PlotTitle(g, plot, color, caption.Get());
      const IRECT reductionBar(plot.L, plot.T + 4.f, plot.R, plot.T + 8.f);
      const IRECT transfer(plot.L, plot.T + 14.f, plot.MW() - 8.f, plot.B), reduction(plot.MW() + 8.f, plot.T + 14.f, plot.R, plot.B);
      g.FillRect(surface, reductionBar);
      g.FillRect(ampColor.WithOpacity(.8f), IRECT(reductionBar.L, reductionBar.T,
        reductionBar.L + reductionBar.W() * std::clamp(mReductionNow / compressionReductionRange, 0.f, 1.f), reductionBar.B));
      if (mReductionNow > compressionReductionRange)
        g.FillTriangle(reductionOverflowColor, reductionBar.R, reductionBar.MH(),
          reductionBar.R - 5.f, reductionBar.T - 3.f, reductionBar.R - 5.f, reductionBar.B + 3.f);
      const float floor = -60.f;
      PlotGrid(g, transfer);
      PlotCurve(g, transfer, [&](double x) { return floor * (1. - x); }, floor, 18., muted.WithOpacity(.5f), 1.f);
      const double amount = value(uButterCompress) * .01, mix = value(uButterMix) * .01, outDb = value(uButterOutput);
      const auto response = [&](double input) { return ButterComp::SteadyOutputDB(input, amount, mix, outDb); };
      PlotCurve(g, transfer, [&](double x) { return response(floor * (1. - x)); }, floor, 18., color);
      const float inputDB = 20.f * std::log10(std::max(mMeter.input, 1.e-6f));
      if (inputDB > floor)
      {
        const float px = transfer.L + transfer.W() * std::clamp(1.f - inputDB / floor, 0.f, 1.f);
        const float py = transfer.B - transfer.H() * static_cast<float>(std::clamp((response(inputDB) - floor) / (18. - floor), 0., 1.));
        g.FillCircle(text, px, py, 3.f);
      }
      DrawReductionHistory(g, reduction);
      PlotDetail(g, plot, "Left: steady-tone soft-knee transfer with automatic makeup, Mix and Output. Right: live detector gain reduction (red tip > 16 dB).");
      PlotFooter(g, plot, "IN -60..0 / OUT -60..+18 dB", "GR 0 - 16 dB");
    }
    else if (effect == SlotEffect::CosmicEcho)
    {
      const auto value=[&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot,p))->Value(); };
      ImpulseProbe::Request request;
      request.effect=SlotEffect::CosmicEcho;
      auto& c=request.controls;
      c.cosmicStyle=static_cast<int>(value(uCosmicStyle));
      c.cosmic={value(uCosmicTime),value(uCosmicWarp),value(uCosmicFeedback),value(uCosmicDensity),value(uCosmicTone),
                value(uCosmicMotion),100.}; // Wet only: the dry attack would hide the response.
      request.key=ImpulseProbe::Key(request.effect,{c.cosmic[0],c.cosmic[1],c.cosmic[2],c.cosmic[3],c.cosmic[4],c.cosmic[5],
                                                    static_cast<double>(c.cosmicStyle)});
      auto& probe=PLUG()->GetImpulseProbe();
      probe.Ask(request);
      const auto measured=probe.Latest();
      const double rate=PLUG()->GetSampleRate()>0. ? PLUG()->GetSampleRate() : 48000.;
      DrawCosmicSetup(g,plot,value,measured,measured.key==request.key,rate);
      if(measured.key!=request.key) mEditor->SetDirty(false); // Redraw until the measurement arrives.
    }
    else if (effect == SlotEffect::NoiseGate || effect == SlotEffect::NoisePrint || effect == SlotEffect::AIGate
        || effect == SlotEffect::SmoothComp || effect == SlotEffect::PunchComp || effect == SlotEffect::OptoComp || effect == SlotEffect::Limiter)
    {
      const bool gate = effect == SlotEffect::NoiseGate;
      // The AI gate shares the Smart Gate's full-width history and final gate.
      const bool ai = effect == SlotEffect::AIGate;
      const bool smart = effect == SlotEffect::NoisePrint || ai;
      const double threshold = smart ? GetDelegate()->GetParam(SlotUtilityParam(mSlot, uNoiseGateThreshold))->Value()
                             : effect == SlotEffect::Limiter ? GetDelegate()->GetParam(SlotUtilityParam(mSlot, uLimiterCeiling))->Value()
                             : GetDelegate()->GetParam(SlotDynamicsParam(mSlot, gate ? 0 : 3))->Value();
      const bool off = smart && threshold <= -100.;
      const bool learning = effect == SlotEffect::NoisePrint && GetDelegate()->GetParam(SlotUtilityParam(mSlot, uNoiseLearn))->Bool();
      const bool clipper = effect == SlotEffect::Limiter && GetDelegate()->GetParam(SlotUtilityParam(mSlot, uLimiterMode))->Int() == 1;
      WDL_String caption;
      // A fully closed final gate outputs exact silence: its gain is zero, not a level drop.
      const bool closed = smart && mReductionNow >= 119.5f;
      if (learning) caption.Set("Learning noise print...");
      else if (off) caption.SetFormatted(64, "Final gate off | GR %.1f dB", mReductionNow);
      else if (closed) caption.Set("Gate on CLEAN | closed: silent");
      else if (smart) caption.SetFormatted(64, "Gate on CLEAN | GR %.1f dB", mReductionNow);
      else if (effect == SlotEffect::Limiter) caption.SetFormatted(64, "%s | GR %.1f dB", clipper ? "Clipper" : "Peak Limiter", mReductionNow);
      else caption.SetFormatted(64, "GR %.1f dB", mReductionNow);
      PlotTitle(g,plot,color,caption.Get());
      const bool compressor=effect==SlotEffect::SmoothComp || effect==SlotEffect::PunchComp || effect==SlotEffect::OptoComp;
      const bool limiter = effect == SlotEffect::Limiter;
      const float chartTop = limiter ? plot.T + 17.f : plot.T + 14.f;
      const IRECT history(smart || limiter ? plot.L : plot.MW()+8, chartTop, plot.R, plot.B);
      const IRECT reductionBar(plot.L, limiter ? plot.T + 8.f : plot.T + 4.f, plot.R, limiter ? plot.T + 11.f : plot.T + 8.f);
      const float reductionRange = ai ? 40.f : gate || smart ? 24.f : compressionReductionRange;
      g.FillRect(surface,reductionBar);
      g.FillRect(ampColor.WithOpacity(.8f),IRECT(reductionBar.L,reductionBar.T,
        reductionBar.L+reductionBar.W()*std::clamp(mReductionNow/reductionRange,0.f,1.f),reductionBar.B));
      if (mReductionNow > reductionRange)
        g.FillTriangle(reductionOverflowColor, reductionBar.R, reductionBar.MH(),
          reductionBar.R-5.f, reductionBar.T-3.f, reductionBar.R-5.f, reductionBar.B+3.f);
      const float floor=gate || smart ? -100.f : -60.f;
      const float drive = limiter ? static_cast<float>(GetDelegate()->GetParam(SlotUtilityParam(mSlot, uLimiterInput))->Value()) : 0.f;
      if (limiter)
      {
        const double clipKnee = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uLimiterClip))->Value() * .01;
        PlotDetail(g,plot,clipper
          ? "Red strip: peaks entered clipper. Solid: Ceiling; dashed: Ceiling minus Input. Shaded: soft-clip knee. Amber shade: gain reduction."
          : "Red strip: input crossed ceiling after Input gain. Solid: Ceiling; dashed: Ceiling minus Input. Gray: input. Colour: output. Amber shade: gain reduction.");
        PlotFooter(g,plot,"IN / OUT 0 / -60 dB | red strip: over ceiling","Older > now");
        DrawCeilingHistory(g, IRECT(plot.L, plot.T + 1.f, plot.R, plot.T + 5.f));
        // Subtle output Ceiling reference line + optional soft-clip knee region.
        const float ceilY = history.T + history.H() * std::clamp(static_cast<float>(threshold) / floor, 0.f, 1.f);
        if (clipper || clipKnee > .01)
        {
          const float kneeY = history.T + history.H() * std::clamp(static_cast<float>(threshold - 3. * clipKnee) / floor, 0.f, 1.f);
          g.FillRect(boostColor.WithOpacity(.12f), IRECT(history.L, ceilY, history.R, kneeY));
        }
        g.DrawLine(color.WithOpacity(.45f), history.L, ceilY, history.R, ceilY, nullptr, 1.f);
      }
      else if(!smart)
      {
        const IRECT transfer(plot.L, chartTop, plot.MW()-8, plot.B);
        const double topDB = gate ? 0. : 18.;
        PlotGrid(g,transfer);
        const double mix=GetDelegate()->GetParam(SlotUtilityParam(mSlot,uCompMix))->Value()*.01;
        const double makeup=GetDelegate()->GetParam(SlotDynamicsParam(mSlot,5))->Value();
        const double range=GetDelegate()->GetParam(SlotDynamicsParam(mSlot,2))->Value();
        const bool tight=GetDelegate()->GetParam(SlotUtilityParam(mSlot,uGateMode))->Int()==1;
        PlotCurve(g,transfer,[&](double x) { return floor*(1.-x); },floor,topDB,muted.WithOpacity(.5f),1.f);
        const auto response=[&](double input) {
          if(gate) return input-(input>=threshold ? 0. : tight ? range : std::min(range,threshold-input));
          const double ratio=GetDelegate()->GetParam(SlotUtilityParam(mSlot,effect==SlotEffect::PunchComp ? uPunchRatio : effect==SlotEffect::OptoComp ? uOptoRatio : uSmoothRatio))->Value();
          const double reduction=SlotDynamics::SteadyToneReductionDB(effect,input,threshold,ratio);
          return input+20.*std::log10(1.-mix+mix*std::pow(10.,(makeup-reduction)*.05));
        };
        PlotCurve(g,transfer,[&](double x) { return response(floor*(1.-x)); },floor,topDB,color);
        const float inputDB=20.f*std::log10(std::max(mMeter.input,1.e-6f));
        if(inputDB>floor)
        {
          const float px=transfer.L+transfer.W()*std::clamp(1.f-inputDB/floor,0.f,1.f);
          const float py=transfer.B-transfer.H()*static_cast<float>(std::clamp((response(inputDB)-floor)/(topDB-floor),0.,1.));
          g.FillCircle(text,px,py,3.f);
        }
        WDL_String info;
        if(effect == SlotEffect::SmoothComp || effect == SlotEffect::OptoComp) info.Set("Dot: live peak on steady-tone RMS curve. Gray: input; colour: output before makeup. Amber bar: gain reduction; red tip: beyond 16 dB.");
        else if(compressor) info.Set("Dot: live input on the compression curve. Gray: input; colour: output before makeup. Amber bar: gain reduction; red tip: beyond 16 dB.");
        else info.Set("Dot: live input. Hysteresis sets the closing threshold below the opening threshold. Gray: input; colour: output. Amber bar and shade: attenuation.");
        PlotDetail(g,plot,info.Get());
        if (gate) info.SetFormatted(64,"IN %.0f..0 / OUT %.0f..0 dB",floor,floor);
        else info.SetFormatted(80,"IN %.0f..0 / OUT %.0f..+18 | GR 0..16 dB",floor,floor);
        PlotFooter(g,plot,info.Get(),gate ? "Live 0..-100" : "Live 0..-60");
      }
      else
      {
        PlotDetail(g,plot,"Gray IN / amber CLEAN / colour OUT | dashed: gate on CLEAN | shade: IN - OUT");
        PlotFooter(g,plot,ai ? "0 / -100 dB | GR bar, shade 0 - 40 dB" : "0 / -100 dB | GR bar, shade 0 - 24 dB","Older > now");
      }
      if (gate || smart || limiter)
        DrawMeasuredDrop(g, history, reductionRange, drive);
      levels(gate || smart ? -100.f : -60.f, history);
      if (gate)
      {
        const auto bandY = [&](double db) { return history.T+history.H()*std::clamp(static_cast<float>(db)/floor,0.f,1.f); };
        g.FillRect(ampColor.WithOpacity(.12f),IRECT(history.L,bandY(threshold),history.R,bandY(threshold-GetDelegate()->GetParam(SlotUtilityParam(mSlot,uGateHysteresis))->Value())));
      }
      if (!off)
      {
        const float y = history.T+history.H()*std::clamp((static_cast<float>(threshold) - drive)/floor,0.f,1.f);
        const IColor line = limiter ? muted.WithOpacity(.6f) : ampColor;
        for (float x = history.L; x < history.R; x += 8.f)
          g.DrawLine(line, x, y, std::min(x + 4.f, history.R), y, nullptr, limiter ? 1.f : 1.5f);
      }
    }
    else if (effect == SlotEffect::VolumePedal)
    {
      const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
      std::array<double, 6> v{};
      for (int i = 0; i < 6; ++i) v[i] = value(uVolumePosition + i);
      const bool invert = value(uVolumeInvert) >= .5;
      PlotTitle(g, plot, color, invert ? "Pedal curve (inverted) | level vs position" : "Pedal curve | level vs position");
      const int cc = static_cast<int>(std::lround(v[5]));
      WDL_String text;
      if (cc > 0) text.SetFormatted(96, "%s | dot: live position, MIDI CC %d or Position", invert ? "Toe left, heel right" : "Heel left, toe right", cc);
      else text.Set(invert ? "Toe left, heel right | dot: live position" : "Heel left, toe right | dot: live position");
      PlotDetail(g, plot, text.Get());
      PlotGrid(g, plot);
      constexpr double low = -60., high = 12.;
      const auto level = [&](double x) {
        return std::clamp(20. * std::log10(std::max(1.e-6, SlotVolumePedal::Gain(x, v, invert))), low, high);
      };
      const auto y = [&](double db) { return plot.B - plot.H() * static_cast<float>((db - low) / (high - low)); };
      g.DrawLine(border.WithOpacity(.9f), plot.L, y(0.), plot.R, y(0.));
      PlotCurve(g, plot, level, low, high, color);
      const double live = mMeter.pedalPosition >= 0.f ? mMeter.pedalPosition : v[0] * .01;
      const double liveDB = mMeter.pedalPosition >= 0.f
                              ? std::clamp(20. * std::log10(std::max(1.e-6, double(mMeter.pedalGain))), low, high) : level(live);
      const float px = plot.L + plot.W() * static_cast<float>(live);
      g.DrawLine(ampColor.WithOpacity(.5f), px, plot.T, px, plot.B);
      g.FillCircle(ampColor, px, y(liveDB), 4.f);
      text.SetFormatted(64, "%.0f%% | %s", live * 100., liveDB <= low ? "muted" : "");
      if (liveDB > low) text.SetFormatted(64, "%.0f%% | %+.1f dB", live * 100., liveDB);
      PlotFooter(g, plot, "+12 / -60 dB", text.Get());
    }
    else if (effect == SlotEffect::AutoSwell)
    {
      const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
      const double rise = value(uSwellRise), release = value(uSwellRelease), threshold = value(uSwellThreshold);
      const double hold = value(uSwellHold);
      const bool onset = value(uSwellRetrigger) >= .5;
      const IRECT sketch(plot.L, plot.T, plot.MW() - 8.f, plot.B), history(plot.MW() + 8.f, plot.T, plot.R, plot.B);
      WDL_String text;
      PlotTitle(g, plot, color, onset ? "Envelope | Onset retrigger" : "Envelope | Gate trigger");
      PlotDetail(g, plot, onset
        ? "Left: rise, legato onset re-swell (120 Hz HPF detector) and release. Right: live IN/OUT; dashed: threshold."
        : "Left: shaped rise, re-arm hold and release envelope. Right: live input and output; dashed line: trigger threshold.");
      const double total = rise + hold + 3. * release;
      const float riseEnd = sketch.L + sketch.W() * static_cast<float>(rise / total);
      const float holdEnd = std::max(riseEnd + 2.f, sketch.L + sketch.W() * static_cast<float>((rise + hold) / total));
      PlotGrid(g, sketch);
      PlotTimeMarks(g, sketch, [&](double t) { return sketch.L + sketch.W() * static_cast<float>(t * 1000. / total); });
      g.FillRect(color.WithOpacity(.14f), IRECT(riseEnd, sketch.T, holdEnd, sketch.B));
      const double mix = value(uSwellMix) * .01, curveExp = value(uSwellCurve);
      PlotCurve(g, sketch, [&](double x) {
        const double t = x * total;
        double gain = t < rise ? t / rise : t < rise + hold ? 1. : std::exp(-(t - rise - hold) / release);
        return 1. - mix + mix * std::pow(gain, curveExp);
      }, 0., 1., color);
      if (onset)
      {
        // Illustrate a legato pick retriggering the swell mid-sustain (5 ms dip + fresh rise).
        const double reAt = rise + hold * .4;
        PlotCurve(g, sketch, [&](double x) {
          const double t = x * total;
          if (t < reAt) return 1. - mix + mix * std::pow(std::min(1., t / rise), curveExp);
          const double dt = t - reAt;
          const double gain = dt < 5. ? 1. - dt / 5. : dt < 5. + rise ? (dt - 5.) / rise : 1.;
          return 1. - mix + mix * std::pow(std::clamp(gain, 0., 1.), curveExp);
        }, 0., 1., ampColor.WithOpacity(.75f), 1.1f);
      }
      levels(-72.f, history);
      const auto historyY = [&](double db) { return history.T + history.H() * static_cast<float>(std::clamp(db / -72., 0., 1.)); };
      g.FillRect(ampColor.WithOpacity(.12f), IRECT(history.L, historyY(threshold), history.R, historyY(threshold - 3.)));
      for (float x = history.L; x < history.R; x += 8.f)
        g.DrawLine(ampColor, x, historyY(threshold), std::min(x + 4.f, history.R), historyY(threshold), nullptr, 1.5f);
      text.SetFormatted(64, "Sketch %.1f s | live 0..-72 dB", total * .001);
      PlotFooter(g,plot,text.Get(),"Older > now");
    }
    else if (effect == SlotEffect::ConsoleEQ)
      DrawConsoleEQ(g, plot, color);
    else if (effect == SlotEffect::PitchShift)
    {
      const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
      const double interval = value(uPitchInterval), cents = value(uPitchFine);
      const int pitchMode = std::clamp(static_cast<int>(value(uPitchMode)), 0, 2);
      const char* modeNames[]{"Classic", "Tight", "Smooth"};
      const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
      const double upper = std::min(20000., .49 * rate);
      WDL_String caption;
      caption.SetFormatted(96, "Pitch (%s) | %+.0f st | %+.1f ct", modeNames[pitchMode], interval, cents);
      PlotTitle(g, plot, color, caption.Get());
      PlotDetail(g, plot, "Live output spectrum + wet High cut curve | dry + one shifted voice (no key tracking)");
      PlotFrequencyAxis(g, plot, upper, "Spectrum -72 / 0 dBFS | High cut");
      DrawSignalSpectrum(g, plot);
      // Overlay the shifted voice's 2-pole High cut curve so tone/mix controls respond when idle.
      const double cut = std::min(value(uPitchTone), .45 * rate);
      const double mix = value(uPitchMix) * .01;
      PlotCurve(g, plot, [&](double x) {
        const double hz = 20. * std::pow(upper / 20., x);
        const double r = hz / cut;
        const double wetMag = 1. / std::hypot(1. - r * r, 1.4142135623730951 * r);
        const double mag = 1. - mix + mix * wetMag;
        return 20. * std::log10(std::max(1.e-6, mag));
      }, -36., 6., color.WithOpacity(.75f), 1.3f);
    }
    else if (effect == SlotEffect::Utility)
      DrawUtility(g, plot, color);
    else if (effect == SlotEffect::Wah)
    {
      DrawSignalSpectrum(g, plot); // Behind the response curve, as on the other EQ / Filter views.
      DrawSetup(g, effect, plot, color);
    }
    else if (DrawSetup(g, effect, plot, color))
    {
    }
    else if (IsReverb(effect) || effect == SlotEffect::ShimmerReverb)
    {
      DrawSpaceSetup(g,effect,plot,color,[&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot,p))->Value(); },
        PLUG()->GetSampleRate()>0. ? PLUG()->GetSampleRate() : 48000.);
    }
    else if (DrawModulationSetup(g, effect, plot, color,
               [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); },
               PLUG()->GetTempo(), PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.))
    {
    }
    else if (effect == SlotEffect::PedalDrive)
      DrawPedalDrive(g, plot, color);
    else if (effect == SlotEffect::PedalDistortion)
      DrawPedalDistortion(g, plot, color);
    else if (DrawDriveSetup(g, effect, plot, color,
               [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); },
               GetDelegate()->GetParam(SlotEQParam(mSlot, 3))->Value(),
               PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000., mMeter.input))
    {
    }
    else if (effect == SlotEffect::ToneEQ || effect == SlotEffect::CutEQ || effect == SlotEffect::ParametricEQ
             || effect == SlotEffect::SynthFilter)
    {
      const auto eqValue = [&](int p) { return GetDelegate()->GetParam(SlotEQParam(mSlot, p))->Value(); };
      const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
      const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
      const double upper = std::min(20000., .49 * rate), span = std::log(upper / 20.);
      const bool filter = effect == SlotEffect::SynthFilter;
      const auto cutoff = [&](int channel) {
        return mMeter.filterCutoff[channel] > 0.f ? double(mMeter.filterCutoff[channel])
                                                : std::min(.4 * rate, value(uFilterCutoff));
      };
      const auto resonance = [&](int channel) {
        return mMeter.filterQ[channel] > 0.f ? double(mMeter.filterQ[channel]) : value(uFilterResonance);
      };
      const std::array<double, 27> key{static_cast<double>(effect), rate, eqValue(0), eqValue(1), eqValue(2),
                                     eqValue(3), eqValue(4), eqValue(5), value(uFrequency), value(uGain), value(uQ), value(uEQMode),
                                     filter ? cutoff(0) : 0., filter ? resonance(0) : 0.,
                                     filter ? cutoff(1) : 0., filter ? resonance(1) : 0., filter ? value(uFilterMode) : 0.,
      value(uParamLowQ), value(uParamHighQ), value(uParamShelfGain), value(uParamLowMode), value(uToneMidFrequency), value(uEQOutput),
      filter ? value(uFilterOutput) : 0., filter ? value(uFilterMix) : 100.,
      effect == SlotEffect::ToneEQ ? value(uToneVoicing) : 0., effect == SlotEffect::CutEQ ? value(uCutSlope) : 1.};
      if (key != mEQKey)
      {
        mEQKey = key;
        EQControls eq; eq.bass = key[2]; eq.mid = key[3]; eq.treble = key[4];
        eq.highPass = key[5]; eq.lowPass = key[6]; eq.presence = key[7];
        UtilityControls utility; utility.frequency = key[8]; utility.gain = key[9]; utility.q = key[10]; utility.eqMode = key[11];
        utility.cutoff = key[12]; utility.resonance = key[13];
        utility.filterMode = static_cast<int>(key[16]);
        utility.paramLowQ = key[17]; utility.paramHighQ = key[18];
        utility.paramShelfGain = key[19]; utility.paramLowMode = static_cast<int>(key[20]);
        eq.midFrequency = key[21]; utility.extra.eqOutput = key[22];
        utility.extra.filterOutput = key[23]; utility.extra.filterMix = key[24];
        utility.toneVoicing = static_cast<int>(key[25]); utility.cutSlope = static_cast<int>(key[26]);
        const grid_eq_response::Response response(rate, effect, eq, utility);
        utility.cutoff = key[14]; utility.resonance = key[15];
        const grid_eq_response::Response rightResponse(rate, effect, eq, utility);
        for (size_t i = 0; i < mEQCurve.size(); ++i)
        {
          // Include the exact center so a narrow notch is visible between log-spaced samples.
          const double hz = i == mEQCurve.size() - 1 ? std::clamp(std::min(filter ? key[12] : utility.frequency, .4 * rate), 20., upper)
                                                    : 20. * std::exp(span * i / (mEQCurve.size() - 2));
          mEQCurve[i] = {static_cast<float>(std::log(hz / 20.) / span),
                        static_cast<float>(20. * std::log10(std::max(1.e-12, response.Magnitude(hz)))),
                        static_cast<float>(20. * std::log10(std::max(1.e-12, filter ? rightResponse.Magnitude(hz) : response.Magnitude(hz))))};
        }
        std::sort(mEQCurve.begin(), mEQCurve.end());
      }
      WDL_String caption;
      if (filter)
      {
        const int fm = std::clamp(static_cast<int>(value(uFilterMode)), 0, 5);
        const char* filterNames[]{"Low-pass", "High-pass", "Band-pass", "Ladder 24", "Notch", "Formant"};
        caption.SetFormatted(64, "Filter | %s", filterNames[fm]);
      }
      else if (effect == SlotEffect::ToneEQ)
      {
        const int tv = std::clamp(static_cast<int>(value(uToneVoicing)), 0, 3);
        const char* toneNames[]{"Active", "Blackface", "Plexi", "Top Boost"};
        caption.SetFormatted(64, "Guitar EQ | %s", toneNames[tv]);
      }
      else if (effect == SlotEffect::CutEQ)
      {
        const int cs = std::clamp(static_cast<int>(value(uCutSlope)), 0, 3);
        const int slopes[]{6, 12, 18, 24};
        caption.SetFormatted(64, "Cut EQ | %d dB/oct", slopes[cs]);
      }
      else caption.Set("EQ response");
      PlotTitle(g,plot,color,caption.Get());
      WDL_String detail;
      const double sweep = (value(uFilterDown) >= .5 ? -1. : 1.) * value(uFilterEnvelope);
      if (filter) detail.SetFormatted(80, "Shaded: envelope range, full at %.0f dBFS peaks", -12. - value(uFilterSensitivity));
      else if (effect == SlotEffect::ParametricEQ && value(uEQMode) < .5)
        detail.SetFormatted(80, "Bell width %.2f oct | end-band Q applied",
          2. / std::log(2.) * std::asinh(1. / (2. * std::clamp(value(uQ), .1, 20.))));
      else detail.Set("Curve + live output spectrum");
      PlotDetail(g,plot,detail.Get());
      // Allow room for resonant cuts, Ladder resonance and overlapping shelf/bell boosts.
      float range = filter ? 24.f : 12.f;
      for (const auto& point : mEQCurve)
        if (point[1] > -36.f) range = std::max(range, std::min(36.f, 6.f * std::ceil(std::abs(point[1]) / 6.f)));
      if (effect == SlotEffect::ParametricEQ && key[20] == 1.)
        range = std::max(range, static_cast<float>(6. * std::ceil((std::abs(key[9]) + std::abs(key[19]) + std::abs(key[22])) / 6.)));
      WDL_String scale; scale.SetFormatted(32, "Curve -%.0f / +%.0f dB", range, range);
      PlotFrequencyAxis(g,plot,upper,scale.Get());
      const auto y = [&](float db) { return plot.T + plot.H() * (range - std::clamp(db, -range, range)) / (2.f * range); };
      for (float db : {-range, -range * .5f, 0.f, range * .5f, range})
        g.DrawLine(border.WithOpacity(db == 0.f ? .9f : .4f), plot.L, y(db), plot.R, y(db));
      WDL_String tick; tick.SetFormatted(16, "+%.0f", range);
      g.DrawText(Text(11.f, color), tick.Get(), IRECT(plot.L + 2.f, plot.T, plot.L + 40.f, plot.T + 12.f));
      tick.SetFormatted(16, "-%.0f", range);
      g.DrawText(Text(11.f, color), tick.Get(), IRECT(plot.L + 2.f, plot.B - 12.f, plot.L + 40.f, plot.B));
      for (double hz : {100., 1000., 10000.})
      {
        const float x = plot.L + static_cast<float>(plot.W() * std::log(hz / 20.) / span);
        if (hz < upper) g.DrawLine(border.WithOpacity(.35f), x, plot.T, x, plot.B);
      }
      const auto frequencyX = [&](double hz) {
        return plot.L + plot.W() * static_cast<float>(std::log(std::clamp(hz, 20., upper) / 20.) / span);
      };
      if (effect == SlotEffect::ParametricEQ && value(uEQMode) < .5)
      {
        // RBJ bell: bandwidth in octaves between the -3 dB-from-peak points.
        const double center = std::min(value(uFrequency), .4 * rate);
        const double octaves = 2. / std::log(2.) * std::asinh(1. / (2. * std::clamp(value(uQ), .1, 20.)));
        g.FillRect(color.WithOpacity(.08f), IRECT(frequencyX(center * std::exp2(-.5 * octaves)), plot.T,
                                                  frequencyX(center * std::exp2(.5 * octaves)), plot.B));
      }
      DrawSignalSpectrum(g, plot);
      const auto curve = [&](size_t component, IColor ink, float width) {
        g.PathClear();
        g.PathMoveTo(plot.L + plot.W() * mEQCurve[0][0], y(mEQCurve[0][component]));
        for (size_t i = 1; i < mEQCurve.size(); ++i)
          g.PathLineTo(plot.L + plot.W() * mEQCurve[i][0], y(mEQCurve[i][component]));
        g.PathStroke(IPattern(ink), width);
      };
      if (filter && (std::abs(key[12] - key[14]) > 1. || std::abs(key[13] - key[15]) > .01))
        curve(2, color.WithOpacity(.5f), 1.f);
      curve(1, color, 1.5f);
      // Sample onto a uniform log grid for hover frequency/dB readout.
      std::array<float, 129> eqHover{};
      size_t cursor = 0;
      for (int i = 0; i < 129; ++i)
      {
        const float target = i / 128.f;
        while (cursor + 1 < mEQCurve.size() && mEQCurve[cursor + 1][0] < target) ++cursor;
        eqHover[i] = mEQCurve[cursor][1];
      }
      PlotFrequencyCurve(g, eqHover.data(), 129);
      if(filter)
      {
        // Cutoff x 2^(+/-Envelope x min(1, 4 x Sensitivity x input peak)): at 0 dB the full
        // shift needs -12 dBFS peaks, so quieter playing uses only part of this range.
        const double rest=std::clamp(value(uFilterCutoff),20.,std::min(upper,.4*rate));
        const double full=std::clamp(value(uFilterCutoff)*std::exp2(sweep),20.,std::min(upper,.4*rate));
        g.FillRect(ampColor.WithOpacity(.08f),IRECT(frequencyX(std::min(rest,full)),plot.T,frequencyX(std::max(rest,full)),plot.B));
      }
      if(filter)
        for(double hz : {value(uFilterCutoff),value(uFilterCutoff)*std::exp2(sweep)})
        {
          hz=std::clamp(hz,20.,std::min(upper,.4*rate));
          const float x=plot.L+plot.W()*static_cast<float>(std::log(hz/20.)/span);
          for(float py=plot.T;py<plot.B;py+=8.f) g.DrawLine(ampColor.WithOpacity(.6f),x,py,x,std::min(py+4.f,plot.B));
        }
    }
    else
    {
      UpdateIRResponse();
      const bool longIR = mIRResponseValid ? mIRLong : GetDelegate()->GetParam(SlotUtilityParam(mSlot, uIRLength))->Bool();
      const bool dual = mIRResponseValid && mIRPreview.dual;
      const double balance = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uIRBalance))->Value();
      const bool invertB = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uIRPhaseInvert))->Bool();
      const double alignMs = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uIRAlign))->Value();
      const double lowCut = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uIRLowCut))->Value();
      const double highCut = GetDelegate()->GetParam(SlotUtilityParam(mSlot, uIRHighCut))->Value();
      const std::array<double, 5> irDisplayKey{balance, invertB ? 1. : 0., alignMs, lowCut, highCut};
      if (mIRPreviewRevision != mIRDisplayRevision || irDisplayKey != mIRDisplayKey)
      {
        mIRDisplayRevision = mIRPreviewRevision;
        mIRDisplayKey = irDisplayKey;
        mIRDisplayCurves = mIRResponseValid
          ? grid_response_fft::EvaluateIRDisplay(mIRPreview, balance, invertB, alignMs, lowCut, highCut)
          : grid_response_fft::IRDisplayCurves{};
      }
      const auto& curves = mIRDisplayCurves;
      if (mIRResponseValid) mIRResponse = curves.finalDB;
      PlotTitle(g, plot, color, dual ? (longIR ? "Dual IR | tail envelope" : "Dual IR | frequency response")
                                     : (longIR ? "IR | tail envelope" : "IR | frequency response"));
      WDL_String detail;
      if (longIR)
      {
        if (dual)
          detail.SetFormatted(140, "A %.0f%% / B %.0f%% | %+.2f ms%s | %.3f s | Estimated peak envelope",
                              100. - balance, balance, alignMs, invertB ? " | B inverted" : "", mIRSeconds);
        else
          detail.SetFormatted(100, "%.3f s | Peak envelope, relative to peak", mIRSeconds);
      }
      else
      {
        if (dual)
          detail.SetFormatted(160, "A %.0f%% / B %.0f%% | %+.2f ms%s | %.3f s | Includes Low/High cut; shaded = phase cancellation; fill = live output",
                              100. - balance, balance, alignMs, invertB ? " | B inverted" : "", mIRSeconds);
        else
          detail.SetFormatted(120, "%.3f s | Relative to peak, includes Low/High cut | Fill: live output spectrum", mIRSeconds);
      }
      PlotDetail(g, plot, detail.Get());
      if (longIR)
      {
        PlotGrid(g, plot);
        if (mIRResponseValid && mIRSeconds > 0.)
          PlotTimeMarks(g, plot, [&](double t) { return plot.L + plot.W() * static_cast<float>(t / mIRSeconds); });
        WDL_String axis; axis.SetFormatted(60, "0 - %.3f s | %s", mIRSeconds, dual ? "Estimated peak envelope" : "Peak envelope");
        PlotFooter(g, plot, axis.Get(), "0 / -60 dB");
      }
      else
      {
        PlotFrequencyAxis(g, plot, mIRUpper, "0 / -36 dB");
        g.DrawText(Text(11.f, color), "0 dB", IRECT(plot.L + 2.f, plot.T, plot.L + 42.f, plot.T + 12.f));
        if (!dual) g.DrawText(Text(11.f, color), "-36", IRECT(plot.L + 2.f, plot.B - 12.f, plot.L + 42.f, plot.B));
        DrawSignalSpectrum(g, plot);
      }
      if (mIRResponseValid)
      {
        const double floor = longIR ? -60. : -36.;
        const auto sampleCurve = [&](const std::array<float, grid_response_fft::kIRBins>& bins) {
          return [&](double x) {
            const double position = x * (bins.size() - 1);
            const size_t i = std::min(bins.size() - 2, static_cast<size_t>(position));
            return bins[i] + (position - i) * (bins[i + 1] - bins[i]);
          };
        };
        if (!longIR)
          PlotFrequencyCurve(g, curves.finalDB.data(), curves.finalDB.size());
        if (dual && !longIR && curves.hasCancellation)
        {
          // Shade the gap where complex blending drops below the in-phase magnitude sum.
          const auto yAt = [&](double db) {
            return plot.B - plot.H() * static_cast<float>(std::clamp((db - floor) / (0. - floor), 0., 1.));
          };
          constexpr size_t count = grid_response_fft::kIRBins;
          g.PathClear();
          g.PathMoveTo(plot.L, yAt(curves.incoherentDB[0]));
          for (size_t i = 1; i < count; ++i)
            g.PathLineTo(plot.L + plot.W() * static_cast<float>(i) / static_cast<float>(count - 1), yAt(curves.incoherentDB[i]));
          for (size_t i = count; i-- > 0;)
            g.PathLineTo(plot.L + plot.W() * static_cast<float>(i) / static_cast<float>(count - 1), yAt(curves.finalDB[i]));
          g.PathClose();
          g.PathFill(IPattern(boostColor.WithOpacity(.16f)));
        }
        if (dual)
        {
          if (balance < 99.99)
            PlotCurve(g, plot, sampleCurve(curves.curveADB), floor, 0., tuneColor.WithOpacity(.50f), 1.f);
          if (balance > .01)
            PlotCurve(g, plot, sampleCurve(curves.curveBDB), floor, 0., reverbColor.WithOpacity(.50f), 1.f);
        }
        PlotCurve(g, plot, sampleCurve(curves.finalDB), floor, 0., color);
        if (dual)
        {
          const IRECT pill(plot.L + 6.f, plot.B - 20.f, plot.L + 132.f, plot.B - 4.f);
          g.FillRoundRect(surface.WithOpacity(.84f), pill, 3.f);
          g.DrawRoundRect(border.WithOpacity(.55f), pill, 3.f);
          const float cy = pill.MH();
          const auto entry = [&](float x, IColor swatch, float width, const char* name, IColor ink, float textW) {
            g.DrawLine(swatch, x, cy, x + 8.f, cy, nullptr, width);
            g.DrawText(Text(10.5f, ink), name, IRECT(x + 11.f, pill.T, x + 11.f + textW, pill.B));
          };
          entry(pill.L + 6.f, tuneColor.WithOpacity(.85f), 1.5f, "A", muted, 14.f);
          entry(pill.L + 36.f, reverbColor.WithOpacity(.85f), 1.5f, "B", muted, 14.f);
          entry(pill.L + 66.f, color, 2.f, "Blend", text, 42.f);
        }
      }
      else
        g.DrawText(Text(13.f, muted, EAlign::Center), "IR file unavailable", plot);
    }
  }
  bool DrawSetup(IGraphics& g, SlotEffect effect, const IRECT& plot, IColor color)
  {
    return grid_ui::DrawEffectSetup(g, effect, plot, color,
      [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); },
      PLUG()->GetTempo(), PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000., mMeter.pedalPosition);
  }
  // Utility reshapes stereo, so it shows the live output as a goniometer (mid up, side across)
  // with a correlation meter: mono is a vertical line, Width spreads it, Balance tilts it and
  // one inverted channel turns it horizontal with negative correlation.
  void DrawUtility(IGraphics& g, const IRECT& plot, IColor color)
  {
    using namespace grid_ui;
    PlotTitle(g, plot, color, "Stereo field | correlation");
    PlotDetail(g, plot, "Goniometer: up = mono, across = side | correlation");
    const IRECT scope(plot.L, plot.T, plot.L + plot.H(), plot.B), meters(scope.R + 18.f, plot.T, plot.R, plot.B);
    g.DrawRect(border.WithOpacity(.5f), scope);
    g.DrawLine(border.WithOpacity(.6f), scope.MW(), scope.T, scope.MW(), scope.B);
    g.DrawLine(border.WithOpacity(.35f), scope.L, scope.T, scope.R, scope.B);
    g.DrawLine(border.WithOpacity(.35f), scope.R, scope.T, scope.L, scope.B);
    g.DrawText(Text(11.f, muted), "L", IRECT(scope.L + 3.f, scope.T, scope.L + 20.f, scope.T + 13.f));
    g.DrawText(Text(11.f, muted, EAlign::Far), "R", IRECT(scope.R - 20.f, scope.T, scope.R - 3.f, scope.T + 13.f));
    const bool live = Now() - mSpectrumTime < .5;
    double peak = 1.e-4, sumL = 0., sumR = 0., product = 0.;
    for (size_t i = 0; i < mScopeLeft.size(); ++i)
    {
      peak = std::max({peak, std::abs(static_cast<double>(mScopeLeft[i])), std::abs(static_cast<double>(mScopeRight[i]))});
      sumL += mScopeLeft[i] * mScopeLeft[i]; sumR += mScopeRight[i] * mScopeRight[i]; product += mScopeLeft[i] * mScopeRight[i];
    }
    const bool signal = live && peak > 1.e-3;
    if (signal)
    {
      // Auto-scaled so the shape stays readable at any level; level is on the meters.
      const float half = scope.W() * .5f * .92f;
      g.PathClear();
      for (size_t i = 0; i < mScopeLeft.size(); ++i)
      {
        const auto [side, mid] = signal_monitor::Goniometer(mScopeLeft[i] / peak, mScopeRight[i] / peak);
        const float x = scope.MW() + half * static_cast<float>(side);
        const float y = scope.MH() - half * static_cast<float>(mid);
        g.PathRect(IRECT(x - .75f, y - .75f, x + .75f, y + .75f));
      }
      g.PathFill(IPattern(color.WithOpacity(.55f)));
    }
    else g.DrawText(Text(12.f, muted, EAlign::Center), "Play to see", scope);
    // Correlation, then left and right RMS on one dB scale.
    const double correlation = signal && sumL > 0. && sumR > 0. ? product / std::sqrt(sumL * sumR) : 0.;
    const auto bar = [&](float top, const char* label) {
      const IRECT r(meters.L + 22.f, top, meters.R, top + 10.f);
      g.DrawText(Text(11.f, muted), label, IRECT(meters.L, top - 2.f, meters.L + 20.f, top + 12.f));
      g.FillRect(surface, r); g.DrawRect(border, r);
      return r;
    };
    const IRECT corr = bar(meters.T + 10.f, "Cor");
    g.DrawLine(muted, corr.MW(), corr.T - 3.f, corr.MW(), corr.B + 3.f);
    if (signal)
    {
      const float x = corr.MW() + corr.W() * .5f * static_cast<float>(std::clamp(correlation, -1., 1.));
      g.FillRect(correlation < 0. ? ampColor : color, IRECT(std::min(x, corr.MW()), corr.T, std::max(x, corr.MW()), corr.B));
    }
    g.DrawText(Text(11.f, muted), "-1", IRECT(corr.L, corr.B + 2.f, corr.L + 20.f, corr.B + 14.f));
    g.DrawText(Text(11.f, muted, EAlign::Far), "+1", IRECT(corr.R - 20.f, corr.B + 2.f, corr.R, corr.B + 14.f));
    const auto level = [&](float top, const char* label, double sum) {
      const IRECT r = bar(top, label);
      const double rms = signal ? std::sqrt(sum / mScopeLeft.size()) : 0.;
      const double fill = std::clamp((20. * std::log10(std::max(1.e-6, rms)) + 60.) / 60., 0., 1.);
      g.FillRect(color, IRECT(r.L, r.T, r.L + r.W() * static_cast<float>(fill), r.B));
    };
    level(meters.T + 52.f, "L", sumL);
    level(meters.T + 72.f, "R", sumR);
    PlotFooter(g, plot, "Scope auto-scaled", "RMS -60..0 dB");
  }
  // Three independent detectors with shared up/down amounts and timing.
  void DrawMultiband(IGraphics& g, const IRECT& plot, IColor color)
  {
    using namespace grid_ui;
    using namespace multiband_view;
    const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
    const double upper = Upper(PLUG()->GetSampleRate());
    const double threshold = value(uMultibandThreshold);
    const bool down = value(uMultibandDownward) > 0., up = value(uMultibandUpward) > 0.;
    WDL_String caption;
    caption.SetFormatted(96, "Threshold %.1f dB | Down %.1f:1 | Up %.1f:1", threshold,
      std::pow(20., value(uMultibandDownward) * .01), std::pow(4., value(uMultibandUpward) * .01));
    PlotTitle(g, plot, color, caption.Get());
    PlotDetail(g, plot, "Each band reacts independently. Solid = downward threshold; dashed = upward threshold. "
      "Amber = gain reduction; blue = upward lift, before band gains and Mix. "
      "Drag vertical split lines horizontally, or elsewhere vertically for Threshold. Double-click resets.");
    PlotFrequencyAxis(g, plot, upper, "Band detector -72 / 0 dBFS");
    const float low = X(plot, value(uMultibandLowSplit), upper), high = X(plot, std::max(value(uMultibandHighSplit), value(uMultibandLowSplit)), upper);
    const std::array<std::pair<float, float>, 3> bands{{{plot.L, low}, {low, high}, {high, plot.R}}};
    const char* names[]{"LOW", "MID", "HIGH"};
    WDL_String label;
    // Actual detector thresholds include the DSP's band offsets.
    for (int b = 0; b < 3; ++b)
    {
      const auto [left, right] = bands[b];
      if (right - left < 6.f) continue;
      const IRECT lane(left + 2.f, plot.T + 24.f, right - 2.f, plot.B - 26.f);
      const double bandThreshold = threshold + SlotMultiband::kOffset[b];
      const float downY = Y(lane, bandThreshold), upY = Y(lane, bandThreshold - SlotMultiband::kUpwardGap);
      g.FillRect(surface, lane);
      if (down) g.FillRect(ampColor.WithOpacity(.10f), IRECT(lane.L, lane.T, lane.R, downY));
      if (up) g.FillRect(cabColor.WithOpacity(.10f), IRECT(lane.L, upY, lane.R, lane.B));
      for (double db : {-12., -24., -36., -48., -60.})
        g.DrawLine(border.WithOpacity(.3f), lane.L, Y(lane, db), lane.R, Y(lane, db));
      if (down) g.DrawLine(ampColor, lane.L, downY, lane.R, downY, nullptr, 1.5f);
      if (up) for (float x = lane.L; x < lane.R; x += 7.f)
        g.DrawLine(cabColor, x, upY, std::min(x + 3.f, lane.R), upY);
      // Input level is measured; the signed gain meter excludes the output trims.
      const float centre = lane.MW(), level = Y(lane, mMeter.bandLevel[b]);
      const float halfWidth = std::min(14.f, lane.W() * .15f);
      g.FillRect(text.WithOpacity(.35f), IRECT(centre - halfWidth, level, centre + halfWidth, lane.B));
      const double gain = mMeter.bandGain[b];
      const auto ink = gain < 0. ? ampColor : cabColor;
      const float moved = Y(lane, mMeter.bandLevel[b] + gain);
      g.DrawLine(ink, centre - halfWidth - 2.f, moved, centre + halfWidth + 2.f, moved, nullptr, 2.f);
      if (lane.W() > 38.f)
      {
        g.DrawText(Text(11.f, text, EAlign::Center), names[b], IRECT(left, plot.T, right, plot.T + 13.f));
        label.SetFormatted(32, "D %.0f / U %.0f", bandThreshold, bandThreshold - SlotMultiband::kUpwardGap);
        g.DrawText(Text(10.f, muted, EAlign::Center), label.Get(), IRECT(left, plot.T + 12.f, right, plot.T + 24.f));
        label.SetFormatted(32, "%s %.1f", gain < -.05 ? "GR" : gain > .05 ? "Lift" : "Gain", std::abs(gain));
        g.DrawText(Text(11.f, ink, EAlign::Center), label.Get(), IRECT(left, plot.B - 24.f, right, plot.B - 11.f));
        const float extent = std::min(lane.W() * .45f, 45.f), zero = lane.MW(), y = plot.B - 5.f;
        g.DrawLine(border, zero - extent, y, zero + extent, y, nullptr, 3.f);
        g.DrawLine(ink, zero, y, zero + extent * static_cast<float>(std::clamp(gain / 18., -1., 1.)), y, nullptr, 3.f);
        g.DrawLine(muted, zero, y - 3.f, zero, y + 3.f);
      }
    }
    // Render the live output spectrum faintly across the 3 band lanes to guide split placement.
    DrawSignalSpectrum(g, IRECT(plot.L, plot.T + 24.f, plot.R, plot.B - 26.f), false);
    for (int split = 0; split < 2; ++split)
    {
      const float x = split ? high : low;
      g.DrawLine(color, x, plot.T, x, plot.B, nullptr, 2.f);
      g.FillCircle(color, x, plot.MH(), 5.f);
      const double hz = value(split ? uMultibandHighSplit : uMultibandLowSplit);
      label.SetFormatted(32, hz >= 1000. ? "%.1fk" : "%.0f Hz", hz >= 1000. ? hz * .001 : hz);
      g.DrawText(Text(10.f, color, EAlign::Near), label.Get(), IRECT(x + 4.f, plot.MH() + 7.f, std::min(x + 58.f, plot.R), plot.MH() + 20.f));
    }
  }
  void DrawOutboardChannel(IGraphics& g, const IRECT& plot, IColor color)
  {
    using namespace grid_ui;
    const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
    const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
    WDL_String caption;
    caption.SetFormatted(96, "GR %.1f dB", mReductionNow);
    PlotTitle(g, plot, color, caption.Get());
    PlotDetail(g, plot, "Left: cut response and output spectrum. Right: detector gain reduction; red lower edge marks reduction beyond 16 dB.");
    const IRECT eq(plot.L, plot.T, plot.L + std::round(plot.W() * .62f), plot.B), reduction(eq.R + 10.f, plot.T, plot.R, plot.B);

    // Cuts: the module's own DSP measured with compression and saturation off, then Mix & Output applied.
    UpdateMeasuredResponse(SlotEffect::OutboardChannel, {value(uStripLowCut), value(uStripHighCut), 0., 25., 0., 0., 100.}, rate);
    const double stripMix = std::clamp(value(uStripMix) * .01, 0., 1.), stripOut = value(uStripOutput);
    const auto stripDb = [&](double x) {
      const double wet = std::pow(10., MeasuredResponse(x) * .05);
      return stripOut + 20. * std::log10(std::max(1.e-6, 1. - stripMix + stripMix * wet));
    };
    const double upper = std::min(20000., .49 * rate);
    PlotGrid(g, eq);
    PlotFrequency(g, eq, 20., upper);
    for (double hz : {100., 1000., 10000.})
      if (hz < upper)
      {
        const float x = eq.L + eq.W() * static_cast<float>(std::log(hz / 20.) / std::log(upper / 20.));
        g.DrawLine(border.WithOpacity(.35f), x, eq.T, x, eq.B);
      }
    DrawSignalSpectrum(g, eq, false);
    const double eqHigh = std::max(6., 6. * std::ceil((stripOut + 3.) / 6.));
    const double eqLow = std::min(-24., eqHigh - 30.);
    PlotCurve(g, eq, stripDb, eqLow, eqHigh, color);
    std::array<float, 129> stripHover{};
    for (int i = 0; i < 129; ++i) stripHover[i] = static_cast<float>(stripDb(i / 128.));
    PlotFrequencyCurve(g, stripHover.data(), 129);

    DrawReductionHistory(g, reduction);
    WDL_String leftFoot; leftFoot.SetFormatted(32, "Cuts %.0f / %+.0f dB", eqLow, eqHigh);
    PlotFooter(g, plot, leftFoot.Get(), "GR 0 - 16 dB");
  }
  // Console EQ: the measured small-signal response over the live output spectrum.
  void DrawConsoleEQ(IGraphics& g, const IRECT& plot, IColor color)
  {
    using namespace grid_ui;
    const auto value = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Value(); };
    const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
    const double upper = std::min(20000., .49 * rate);
    std::array<double, 7> controls{};
    for (int i = 0; i < 7; ++i) controls[i] = value(uConsoleTreble + i);
    UpdateMeasuredResponse(SlotEffect::ConsoleEQ, controls, rate,
                           static_cast<int>(value(uConsoleBassRange)), value(uConsoleBassLowFreq));
    const double outDb = value(uEQOutput);
    std::array<float, 129> curveDb{};
    float range = 12.f;
    for (int i = 0; i < 129; ++i)
    {
      const double db = MeasuredResponse(i / 128.) + outDb;
      curveDb[i] = static_cast<float>(db);
      if (db > -36.) range = std::max(range, std::min(36.f, 6.f * std::ceil(static_cast<float>(std::abs(db)) / 6.f)));
    }
    WDL_String caption;
    caption.Set("Console EQ | measured response");
    PlotTitle(g, plot, color, caption.Get());
    PlotDetail(g, plot, "Measured three-band console EQ + smooth cuts | fill: live output spectrum");
    WDL_String scale; scale.SetFormatted(32, "Curve -%.0f / +%.0f dB", range, range);
    PlotFrequencyAxis(g, plot, upper, scale.Get());
    WDL_String tick;
    tick.SetFormatted(16, "+%.0f", range);
    g.DrawText(Text(11.f, color), tick.Get(), IRECT(plot.L + 2.f, plot.T, plot.L + 40.f, plot.T + 12.f));
    tick.SetFormatted(16, "-%.0f", range);
    g.DrawText(Text(11.f, color), tick.Get(), IRECT(plot.L + 2.f, plot.B - 12.f, plot.L + 40.f, plot.B));
    DrawSignalSpectrum(g, plot);
    PlotCurve(g, plot, [&](double x) { return MeasuredResponse(x) + outDb; }, -range, range, color);
    PlotFrequencyCurve(g, curveDb.data(), 129);
  }
  double MeasuredResponse(double x) const
  {
    const double position = x * (mResponse.size() - 1);
    const size_t i = std::min(mResponse.size() - 2, static_cast<size_t>(position));
    return mResponse[i] + (position - i) * (mResponse[i + 1] - mResponse[i]);
  }
  // Magnitude from a quiet impulse through a private copy of the module's DSP. With
  // Outboard Channel's compression and saturation off, and at Console EQ's quiet-signal
  // level, the strip is linear, so this is the response the controls actually produce.
  void UpdateMeasuredResponse(SlotEffect effect, const std::array<double, 7>& values, double rate,
                              int consoleBassRange = 0, double consoleBassLowFreq = 120.)
  {
    std::array<double, 11> key{static_cast<double>(effect), rate};
    std::copy(values.begin(), values.end(), key.begin() + 2);
    key[9] = static_cast<double>(consoleBassRange);
    key[10] = consoleBassLowFreq;
    if (key == mResponseKey) return;
    mResponseKey = key;
    SlotOutboard strip;
    strip.Reset(rate, effect);
    UtilityControls controls;
    (effect == SlotEffect::ConsoleEQ ? controls.consoleEQ : controls.strip) = values;
    controls.consoleBassRange = consoleBassRange;
    controls.consoleBassLowFreq = consoleBassLowFreq;
    constexpr int length = 4096;
    constexpr double level = 1.e-3;
    std::vector<double> silence(length, 0.), impulse(length, 0.);
    strip.Process(silence.data(), nullptr, length, controls); // Let control smoothing settle first.
    impulse[0] = level;
    strip.Process(impulse.data(), nullptr, length, controls);
    grid_response_fft::MeasureLinearResponse(impulse.data(), length, rate, mResponse, level);
  }
  // Measured level drop, IN minus OUT before a known output trim, hanging from the top of a
  // level history on a GR scale. Unlike a gain estimate it cannot exceed the input above -100 dB.
  void DrawMeasuredDrop(IGraphics& g, const IRECT& area, float range, float trimDB = 0.f)
  {
    const size_t size = mInputHistory.size();
    const float step = area.W() / static_cast<float>(size - 1);
    bool any = false;
    g.PathClear();
    for (size_t i = 0; i < size; ++i)
    {
      const size_t k = (mReductionWrite + i) % size;
      const float drop = 20.f * std::log10(std::max(mInputHistory[k], 1.e-5f) / std::max(mOutputHistory[k], 1.e-5f)) + trimDB;
      if (drop <= 0.f) continue;
      const float x = area.L + step * static_cast<float>(i);
      g.PathRect(IRECT(std::max(area.L, x - .5f * step), area.T,
        std::min(area.R, x + .5f * step), area.T + area.H() * std::min(drop / range, 1.f)));
      any = true;
    }
    if (any) g.PathFill(IPattern(grid_ui::ampColor.WithOpacity(.16f)));
  }
  void DrawCeilingHistory(IGraphics& g, const IRECT& area)
  {
    using namespace grid_ui;
    g.FillRect(surface, area);
    const size_t size = mCeilingHistory.size();
    const float step = area.W() / static_cast<float>(size - 1);
    const auto crossed = [&](size_t i) { return mCeilingHistory[(mReductionWrite + i) % size]; };
    for (size_t i = 0; i < size;)
    {
      if (!crossed(i)) { ++i; continue; }
      const size_t first = i++;
      while (i < size && crossed(i)) ++i;
      const float left = std::max(area.L, area.L + step * (static_cast<float>(first) - .5f));
      const float right = std::min(area.R, area.L + step * (static_cast<float>(i) - .5f));
      g.FillRect(reductionOverflowColor, IRECT(left, area.T, right, area.B));
    }
  }
  // Gain reduction over time, hanging from 0 dB at the top like a console GR meter.
  void DrawReductionHistory(IGraphics& g, const IRECT& area)
  {
    using namespace grid_ui;
    constexpr float range = grid_ui::compressionReductionRange;
    g.DrawRect(border.WithOpacity(.5f), area);
    for (float db : {2.f, 4.f, 8.f, 12.f})
    {
      const float y = area.T + area.H() * db / range;
      g.DrawLine(border.WithOpacity(.4f), area.L, y, area.R, y);
      WDL_String label; label.SetFormatted(8, "-%.0f", db);
      g.DrawText(Text(11.f, muted, EAlign::Far), label.Get(), IRECT(area.R - 26.f, y - 12.f, area.R - 3.f, y));
    }
    g.DrawText(Text(11.f, muted), "GR", IRECT(area.L + 3.f, area.T, area.L + 30.f, area.T + 13.f));
    const auto size = mReductionHistory.size();
    const float step = area.W() / static_cast<float>(size - 1);
    bool hasOverflow = false;
    g.PathClear();
    for (size_t i = 0; i < size; ++i)
    {
      const float reduction = mReductionHistory[(mReductionWrite + i) % size];
      const float y = area.T + area.H() * std::clamp(reduction / range, 0.f, 1.f);
      const float x = area.L + step * static_cast<float>(i);
      g.PathRect(IRECT(std::max(area.L, x - .5f * step), area.T, std::min(area.R, x + .5f * step), y));
      if (reduction > range) hasOverflow = true;
    }
    g.PathFill(IPattern(ampColor.WithOpacity(.3f)));
    g.PathClear();
    for (size_t i = 0; i < size; ++i)
    {
      const float reduction = mReductionHistory[(mReductionWrite + i) % size];
      const float y = area.T + area.H() * std::clamp(reduction / range, 0.f, 1.f);
      const float x = area.L + step * static_cast<float>(i);
      if (i == 0) g.PathMoveTo(x, y);
      else g.PathLineTo(x, y);
    }
    g.PathStroke(IPattern(ampColor), 1.5f);
    if (hasOverflow)
    {
      g.PathClear();
      for (size_t i = 0; i < size; ++i)
      {
        const float reduction = mReductionHistory[(mReductionWrite + i) % size];
        if (reduction <= range) continue;
        const float x = area.L + step * static_cast<float>(i);
        g.PathRect(IRECT(std::max(area.L, x - .5f * step), area.B - 3.f, std::min(area.R, x + .5f * step), area.B));
      }
      g.PathFill(IPattern(reductionOverflowColor));
    }
  }
  // Live output spectrum as a filled area on its own dBFS scale: a different
  // form from the response line. Stale spectra (no window for 0.5 s) are hidden.
  void DrawSignalSpectrum(IGraphics& g, const IRECT& area, bool labels = true)
  {
    using namespace grid_ui;
    if (Now() - mSpectrumTime >= .5) return;
    const auto signalY = [&](float db) {
      return area.B - area.H() * std::clamp((db + 72.f) / 72.f, 0.f, 1.f);
    };
    const float step = area.W() / static_cast<float>(mSpectrum.size() - 1);
    g.PathClear(); g.PathMoveTo(area.L, area.B);
    for (size_t i = 0; i < mSpectrum.size(); ++i)
      g.PathLineTo(area.L + step * i, signalY(mSpectrum[i]));
    g.PathLineTo(area.R, area.B); g.PathClose();
    g.PathFill(IPattern(ampColor.WithOpacity(.2f)));
    g.PathClear(); g.PathMoveTo(area.L, signalY(mSpectrum[0]));
    for (size_t i = 1; i < mSpectrum.size(); ++i)
      g.PathLineTo(area.L + step * i, signalY(mSpectrum[i]));
    g.PathStroke(IPattern(ampColor.WithOpacity(.55f)), 1.f);
    if (!labels) return;
    g.DrawText(Text(11.f, ampColor, EAlign::Far), "0 dBFS", IRECT(area.R - 60.f, area.T, area.R - 2.f, area.T + 12.f));
    g.DrawText(Text(11.f, ampColor, EAlign::Far), "-72", IRECT(area.R - 60.f, area.B - 12.f, area.R - 2.f, area.B));
  }
  void UpdateNamProfile(double upper)
  {
    const auto pathText = PLUG()->GetSlotPath(mSlot);
    const auto library = PLUG()->GetCaptureLibrary();
    auto& toneCache = nam_library::SharedToneCache::Instance();
    if (!pathText.empty()) toneCache.EnsureLoaded(user_paths::ToneMapCacheFile());
    const uint64_t toneGen = toneCache.Generation();
    if (pathText != mNamProfilePath || library.get() != mNamProfileLibrary || toneGen != mNamProfileToneGen)
    {
      mNamProfilePath = pathText;
      mNamProfileLibrary = library.get();
      mNamProfileToneGen = toneGen;
      mNamProfile.reset();
      mNamCharacter.reset();
      mNamProfileHasFreq = false;
      mNamProfileUpper = 0.;
      if (!pathText.empty())
      {
        const auto path = std::filesystem::u8path(pathText);
        std::string hash;
        bool found = false;
        if (library)
        {
          for (const auto& entry : library->captures)
            if (nam_library::SamePath(entry.path, path))
            {
              hash = entry.hash;
              mNamProfile = nam_library::ReadCaptureProfile(*library, entry);
              found = true;
              break;
            }
        }
        if (!found)
        {
          nam_library::Capture entry;
          entry.path = path;
          mNamProfile = nam_library::ReadCaptureProfile(entry);
        }
        if (!mNamProfile)
        {
          if (const auto feat = toneCache.LookupNam(hash, pathText))
            mNamProfile = nam_library::BuildCaptureProfile(*feat);
          else
            nam_library::SharedSingleToneAnalyzer(user_paths::ToneMapCacheFile()).Request(path, hash, nam_library::FileKind::NAM);
        }
        if (mNamProfile) mNamCharacter = nam_library::DeriveCharacter(*mNamProfile);
      }
    }
    if (mNamProfile && mNamProfileUpper != upper)
    {
      mNamProfileUpper = upper;
      mNamProfileHasFreq = false;
      mNamProfileFreq.fill(std::numeric_limits<float>::quiet_NaN());
      std::vector<std::pair<double, double>> pts;
      for (const auto& curve : mNamProfile->response)
      {
        pts.clear();
        for (const auto& p : curve)
          if (p.gainDb && p.input > 0.) pts.emplace_back(std::log(p.input), *p.gainDb);
        if (pts.size() >= 2) break;
      }
      if (pts.size() >= 2)
      {
        const auto sampleAt = [&](double logHz) {
          if (logHz <= pts.front().first) return pts.front().second;
          if (logHz >= pts.back().first) return pts.back().second;
          for (size_t i = 1; i < pts.size(); ++i)
            if (logHz <= pts[i].first)
            {
              const double t = (logHz - pts[i - 1].first) / std::max(1.e-9, pts[i].first - pts[i - 1].first);
              return pts[i - 1].second + t * (pts[i].second - pts[i - 1].second);
            }
          return pts.back().second;
        };
        const double refDb = sampleAt(std::log(1000.));
        const double minLog = pts.front().first, maxLog = pts.back().first;
        for (size_t i = 0; i < mNamProfileFreq.size(); ++i)
        {
          const double hz = 20. * std::pow(upper / 20., static_cast<double>(i) / 384.);
          const double logHz = std::log(hz);
          if (logHz >= minLog && logHz <= maxLog)
            mNamProfileFreq[i] = static_cast<float>(sampleAt(logHz) - refDb);
        }
        mNamProfileHasFreq = true;
      }
    }
  }
  void DrawNAM(IGraphics& g, const IRECT& plot, IColor color)
  {
    using namespace grid_ui;
    const auto eqValue = [&](int p) { return GetDelegate()->GetParam(SlotEQParam(mSlot, p))->Value(); };
    const double rate = PLUG()->GetSampleRate() > 0. ? PLUG()->GetSampleRate() : 48000.;
    const double upper = std::min(20000., .49 * rate);
    UpdateNamProfile(upper);

    const bool hasGain = mNamProfile && std::any_of(mNamProfile->gainSweep.begin(), mNamProfile->gainSweep.end(),
      [](const auto& p) { return p.gainDb.has_value(); });
    const bool hasThd = (mNamCharacter && std::any_of(mNamCharacter->thdPercent.begin(), mNamCharacter->thdPercent.end(),
      [](const auto& v) { return v.has_value(); }))
      || (mNamProfile && std::any_of(mNamProfile->characterSweep.begin(), mNamProfile->characterSweep.end(),
        [](const auto& s) { return s.thdPercent.has_value(); }));
    const bool hasProfileDynamics = hasGain || hasThd;

    const float leftW = hasProfileDynamics ? std::clamp(plot.W() * .40f, plot.H(), 204.f) : plot.H();
    const IRECT leftBox(plot.L, plot.T, plot.L + leftW, plot.B);
    const IRECT eqPlot(leftBox.R + 14.f, plot.T, plot.R, plot.B);
    const double inputKnobDb = GetDelegate()->GetParam(SlotInputParam(mSlot))->Value();
    const auto info = PLUG()->GetSlotModelInfo(mSlot);

    WDL_String title;
    if (hasProfileDynamics || mNamProfileHasFreq)
    {
      if (mNamCharacter && !mNamCharacter->gain.empty())
        title.SetFormatted(80, "Capture (%s) | Drive & EQ", mNamCharacter->gain.c_str());
      else
        title.Set("Capture | Drive & EQ");
    }
    else
      title.Set("Capture | measured IN > OUT");
    PlotTitle(g, plot, color, title.Get());

    WDL_String detail;
    if (hasProfileDynamics || mNamProfileHasFreq)
    {
      if (info.hasInput)
        detail.SetFormatted(120, "Calibrated %.1f dBu | Orange: gain/spectrum | Purple: THD | White: drive | Shaded: profile | Pink: post EQ", info.input);
      else
        detail.Set("Orange: gain & spectrum | Purple: THD | White: live drive | Shaded: profile | Pink: post EQ");
    }
    else if (info.hasInput)
      detail.SetFormatted(96, "Peak levels 0 to -60 dBFS | calibrated %.1f dBu | Pink: post EQ", info.input);
    else
      detail.Set("Peaks 0 / -60 dB | right: spectrum (orange) & post EQ (pink)");
    PlotDetail(g, plot, detail.Get());

    if (hasProfileDynamics)
    {
      const IRECT chart(leftBox.L, leftBox.T, leftBox.R, leftBox.B - 13.f);
      const auto xAt = [&](double dbfs) {
        return chart.L + chart.W() * static_cast<float>(std::clamp((dbfs + 42.) / 42., 0., 1.));
      };
      const auto gainY = [&](double db) {
        return chart.B - chart.H() * static_cast<float>(std::clamp((db + 12.) / 48., 0., 1.));
      };
      const auto thdY = [&](double pct) {
        return chart.B - chart.H() * static_cast<float>(std::clamp(pct / 100., 0., 1.));
      };

      g.DrawRect(border.WithOpacity(.45f), chart);
      // Gridlines: 0 dB gain, +12 dB / 50% THD mid-line, and -30 / -12 dBFS pick anchors.
      g.DrawLine(border.WithOpacity(.45f), chart.L, gainY(0.), chart.R, gainY(0.));
      g.DrawLine(border.WithOpacity(.3f), chart.L, chart.MH(), chart.R, chart.MH());
      for (double lvl : {-30., -12.})
      {
        const float gx = xAt(lvl);
        g.DrawLine(border.WithOpacity(.35f), gx, chart.T, gx, chart.B);
      }

      // Purple THD bars at -42 / -30 / -12 dBFS + smooth sweep line.
      if (hasThd)
      {
        if (mNamCharacter)
        {
          for (size_t i = 0; i < mNamCharacter->thdPercent.size(); ++i)
            if (const auto& thd = mNamCharacter->thdPercent[i])
            {
              const float x = xAt(mNamCharacter->kPickLevels[i]);
              const float barL = std::max(chart.L, x - 4.f), barR = std::min(chart.R, x + 4.f);
              g.FillRect(border.WithOpacity(.16f), IRECT(barL, chart.T, barR, chart.B));
              if (*thd > 0.)
              {
                const float top = std::min(chart.B - 1.f, thdY(*thd));
                g.FillRect(reverbColor.WithOpacity(.30f), IRECT(barL, top, barR, chart.B));
                g.DrawLine(reverbColor.WithOpacity(.85f), barL, top, barR, top, nullptr, 1.3f);
              }
            }
        }
        g.PathClear();
        bool drawing = false, hasCurve = false;
        int thdCount = 0;
        for (const auto& step : mNamProfile->characterSweep) thdCount += step.thdPercent.has_value();
        if (thdCount >= 2)
        {
          for (const auto& step : mNamProfile->characterSweep)
          {
            if (!step.thdPercent) { drawing = false; continue; }
            const float x = xAt(step.inputDbfs), ty = thdY(*step.thdPercent);
            if (drawing) g.PathLineTo(x, ty);
            else g.PathMoveTo(x, ty);
            drawing = hasCurve = true;
          }
          if (hasCurve) g.PathStroke(reverbColor.WithOpacity(.85f), 1.3f);
        }
      }

      // Orange Gain curve (-12 .. +36 dB fixed scale).
      if (hasGain)
      {
        g.PathClear();
        bool drawing = false, hasPoints = false;
        const auto& sweep = mNamProfile->gainSweep;
        for (size_t i = 0; i < sweep.size(); ++i)
        {
          if (!sweep[i].gainDb) { drawing = false; continue; }
          const float x = xAt(sweep[i].input), gy = gainY(*sweep[i].gainDb);
          if (drawing) g.PathLineTo(x, gy);
          else
          {
            g.PathMoveTo(x, gy);
            if (i + 1 == sweep.size() || !sweep[i + 1].gainDb) g.PathLineTo(x + 1.f, gy);
          }
          drawing = hasPoints = true;
        }
        if (hasPoints) g.PathStroke(ampColor, 1.6f);
      }

      // Helper to sample profile curves at the driven input level for live operating dots.
      const auto sampleThd = [&](double dbfs) -> std::optional<double> {
        std::vector<std::pair<double, double>> pts;
        for (const auto& s : mNamProfile->characterSweep)
          if (s.thdPercent) pts.emplace_back(s.inputDbfs, *s.thdPercent);
        if (pts.empty() && mNamCharacter)
          for (size_t i = 0; i < mNamCharacter->thdPercent.size(); ++i)
            if (mNamCharacter->thdPercent[i]) pts.emplace_back(mNamCharacter->kPickLevels[i], *mNamCharacter->thdPercent[i]);
        if (pts.empty()) return std::nullopt;
        if (dbfs <= pts.front().first) return pts.front().second;
        if (dbfs >= pts.back().first) return pts.back().second;
        for (size_t i = 1; i < pts.size(); ++i)
          if (dbfs <= pts[i].first)
          {
            const double t = (dbfs - pts[i - 1].first) / std::max(1.e-9, pts[i].first - pts[i - 1].first);
            return pts[i - 1].second + t * (pts[i].second - pts[i - 1].second);
          }
        return pts.back().second;
      };
      const auto sampleGain = [&](double dbfs) -> std::optional<double> {
        std::vector<std::pair<double, double>> pts;
        for (const auto& p : mNamProfile->gainSweep)
          if (p.gainDb) pts.emplace_back(p.input, *p.gainDb);
        if (pts.empty()) return std::nullopt;
        if (dbfs < pts.front().first || dbfs > pts.back().first) return std::nullopt;
        for (size_t i = 1; i < pts.size(); ++i)
          if (dbfs <= pts[i].first)
          {
            const double t = (dbfs - pts[i - 1].first) / std::max(1.e-9, pts[i].first - pts[i - 1].first);
            return pts[i - 1].second + t * (pts[i].second - pts[i - 1].second);
          }
        return pts.front().second;
      };

      // Recent playing range (20th..95th percentile of active pre-slot peaks shifted by Input knob).
      std::array<float, 120> active{};
      size_t activeCount = 0;
      for (float v : mInputHistory)
        if (v > 2.e-4f) active[activeCount++] = 20.f * std::log10(v) + static_cast<float>(inputKnobDb);
      if (activeCount >= 3)
      {
        std::sort(active.begin(), active.begin() + activeCount);
        const float loDb = active[activeCount / 5];
        const float hiDb = active[(activeCount * 19) / 20];
        const float bx1 = xAt(loDb), bx2 = std::max(bx1 + 2.f, xAt(hiDb));
        g.FillRect(accent.WithOpacity(.12f), IRECT(bx1, chart.T, bx2, chart.B));
      }

      // Live driven input cursor (or faint -18 dBFS + Input reference tick while silent).
      const bool liveActive = mMeter.input > 2.e-4f;
      const double cursorDb = liveActive
        ? 20. * std::log10(std::max(mMeter.input, 1.e-6f)) + inputKnobDb
        : -18. + inputKnobDb;
      const float cx = xAt(cursorDb);
      const bool overZero = liveActive && cursorDb > 0.;
      const IColor cursorInk = overZero ? reductionOverflowColor : accent;
      if (liveActive)
      {
        g.DrawLine(cursorInk.WithOpacity(.85f), cx, chart.T, cx, chart.B, nullptr, 1.3f);
        if (const auto thd = sampleThd(cursorDb))
        {
          const float ty = thdY(*thd);
          g.FillCircle(cursorInk, cx, ty, 3.8f);
          g.FillCircle(reverbColor, cx, ty, 2.2f);
        }
        if (const auto gain = sampleGain(cursorDb))
        {
          const float gy = gainY(*gain);
          g.FillCircle(cursorInk, cx, gy, 3.8f);
          g.FillCircle(ampColor, cx, gy, 2.2f);
        }
      }
      else
      {
        for (float y = chart.T; y < chart.B; y += 6.f)
          g.DrawLine(accent.WithOpacity(.38f), cx, y, cx, std::min(y + 3.f, chart.B), nullptr, 1.f);
        if (const auto thd = sampleThd(cursorDb))
          g.FillCircle(accent.WithOpacity(.55f), cx, thdY(*thd), 2.5f);
      }

      // Scale cues inside corners and -42..-0 dBFS axis ticks underneath.
      g.DrawText(Text(10.f, ampColor.WithOpacity(.85f)), "36 dB", IRECT(chart.L + 3.f, chart.T + 1.f, chart.L + 42.f, chart.T + 12.f));
      g.DrawText(Text(10.f, muted.WithOpacity(.7f)), "0", IRECT(chart.L + 3.f, gainY(0.) - 11.f, chart.L + 18.f, gainY(0.)));
      if (hasThd)
        g.DrawText(Text(10.f, reverbColor.WithOpacity(.85f), EAlign::Far), "100% THD",
                   IRECT(chart.L, chart.T + 1.f, chart.R - 3.f, chart.T + 12.f));
      const auto tickStyle = Text(10.f, muted.WithOpacity(.85f));
      g.DrawText(tickStyle.WithAlign(EAlign::Near), "-42", IRECT(chart.L, chart.B + 1.f, chart.L + 26.f, leftBox.B));
      g.DrawText(tickStyle.WithAlign(EAlign::Center), "-30", IRECT(xAt(-30.) - 14.f, chart.B + 1.f, xAt(-30.) + 14.f, leftBox.B));
      g.DrawText(tickStyle.WithAlign(EAlign::Center), "-12", IRECT(xAt(-12.) - 14.f, chart.B + 1.f, xAt(-12.) + 14.f, leftBox.B));
      g.DrawText(tickStyle.WithAlign(EAlign::Far), "0 dBFS", IRECT(chart.R - 42.f, chart.B + 1.f, chart.R, leftBox.B));
    }
    else
      DrawTransferScatter(g, leftBox, color, -60.f);

    // Right panel: Shaded NAM profile backdrop + live output spectrum (orange) + Post-EQ (pink).
    const IRECT eqChart(eqPlot.L, eqPlot.T, eqPlot.R, hasProfileDynamics ? eqPlot.B - 13.f : eqPlot.B);
    const std::array<double, 6> namEqKey{rate, eqValue(0), eqValue(1), eqValue(2), eqValue(3), eqValue(4)};
    if (namEqKey != mNamEQKey)
    {
      mNamEQKey = namEqKey;
      EQControls eq; eq.bass = namEqKey[1]; eq.mid = namEqKey[2]; eq.treble = namEqKey[3];
      eq.highPass = namEqKey[4]; eq.lowPass = namEqKey[5]; eq.presence = 0.;
      const grid_eq_response::Response tone(rate, SlotEffect::ToneEQ, eq, {});
      const grid_eq_response::Response cuts(rate, SlotEffect::CutEQ, eq, {});
      for (size_t i = 0; i < mNamEQCurve.size(); ++i)
      {
        const double hz = 20. * std::pow(upper / 20., static_cast<double>(i) / 384.);
        mNamEQCurve[i] = static_cast<float>(20. * std::log10(std::max(1.e-9, tone.Magnitude(hz) * cuts.Magnitude(hz))));
      }
    }
    PlotFrequency(g, eqChart, 20., upper);
    PlotGrid(g, eqChart);
    for (const auto& [hz, label] : std::array<std::pair<double, const char*>, 3>{{{100., "100"}, {1000., "1k"}, {10000., "10k Hz"}}})
      if (hz < upper)
      {
        const float gx = eqChart.L + eqChart.W() * static_cast<float>(std::log(hz / 20.) / std::log(upper / 20.));
        g.DrawLine(border.WithOpacity(.35f), gx, eqChart.T, gx, eqChart.B);
        if (hasProfileDynamics)
        {
          IRECT box(gx - 18.f, eqChart.B + 1.f, gx + 18.f, eqPlot.B);
          auto align = EAlign::Center;
          if (box.R > eqChart.R) { box.R = eqChart.R; align = EAlign::Far; }
          g.DrawText(Text(10.f, muted.WithOpacity(.85f), align), label, box);
        }
      }
    float eqRange = 12.f;
    for (float db : mNamEQCurve)
      if (db > -36.f) eqRange = std::max(eqRange, std::min(36.f, 6.f * std::ceil(std::abs(db) / 6.f)));

    // Subtle shaded NAM profile frequency backdrop (normalized to 0 dB at 1 kHz, neutral white tint).
    if (mNamProfileHasFreq)
    {
      const auto xAtIdx = [&](size_t idx) {
        return eqChart.L + eqChart.W() * static_cast<float>(idx) / 384.f;
      };
      const auto yAtDb = [&](float db) {
        return eqChart.B - eqChart.H() * static_cast<float>(std::clamp((db + eqRange) / (2.f * eqRange), 0.f, 1.f));
      };
      size_t i = 0;
      while (i < mNamProfileFreq.size())
      {
        while (i < mNamProfileFreq.size() && !std::isfinite(mNamProfileFreq[i])) ++i;
        if (i >= mNamProfileFreq.size()) break;
        const size_t segStart = i;
        while (i < mNamProfileFreq.size() && std::isfinite(mNamProfileFreq[i])) ++i;
        const size_t segEnd = i - 1;
        if (segEnd > segStart)
        {
          g.PathClear();
          g.PathMoveTo(xAtIdx(segStart), eqChart.B);
          for (size_t k = segStart; k <= segEnd; ++k)
            g.PathLineTo(xAtIdx(k), yAtDb(mNamProfileFreq[k]));
          g.PathLineTo(xAtIdx(segEnd), eqChart.B);
          g.PathClose();
          g.PathFill(IPattern(accent.WithOpacity(.09f)));

          g.PathClear();
          g.PathMoveTo(xAtIdx(segStart), yAtDb(mNamProfileFreq[segStart]));
          for (size_t k = segStart + 1; k <= segEnd; ++k)
            g.PathLineTo(xAtIdx(k), yAtDb(mNamProfileFreq[k]));
          g.PathStroke(IPattern(accent.WithOpacity(.20f)), 1.f);
        }
      }
    }

    DrawSignalSpectrum(g, eqChart);

    // Distinct pink Post-EQ curve (matches EQ modules, clearly separated from orange spectrum).
    PlotCurve(g, eqChart, [&](double x) {
      return static_cast<double>(mNamEQCurve[static_cast<size_t>(std::lround(x * 384.))]);
    }, -eqRange, eqRange, eqColor, 1.8f);
    PlotFrequencyCurve(g, mNamEQCurve.data(), std::min<size_t>(384, mNamEQCurve.size()));

    WDL_String topTick, botTick;
    topTick.SetFormatted(12, "+%.0f", eqRange);
    botTick.SetFormatted(12, "-%.0f", eqRange);
    g.DrawText(Text(10.f, eqColor.WithOpacity(.85f)), topTick.Get(), IRECT(eqChart.L + 2.f, eqChart.T, eqChart.L + 30.f, eqChart.T + 12.f));
    g.DrawText(Text(10.f, eqColor.WithOpacity(.85f)), botTick.Get(), IRECT(eqChart.L + 2.f, eqChart.B - 12.f, eqChart.L + 30.f, eqChart.B));

    WDL_String leftFoot, eqFoot;
    if (hasProfileDynamics) leftFoot.SetFormatted(48, "-42..0 dBFS | Input %+.1f dB", inputKnobDb);
    else leftFoot.Set("Faint = older | diagonal = unity");
    eqFoot.SetFormatted(32, "Post EQ +/-%.0f dB", eqRange);
    PlotFooter(g, plot, leftFoot.Get(), eqFoot.Get());
  }
  // Measured IN vs OUT peaks as a cloud: the module's real level transfer
  // emerges from playing. Newer points are brighter; the diagonal is unity.
  void DrawTransferScatter(IGraphics& g, const IRECT& area, IColor color, float floorDB)
  {
    using namespace grid_ui;
    g.DrawRect(border.WithOpacity(.5f), area);
    g.DrawLine(border.WithOpacity(.6f), area.L, area.B, area.R, area.T);
    const auto position = [&](float db) { return std::clamp(1.f - db / floorDB, 0.f, 1.f); };
    for (size_t i = 0; i < mInputHistory.size(); ++i)
    {
      const size_t index = (mReductionWrite + i) % mInputHistory.size();
      const float in = 20.f * std::log10(std::max(mInputHistory[index], 1.e-6f));
      const float out = 20.f * std::log10(std::max(mOutputHistory[index], 1.e-6f));
      if (in <= floorDB) continue;
      const float age = static_cast<float>(i) / static_cast<float>(mInputHistory.size() - 1);
      g.FillCircle(color.WithOpacity(.15f + .85f * age), area.L + area.W() * position(in), area.B - area.H() * position(out), 1.6f);
    }
    g.DrawText(Text(11.f, muted, EAlign::Far), "IN", IRECT(area.R - 22.f, area.B - 13.f, area.R - 2.f, area.B));
    g.DrawText(Text(11.f, muted), "OUT", IRECT(area.L + 2.f, area.T, area.L + 32.f, area.T + 13.f));
  }
  void UpdateIRResponse()
  {
    // IRs with identical magnitudes can have different phase and cancel differently.
    mIRPreview = PLUG()->GetSlotIRPreview(mSlot, &mIRPreviewRevision);
    mIRResponse = mIRPreview.response;
    mIRUpper = mIRPreview.upper;
    mIRSeconds = mIRPreview.seconds;
    mIRLong = mIRPreview.longIR;
    mIRResponseValid = mIRPreview.valid;
  }
  // Wah's Auto button: one click wires Env 1 to the selected slot's Position. The matrix row is
  // ordinary saved state, so the assignment survives rig presets and scenes and can be edited or
  // cleared on the Modulation page like any other row.
  void AssignAutoWah()
  {
    // Matrix destinations store the slot-control index, not the module control index.
    const int position = parameter_layout::SlotControlIndex(uWahPosition);
    if (PLUG()->AddModulation(grid_performance::SourceEnv1, static_cast<int>(mSlot), position) < 0)
      grid_ui::ShowNotice(GetUI(), "Modulation",
                          "All eight modulation rows are in use. Clear a row on the Modulation page.");
  }
  void Refresh()
  {
    if (!mModelButton)
      return;
    const auto path = PLUG()->GetSlotPath(mSlot);
    const auto pathB = PLUG()->GetSlotIR2Path(mSlot);
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    if (effect != mPlotEffect || path != mPlotPath || pathB != mPlotPathB)
    {
      mDelayPage = 0;
      mPlotEffect = effect; mPlotPath = path; mPlotPathB = pathB; mInputHistory = {}; mOutputHistory = {}; mCleanHistory = {}; mReductionHistory = {};
      mCeilingHistory = {}; mLoFiHistory = {}; mSpectrumTime = 0.; mLevels.Clear();
      mReductionWrite = 0; mReductionNow = 0.f;
    }
    const bool nam = effect == SlotEffect::NAM;
    const bool gate = effect == SlotEffect::NoiseGate;
    const bool compressor = effect == SlotEffect::SmoothComp || effect == SlotEffect::PunchComp || effect == SlotEffect::OptoComp;
    const bool ir = effect == SlotEffect::CabinetIR;
    if (!ir) mEditIRB = false;
    mPresetLabelDirty = true;
    mTooltipDirty = true;
    const bool selected = PLUG()->GetSelectedSlot() == mSlot;
    LayoutHeader(*GetUI(), false);
    mEditor->Hide(!selected || PLUG()->IsTunerActive() || PLUG()->IsRoutingOpen() || PLUG()->IsSignalMonitorOpen());
    mPatternTapHandles->Show(!mEditor->IsHidden() && effect == SlotEffect::PatternDelay && PLUG()->GetShowVisualizations());
    if (mPlotDragHandles)
      mPlotDragHandles->Show(!mEditor->IsHidden() && effect != SlotEffect::PatternDelay && effect != SlotEffect::Multiband && PLUG()->GetShowVisualizations());
    if (selected)
    {
      const bool empty = nam && path.empty();
      mEnabled->Hide(empty);
      for (auto* button : mStepButtons) button->Hide(empty || ir);
      mPresetButton->Hide(empty || !HasModulePresets(effect));
      if (mStarButton)
      {
        const auto starKey = PLUG()->GetSlotStarKey(mSlot, mEditIRB);
        const bool showStar = !empty && !starKey.empty();
        mStarButton->Hide(!showStar);
        if (showStar) mStarButton->SetLevel(PLUG()->GetLibraryStar(starKey));
      }
      LoadUserPresets(false);
      mBrowserButton->Hide(false);
      mBrowserButton->SetTooltip(ir ? (mEditIRB ? "Browse files for IR B." : "Browse files for IR A.")
                                    : "Browse this module's category or file folder. The current item is selected.");
      mQualityButton->Hide(!PLUG()->CanToggleSlotQuality(mSlot));
      mQualityButton->SetLabelStr(GetDelegate()->GetParam(SlotFullParam(mSlot))->Bool() ? "Quality: A2" : "Quality: A2 Lite");
      mAutoWah->Hide(effect != SlotEffect::Wah);
      mDelayPageButton->Hide(effect_presentation::DetailPages(effect) < 2);
      mDelayPageButton->SetLabelStr(effect_presentation::PageLabel(effect, mDelayPage));
      for (int side = 0; side < 2; ++side)
      {
        auto* button = mIRSides[side];
        button->Hide(!ir);
        if (!ir) continue;
        const auto& file = side ? pathB : path;
        const bool loaded = side ? PLUG()->IsSlotIR2Loaded(mSlot) : PLUG()->IsSlotIR1Loaded(mSlot);
        using Status = grid_ui::IRSideButton::Status;
        button->SetSideState(mEditIRB == (side == 1), loaded ? Status::Loaded : file.empty() ? Status::Empty : Status::Missing);
        const auto tip = std::string(side ? "IR B: " : "IR A: ") + (file.empty() ? "Empty" : file)
          + (!loaded && !file.empty() ? " (missing)" : "") + ". Click to select for browsing. Right-click for file actions.";
        button->SetTooltip(tip.c_str());
      }
      for (auto* knob : mNAMKnobs)
        knob->Hide(!nam || path.empty());
      for (int i = 0; i < 6; ++i)
        mFXKnobs[i]->Hide(i < 3 ? !gate : !compressor);
      mBandHandles->Hide(effect != SlotEffect::Multiband);
      for (int i = 0; i < 7; ++i)
        mEQKnobs[i]->Hide(i < 3   ? (effect != SlotEffect::ToneEQ && !(nam && !path.empty()))
                          : i < 6 ? effect != SlotEffect::CutEQ
                                  : !ir);
      const auto flag = [&](int p) { return GetDelegate()->GetParam(SlotUtilityParam(mSlot, p))->Bool(); };
      const bool sync = flag(uTempoSync), notch = flag(uEQMode), vibrato = flag(uVibeMode), shelf = flag(uParamLowMode);
      const bool dualIRActive = ir && PLUG()->IsSlotIR1Loaded(mSlot) && PLUG()->IsSlotIR2Loaded(mSlot);
      const int activeMode = IsExpandedDelay(effect)
        ? GetDelegate()->GetParam(SlotUtilityParam(mSlot, ExpandedDelayModeControl(effect)))->Int()
        : effect == SlotEffect::ConsoleEQ
          ? GetDelegate()->GetParam(SlotUtilityParam(mSlot, uConsoleBassRange))->Int()
          : -1;
      for (int i = 0; i < kUtilityControls; ++i)
      {
        const bool onPage = effect_presentation::HeaderControl(i) || effect_presentation::ReplacedControl(effect, i) >= 0
                         || effect_presentation::DetailPage(effect, i) == mDelayPage;
        const bool visible = effect_presentation::Visible(effect, i, sync, notch, vibrato, shelf)
                          && !effect_presentation::DisplayControl(i) && onPage
                          && effect_presentation::ModeVisible(effect, i, activeMode);
        const bool dimmed = effect_presentation::DimmedControl(effect, i, dualIRActive);
        if (auto* knob = dynamic_cast<grid_ui::Knob*>(mUtilityKnobs[i])) knob->SetDimmed(dimmed);
        else if (auto* toggle = dynamic_cast<grid_ui::Toggle*>(mUtilityKnobs[i])) toggle->SetDimmed(dimmed);
        mUtilityKnobs[i]->Hide(!visible || (nam && path.empty()));
        if (!visible) continue;
        const int mode = GetDelegate()->GetParam(SlotUtilityParam(mSlot, effect == SlotEffect::PedalDrive ? uPedalStyle
                                                                        : effect == SlotEffect::GraphicEQ ? uGraphicVoicing
                                                                        : effect == SlotEffect::Granulator ? uGranulatorMode : i))->Int();
        const auto tooltip = effect_presentation::ControlTooltip(effect, i, mode, dimmed);
        mUtilityKnobs[i]->SetTooltip(tooltip.c_str());
        const auto setBounds = [](IControl* control, const IRECT& bounds) {
          if (control->GetRECT() != bounds || control->GetTargetRECT() != bounds)
            control->SetTargetAndDrawRECTs(bounds);
        };
        if (effect_presentation::HeaderControl(i))
          setBounds(mUtilityKnobs[i], grid_ui::HeaderControlBounds(effect, i));
        else
          setBounds(mUtilityKnobs[i], grid_ui::ControlBounds(effect_presentation::EditorPosition(effect, i), effect_presentation::Dials(effect)));
        if (auto* knob = dynamic_cast<grid_ui::Knob*>(mUtilityKnobs[i]))
          if (std::strcmp(knob->GetLabelStr(), effect_presentation::Label(effect, i, mode)) != 0)
            knob->SetLabelStr(effect_presentation::Label(effect, i, mode));
      }
      const auto setEQBounds = [](IControl* control, const IRECT& bounds) {
        if (control->GetRECT() != bounds || control->GetTargetRECT() != bounds)
          control->SetTargetAndDrawRECTs(bounds);
      };
      if (effect == SlotEffect::ParametricEQ)
      {
        mEQKnobs[3]->Hide(false);
        mEQKnobs[4]->Hide(false);
        setEQBounds(mEQKnobs[3], grid_ui::ControlBounds(4, effect_presentation::Dials(effect)));
        setEQBounds(mEQKnobs[4], grid_ui::ControlBounds(6, effect_presentation::Dials(effect)));
      }
      else
      {
        setEQBounds(mEQKnobs[3], grid_ui::ControlBounds(0));
        setEQBounds(mEQKnobs[4], grid_ui::ControlBounds(1));
      }
      static_cast<grid_ui::Knob*>(mEQKnobs[3])->SetLabelStr(effect == SlotEffect::ParametricEQ && shelf ? "Low shelf" : "Low cut");
      if (nam && !path.empty())
      {
        mEQKnobs[3]->Hide(false);
        mEQKnobs[4]->Hide(false);
        setEQBounds(mEQKnobs[3], grid_ui::ControlBounds(5));
        setEQBounds(mEQKnobs[4], grid_ui::ControlBounds(6));
      }
      if (effect == SlotEffect::Boost || effect == SlotEffect::TubeBoost)
      {
        mEQKnobs[3]->Hide(false);
        setEQBounds(mEQKnobs[3], grid_ui::ControlBounds(2));
      }
      for (int i = 0; i < 3; ++i)
        setEQBounds(mEQKnobs[i], grid_ui::ControlBounds(nam ? i + 1 : i));
    }
    const auto& displayedPath = ir && mEditIRB ? pathB : path;
    std::string moduleLabel;
    if (displayedPath.empty())
      moduleLabel = ir ? (mEditIRB ? "+ Load IR B" : "+ Load IR A") : nam ? "+ Add module" : SlotEffectDisplayName(effect);
    else
    {
      moduleLabel = nam_library::PathText(std::filesystem::u8path(displayedPath).stem());
      if (ir && !(mEditIRB ? PLUG()->IsSlotIR2Loaded(mSlot) : PLUG()->IsSlotIR1Loaded(mSlot))) moduleLabel += " (missing)";
    }
    mModelButton->SetLabelStr(moduleLabel.c_str());
    mModelButton->SetModeStr(ir ? "" : grid_ui::SlotModeName(*PLUG(), static_cast<int>(mSlot)).c_str());
    mModelButton->SetDirty(false);
    SetTooltip(path.empty() ? "Click to browse modules. Right-click for Clear / Copy / Move / Swap."
                            : path.c_str());
    if (mEditor && selected)
    {
      UpdateModuleTooltip(*GetUI());
      mTooltipDirty = false;
      mEditor->SetDirty(false);
    }
    SetDirty(false);
  }
  void Load(const std::string& path)
  {
    auto extension = nam_library::PathText(std::filesystem::u8path(path).extension());
    for (auto& ch : extension)
      ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    const bool ir = extension == ".wav";
    ShowError(ir ? PLUG()->LoadSlotIR(mSlot, path.c_str()) : PLUG()->LoadSlot(mSlot, path.c_str()));
    Refresh();
  }
  void ShowError(const std::string& error)
  {
    if (!error.empty())
      GetUI()->ShowMessageBox(error.c_str(), "Slot operation failed", kMB_OK);
  }
  // Every built-in module can hold user presets; captures and IRs are files themselves.
  static bool HasModulePresets(SlotEffect effect) { return module_presets::Supported(effect); }
  // Re-reads the user presets when the module changes, or always when forced (menu, save).
  void LoadUserPresets(bool force)
  {
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    if (!force && mUserPresetsLoaded && effect == mUserPresetsEffect) return;
    mUserPresets = HasModulePresets(effect) ? PLUG()->GetUserModulePresets(effect, &mUnreadablePresets)
                                            : std::vector<module_presets::UserPreset>{};
    mUserPresetsEffect = effect;
    mUserPresetsLoaded = true;
    mPresetLabelDirty = true;
  }
  // The factory or user preset the current controls equal, or empty.
  std::string MatchingPresetName(SlotEffect effect)
  {
    const auto values = PLUG()->GetSlotValues(mSlot);
    if (const int factory = module_presets::Matching(effect, values); factory >= 0) return module_presets::For(effect)[factory].name;
    const auto profile = PLUG()->GetNoiseProfile(mSlot);
    if (mUserPresetsEffect == effect)
      for (const auto& preset : mUserPresets)
        if (module_presets::MatchesUser(effect, preset, values, profile)) return preset.name;
    return {};
  }
  // Factory presets, then a divider and the player's presets, then saving. Factory presets
  // are read-only: Save current as... writes a new user preset.
  void ShowPresetMenu()
  {
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    if (!HasModulePresets(effect)) return;
    LoadUserPresets(true);
    const auto presets = module_presets::For(effect);
    const auto values = PLUG()->GetSlotValues(mSlot);
    const int factory = module_presets::Matching(effect, values);
    mMenu.Clear();
    for (size_t i = 0; i < presets.size(); ++i)
      mMenu.AddItem(new IPopupMenu::Item(presets[i].name, static_cast<int>(i) == factory ? IPopupMenu::Item::kChecked : 0,
                                         kPresetTag - static_cast<int>(i)));
    if (!mUserPresets.empty() && mMenu.NItems()) mMenu.AddSeparator();
    bool matched = factory >= 0;
    const auto profile = PLUG()->GetNoiseProfile(mSlot);
    for (size_t i = 0; i < mUserPresets.size() && i < kMaximumUserPresets; ++i)
    {
      const bool checked = !matched && module_presets::MatchesUser(effect, mUserPresets[i], values, profile);
      matched |= checked;
      mMenu.AddItem(new IPopupMenu::Item(mUserPresets[i].name.c_str(), checked ? IPopupMenu::Item::kChecked : 0,
                                         kUserPresetTag - static_cast<int>(i)));
    }
    if (mUnreadablePresets > 0)
    {
      const auto note = std::to_string(mUnreadablePresets) + (mUnreadablePresets == 1 ? " preset file" : " preset files")
                        + " could not be read";
      mMenu.AddItem(new IPopupMenu::Item(note.c_str(), IPopupMenu::Item::kDisabled, -1));
    }
    if (mMenu.NItems()) mMenu.AddSeparator();
    const bool folder = !PLUG()->GetModulePresetFolder(effect).empty();
    mMenu.AddItem(new IPopupMenu::Item(folder ? "Save current as..." : "Save current as... (add a preset folder in Settings)",
                                       folder ? 0 : IPopupMenu::Item::kDisabled, kSavePresetTag));
    mMenu.AddItem(new IPopupMenu::Item("Show presets folder", folder ? 0 : IPopupMenu::Item::kDisabled, kShowPresetsTag));
    GetUI()->CreatePopupMenu(*this, mMenu, mPresetButton->GetRECT());
  }
  void SaveUserPreset()
  {
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    const auto folder = PLUG()->GetModulePresetFolder(effect);
    if (folder.empty()) return;
    mSavePresetEffect = effect;
    mSavePresetFolder = folder;
    const auto suggested = MatchingPresetName(effect);
    const auto name = suggested.empty() ? std::string("My ") + module_presets::Utf8(folder.filename()) : suggested;
    GetUI()->GetControlWithTag(kCtrlTagModulePresetName)->As<NAMModulePresetNameControl>()->Open(*this, name.c_str());
  }
  void OnTextEntryCompletion(const char* name, int) override
  {
    if (auto* prompt = GetUI()->GetControlWithTag(kCtrlTagModulePresetName))
      prompt->As<NAMModulePresetNameControl>()->Close();
    if (!name || !*name || PLUG()->GetSlotEffect(mSlot) != mSavePresetEffect) return;
    try
    {
      const auto path = module_presets::NamedUserFile(mSavePresetFolder, name);
      if (std::filesystem::exists(path))
      {
        const auto message = "Replace the saved preset \"" + module_presets::Utf8(path.stem()) + "\"?";
        if (GetUI()->ShowMessageBox(message.c_str(), "Replace module preset", kMB_YESNO) != kYES) return;
      }
      if (const auto failure = PLUG()->SaveUserModulePreset(mSlot, path); !failure.empty())
        grid_ui::ShowNotice(GetUI(), "Cannot save the module preset", failure.c_str());
      else
      {
        LoadUserPresets(true); // Read the module folder immediately; no library scan is needed.
        Refresh();
      }
    }
    catch (const std::exception& error)
    {
      grid_ui::ShowNotice(GetUI(), "Cannot save the module preset", error.what());
    }
  }
  void ShowEditMenu()
  {
    mMenu.Clear();
    mMenu.AddItem(new IPopupMenu::Item("Clear slot", 0, -11));
    mMenu.AddSeparator();
    for (int mode = 0; mode < 3; ++mode)
    {
      auto* destinations = new IPopupMenu;
      for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
        if (slot != mSlot)
        {
          auto label = GridSlotName(slot) + ": ";
          const auto path = PLUG()->GetSlotPath(slot);
          label += path.empty() ? PLUG()->IsSlotLoaded(slot) ? SlotEffectDisplayName(PLUG()->GetSlotEffect(slot)) : "Empty"
                                : nam_library::PathText(std::filesystem::u8path(path).stem());
          destinations->AddItem(new IPopupMenu::Item(label.c_str(), 0, -1000 - mode * 16 - static_cast<int>(slot)));
        }
      mMenu.AddItem(mode == 0 ? "Copy to (replace)" : mode == 1 ? "Move to (replace)" : "Swap with", destinations);
    }
    GetUI()->CreatePopupMenu(*this, mMenu, mCardBounds);
  }
  void ShowMenu()
  {
    mMenuLibrary = PLUG()->GetCaptureLibrary();
    nam_library::FillModuleMenu(mMenu, *mMenuLibrary, PLUG()->GetCaptureFilter(), PLUG()->GetSlotPath(mSlot),
                                PLUG()->GetSlotEffect(mSlot), PLUG()->CanToggleSlotQuality(mSlot),
                                GetDelegate()->GetParam(SlotFullParam(mSlot))->Value() < .5,
                                PLUG()->IsLibraryScanning());
    GetUI()->CreatePopupMenu(*this, mMenu, mCardBounds);
  }
  void OpenBrowser()
  {
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    PLUG()->OpenLibraryBrowser(nam_library::BrowserContext::Cell,
      effect == SlotEffect::CabinetIR ? nam_library::FileKind::IR
      : effect == SlotEffect::NAM && !PLUG()->GetSlotPath(mSlot).empty() ? nam_library::FileKind::NAM
      : nam_library::FileKind::Module, mSlot, effect == SlotEffect::CabinetIR && mEditIRB);
  }
  bool LongIR()
  {
    return GetDelegate()->GetParam(SlotUtilityParam(mSlot, uIRLength))->Bool();
  }
  void ShowIRMenu(bool sideB)
  {
    mIRMenuB = sideB;
    mMenu.Clear();
    mMenu.AddItem(new IPopupMenu::Item(sideB ? "Browse IR B..." : "Browse IR A...", 0, kBrowseIRSideTag));
    mMenu.AddItem(new IPopupMenu::Item(sideB ? "Open IR B file..." : "Open IR A file...", 0, kOpenIRSideFileTag));
    if (!(sideB ? PLUG()->GetSlotIR2Path(mSlot) : PLUG()->GetSlotPath(mSlot)).empty())
    {
      mMenu.AddSeparator();
      mMenu.AddItem(new IPopupMenu::Item(sideB ? "Clear IR B" : "Clear IR A", 0, kClearIRSideTag));
    }
    GetUI()->CreatePopupMenu(*this, mMenu, mIRSides[sideB]->GetRECT());
  }
  void Step(int direction)
  {
    const auto effect = PLUG()->GetSlotEffect(mSlot);
    if (effect == SlotEffect::CabinetIR) return;
    if (effect != SlotEffect::NAM)
    {
      PLUG()->SetSlotEffect(mSlot, nam_library::StepModule(effect, direction));
      Refresh(); return;
    }
    const auto path = std::filesystem::u8path(PLUG()->GetSlotPath(mSlot));
    if (path.empty()) return;
    const auto files = nam_library::SiblingFiles(path, false, PLUG()->GetLibraryFolders(nam_library::FileKind::NAM));
    if (files.empty()) return;
    const auto found = std::find(files.begin(), files.end(), path);
    const int current = found == files.end() ? -1 : static_cast<int>(found - files.begin());
    const int count = static_cast<int>(files.size());
    const int next = current < 0 ? (direction > 0 ? 0 : count - 1) : (current + direction + count) % count;
    Load(nam_library::PathText(files[next]));
  }
  bool Occupied(size_t slot)
  { return PLUG()->GetSlotEffect(slot) != SlotEffect::NAM || !PLUG()->GetSlotPath(slot).empty(); }
  // Drag conventions follow DAW devices: plain drag swaps (or moves into an empty tile),
  // Shift replaces the target, Alt/Option duplicates (Ctrl/Cmd also, as in Ableton and Reaper).
  static SlotEditMode DropMode(const IMouseMod& mod, bool occupied)
  { return mod.A || mod.C ? SlotEditMode::Copy : mod.S || !occupied ? SlotEditMode::Move : SlotEditMode::Swap; }
  void UpdateDrop(float x, float y, const IMouseMod& mod)
  {
    Drop drop{GetUI(), static_cast<int>(mSlot)};
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
      if (slot != mSlot && GetUI()->GetControlWithTag(kCtrlTagGridSlotBase + static_cast<int>(slot))->IsHit(x, y))
      {
        drop.target = static_cast<int>(slot);
        drop.occupied = Occupied(slot);
        drop.mode = DropMode(mod, drop.occupied);
      }
    if (drop.target != sDrop.target || drop.mode != sDrop.mode || drop.source != sDrop.source) { sDrop = drop; DirtySlots(); }
  }
  void DirtySlots()
  {
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
      GetUI()->GetControlWithTag(kCtrlTagGridSlotBase + static_cast<int>(slot))->SetDirty(false);
  }
  void DrawDrop(IGraphics& g)
  {
    using namespace grid_ui;
    if (sDrop.ui != GetUI()) return;
    if (sDrop.source == static_cast<int>(mSlot))
      g.FillRoundRect(background.WithOpacity(.55f), mCardBounds, 4.f);
    if (sDrop.target != static_cast<int>(mSlot)) return;
    g.FillRoundRect(background.WithOpacity(.75f), mCardBounds, 4.f);
    g.DrawRoundRect(accent, mCardBounds.GetPadded(-1.f), 4.f, nullptr, 2.f);
    const char* action = sDrop.mode == SlotEditMode::Swap ? "Swap"
                       : sDrop.mode == SlotEditMode::Move ? (sDrop.occupied ? "Replace" : "Move here")
                       : sDrop.occupied ? "Replace with copy" : "Duplicate here";
    g.DrawText(Text(15.f, accent, EAlign::Center), action,
               IRECT(mCardBounds.L, mCardBounds.T + 16, mCardBounds.R, mCardBounds.T + 42));
    g.DrawText(Text(12.f, muted, EAlign::Center), "Shift replaces | Alt duplicates",
               IRECT(mCardBounds.L, mCardBounds.T + 44, mCardBounds.R, mCardBounds.T + 62));
  }
  IRECT NameButton() const { return IRECT(mCardBounds.L + 8, mCardBounds.T + 30, mCardBounds.R - 8, mCardBounds.B - 7); }
  bool mNameHover = false, mIdHover = false;
  // One drag at a time per editor; the owning UI keeps other plugin instances unaffected.
  struct Drop { const IGraphics* ui = nullptr; int source = -1, target = -1; SlotEditMode mode = SlotEditMode::Swap; bool occupied = false; };
  static Drop sDrop;
  float mPressX = 0.f, mPressY = 0.f;
  bool mPressBrowse = false, mPressDrag = false, mDragging = false;
  IRECT mCardBounds;
  size_t mSlot;
  grid_ui::Editor* mEditor = nullptr;
  grid_ui::PlotHelp* mPlotHelp = nullptr;
  MultibandHandles* mBandHandles = nullptr;
  PatternTapHandles* mPatternTapHandles = nullptr;
  PlotDragHandles* mPlotDragHandles = nullptr;
  grid_ui::ModuleButton* mModelButton = nullptr;
  grid_ui::BrowserButton* mBrowserButton = nullptr;
  grid_ui::StarButton* mStarButton = nullptr;
  std::array<grid_ui::Button*, 2> mStepButtons{};
  grid_ui::Button* mQualityButton = nullptr;
  grid_ui::Button* mAutoWah = nullptr;
  grid_ui::Button* mDelayPageButton = nullptr;
  std::array<grid_ui::IRSideButton*, 2> mIRSides{};
  bool mEditIRB = false, mIRMenuB = false;
  int mDelayPage = 0;
  grid_ui::Button* mPresetButton = nullptr;
  static constexpr int kPresetTag = -2000; // Module preset menu items: -2000 - index.
  static constexpr int kSavePresetTag = -2900, kShowPresetsTag = -2901;
  static constexpr int kBrowseIRSideTag = -2950, kOpenIRSideFileTag = -2951, kClearIRSideTag = -2952;
  static constexpr int kUserPresetTag = -3000; // User preset menu items: -3000 - index.
  static constexpr size_t kMaximumUserPresets = 2000;
  std::vector<module_presets::UserPreset> mUserPresets;
  SlotEffect mUserPresetsEffect = SlotEffect::NAM;
  int mUnreadablePresets = 0;
  bool mUserPresetsLoaded = false;
  SlotEffect mSavePresetEffect = SlotEffect::NAM;
  std::filesystem::path mSavePresetFolder;
  ILayerPtr mPedalPreview;
  std::array<double, 11> mPedalPreviewKey{};
  ILayerPtr mPedalDistortionPreview;
  std::array<double, 10> mPedalDistortionPreviewKey{};
  SlotEffect mPlotEffect = SlotEffect::NAM;
  SlotEffect mPresetLabelEffect = SlotEffect::NAM;
  bool mPresetLabelDirty = true, mTooltipDirty = true;
  std::string mPlotPath, mPlotPathB;
  std::array<float, 120> mInputHistory{}, mOutputHistory{}, mCleanHistory{}, mReductionHistory{};
  std::array<bool, 120> mCeilingHistory{};
  std::array<float, 96> mResponse{};
  std::array<float, grid_eq_signal::scopeSize> mScopeLeft{}, mScopeRight{};
  std::array<double, 11> mResponseKey{-1.};
  std::array<double, 27> mEQKey{};
  std::array<std::array<float, 3>, 386> mEQCurve{};
  std::array<double, 6> mNamEQKey{-1.};
  std::array<double, 6> mTransientKey{-999.};
  std::array<float, 128> mTransientDry{}, mTransientWet{};
  std::array<float, 385> mNamEQCurve{};
  std::string mNamProfilePath;
  const nam_library::Snapshot* mNamProfileLibrary = nullptr;
  uint64_t mNamProfileToneGen = 0;
  std::optional<nam_library::CaptureProfile> mNamProfile;
  std::optional<nam_library::CaptureCharacter> mNamCharacter;
  bool mNamProfileHasFreq = false;
  std::array<float, 385> mNamProfileFreq{};
  double mNamProfileUpper = 0.;
  std::array<double, graphic_eq::kBands + 4> mGraphicKey{-1.};
  std::array<float, 385> mGraphicCurve{};
  uint64_t mIRPreviewRevision = 0, mIRDisplayRevision = 0;
  std::array<double, 5> mIRDisplayKey{};
  grid_response_fft::IRDisplayCurves mIRDisplayCurves{};
  std::array<float, signal_monitor::spectrumPoints> mSpectrum{};
  double mSpectrumTime = 0.; // Last window received; stale spectra are hidden.
  grid_response_fft::IRPreview mIRPreview{};
  std::array<float, grid_response_fft::kIRBins> mIRResponse{};
  double mIRUpper = 20000.;
  double mIRSeconds = 0.;
  bool mIRLong = false;
  bool mIRResponseValid = false;
  size_t mReductionWrite = 0;
  float mReductionNow = 0.f;
  grid_ui::EnableButton* mEnabled = nullptr;
  std::array<IControl*, 2> mNAMKnobs{};
  std::array<IControl*, 6> mFXKnobs{};
  std::array<IControl*, 7> mEQKnobs{};
  std::array<IControl*, kUtilityControls> mUtilityKnobs{};
  static double Now()
  { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
  // Bit per grid_performance::Source with an active matrix row on this slot.
  uint32_t ModulationSources()
  {
    using namespace grid_performance;
    const auto v = PLUG()->PerformanceValues();
    uint32_t sources = 0;
    for (int row = 0; row < rows; ++row)
      if (RowActive(v, row) && static_cast<int>(v[RowParam(row, RowSlot)]) == static_cast<int>(mSlot)
          && grid_modulation::Modulatable(static_cast<int>(v[RowParam(row, RowDestination)])))
        sources |= 1u << static_cast<int>(v[RowParam(row, RowSource)]);
    return sources;
  }
  bool mLastSync = false, mLastEnabled = true, mLastLoaded = false, mLastNoiseLearn = false;
  uint32_t mModulationSources = 0;
  SlotMeterData mMeter;
  LoFiTapeHistory mLoFiHistory;
  LevelComparison mLevels;
  grid_ui::ModuleLevels mModuleLevels;
  double mTick = Now(), mInputClip = 0., mOutputClip = 0.;
  IPopupMenu mMenu;
  std::shared_ptr<const nam_library::Snapshot> mMenuLibrary;
  std::shared_ptr<void> mLifetime = std::make_shared<int>(0);
};

// Define after the enclosing class is complete so Clang can initialize Drop's defaults.
inline NAMGridSlotControl::Drop NAMGridSlotControl::sDrop{};

// Opaque full-page settings: child controls and their background share one coordinate system.
class NAMGridSettingsControl : public IContainerBase
{
public:
  NAMGridSettingsControl(const IRECT& r)
  : IContainerBase(r)
  {
  }
  ~NAMGridSettingsControl() override { mLifetime.reset(); }
  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    g.FillRect(background, mRECT);
    g.DrawText(Text(13.f, muted), "LIBRARY FOLDERS", IRECT(kLeft, 106, 400, 134));
    const auto rows = Rows();
    mScroll = std::min(mScroll, std::max(0, static_cast<int>(rows.size()) - kRows));
    for (int row = 0; row < kRows && mScroll + row < static_cast<int>(rows.size()); ++row)
    {
      const auto& entry = rows[mScroll + row];
      const float top = kListTop + row * kRowPitch;
      g.FillRoundRect(surface, IRECT(kLeft, top, kRight, top + kRowHeight), 3.f);
      // The folder kind carries the same colour as that kind's module badges: captures orange,
      // IRs blue, rig presets the plugin's own accent.
      const IColor kindColor = entry.kind == nam_library::FileKind::NAM ? ampColor
                             : entry.kind == nam_library::FileKind::IR ? cabColor : accent;
      g.DrawText(Text(14.f, kindColor), KindLabel(entry.kind), IRECT(kLeft + 12, top, kLeft + 92, top + kRowHeight));
      FittedText(g, Text(14.f), entry.path.c_str(), IRECT(kLeft + 96, top, kOpenL - 8, top + kRowHeight));
      g.DrawText(Text(14.f, muted, EAlign::Center), "Open", IRECT(kOpenL, top, kOpenR, top + kRowHeight));
      g.DrawText(Text(14.f, muted, EAlign::Center), "Remove", IRECT(kRemoveL, top, kRemoveR, top + kRowHeight));
    }
    if (rows.empty())
      g.DrawText(Text(14.f, muted), "No library folders. Add NAM, IR and preset folders; each is scanned only for its own file type.",
                 IRECT(kLeft + 12, kListTop, kRight - 12, kListTop + kRowHeight));
    g.DrawText(Text(14.f, muted), PLUG()->GetCaptureStatus().c_str(),
               IRECT(kLeft, kListTop + kRows * kRowPitch + 4, kRight, kListTop + kRows * kRowPitch + 28));
    g.DrawText(Text(13.f, muted), "RIG BEHAVIOUR · saved with the rig and scenes", IRECT(kLeft, 498, kRight, 522));
    g.DrawText(Text(13.f, muted), "Trails keeps bypassed echoes ringing. Keep dry level adds ambience without reducing the dry signal.",
               IRECT(kLeft, 572, kRight, 596));
    g.DrawText(Text(13.f, muted), "DISPLAY · saved as a user preference", IRECT(kLeft, 600, kRight, 622));
    g.DrawText(Text(14.f), "NAM Grid " PLUG_VERSION_STR,
               IRECT(kLeft, kFooterTop - 4, 440, kFooterTop + 16));
    g.DrawText(Text(13.f, muted), "Free and open source",
               IRECT(kLeft, kFooterTop + 16, 440, kFooterTop + 36));
  }
  void OnAttached() override
  {
    using namespace grid_ui;
    AddChildControl(new HintLabel(IRECT(kLeft, 4, 360, 44), "Settings", Text(23.f),
      "NAM, IR and preset folders are separate lists; each folder is scanned only for its own file type. Add a folder to several lists if it mixes types. Up to 32 folders per type.", Icon::Settings));
    AddChildControl(new Button(IRECT(kRight - 80, grid_layout::pageHeaderTop, kRight, grid_layout::pageHeaderBottom), [this](IControl*) { Hide(true); }, "Close", Icon::Close));
    AddChildControl(new Button(IRECT(kRight - 242, grid_layout::pageHeaderTop, kRight - 90, grid_layout::pageHeaderBottom), [this](IControl*) {
      PLUG()->OpenLibraryBrowser(nam_library::BrowserContext::Library, nam_library::FileKind::NAM);
    }, "Browse library", Icon::Browse));
    // settings.json lives in the platform's per-user config folder (see UserPaths.h).
    AddChildControl(new Button(IRECT(kRight - 428, grid_layout::pageHeaderTop, kRight - 252, grid_layout::pageHeaderBottom), [this](IControl*) {
      Reveal(nam_library::PathText(user_paths::ConfigFolder()));
    }, "Settings folder", Icon::Folder))->SetTooltip(("Open the folder that holds settings.json: "
                                        + nam_library::PathText(user_paths::ConfigFolder())).c_str());
    for (int i = 0; i < 3; ++i)
    {
      const auto kind = kKinds[i];
      mAdd[i] = new Button(kAddRects[i], [this, kind](IControl*) {
        WDL_String folder;
        GetUI()->PromptForDirectory(folder, [this, kind, alive = std::weak_ptr<void>(mLifetime)](const WDL_String&, const WDL_String& chosen) {
          const auto guard = alive.lock();
          if (!guard) return;
          if (chosen.GetLength()) PLUG()->AddLibraryFolder(kind, chosen.Get());
        });
      }, i == 0 ? "+ NAM folder" : i == 1 ? "+ IR folder" : "+ Preset folder", Icon::None, false,
         i == 0 ? ampColor : i == 1 ? cabColor : accent);
      mAdd[i]->SetTooltip(i == 0 ? "Add a folder of .nam captures. Only .nam files in it and its subfolders are indexed."
                          : i == 1 ? "Add a folder of .wav impulse responses. Only .wav files in it and its subfolders are indexed."
                                   : "Add a rig preset folder. Only .ngrid files in it and its subfolders are indexed.");
      AddChildControl(mAdd[i]);
    }
    AddChildControl(
      new Button(OptionRect(0), [this](IControl*) { PLUG()->RescanCaptureFolder(); }, "Rescan all"))->SetTooltip(
      "Index NAM, IR and preset folders. Use this when the library is not indexed or files have changed.");
    mStartupScan = new Button(
      OptionRect(1), [this](IControl*) { PLUG()->SetRescanOnStartup(!PLUG()->GetRescanOnStartup()); },
      "Startup rescan: ON");
    mStartupScan->SetTooltip(
      "Refresh library folders when opening an instance or project. When off, restore the saved index; missing, empty or factory-only libraries still rescan automatically.");
    AddChildControl(mStartupScan);
    mVisualizations = new Button(OptionRect(2), [this](IControl*) {
      PLUG()->SetShowVisualizations(!PLUG()->GetShowVisualizations());
    }, "Visualizations: ON");
    AddChildControl(mVisualizations);
    mVisualizations->SetTooltip("Show parameter plots and level displays beside the selected module's controls.");
    mMainMacros = new Button(OptionRect(3), [this](IControl*) {
      PLUG()->SetShowMainMacros(!PLUG()->GetShowMainMacros());
    }, "Main macros: OFF");
    AddChildControl(mMainMacros);
    mMainMacros->SetTooltip("Show the four macro knobs below IN on the main page. This preference does not change macro values or modulation assignments.");
    mPresetSwitch = new Button(OptionRect(4), [this](IControl*) {
      PLUG()->SetPresetCrossfade(!PLUG()->GetPresetCrossfade());
    }, "Preset switch: Short fade");
    AddChildControl(mPresetSwitch);
    mPresetSwitch->SetTooltip("How rig presets change while audio plays. Short fade dips the output for about 25 ms "
                              "and runs one rig at a time. Crossfade blends both rigs over 40 ms for a seamless change, "
                              "briefly using about twice the CPU.");
    mTrails = new Button(IRECT(kLeft, 532, kLeft + 212, 564), [this](IControl*) {
      const int id = PerformanceParam(grid_performance::Trails);
      PLUG()->SetParameterFromUI(id, PLUG()->GetParam(id)->Bool() ? 0. : 1.);
    }, "Trails: OFF");
    AddChildControl(mTrails)->SetTooltip("Let bypassed delays and reverbs ring out. New playing no longer reaches their tails. Saved with this rig, not as a user preference.");
    mKeepDry = new Button(IRECT(kLeft + 222, 532, kLeft + 466, 564), [this](IControl*) {
      const int id = PerformanceParam(grid_performance::MixLaw);
      PLUG()->SetParameterFromUI(id, PLUG()->GetParam(id)->Bool() ? 0. : 1.);
    }, "Keep dry level: OFF");
    AddChildControl(mKeepDry)->SetTooltip("Delays/reverbs only. Off: Mix crossfades dry to wet. On: dry stays at unity while Mix adds wet. At 50%: 100% dry + 50% wet. Leave off for wet-only parallel returns. Saved with this rig.");
    mUiScale = new DropdownButton(IRECT(kLeft, 626, kLeft + 212, 658),
      [this](IPopupMenu& menu) {
        const int cur = PLUG()->GetEffectiveUiScalePercent();
        void* win = GetUI() ? GetUI()->GetWindow() : nullptr;
        const int maxPct = user_paths::MaxFittingUiScalePercent(PLUG_WIDTH, PLUG_HEIGHT, win);
        for (int pct : nam_library::kUiScalePercents)
        {
          char item[24]{};
          std::snprintf(item, sizeof(item), "%d%%", pct);
          int flags = pct == cur ? IPopupMenu::Item::kChecked : 0;
          if (pct > maxPct) flags |= IPopupMenu::Item::kDisabled;
          menu.AddItem(new IPopupMenu::Item(item, flags, pct));
        }
      },
      [this](int pct) { PLUG()->SetUiScalePercent(pct); },
      "UI scale: 100%");
    AddChildControl(mUiScale)->SetTooltip("Scale the plugin editor window (100% to 200%, clamped to fit your display). Saved as a user preference.");
    mBrowserTextSize = new DropdownButton(IRECT(kLeft + 222, 626, kLeft + 466, 658),
      [this](IPopupMenu& menu) {
        static constexpr const char* kNames[4]{"Small", "Normal", "Large", "Larger"};
        const int cur = std::clamp(PLUG()->GetBrowserTextSize(), -1, 2);
        for (int i = -1; i <= 2; ++i)
          menu.AddItem(new IPopupMenu::Item(kNames[i + 1], i == cur ? IPopupMenu::Item::kChecked : 0, i));
      },
      [this](int size) { PLUG()->SetBrowserTextSize(size); },
      "Browser text: Normal");
    AddChildControl(mBrowserTextSize)->SetTooltip("Adjust row height and font size in the library browser list (Small, Normal, Large, or Larger).");
    const auto link = [&](float left, float right, const char* label, const char* url, const char* help) {
      AddChildControl(new Button(IRECT(left, kFooterTop, right, kFooterTop + kFooterHeight),
        [url](IControl* control) { control->GetUI()->OpenURL(url); }, label))->SetTooltip(help);
    };
    link(kRight - 492, kRight - 332, "Documentation", CLAP_MANUAL_URL, "Open the NAM Grid documentation site.");
    link(kRight - 322, kRight - 178, "Source code", PLUG_URL_STR, "Open the NAM Grid source repository.");
    link(kRight - 168, kRight, "Report an issue", CLAP_SUPPORT_URL, "Report a problem or suggest an improvement.");
  }
  void Hide(bool hide) override
  {
    IContainerBase::Hide(hide);
    if (GetUI())
      GetUI()->SetAllControlsDirty();
  }
  bool IsDirty() override
  {
    if (IsHidden()) return false;
    const char* scanLabel = PLUG()->GetRescanOnStartup() ? "Startup rescan: ON" : "Startup rescan: OFF";
    const char* visualLabel = PLUG()->GetShowVisualizations() ? "Visualizations: ON" : "Visualizations: OFF";
    if (mVisualizations && std::strcmp(mVisualizations->GetLabelStr(), visualLabel) != 0)
      mVisualizations->SetLabelStr(visualLabel);
    const char* macroLabel = PLUG()->GetShowMainMacros() ? "Main macros: ON" : "Main macros: OFF";
    if (mMainMacros && std::strcmp(mMainMacros->GetLabelStr(), macroLabel) != 0)
      mMainMacros->SetLabelStr(macroLabel);
    const char* switchLabel = PLUG()->GetPresetCrossfade() ? "Preset switch: Crossfade" : "Preset switch: Short fade";
    if (mPresetSwitch && std::strcmp(mPresetSwitch->GetLabelStr(), switchLabel) != 0)
      mPresetSwitch->SetLabelStr(switchLabel);
    if (mStartupScan && std::strcmp(mStartupScan->GetLabelStr(), scanLabel) != 0)
      mStartupScan->SetLabelStr(scanLabel);
    const char* trails = PLUG()->GetParam(PerformanceParam(grid_performance::Trails))->Bool() ? "Trails: ON" : "Trails: OFF";
    const char* dry = PLUG()->GetParam(PerformanceParam(grid_performance::MixLaw))->Bool() ? "Keep dry level: ON" : "Keep dry level: OFF";
    if (mTrails && std::strcmp(mTrails->GetLabelStr(), trails) != 0) mTrails->SetLabelStr(trails);
    if (mKeepDry && std::strcmp(mKeepDry->GetLabelStr(), dry) != 0) mKeepDry->SetLabelStr(dry);
    if (mUiScale)
    {
      char scaleBuf[32]{};
      std::snprintf(scaleBuf, sizeof(scaleBuf), "UI scale: %d%%", PLUG()->GetEffectiveUiScalePercent());
      if (std::strcmp(mUiScale->GetLabelStr(), scaleBuf) != 0) mUiScale->SetLabelStr(scaleBuf);
    }
    if (mBrowserTextSize)
    {
      static constexpr const char* kSizes[4]{"Browser text: Small", "Browser text: Normal", "Browser text: Large", "Browser text: Larger"};
      const char* lbl = kSizes[std::clamp(PLUG()->GetBrowserTextSize(), -1, 2) + 1];
      if (std::strcmp(mBrowserTextSize->GetLabelStr(), lbl) != 0) mBrowserTextSize->SetLabelStr(lbl);
    }
    for (int i = 0; i < 3; ++i)
    {
      const bool full = PLUG()->GetLibraryFolders(kKinds[i]).size() >= 32;
      if (mAdd[i] && mAdd[i]->IsDisabled() != full)
        mAdd[i]->SetDisabled(full);
    }
    return IContainerBase::IsDirty();
  }
  void OnMouseDown(float x, float y, const IMouseMod&) override
  {
    const bool open = x >= kOpenL && x <= kOpenR;
    if ((!open && (x < kRemoveL || x > kRemoveR)) || y < kListTop || y >= kListTop + kRows * kRowPitch)
      return;
    const int row = static_cast<int>((y - kListTop) / kRowPitch);
    if (y > kListTop + row * kRowPitch + kRowHeight)
      return;
    const auto rows = Rows();
    if (mScroll + row >= static_cast<int>(rows.size()))
      return;
    const auto& entry = rows[mScroll + row];
    if (open) Reveal(entry.path);
    else PLUG()->RemoveLibraryFolder(entry.kind, entry.index);
    SetDirty(false);
  }
  void OnMouseWheel(float, float y, const IMouseMod&, float delta) override
  {
    if (y < kListTop || y > kListTop + kRows * kRowPitch)
      return;
    mScroll = std::clamp(mScroll + (delta < 0 ? 1 : -1), 0, std::max(0, static_cast<int>(Rows().size()) - kRows));
    SetDirty(false);
  }
  bool OnKeyDown(float, float, const IKeyPress& key) override
  {
    if (key.VK == kVK_ESCAPE)
    {
      Hide(true);
      return true;
    }
    return false;
  }

private:
  // One list of all source folders, grouped by the single file kind each one indexes.
  static constexpr std::array<nam_library::FileKind, 3> kKinds{
    nam_library::FileKind::NAM, nam_library::FileKind::IR, nam_library::FileKind::RigPreset};
  static constexpr float kLeft = grid_layout::pageLeft, kRight = grid_layout::pageRight;
  inline static const std::array<IRECT, 3> kAddRects{IRECT(kRight - 424, 106, kRight - 286, 134), IRECT(kRight - 276, 106, kRight - 138, 134), IRECT(kRight - 128, 106, kRight, 134)};
  static constexpr float kListTop = 146.f, kRowPitch = 38.f, kRowHeight = 32.f;
  static constexpr float kOpenL = kRight - 156.f, kOpenR = kRight - 86.f, kRemoveL = kRight - 80.f, kRemoveR = kRight - 8.f;
  // Footer uses the same button height and spacing as the page options.
  static constexpr float kFooterTop = grid_layout::height - 44.f, kFooterHeight = 32.f;
  // Five equal option buttons across the page.
  static IRECT OptionRect(int index)
  {
    const float gap = grid_layout::pageGap;
    const float width = (kRight - kLeft - 4 * gap) / 5.f, left = kLeft + index * (width + gap);
    return IRECT(left, 54, left + width, 86);
  }
  // Explorer on Windows, Finder on macOS. A missing folder is created first, so opening never fails silently.
  void Reveal(const std::string& folder)
  {
    std::error_code error;
    std::filesystem::create_directories(std::filesystem::u8path(folder), error);
    WDL_String path(folder.c_str());
    GetUI()->RevealPathInExplorerOrFinder(path, false);
  }
  static constexpr int kRows = 8;
  struct Row { nam_library::FileKind kind; size_t index; std::string path; };
  std::vector<Row> Rows()
  {
    std::vector<Row> rows;
    for (const auto kind : kKinds)
    {
      const auto folders = PLUG()->GetLibraryFolders(kind);
      for (size_t i = 0; i < folders.size(); ++i) rows.push_back({kind, i, folders[i]});
    }
    return rows;
  }
  static const char* KindLabel(nam_library::FileKind kind)
  { return kind == nam_library::FileKind::NAM ? "NAM" : kind == nam_library::FileKind::IR ? "IR" : "Presets"; }
  int mScroll = 0;
  std::array<grid_ui::Button*, 3> mAdd{};
  grid_ui::Button* mStartupScan = nullptr;
  grid_ui::Button* mVisualizations = nullptr;
  grid_ui::Button* mPresetSwitch = nullptr;
  grid_ui::Button* mMainMacros = nullptr;
  grid_ui::Button* mTrails = nullptr;
  grid_ui::Button* mKeepDry = nullptr;
  grid_ui::DropdownButton* mUiScale = nullptr;
  grid_ui::DropdownButton* mBrowserTextSize = nullptr;
  std::shared_ptr<void> mLifetime = std::make_shared<int>(0);
};


// Hover help for the tuner's pitch history, which has no header or legend of its own.
class TunerHistoryHelp : public IControl
{
public:
  explicit TunerHistoryHelp(const IRECT& bounds) : IControl(bounds)
  {
    SetIgnoreMouse(false);
    WDL_String tip;
    tip.SetFormatted(160, "Pitch history shows the last 6 seconds within ±%d cents. Green marks ±3 cents. Larger offsets pin to the edge.",
                     grid_tuner::historyCentsRange);
    SetTooltip(tip.Get());
  }
  void Draw(IGraphics&) override {}
};
class ModePillButton : public grid_ui::Button
{
public:
  using grid_ui::Button::Button;
  void SetSelected(bool selected)
  {
    if (mSelected == selected) return;
    mSelected = selected;
    SetDirty(false);
  }
  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    const IColor fill = mSelected ? IColor(255, 56, 62, 70) : (GetValue() > .5 ? IColor(255, 49, 53, 59) : surface);
    const IColor edge = mSelected ? accent.WithOpacity(.75f) : (mMouseIsOver && !IsDisabled() ? muted : border);
    g.FillRoundRect(fill, mRECT, 3.f);
    g.DrawRoundRect(edge, mRECT, 3.f);
    g.DrawText(Text(13.f, mSelected ? accent : text, EAlign::Center), GetLabelStr(), mRECT.GetHPadded(-4.f));
  }
private:
  bool mSelected = false;
};

class NAMGridTunerControl : public IContainerBase
{
  // Left section: the note/chord readout, then controls in a column; the tuning bar or active
  // note badges span the bottom. The pitch history or chroma/chord history fills the right section.
  static constexpr float kHistoryL = grid_layout::visualizationLeft, kLeftL = 24.f, kLeftR = kHistoryL - 20.f, kColumnL = kLeftR - 170.f, kNoteR = kColumnL - 16.f;

public:
  explicit NAMGridTunerControl(const IRECT& r) : IContainerBase(r) {}
  void OnAttached() override
  {
    using namespace grid_ui;
    // Mode switcher in the header: Tuner (default) | Chords.
    mTunerTab = static_cast<ModePillButton*>(AddChildControl(new ModePillButton(
      IRECT(kLeftL, 488, kLeftL + 70, 512), [this](IControl*) { SetChordView(false); }, "Tuner")));
    mTunerTab->SetTooltip("Single-note chromatic tuner with pitch history.");
    mChordsTab = static_cast<ModePillButton*>(AddChildControl(new ModePillButton(
      IRECT(kLeftL + 76, 488, kLeftL + 150, 512), [this](IControl*) { SetChordView(true); }, "Chords")));
    mChordsTab->SetTooltip("Chord and note analyzer on clean input. Strum or arpeggiate slowly.");

    // Close sits in the left section, above Mute output, so the right panel can use the full height.
    AddChildControl(new Button(IRECT(kLeftR - 80, 488, kLeftR, 512), [this](IControl*) {
      DisableTunerFromUI(GetUI());
    }, "Close", Icon::Close));
    mHistoryHelp = AddChildControl(new TunerHistoryHelp(IRECT(kHistoryL, grid_layout::visualizationTop,
                                                              grid_layout::visualizationRight, grid_layout::visualizationBottom)));
    // Tuner right-column controls: Mute output on top, Reference below at module knob size.
    mMuteToggle = AddChildControl(new Toggle(IRECT(kColumnL, 520, kLeftR, 546), kTunerMute, "Mute output"));
    mMuteToggle->SetTooltip("Silence the output while tuning. Turning the tuner off always restores sound.");
    const float knobHalf = grid_layout::parameterWidth * .5f - 4.f, knobX = (kColumnL + kLeftR) * .5f;
    mRefKnob = AddChildControl(new Knob(IRECT(knobX - knobHalf, 558, knobX + knobHalf, 558 + grid_layout::knobBottom - grid_layout::knobTop),
                                        kTunerReference, "Reference", true));

    // Chord analyzer right-column controls.
    mChordModeBtn = static_cast<Button*>(AddChildControl(new Button(
      IRECT(kColumnL, 520, kLeftR, 546), [this](IControl*) {
        const auto cur = PLUG()->ChordDetectionMode();
        const auto next = cur == grid_chord::Mode::Auto ? grid_chord::Mode::Arpeggio
                        : cur == grid_chord::Mode::Arpeggio ? grid_chord::Mode::Strum : grid_chord::Mode::Auto;
        PLUG()->SetChordDetectionMode(next);
        SyncChordButtons();
      }, "Mode: Auto")));
    mChordModeBtn->SetTooltip("Auto blends strummed polyphonic detection with arpeggiated note accumulation. Arpeggio collects single picked notes; Strum reads simultaneous chords.");
    mChordHoldBtn = static_cast<ModePillButton*>(AddChildControl(new ModePillButton(
      IRECT(kColumnL, 556, kLeftR, 582), [this](IControl*) {
        PLUG()->SetChordHold(!PLUG()->IsChordHold());
        SyncChordButtons();
      }, "Hold")));
    mChordHoldBtn->SetTooltip("Freeze the currently detected chord and notes on screen.");
    mChordClearBtn = static_cast<Button*>(AddChildControl(new Button(
      IRECT(kColumnL, 592, kLeftR, 618), [this](IControl*) {
        PLUG()->ClearChords();
        SetDirty(false);
      }, "Clear")));
    mChordClearBtn->SetTooltip("Clear accumulated notes and recent chord history.");

    SetChordView(false);
  }
  void Hide(bool hide) override
  {
    IContainerBase::Hide(hide);
    if (!hide)
      SetChordView(mChordView);
    else if (PLUG())
      PLUG()->SetChordAnalyzerActive(false);
  }
  void Refresh()
  {
    ForAllChildrenFunc([this](int, IControl* control) {
      const int parameter = control->GetParamIdx();
      if (parameter >= 0) control->SetValueFromDelegate(GetDelegate()->GetParam(parameter)->GetNormalized());
    });
    SyncChordButtons();
  }
  bool IsDirty() override
  {
    if (!IsHidden()) SetDirty(false);
    return IContainerBase::IsDirty();
  }
  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    DrawEditorBackground(g, mRECT);
    const double reference = GetDelegate()->GetParam(kTunerReference)->Value();
    if (mChordView)
    {
      PLUG()->SetChordReference(reference);
      g.DrawText(Text(13.f, muted), "Clean input · before the grid", IRECT(kLeftL + 160, grid_layout::moduleHeaderTop, kLeftR - 86, grid_layout::moduleHeaderTop + 28));
      DrawChordView(g);
      return;
    }

    g.DrawText(Text(13.f, muted), "Clean input · before the grid", IRECT(kLeftL + 160, grid_layout::moduleHeaderTop, kLeftR - 86, grid_layout::moduleHeaderTop + 28));
    const double frequency = PLUG()->TunerFrequency();
    const auto pitch = grid_tuner::ToPitch(frequency, reference);
    const auto pitchColor = [](double cents) {
      return std::abs(cents) <= 3. ? tuneColor : std::abs(cents) <= 10. ? IColor(255, 238, 187, 97) : IColor(255, 235, 135, 119);
    };
    if (pitch.valid)
    {
      const char* notes[]{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
      const std::string label = std::string(notes[(pitch.note % 12 + 12) % 12]) + std::to_string(pitch.note / 12 - 1);
      g.DrawText(Text(64.f, pitchColor(pitch.cents), EAlign::Center), label.c_str(), IRECT(kLeftL, 520, kNoteR, 600));
      WDL_String value; value.SetFormatted(64, "%+.1f cents", pitch.cents);
      g.DrawText(Text(20.f, pitchColor(pitch.cents), EAlign::Center), value.Get(), IRECT(kLeftL, 598, kNoteR, 626));
      value.SetFormatted(64, "%.1f Hz", frequency);
      g.DrawText(Text(13.f, muted, EAlign::Center), value.Get(), IRECT(kLeftL, 626, kNoteR, 646));
    }
    else g.DrawText(Text(23.f, muted, EAlign::Center), "Play a note", IRECT(kLeftL, 545, kNoteR, 625));
    // Tuning bar across the whole left section: ±50 cents, the ±3 cent window shaded green.
    const IRECT bar(kLeftL, 664, kLeftR, 684);
    const auto barX = [&](double cents) { return bar.MW() + bar.W() * .5f * static_cast<float>(std::clamp(cents, -50., 50.) / 50.); };
    g.FillRect(tuneColor.WithOpacity(.15f), IRECT(barX(-3.), bar.T + 4, barX(3.), bar.B - 4));
    g.DrawLine(border, bar.L, bar.MH(), bar.R, bar.MH());
    for (int cents : {-50, -25, -10, 10, 25, 50})
      g.DrawLine(border, barX(cents), bar.MH() - 4, barX(cents), bar.MH() + 4);
    g.DrawLine(text, bar.MW(), bar.T, bar.MW(), bar.B);
    if (pitch.valid)
    {
      const float x = barX(pitch.cents);
      g.FillRoundRect(pitchColor(pitch.cents), IRECT(x - 3, bar.T + 3, x + 3, bar.B - 3), 1.5f);
    }

    // Full height: the cent ticks and the time marks, counted back from now at the right,
    // label the axes, so neither a header nor a legend is needed.
    const IRECT panel(kHistoryL, grid_layout::visualizationTop, grid_layout::visualizationRight, grid_layout::visualizationBottom),
                plot(kHistoryL + 38, panel.T + 12, panel.R - 12, panel.B - 12 - grid_layout::timeLabelGap - grid_layout::timeLabelHeight);
    VisualizationBackground(g, panel);
    constexpr double range = grid_tuner::historyCentsRange;
    const auto yFor = [&](double cents) { return plot.MH() - plot.H() * .5f * static_cast<float>(std::clamp(cents, -range, range) / range); };
    g.FillRect(tuneColor.WithOpacity(.08f), IRECT(plot.L, yFor(3.), plot.R, yFor(-3.)));
    for (int cents : {-grid_tuner::historyCentsRange, -5, 0, 5, grid_tuner::historyCentsRange})
    {
      const float y = yFor(cents);
      g.DrawLine(cents == 0 ? muted.WithOpacity(.6f) : border.WithOpacity(.45f), plot.L, y, plot.R, y);
      WDL_String tick; tick.SetFormatted(16, cents ? "%+d" : "%d", cents);
      g.DrawText(Text(13.f, muted, EAlign::Far), tick.Get(), IRECT(panel.L + 2, y - 8, plot.L - 7, y + 8));
    }
    // The tuner page has no plot help layer, so its history gets marks without the hover readout.
    grid_ui::PlotTimeMarks(g, plot, [&](double t) { return plot.R - plot.W() * static_cast<float>(t * 1000. / grid_tuner::historyDurationMs); }, false);
    const auto now = grid_tuner::Tuner::Now();
    grid_tuner::Pitch previous{};
    float previousX = 0, previousY = 0;
    long long previousTime = 0;
    for (const auto& point : PLUG()->TunerHistory())
    {
      const auto current = grid_tuner::ToPitch(point.frequency, reference);
      const auto age = now - point.milliseconds;
      if (!current.valid || age < 0 || age > grid_tuner::historyDurationMs) { previous = {}; continue; }
      const float x = plot.R - plot.W() * static_cast<float>(age) / grid_tuner::historyDurationMs;
      const float y = yFor(current.cents);
      const auto color = pitchColor(current.cents).WithOpacity(.35f + .65f * (1.f - static_cast<float>(age) / grid_tuner::historyDurationMs));
      if (grid_tuner::Connect(previous, current) && point.milliseconds - previousTime <= 150)
        g.DrawLine(color, previousX, previousY, x, y, nullptr, 2.f);
      else g.FillCircle(color, x, y, 1.5f);
      previous = current; previousTime = point.milliseconds; previousX = x; previousY = y;
    }
    g.DrawText(Text(13.f, muted), "Play one string. Green = within ±3 cents.", IRECT(24, panel.B - 20, kLeftR, panel.B + 3));
  }

private:
  void SetChordView(bool chords)
  {
    mChordView = chords;
    if (mTunerTab) mTunerTab->SetSelected(!chords);
    if (mChordsTab) mChordsTab->SetSelected(chords);
    if (mHistoryHelp) mHistoryHelp->Hide(chords);
    if (mMuteToggle) mMuteToggle->Hide(chords);
    if (mRefKnob) mRefKnob->Hide(chords);
    if (mChordModeBtn) mChordModeBtn->Hide(!chords);
    if (mChordHoldBtn) mChordHoldBtn->Hide(!chords);
    if (mChordClearBtn) mChordClearBtn->Hide(!chords);
    if (PLUG()) PLUG()->SetChordAnalyzerActive(!IsHidden() && chords);
    SyncChordButtons();
    SetDirty(false);
  }
  void SyncChordButtons()
  {
    if (!PLUG()) return;
    if (mChordModeBtn)
    {
      const auto mode = PLUG()->ChordDetectionMode();
      mChordModeBtn->SetLabelStr(mode == grid_chord::Mode::Auto ? "Mode: Auto"
                               : mode == grid_chord::Mode::Arpeggio ? "Mode: Arpeggio" : "Mode: Strum");
      mChordModeBtn->SetDirty(false);
    }
    if (mChordHoldBtn)
    {
      const bool hold = PLUG()->IsChordHold();
      mChordHoldBtn->SetSelected(hold);
      mChordHoldBtn->SetLabelStr(hold ? "Hold: On" : "Hold");
    }
  }
  void DrawChordView(IGraphics& g)
  {
    using namespace grid_ui;
    const auto snap = PLUG()->ReadChords();
    const auto& chord = snap.chord;
    const std::string name = grid_chord::DisplayName(chord);

    if (!name.empty())
    {
      const float fontSize = name.size() <= 5 ? 52.f : name.size() <= 8 ? 40.f : 30.f;
      g.DrawText(Text(fontSize, accent, EAlign::Center), name.c_str(), IRECT(kLeftL, 522, kNoteR, 588));
      std::string subtitle;
      if (chord.inversion && *chord.inversion) subtitle = chord.inversion;
      else if (chord.noteCount == 1) subtitle = "Single note";
      if (snap.hold) subtitle += subtitle.empty() ? "Held" : " · Held";
      if (!subtitle.empty())
        g.DrawText(Text(14.f, muted, EAlign::Center), subtitle.c_str(), IRECT(kLeftL, 592, kNoteR, 616));
    }
    else if (chord.noteCount > 0)
    {
      g.DrawText(Text(24.f, muted, EAlign::Center), "Custom voicing", IRECT(kLeftL, 540, kNoteR, 588));
    }
    else
    {
      g.DrawText(Text(19.f, muted, EAlign::Center), "Play or arpeggiate", IRECT(kLeftL, 542, kNoteR, 580));
      g.DrawText(Text(13.f, muted.WithOpacity(.75f), EAlign::Center), "a chord", IRECT(kLeftL, 578, kNoteR, 604));
    }

    // Active detected note badges along the bottom of the left section.
    const IRECT notesRow(kLeftL, 646, kLeftR, 676);
    if (chord.noteCount > 0)
    {
      const size_t shown = std::min<size_t>(chord.noteCount, 8);
      const float pillW = std::min(56.f, (notesRow.W() - (shown - 1) * 6.f) / static_cast<float>(shown));
      const float totalW = shown * pillW + (shown - 1) * 6.f;
      float x = notesRow.L + (notesRow.W() - totalW) * .5f;
      for (size_t i = 0; i < shown; ++i)
      {
        const auto& n = chord.notes[i];
        const IColor tint = n.role == grid_chord::NoteRole::Root ? ampColor
                          : n.role == grid_chord::NoteRole::Bass ? cabColor : tuneColor;
        const IRECT pill(x, notesRow.T + 2, x + pillW, notesRow.B - 2);
        g.FillRoundRect(tint.WithOpacity(.16f), pill, 4.f);
        g.DrawRoundRect(tint.WithOpacity(.65f), pill, 4.f);
        const std::string lbl = grid_chord::MidiName(n.midi);
        g.DrawText(Text(12.f, tint, EAlign::Center), lbl.c_str(), pill);
        x += pillW + 6.f;
      }
    }
    else
    {
      g.DrawLine(border.WithOpacity(.4f), notesRow.L, notesRow.MH(), notesRow.R, notesRow.MH());
    }

    // Right panel: 12-pitch-class chroma bars on top + recent chord history below.
    const IRECT panel(kHistoryL, grid_layout::visualizationTop, grid_layout::visualizationRight, grid_layout::visualizationBottom);
    VisualizationBackground(g, panel);

    const IRECT chromaPlot(panel.L + 16, panel.T + 26, panel.R - 16, panel.T + 128);
    g.DrawText(Text(12.f, muted), "Pitch-class activity (Orange = root · Blue = bass · Green = chord tone)",
               IRECT(panel.L + 16, panel.T + 6, panel.R - 16, panel.T + 22));
    g.DrawLine(border.WithOpacity(.45f), chromaPlot.L, chromaPlot.B, chromaPlot.R, chromaPlot.B);

    std::array<int, 12> pcRoles{}; // 0 = none, 1 = chord tone, 2 = bass, 3 = root
    for (size_t i = 0; i < chord.noteCount; ++i)
    {
      const int pc = chord.notes[i].midi % 12;
      const int r = chord.notes[i].role == grid_chord::NoteRole::Root ? 3
                  : chord.notes[i].role == grid_chord::NoteRole::Bass ? 2 : 1;
      pcRoles[pc] = std::max(pcRoles[pc], r);
    }

    const float colW = chromaPlot.W() / 12.f;
    for (int pc = 0; pc < 12; ++pc)
    {
      const float cx = chromaPlot.L + pc * colW;
      const float barL = cx + 4.f, barR = cx + colW - 4.f;
      const float level = std::max(snap.chroma[pc], pcRoles[pc] > 0 ? .28f : 0.f);
      const IColor barColor = pcRoles[pc] == 3 ? ampColor
                            : pcRoles[pc] == 2 ? cabColor
                            : pcRoles[pc] == 1 ? tuneColor : muted.WithOpacity(.45f);
      g.FillRoundRect(border.WithOpacity(.18f), IRECT(barL, chromaPlot.T, barR, chromaPlot.B), 2.f);
      if (level > .02f)
      {
        const float top = chromaPlot.B - std::clamp(level, 0.f, 1.f) * chromaPlot.H();
        g.FillRoundRect(barColor.WithOpacity(pcRoles[pc] > 0 ? .75f : .35f), IRECT(barL, top, barR, chromaPlot.B), 2.f);
      }
      g.DrawText(Text(12.f, pcRoles[pc] > 0 ? barColor : muted, EAlign::Center),
                 grid_chord::PcName(pc), IRECT(cx, chromaPlot.B + 3, cx + colW, chromaPlot.B + 19));
    }

    // Recent chord history strip along the bottom of the right panel.
    const IRECT recentHeader(panel.L + 16, panel.B - 58, panel.R - 16, panel.B - 42);
    g.DrawText(Text(12.f, muted), "Recent chords", recentHeader);
    const IRECT recentRow(panel.L + 16, panel.B - 38, panel.R - 16, panel.B - 12);
    if (snap.recentCount > 0)
    {
      const size_t maxShown = std::min<size_t>(snap.recentCount, 6);
      const float slotW = (recentRow.W() - (maxShown - 1) * 6.f) / static_cast<float>(maxShown);
      for (size_t i = 0; i < maxShown; ++i)
      {
        const float rx = recentRow.L + i * (slotW + 6.f);
        const IRECT pill(rx, recentRow.T, rx + slotW, recentRow.B);
        const bool newest = i == 0;
        g.FillRoundRect(newest ? accent.WithOpacity(.14f) : surface, pill, 3.f);
        g.DrawRoundRect(newest ? accent.WithOpacity(.65f) : border.WithOpacity(.6f), pill, 3.f);
        g.DrawText(Text(12.f, newest ? accent : text.WithOpacity(.8f), EAlign::Center),
                   snap.recentChords[i].c_str(), pill.GetHPadded(-3.f));
      }
    }
    else
    {
      g.DrawText(Text(12.f, muted.WithOpacity(.65f)), "Played chords appear here.", recentRow);
    }

    const char* footer = snap.mode == grid_chord::Mode::Arpeggio
      ? "Arpeggio: pick notes one by one; pause briefly before the next chord."
      : snap.mode == grid_chord::Mode::Strum
      ? "Strum: polyphonic chord estimation from clean input."
      : "Auto: strum chords or arpeggiate slowly on clean input.";
    g.DrawText(Text(13.f, muted), footer, IRECT(24, panel.B - 20, kLeftR, panel.B + 3));
  }

  bool mChordView = false;
  ModePillButton* mTunerTab = nullptr;
  ModePillButton* mChordsTab = nullptr;
  IControl* mHistoryHelp = nullptr;
  IControl* mMuteToggle = nullptr;
  IControl* mRefKnob = nullptr;
  grid_ui::Button* mChordModeBtn = nullptr;
  ModePillButton* mChordHoldBtn = nullptr;
  grid_ui::Button* mChordClearBtn = nullptr;
};
