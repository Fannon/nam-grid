#include "PerformanceSceneState.h"
#include "NoisePrintState.h"
#include "ModulePresets.h"
#include "EmbeddedFont.h"
#include <fstream>
#include <algorithm> // std::clamp, std::min
#include <cmath> // pow
#include <cctype>
#include <filesystem>
#include <iostream>
#include <utility>

#include "../NeuralAmpModelerCore/NAM/activations.h"
#include "../NeuralAmpModelerCore/NAM/get_dsp.h"
// clang-format off
// These includes need to happen in this order or else the latter won't know
// a bunch of stuff.
#include "NeuralAmpModeler.h"
#include "IPlug_include_in_plug_src.h"
// clang-format on
#include "architecture.hpp" // disable_denormals
#include "NAMGridControls.h"
#include "GridPerformanceControls.h"
#include "LibraryBrowserControls.h"
#include "RigPreset.h"
#include "RigPresetControls.h"
#include "UserPaths.h"

using namespace iplug;
using namespace igraphics;

// Project/rig state: one header plus a JSON object whose "schema" is kEffectStateSchema.
const char* const kStateHeader = "###nam-grid###";

EMsgBoxResult _ShowMessageBox(iplug::igraphics::IGraphics* pGraphics, const char* str, const char* caption,
                              EMsgBoxType type)
{
  return pGraphics->ShowMessageBox(str, caption, type);
}

// Per-user settings.json in the platform's config folder; see UserPaths.h.
static std::filesystem::path CaptureSettingsFile() { return user_paths::SettingsFile(); }

NeuralAmpModeler::NeuralAmpModeler(const InstanceInfo& info)
: iplug::Plugin(info, MakeConfig(kNumParams, kNumPresets))
{
  nam::activations::Activation::enable_fast_tanh();
  GetParam(kOutputLevel)->InitGain("Output", 0.0, -40.0, 40.0, 0.1);
  GetParam(kParallelBlend)->InitDouble("A/B Blend", 50., 0., 100., .1, "%");
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
  {
    const auto name = GridSlotName(slot);
    using namespace parameter_layout;
    const auto control = [&](int index) { return name + " " + slotControlNames[index]; };
    const auto initDouble = [&](int index, double initial, double step, const char* unit) {
      GetParam(SlotParam(slot, index))
        ->InitDouble(control(index).c_str(), initial, slotControlRanges[index].minimum, slotControlRanges[index].maximum, step, unit);
    };
    GetParam(SlotInputParam(slot))->InitGain(control(kSlotIn).c_str(), 0., slotControlRanges[kSlotIn].minimum, slotControlRanges[kSlotIn].maximum, .1);
    GetParam(SlotTrimParam(slot))->InitGain(control(kSlotTrim).c_str(), 0., slotControlRanges[kSlotTrim].minimum, slotControlRanges[kSlotTrim].maximum, .1);
    GetParam(SlotActiveParam(slot))->InitBool(control(kSlotEnabled).c_str(), true);
    initDouble(kSlotGateThreshold, -55., .1, "dB");
    initDouble(kSlotGateRelease, 120., 1., "ms");
    initDouble(kSlotGateReduction, 60., .1, "dB");
    initDouble(kSlotCompThreshold, -18., .1, "dB");
    initDouble(kSlotCompRelease, 120., 1., "ms");
    initDouble(kSlotCompMakeup, 0., .1, "dB");
    initDouble(kSlotEQBass, 0., .1, "dB");
    initDouble(kSlotEQMid, 0., .1, "dB");
    initDouble(kSlotEQTreble, 0., .1, "dB");
    initDouble(kSlotEQHighPass, 0., 1., "Hz");
    initDouble(kSlotEQLowPass, 20000., 10., "Hz");
    initDouble(kSlotEQPresence, 0., .1, "dB");
    initDouble(kSlotIRLevel, -18., .1, "dB");
    for (int i = 0; i < kUtilityControls; ++i)
    {
      const auto& p = kEffectParameters[i];
      auto* param = GetParam(SlotUtilityParam(slot, i));
      const auto choices = EffectChoices(i);
      const int flags = IsAlgorithmMode(i) ? IParam::kFlagCannotAutomate : 0;
      if (!choices.empty())
      {
        param->InitEnum(
          (name + " " + p.name).c_str(), static_cast<int>(p.initial), static_cast<int>(choices.size()), "", flags);
        for (int choice = 0; choice < choices.size(); ++choice)
          param->SetDisplayText(choice, choices[choice]);
      }
      else if (p.minimum == 0. && p.maximum == 1. && p.step == 1.)
      {
        // InitBool registers its display texts first; later SetDisplayText calls cannot override them.
        const bool attack = i == uPedalCompAttack;
        param->InitBool((name + " " + p.name).c_str(), p.initial >= .5, "", flags, "", attack ? "Fast" : "off",
                        attack ? "Slow" : "on");
      }
      else if (p.power != 1.)
        param->InitDouble(
          (name + " " + p.name).c_str(), p.initial, p.minimum, p.maximum, p.step, p.unit, 0, "", IParam::ShapePowCurve(p.power));
      else if (p.exponential)
        param->InitDouble(
          (name + " " + p.name).c_str(), p.initial, p.minimum, p.maximum, p.step, p.unit, 0, "", IParam::ShapeExp());
      else
        param->InitDouble((name + " " + p.name).c_str(), p.initial, p.minimum, p.maximum, p.step, p.unit);
      if (i == uNoiseGateThreshold || i == uDistLowPreserve || i == uVolumeCC || i == uWahCC)
        param->SetDisplayText(p.minimum, "Off");
    }
    GetParam(SlotFullParam(slot))->InitBool((name + " Full Quality").c_str(), true);
  }
  GetParam(kTunerReference)->InitDouble("Tuner Reference", 440., 430., 450., .1, "Hz");
  GetParam(kTunerMute)->InitBool("Tuner Mute", true);
  GetParam(kTunerActive)->InitBool("Tuner", false);
  for (int i = 0; i < grid_performance::Count; ++i)
  {
    const auto& p = grid_performance::parameters[i]; auto* param = GetParam(PerformanceParam(i));
    if (i == grid_performance::LFO1Division || i == grid_performance::Seq1Division
        || i == grid_performance::LFO2Division || i == grid_performance::Seq2Division)
    {
      param->InitEnum(p.name, static_cast<int>(p.initial), static_cast<int>(grid_tempo::names.size()));
      for (int d = 0; d < grid_tempo::names.size(); ++d) param->SetDisplayText(d, grid_tempo::names[d]);
    }
    else if (i == grid_performance::LFO1Shape || i == grid_performance::LFO2Shape)
    {
      param->InitEnum(p.name, 0, static_cast<int>(grid_performance::lfoShapeNames.size()), "", IParam::kFlagCannotAutomate);
      for (int shape = 0; shape < grid_performance::lfoShapeNames.size(); ++shape)
        param->SetDisplayText(shape, grid_performance::lfoShapeNames[shape]);
    }
    else if (i == grid_performance::Env1Input || i == grid_performance::Env2Input)
    {
      param->InitEnum(p.name, 0, grid_performance::gridSlot + 1, "", IParam::kFlagCannotAutomate);
      param->SetDisplayText(0, "Grid input");
      for (int slot = 0; slot < grid_performance::gridSlot; ++slot)
        param->SetDisplayText(slot + 1, ("After " + GridSlotName(slot)).c_str());
    }
    else if (i == grid_performance::LFO1Retrigger || i == grid_performance::Seq1Retrigger
             || i == grid_performance::LFO2Retrigger || i == grid_performance::Seq2Retrigger)
    {
      param->InitEnum(p.name, 0, grid_performance::RetriggerModes, "", IParam::kFlagCannotAutomate);
      for (int mode = 0; mode < grid_performance::RetriggerModes; ++mode)
        param->SetDisplayText(mode, grid_performance::retriggerNames[mode]);
    }
    else if (i == grid_performance::LaneMode)
    {
      param->InitEnum(p.name, static_cast<int>(p.initial), grid_performance::LaneTopologies, "", IParam::kFlagCannotAutomate);
      for (int mode = 0; mode < grid_performance::LaneTopologies; ++mode)
        param->SetDisplayText(mode, grid_performance::laneModeNames[mode]);
    }
    else if (i == grid_performance::CrossoverSlope)
    {
      // The split's slope is saved state, not automation: it never reinterprets a recording.
      param->InitEnum(p.name, static_cast<int>(p.initial), grid_performance::SplitSlopes, "", IParam::kFlagCannotAutomate);
      for (int slope = 0; slope < grid_performance::SplitSlopes; ++slope)
        param->SetDisplayText(slope, grid_performance::splitSlopeNames[slope]);
    }
    else if (grid_performance::StateOnly(i))
    {
      // Matrix routing is saved state, not automation (see grid_performance::StateOnly).
      const int field = (i - grid_performance::ModRow) % grid_performance::RowFields;
      if (field == grid_performance::RowSlot)
      {
        param->InitEnum(p.name, 0, grid_performance::gridSlot + 1, "", IParam::kFlagCannotAutomate);
        for (int slot = 0; slot < grid_performance::gridSlot; ++slot) param->SetDisplayText(slot, GridSlotName(slot).c_str());
        param->SetDisplayText(grid_performance::gridSlot, "Grid");
      }
      else if (field == grid_performance::RowDestination)
        param->InitInt(p.name, 0, static_cast<int>(p.minimum), static_cast<int>(p.maximum), "", IParam::kFlagCannotAutomate);
      else
      {
        param->InitEnum(p.name, 0, grid_performance::SourceCount, "", IParam::kFlagCannotAutomate);
        for (int source = 0; source < grid_performance::SourceCount; ++source)
          param->SetDisplayText(source, grid_performance::sourceNames[source]);
      }
    }
    else if (p.minimum == 0. && p.maximum == 1. && p.step == 1.) param->InitBool(p.name, p.initial >= .5);
    else if (p.exponential) param->InitDouble(p.name, p.initial, p.minimum, p.maximum, p.step, p.unit, 0, "", IParam::ShapeExp());
    else param->InitDouble(p.name, p.initial, p.minimum, p.maximum, p.step, p.unit);
    if (i == grid_performance::Env1Threshold || i == grid_performance::Env2Threshold) param->SetDisplayText(grid_performance::kThresholdOff, "Off");
  }
  {
    // Every slot shares its controls' curves; slot 0's parameters stand for all of them.
    std::array<const IParam*, parameter_layout::slotControls> slotCurves{};
    for (int control = 0; control < parameter_layout::slotControls; ++control)
      slotCurves[control] = GetParam(SlotParam(0, control));
    mModulationMatrix.Bind(slotCurves, {GetParam(kParallelBlend), GetParam(PerformanceParam(grid_performance::LaneAGain)),
                                        GetParam(PerformanceParam(grid_performance::LaneBGain)),
                                        GetParam(PerformanceParam(grid_performance::CrossoverFrequency))});
  }
  const auto prepared =
    nam_library::PrepareUserSettings(CaptureSettingsFile(), user_paths::LegacySettingsFile(), user_paths::ContentFolder());
  const auto& librarySettings = prepared.settings;
  mLibraryDefaultSaveFailed = !prepared.saved;
  mRescanOnStartup = librarySettings.rescanOnStartup;
  mShowVisualizations = librarySettings.showVisualizations;
  mShowMainMacros = librarySettings.showMainMacros;
  mPresetCrossfade = librarySettings.presetCrossfade;
  mUiScalePercent = nam_library::SnapUiScalePercent(librarySettings.uiScalePercent);
  mBrowserTextSize = std::clamp(librarySettings.browserTextSize, -1, 2);
  mIrFolders = librarySettings.irFolders;
  mPresetFolders = librarySettings.presetFolders;
  mEmptyRig = _CurrentRig(); // A fresh instance is the empty grid New returns to.
  // Legacy starter presets can be the only entries in an index from an older version.
  // Keep recognizing them so that cache still triggers a scan for the user's files.
  const auto canonicalFolder = [](const std::filesystem::path& folder) {
    std::error_code error;
    const auto canonical = std::filesystem::weakly_canonical(folder, error);
    return error ? folder : canonical;
  };
  const auto presets = canonicalFolder(user_paths::ContentFolder() / "Presets");
  const auto examples = canonicalFolder(presets / "Drive Examples");
  mFactoryLibraryFiles = {nam_library::PathText(presets / "Empty.ngrid")};
  for (const char* name : {"Drive - Screamer", "Drive - Rodent", "Drive - Bass Edge", "Drive - Parallel OD",
                          "Drive - Sustain Fuzz", "Drive - Cascaded Preamp", "Drive - Treble Drive", "Drive - Blues OD",
                          "Drive - Transparent OD", "Drive - Vintage Fuzz", "Drive - Bender Fuzz", "Drive - Octave Fuzz",
                          "Drive - Gated Fuzz", "Drive - Sub Fuzz", "Boost - Flat", "Boost - Tight", "Boost - Warm",
                          "Bass - Split Warm", "Bass - Split Edge"})
    mFactoryLibraryFiles.push_back(nam_library::PathText(examples / (std::string(name) + ".ngrid")));
  SetLibraryFolders(nam_library::FileKind::NAM, librarySettings.namFolders);

  static_assert(PLUG_WIDTH == grid_layout::width && PLUG_HEIGHT == grid_layout::height, "config.h and GridLayout.h must agree");
  mMakeGraphicsFunc = [&]() {

#ifdef OS_IOS
    auto scaleFactor = GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT) * 0.85f;
#else
    const int maxPct = user_paths::MaxFittingUiScalePercent(PLUG_WIDTH, PLUG_HEIGHT);
    const int effectivePct = std::min(mUiScalePercent, maxPct);
    auto scaleFactor = static_cast<float>(effectivePct) * 0.01f;
#endif

    return MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, scaleFactor);
  };

  mLayoutFunc = [&](IGraphics* ui) {
    mUILifetime = std::make_shared<int>(0);
    ui->AttachCornerResizer(EUIResizerMode::Scale, false);
    ui->AttachTextEntryControl();
    ui->EnableMouseOver(true);
    ui->EnableTooltips(true);
#ifdef OS_LINUX
    const auto font = embedded_font::Roboto();
    ui->LoadFont("Roboto-Regular", const_cast<unsigned char*>(font.data()), static_cast<int>(font.size()));
#else
    ui->LoadFont("Roboto-Regular", ROBOTO_FN);
#endif
    const auto b = ui->GetBounds();
    const auto compact = grid_ui::Style();
    ui->AttachControl(new grid_ui::DropBackground(b, COLOR_BLACK));
    // The logo matches the header boxes' height, with equal left, top and bottom margins.
    ui->AttachControl(new grid_ui::Logo(IRECT(grid_layout::headerTop, grid_layout::headerTop, grid_layout::headerBottom, grid_layout::headerBottom)));
    ui->AttachControl(new ITextControl(IRECT(50, 8, 160, 48), PLUG_NAME, grid_ui::Text(28.f)));
    using namespace grid_layout;
    const auto header = [](int left, int right) { return IRECT(left, headerTop, right, headerBottom); };
    for (int scene = 0; scene < 3; ++scene)
      ui->AttachControl(new grid_ui::SceneButton(header(sceneLeft + scenePitch * scene, sceneLeft + scenePitch * scene + sceneWidth), scene));
    ui->AttachControl(new NAMRigPresetControl(header(presetLeft, presetRight)), kCtrlTagPresetName);
    ui->AttachControl(new grid_ui::Button(header(previousLeft, previousLeft + arrowWidth), [this](IControl*) { StepRigPreset(-1); }, "<"), kCtrlTagPresetPrevious);
    ui->AttachControl(new grid_ui::Button(header(nextLeft, nextLeft + arrowWidth), [this](IControl*) { StepRigPreset(1); }, ">"), kCtrlTagPresetNext);
    ui->AttachControl(new grid_ui::Button(header(newLeft, newLeft + fileButtonWidth), [this](IControl*) {
      if (!ConfirmNewRig()) return;
      const auto error = NewRig();
      if (!error.empty() && GetUI()) _ShowMessageBox(GetUI(), error.c_str(), "New rig", EMsgBoxType::kMB_OK);
    }, "New", grid_ui::Icon::New, true), kCtrlTagPresetNew)->SetTooltip("New rig: start an empty rig. Library folders and tuner settings stay.");
    ui->AttachControl(new NAMRigSaveControl(header(saveLeft, saveLeft + fileButtonWidth)), kCtrlTagPresetSave);
    ui->AttachControl(new grid_ui::Button(header(undoLeft, undoLeft + fileButtonWidth), [this](IControl*) { Undo(); },
      "Undo", grid_ui::Icon::Undo, true), kCtrlTagUndo)->SetTooltip("Undo last rig or parameter change (Ctrl/Cmd+Z).");
    ui->AttachControl(new grid_ui::Button(header(redoLeft, redoLeft + fileButtonWidth), [this](IControl*) { Redo(); },
      "Redo", grid_ui::Icon::Redo, true), kCtrlTagRedo)->SetTooltip("Redo last undone change (Ctrl/Cmd+Shift+Z or Ctrl/Cmd+Y).");
    ui->AttachControl(new grid_ui::Button(header(modulationLeft, modulationRight), [this](IControl* caller) {
      CloseSignalMonitor();
      caller->GetUI()->GetControlWithTag(kCtrlTagTuner)->Hide(true);
      caller->GetUI()->GetControlWithTag(kCtrlTagSettingsBox)->Hide(true);
      caller->GetUI()->GetControlWithTag(kCtrlTagPerformance)->Hide(false);
    }, "Modulation", grid_ui::Icon::Modulation))->SetTooltip("Modulation sources, macros and the modulation matrix.");
    ui->AttachControl(new grid_ui::Button(
      header(settingsLeft, settingsRight),
      [this](IControl* caller) {
        CloseSignalMonitor();
        if (mRoutingOpen) SetRoutingOpen(false);
        caller->GetUI()->GetControlWithTag(kCtrlTagTuner)->Hide(true);
        caller->GetUI()->GetControlWithTag(kCtrlTagSettingsBox)->Hide(false);
      },
      "Settings", grid_ui::Icon::Settings, true))->SetTooltip("Settings: library folders, scanning, visualizations and preset switching.");
    ui->AttachControl(new grid_ui::Toggle(header(tunerLeft, tunerRight), kTunerActive, "Tuner", true, grid_ui::Icon::Tuner), kCtrlTagTunerButton)
      ->SetTooltip("Show the tuner in place of the module editor; click again or select a slot to leave it. "
                   "Automatable; mutes the output while on unless Mute output is off.");
    ui->AttachControl(new grid_ui::EditorBackground(IRECT(0, editorTop, width, height)));
    ui->AttachControl(new grid_ui::Wiring(b));
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
    {
      const float left = grid_layout::cardLeft + grid_layout::columnPitch * (slot % 4);
      const float top = grid_layout::cardTop + grid_layout::rowPitch * static_cast<float>(slot / 4);
      ui->AttachControl(new NAMGridSlotControl(IRECT(left, top, left + grid_layout::cardWidth, top + grid_layout::cardHeight), slot),
                        kCtrlTagGridSlotBase + static_cast<int>(slot));
    }
    ui->AttachControl(new grid_ui::FlowKnob(IRECT(4, 67, grid_layout::sidebarRight, 135), PerformanceParam(grid_performance::InputGain), "IN"))
      ->SetTooltip("Input gain before every grid module. Double-click to reset to 0 dB.");
    ui->AttachControl(new grid_ui::FlowKnob(IRECT(sideCenterX - 36, 235, sideCenterX + 36, 303), kParallelBlend, "A / B"))
      ->SetTooltip("Lane balance: 0% is A, 50% is both lanes equally, 100% is B.");
    ui->AttachControl(new grid_ui::RoutingButton(IRECT(sideCenterX - 28, 316, sideCenterX + 28, 360)), kCtrlTagRoutingButton);
    ui->AttachControl(new grid_ui::FlowKnob(IRECT(sideCenterX - 36, 379, sideCenterX + 36, 447), kOutputLevel, "OUT"))
      ->SetTooltip("Final output gain after the complete grid.");
    // Stereo L/R bars beside the IN and OUT knobs, apart from the first and last cards' own level
    // strips; the peak readouts stay clear of the wiring.
    ui->AttachControl(new grid_ui::FlowMeter(IRECT(inputMeterLeft, 68, inputMeterLeft + 7, 140), IRECT(4, 140, sidebarRight, 158), -1), kCtrlTagInputMeter);
    ui->AttachControl(new grid_ui::FlowMeter(IRECT(outputMeterLeft, 380, outputMeterLeft + 7, 452), IRECT(sideCenterX - 32, 450, sideCenterX + 36, 468), 16), kCtrlTagOutputMeter);
    ui->AttachControl(new NAMGridMacroControl(IRECT(0, 170, sidebarRight, 468)), kCtrlTagMainMacros)->Hide(!mShowMainMacros);
    // Each output meter opens its slot's monitor; pad the thin strip for clicking.
    for (int slot = 0; slot < 16; ++slot)
    {
      const float left = cardLeft + columnPitch * (slot % 4) + cardWidth;
      const float top = cardTop + rowPitch * (slot / 4);
      ui->AttachControl(new grid_ui::SlotMeterTap(IRECT(left + 2.f, top + 3.f, left + 10.f, top + cardHeight - 3.f), slot));
      // An input meter shows the preceding output; Pre 1's input is the grid input.
      const float input = cardLeft + columnPitch * (slot % 4);
      ui->AttachControl(new grid_ui::SlotMeterTap(IRECT(input - 10.f, top + 3.f, input - 2.f, top + cardHeight - 3.f), slot - 1, true));
    }
    ui->AttachControl(new NAMGridSignalMonitorControl(IRECT(0, editorTop, width, height)), kCtrlTagSignalMonitor)->Hide(true);
    ui->AttachControl(new NAMGridSettingsControl(b), kCtrlTagSettingsBox)->Hide(true);
    ui->AttachControl(new NAMGridTunerControl(IRECT(0, grid_layout::editorTop, grid_layout::width, grid_layout::height)), kCtrlTagTuner)->Hide(true);
    ui->AttachControl(new NAMGridRoutingControl(IRECT(0, grid_layout::editorTop, grid_layout::width, grid_layout::height)), kCtrlTagRouting)->Hide(true);
    ui->AttachControl(new NAMGridPerformanceControl(b), kCtrlTagPerformance)->Hide(true);
    ui->AttachControl(new NAMLibraryBrowserControl(b), kCtrlTagLibraryBrowser)->Hide(true);
    ui->AttachControl(new NAMModulePresetNameControl(b), kCtrlTagModulePresetName);
    ui->SetKeyHandlerFunc([this, ui](const IKeyPress& key, bool keyUp) {
      // Text entry is dispatched first by iPlug; suppress shortcuts until its panel closes.
      if (!ui->GetControlWithTag(kCtrlTagModulePresetName)->IsHidden()) return true;
      auto* browser = ui->GetControlWithTag(kCtrlTagLibraryBrowser);
      if (!browser->IsHidden())
      {
        // iPlug consumes Escape key-down while editing. The release still reaches
        // this handler, so close the browser before another input event arrives.
        if (keyUp && key.VK != kVK_ESCAPE) return true;
        return browser->As<NAMLibraryBrowserControl>()->HandleKey(key);
      }
      auto* performance = ui->GetControlWithTag(kCtrlTagPerformance);
      if (!keyUp && key.VK == kVK_ESCAPE && !performance->IsHidden()) { performance->Hide(true); return true; }
      if (!keyUp && key.VK == kVK_ESCAPE && IsSignalMonitorOpen()) { CloseSignalMonitor(); return true; }
      auto* tuner = ui->GetControlWithTag(kCtrlTagTuner);
      if (!keyUp && key.VK == kVK_ESCAPE && !tuner->IsHidden())
      {
        grid_ui::DisableTunerFromUI(ui);
        tuner->Hide(true);
        return true;
      }
      auto* settings = ui->GetControlWithTag(kCtrlTagSettingsBox);
      if (!keyUp && key.VK == kVK_ESCAPE && !settings->IsHidden())
      {
        settings->Hide(true);
        return true;
      }
      if (!keyUp && key.VK == kVK_ESCAPE && mRoutingOpen)
      {
        SetRoutingOpen(false);
        return true;
      }
      // Pages own the keyboard, including Delete/Backspace, even outside their child controls.
      if (!performance->IsHidden() || !tuner->IsHidden() || !settings->IsHidden() || mRoutingOpen || IsSignalMonitorOpen())
        return true;
      if (!keyUp && key.C && !key.A && key.VK == 'Z')
      {
        if (key.S) Redo(); else Undo();
        return true;
      }
      if (!keyUp && key.C && !key.A && !key.S && key.VK == 'Y')
      {
        Redo();
        return true;
      }
      if (!keyUp && !key.C && !key.A && !key.S && (key.VK == kVK_DELETE || key.VK == kVK_BACK))
      {
        if (GetSlotEffect(mSelectedSlot) != SlotEffect::NAM || !GetSlotPath(mSelectedSlot).empty())
          ClearSlot(mSelectedSlot);
        return true;
      }
      return false;
    });
    ui->ForAllControlsFunc([](IControl* control) { control->SetDirty(false); });
    _UpdatePresetControls();
    _UpdateUndoControls();
  };
}

NeuralAmpModeler::~NeuralAmpModeler()
{
  mUILifetime.reset();
#ifdef OS_LINUX
  // Without host timer support the Linux idle timer is a thread: finish its ticks before
  // members go away.
  StopIdleTimer();
#endif
  _DeallocateIOPointers();
}

void NeuralAmpModeler::ProcessBlock(iplug::sample** inputs, iplug::sample** outputs, int nFrames)
{
  // CLAP dispatches dynamic tail notifications on the audio thread.
  _UpdateTailSize();

  const size_t numChannelsExternalIn = (size_t)NInChansConnected();
  const size_t numChannelsExternalOut = (size_t)NOutChansConnected();
  const size_t numChannelsInternal = kNumChannelsInternal;
  const size_t numFrames = (size_t)nFrames;
  const double rawSampleRate = GetSampleRate();
  const double sampleRate = std::isfinite(rawSampleRate) && rawSampleRate > 0. ? rawSampleRate : mSampleRatePrepared;

  if (nFrames <= 0)
    return;
  if (numFrames > _GetBufferNumFrames() || mInputPointers == nullptr)
  {
    for (size_t c = 0; c < numChannelsExternalOut; ++c)
      std::fill_n(outputs[c], numFrames, 0.);
    return; // malformed host block; reactivation must prepare the new maximum
  }
  std::fenv_t fe_state;
  std::feholdexcept(&fe_state);
  disable_denormals();
  const bool metering = mEditorOpen.load(std::memory_order_relaxed);
  if (metering != mMetering)
  {
    for (auto& candidate : mGrids)
    {
      candidate.EnableLaneMetering(metering);
      for (auto& stage : candidate.stages) stage.EnableMetering(metering);
    }
    mMetering = metering;
    mMeterFrames = 0;
  }
  // A rig switch first holds the audible rig's controls while the next rig is prepared.
  const auto transition = mRigTransition.Begin();
  const bool holding = transition == RigTransition::kHolding;
  const bool switching = transition == RigTransition::kRunning;
  auto& held = mHeldGlobals.Values()[0];
  if (mRigTransition.Started())
  {
    // Freeze the outgoing rig exactly as it last sounded; the new rig reads fresh controls.
    if (mLastModulated)
      for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
        mOutgoingControls[slot] = (mLastModulatedSlots & (1u << slot)) ? mAnimatedControls[slot] : mAudioControls.Values()[slot];
    else
      mOutgoingControls = mAudioControls.Values();
    mOutgoingRouting = grid_performance::Route(held.performance);
    mOutgoingBlend = held.blend;
    mOutgoingInputGain = mGlobalInputGain;
    mOutgoingOutputGain = mMasterGain;
    mOutgoingGrid = mAudibleGrid;
    mAudibleGrid = mRigTransition.Target();
    mPedalActiveCC.fill(0);
    mPedalKnob.fill(-1.);
    mWahActiveCC.fill(0);
    mWahKnob.fill(-1.);
    mVst3Relay.Reset();
    mLastPedalRelayEpoch = mPedalRelayEpoch.load(std::memory_order_acquire);
  }
  if (!holding)
  {
    const uint32_t relayEpoch = mPedalRelayEpoch.load(std::memory_order_acquire);
    if (relayEpoch != mLastPedalRelayEpoch)
    {
      mLastPedalRelayEpoch = relayEpoch;
      mPedalActiveCC.fill(0);
      mPedalKnob.fill(-1.);
      mWahActiveCC.fill(0);
      mWahKnob.fill(-1.);
      mVst3Relay.Reset();
    }
    _RefreshAudioGlobals();
    if (mRigTransition.Started())
    {
      mGlobalInputGain = held.inputGain;
      mMasterGain = held.outputGain;
    }
  }
  // Preserve host stereo until a mono NAM slot explicitly collapses it.
  _ProcessInput(inputs, numFrames, numChannelsExternalIn, numChannelsInternal, held.inputGain);
  if (metering)
    mInputSender.ProcessBlock(mInputPointers, numFrames, kCtrlTagInputMeter, static_cast<int>(numChannelsInternal));
  mTuner.Enable(IsTunerActive());
  mTuner.Push(mInputPointers[0], mInputPointers[1], nFrames, sampleRate);
  for (size_t channel = 0; channel < numChannelsInternal; ++channel)
    std::copy_n(mInputPointers[channel], nFrames, mOutputPointers[channel]);
  const bool outgoing = switching && mRigTransition.OutgoingAudible();
  if (outgoing)
    for (size_t channel = 0; channel < mOutgoingBuffers.size(); ++channel)
    {
      const auto* src = numChannelsExternalIn ? inputs[std::min(channel, numChannelsExternalIn - 1)] : nullptr;
      auto* dst = mOutgoingBuffers[channel].data();
      if (src)
        for (size_t s = 0; s < numFrames; ++s)
          dst[s] = src[s] * mOutgoingInputGain;
      else
        std::fill_n(dst, numFrames, 0.);
    }
  auto& controls = mAudioControls.Values();
  const double tempo = GetTempo();
  // Song-position sources need the host's beat timeline; iPlug2 leaves -1 without one.
  const bool playing = GetTransportIsRunning() && GetPPQPos() != -1.;
  const double blockBeats = GetPPQPos(), beatsPerFrame = tempo / (60. * sampleRate);
  // A held rig keeps the controls it last used; new values wait in the cache.
  for (size_t slot = 0; !holding && slot < controls.size(); ++slot)
  {
    _RefreshAudioSlot(slot);
    // Host tempo can change without a parameter notification.
    controls[slot].utility.tempo = tempo;
    // Volume Pedal and Wah each follow their MIDI CC from the first message until
    // Position itself changes, then Position until the next message: last move wins.
    // Every matching slot receives the broadcast CC on the same block.
    auto& utility = controls[slot].utility;
    const auto followCC = [&](int cc, double position, double& lastKnob, int& activeCC) {
      if (position != lastKnob || cc != activeCC)
      {
        lastKnob = position;
        activeCC = 0;
      }
      if (cc >= 1 && cc < static_cast<int>(mMidiCCValue.size()) && mMidiCCChanged[cc])
        activeCC = cc;
      return activeCC ? mMidiCCValue[activeCC] / 127. : -1.;
    };
    utility.midiPedal = followCC(static_cast<int>(std::lround(utility.extra.volumePedal[5])),
                                 utility.extra.volumePedal[0], mPedalKnob[slot], mPedalActiveCC[slot]);
    utility.wahMidiPedal = followCC(static_cast<int>(std::lround(utility.wahCC)),
                                    utility.wah[0], mWahKnob[slot], mWahActiveCC[slot]);
    controls[slot].utility.constantDry = held.performance[grid_performance::MixLaw] >= .5;
    controls[slot].utility.trails = held.performance[grid_performance::Trails] >= .5;
  }
#ifdef VST3_API
  // VST3 maps each MIDI CC to a single Position parameter via getMidiControllerAssignment.
  // Mirror genuine moves on that primary real Volume Pedal or Wah slot to sibling real
  // Volume Pedal / Wah slots on the same CC without letting hidden slots hijack CCs or
  // broadcasting restored positions on activation/recall.
  if (!holding)
  {
    const uint32_t pedalMask = mPedalMask.load(std::memory_order_acquire);
    if (pedalMask != 0 || mHadPedalSlots)
    {
      mHadPedalSlots = pedalMask != 0;
      std::array<grid_midi::Vst3PedalRelay<FixedNAMGrid::kSlots>::SlotInput, FixedNAMGrid::kSlots> relaySlots{};
      std::array<double, FixedNAMGrid::kSlots> volMidiOut{}, wahMidiOut{};
      for (size_t slot = 0; slot < controls.size(); ++slot)
      {
        const auto& u = controls[slot].utility;
        relaySlots[slot] = {
          (pedalMask & (1u << slot)) != 0,
          (pedalMask & (1u << (slot + FixedNAMGrid::kSlots))) != 0,
          static_cast<int>(std::lround(u.extra.volumePedal[5])),
          u.extra.volumePedal[0],
          static_cast<int>(std::lround(u.wahCC)),
          u.wah[0]
        };
        volMidiOut[slot] = u.midiPedal;
        wahMidiOut[slot] = u.wahMidiPedal;
      }
      mVst3Relay.ProcessBlock(relaySlots, mPedalKnob, mPedalActiveCC, volMidiOut,
                              mWahKnob, mWahActiveCC, wahMidiOut, mMidiCCValue, mMidiCCChanged);
      for (size_t slot = 0; slot < controls.size(); ++slot)
      {
        controls[slot].utility.midiPedal = volMidiOut[slot];
        controls[slot].utility.wahMidiPedal = wahMidiOut[slot];
      }
    }
  }
#endif
  const auto& performance = held.performance;
  const auto routing = grid_performance::Route(performance);
  const double blend = held.blend;
  auto& grid = mGrids[mAudibleGrid];
  // The one spectrum/scope capture follows the selected slot of the audible grid.
  if (const int slot = metering ? mSpectrumSlot.load(std::memory_order_relaxed) : -1;
      slot != mCaptureSlot || mAudibleGrid != mCaptureGrid)
  {
    for (auto& candidate : mGrids)
      for (auto& stage : candidate.stages) stage.AttachCapture(nullptr);
    if (slot >= 0 && slot < static_cast<int>(FixedNAMGrid::kSlots)) grid.stages[slot].AttachCapture(&mSignalCapture);
    mCaptureSlot = slot; mCaptureGrid = mAudibleGrid;
  }
  const unsigned monitorRequest = mMonitorRequest.load(std::memory_order_acquire);
  const int monitorPoint = metering ? static_cast<int>(monitorRequest & 31u) - 3 : -3;
  const unsigned monitorGeneration = monitorRequest >> 5;
  if (monitorPoint != mAudioMonitorPoint || monitorGeneration != mAudioMonitorGeneration || mAudioMonitorGrid != mAudibleGrid)
  {
    mMonitorCapture.Clear(); mMonitorAccumulator = {};
    mAudioMonitorPoint = monitorPoint; mAudioMonitorGeneration = monitorGeneration; mAudioMonitorGrid = mAudibleGrid;
  }
  for (int i = 0; i < 2; ++i)
    mGrids[i].AttachMonitor(i == mAudibleGrid ? monitorPoint : -3,
      monitorPoint >= 0 && monitorPoint < 16 ? &mMonitorCapture : nullptr, &mMonitorAccumulator);
  if (monitorPoint == -1)
    for (int i = 0; i < nFrames; ++i)
    {
      mMonitorCapture.Push(mInputPointers[0][i], mInputPointers[1][i]);
      mMonitorAccumulator.Push(mInputPointers[0][i], mInputPointers[1][i]);
    }
  // A dip leaves the incoming rig silent at first; it starts once it becomes audible.
  const bool incoming = !switching || mRigTransition.IncomingAudible(nFrames);
  mLastModulated = incoming && mModulation.Active(performance);
  if (mLastModulated)
  {
    // A bounded control quantum avoids audio-rate model inference and keeps
    // modulation responsive without allocating or writing host parameters.
    // Copy only modulated slots once per callback; unmodulated slots point directly to controls.
    uint16_t modulatedSlots = 0;
    for (int row = 0; row < grid_performance::rows; ++row)
    {
      if (!grid_performance::RowActive(performance, row)) continue;
      const int slot = static_cast<int>(performance[grid_performance::RowParam(row, grid_performance::RowSlot)]);
      const int control = static_cast<int>(performance[grid_performance::RowParam(row, grid_performance::RowDestination)]);
      if (slot >= 0 && slot < static_cast<int>(FixedNAMGrid::kSlots) && grid_modulation::Modulatable(control))
        modulatedSlots |= static_cast<uint16_t>(1u << slot);
    }
    std::array<const FixedNAMGrid::Controls*, FixedNAMGrid::kSlots> slotPtrs{};
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
    {
      if ((modulatedSlots & (1u << slot)) != 0)
      {
        mAnimatedControls[slot] = controls[slot];
        slotPtrs[slot] = &mAnimatedControls[slot];
      }
      else
      {
        slotPtrs[slot] = &controls[slot];
      }
    }
    mLastModulatedSlots = modulatedSlots;
    // Each follower listens at the grid input or after its own chosen slot.
    std::array<int, grid_performance::sourceInstances> taps;
    for (int instance = 0; instance < grid_performance::sourceInstances; ++instance)
    {
      taps[instance] = std::clamp(static_cast<int>(performance[grid_performance::SourceParam(grid_performance::Env1Input, instance)]), 0, 16) - 1;
      grid.SetTap(taps[instance], instance);
    }
    // Every MIDI note-on of this block, in frame order.
    for (int i = 0; i < mNoteCount; ++i) mNoteFrames[i] = std::clamp(mNoteFrames[i], 0, nFrames - 1);
    std::sort(mNoteFrames.begin(), mNoteFrames.begin() + mNoteCount);
    int nextNote = 0;
    const bool dynamic = mModulation.DynamicAssignments(performance);
    const int inputPrefix = dynamic ? grid_modulation::Matrix::IndependentInputPrefix(performance) : 0;
    if (inputPrefix > 0)
    {
      grid_modulation::Matrix::Targets targets;
      const int modulated = grid_modulation::Matrix::Collect(performance, mModulation, targets);
      grid_modulation::Matrix::Restore(mAnimatedControls, controls, targets, modulated);
      double initialBlend = blend;
      auto initialRouting = routing;
      mModulationMatrix.Apply(mAnimatedControls, initialBlend, initialRouting, targets, modulated);
      grid.ProcessInputPrefixSlots(mOutputPointers[0], nFrames, slotPtrs, inputPrefix, mModulation.Quantum(), mOutputPointers[1]);
    }
    for (int offset = 0; offset < nFrames;)
    {
      // Keep the first control quantum for block-dependent gain transitions.
      // Once those targets settle, static macro rows can batch the remainder.
      // A dynamic primary or Via source retains the original control schedule.
      const int count = dynamic || offset == 0 ? std::min(mModulation.Quantum(), nFrames - offset) : nFrames - offset;
      // Destinations are fixed for the block; only their amounts change per quantum.
      grid_modulation::Matrix::Targets targets;
      const int modulated = grid_modulation::Matrix::Collect(performance, mModulation, targets);
      grid_modulation::Matrix::Restore(mAnimatedControls, controls, targets, modulated);
      double animatedBlend = blend;
      auto animatedRouting = routing;
      mModulationMatrix.Apply(mAnimatedControls, animatedBlend, animatedRouting, targets, modulated);
      grid.ProcessSlots(mOutputPointers[0] + offset, count, slotPtrs, animatedBlend, mOutputPointers[1] + offset,
                        animatedRouting, inputPrefix);
      // This quantum's notes, as frames within it.
      std::array<int, kMaxNotesPerBlock> notes;
      int noteCount = 0;
      for (; nextNote < mNoteCount && mNoteFrames[nextNote] < offset + count; ++nextNote)
        notes[noteCount++] = mNoteFrames[nextNote] - offset;
      const auto left = [&](int instance) {
        return taps[instance] < 0 ? mInputPointers[0] + offset
                                 : grid.TapLeft(instance) + (taps[instance] < inputPrefix ? offset : 0);
      };
      const auto right = [&](int instance) -> const double* {
        if (taps[instance] < 0) return mInputPointers[1] + offset;
        const auto* tap = grid.TapRight(instance);
        return tap ? tap + (taps[instance] < inputPrefix ? offset : 0) : nullptr;
      };
      mModulation.Advance(left(0), right(0), count, performance, tempo, notes.data(), noteCount, left(1), right(1),
                          {playing, blockBeats + offset * beatsPerFrame});
      offset += count;
    }
  }
  else
  {
    mModulation.Idle();
    for (int instance = 0; instance < grid_performance::sourceInstances; ++instance) grid.SetTap(-1, instance);
    if (incoming)
      grid.Process(mOutputPointers[0], nFrames, controls, blend, mOutputPointers[1], routing);
  }
  // Filter each rig in its own signal domain, before applying its output gain.
  auto** hpfPointers = incoming ? mHighPass[mAudibleGrid].Process(mOutputPointers, numChannelsInternal, numFrames)
                                : mOutputPointers;
  if (switching)
  {
    sample* outgoingPointers[]{mOutgoingBuffers[0].data(), mOutgoingBuffers[1].data()};
    sample** filteredOutgoing = nullptr;
    if (outgoing)
    {
      mGrids[mOutgoingGrid].Process(outgoingPointers[0], nFrames, mOutgoingControls, mOutgoingBlend,
                                   outgoingPointers[1], mOutgoingRouting);
      filteredOutgoing = mHighPass[mOutgoingGrid].Process(outgoingPointers, numChannelsInternal, numFrames);
    }
    for (int i = 0; i < nFrames; ++i)
    {
      mMasterGain = held.outputGain + mMasterCoefficient * (mMasterGain - held.outputGain);
      const double in = mRigTransition.IncomingGain() * mMasterGain;
      const double out = outgoing ? mRigTransition.OutgoingGain() * mOutgoingOutputGain : 0.;
      hpfPointers[0][i] = in * hpfPointers[0][i] + (outgoing ? out * filteredOutgoing[0][i] : 0.);
      hpfPointers[1][i] = in * hpfPointers[1][i] + (outgoing ? out * filteredOutgoing[1][i] : 0.);
      mRigTransition.Advance();
    }
    if (mRigTransition.Done())
      mRigTransition.Finish(); // The outgoing grid is not touched again.
  }
  mNoteCount = 0; // Notes act within their own block only.
  mMidiCCChanged.fill(false);
  if (metering) mMeterFrames += nFrames;
  const int meterInterval = std::max(1, static_cast<int>(sampleRate / 30.));
  const bool sendMeters = mMeterFrames >= meterInterval;
  if (sendMeters)
  {
    mLaneMeterSender.PushData({kCtrlTagRoutingView, {grid.TakeLanePeaks()}});
    mMeterFrames %= meterInterval;
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
    {
      mSlotMeterSender.PushData({kCtrlTagGridSlotBase + static_cast<int>(slot), {grid.stages[slot].TakeMeter()}});
      if (grid.stages[slot].TakeLoFiHistory(mLoFiPacket.vals[0]))
      {
        mLoFiPacket.ctrlTag = kCtrlTagGridSlotBase + static_cast<int>(slot);
        mLoFiHistorySender.PushData(mLoFiPacket);
      }
    }
    if (const int slot = mSpectrumSlot.load(std::memory_order_relaxed); slot >= 0 && slot < static_cast<int>(FixedNAMGrid::kSlots))
    {
      // The packet is a member: a 20 KB window does not belong on a host's audio-thread stack.
      if (grid.stages[slot].TakeSignalWindow(mSignalPacket.vals[0]))
      {
        mSignalPacket.ctrlTag = kCtrlTagGridSlotBase + slot;
        mSlotSignalSender.PushData(mSignalPacket);
      }
    }
  }
  // Mono host outputs downmix; stereo host outputs retain independent channels.
  _ProcessOutput(hpfPointers, outputs, numFrames, numChannelsInternal, numChannelsExternalOut, held.outputGain, !switching);
  if (metering)
    mOutputSender.ProcessBlock(
      outputs, nFrames, kCtrlTagOutputMeter, static_cast<int>(std::min(size_t{2}, numChannelsExternalOut)));
  if (monitorPoint == 16)
    for (int i = 0; i < nFrames; ++i)
    {
      const double l = outputs[0][i], r = numChannelsExternalOut > 1 ? outputs[1][i] : l;
      mMonitorCapture.Push(l, r); mMonitorAccumulator.Push(l, r);
    }
  if (sendMeters && monitorPoint != -3)
  {
    auto& packet = mMonitorPacket.vals[0];
    packet.point = monitorPoint; packet.generation = monitorGeneration;
    packet.meter = mMonitorAccumulator; mMonitorAccumulator = {};
    packet.hasWindow = mMonitorCapture.Take(packet.window);
    mMonitorSender.PushData(mMonitorPacket);
  }
  std::feupdateenv(&fe_state);
}

void NeuralAmpModeler::_RefreshAudioGlobals()
{
  mHeldGlobals.Refresh(0, [&](auto& g) {
    g.inputGain = GetParam(PerformanceParam(grid_performance::InputGain))->DBToAmp();
    g.outputGain = GetParam(kOutputLevel)->DBToAmp();
    for (int i = 0; i < grid_performance::Count; ++i)
      g.performance[i] = GetParam(PerformanceParam(i))->Value();
    g.blend = GetParam(kParallelBlend)->Value() * .01;
  });
}

void NeuralAmpModeler::_RefreshAudioSlot(size_t slot)
{
  mAudioControls.Refresh(slot, [&](auto& c) {
    grid_modulation::VisitSlotControls(c, [&](int control, auto& field) {
      field = grid_modulation::FieldValue<std::remove_reference_t<decltype(field)>>(GetParam(SlotParam(slot, control))->Value());
    });
  });
}

void NeuralAmpModeler::OnReset()
{
  const auto guard = _LockControls();
  ++mResetEpoch;
  _CancelSlotPreviewIfActive();
  const double rawSampleRate = GetSampleRate();
  const double sampleRate = std::isfinite(rawSampleRate) && rawSampleRate > 0. ? rawSampleRate : 48000.;
  const int maxBlockSize = std::max(1, GetBlockSize());
  mSampleRatePrepared = sampleRate;
  mMaxBlockPrepared = maxBlockSize;
  mMeterFrames = 0;
  mAudioControls.InvalidateAll();
  mHeldGlobals.InvalidateAll();
  mLastModulated = false;
  mLastModulatedSlots = 0;
  mModulation.Reset(sampleRate);
  mNoteCount = 0;
  mMidiCCChanged.fill(false);
  mPedalActiveCC.fill(0);
  mPedalKnob.fill(-1.);
  mWahActiveCC.fill(0);
  mWahKnob.fill(-1.);
  mVst3Relay.Reset();
  mLastPedalRelayEpoch = mPedalRelayEpoch.load(std::memory_order_acquire);
  mMasterGain = GetParam(kOutputLevel)->DBToAmp();
  mGlobalInputGain = GetParam(PerformanceParam(grid_performance::InputGain))->DBToAmp();
  mMasterCoefficient = std::exp(-1. / (.005 * sampleRate));
  _PrepareBuffers(kNumChannelsInternal, maxBlockSize);
  for (auto& channel : mInputArray)
    std::fill(channel.begin(), channel.end(), 0.);
  for (auto& channel : mOutputArray)
    std::fill(channel.begin(), channel.end(), 0.);

  _UpdateTailSize();
  mMonitorCapture.Clear(); mMonitorAccumulator = {}; mAudioMonitorGrid = -1;
  mInputSender.Reset(sampleRate);
  mOutputSender.Reset(sampleRate);
  // Adopt pending slots and prepare them for the new rate and maximum block. Any rig
  // switch is complete: the edited grid is audible and the other one is released.
  mRigTransition.FinishStopped();
  mGrids[1 - mEditGrid].ClearStopped();
  mInactiveGridUsed = false;
  mGrids[mEditGrid].ResetStopped(sampleRate, maxBlockSize);
  for (auto& grid : mGrids) grid.EnableLaneMetering(mMetering);
  mAudibleGrid = mOutgoingGrid = mEditGrid;
  for (auto& buffer : mOutgoingBuffers)
    buffer.assign(maxBlockSize, 0.);
  for (size_t i = 0; i < FixedNAMGrid::kSlots; ++i)
  {
    mRequestedLatencies[i] = mGrids[mEditGrid].stages[i].Latency();
    if (mSlotEffects[i] == SlotEffect::CabinetIR
        && (!mSlotIRPreview[i].valid || (!mSlotIRPreview[i].longIR && mSlotIRPreview[i].hostRate != sampleRate)))
    {
      AdaptiveIR::IRData leftA, leftB;
      std::vector<float> rightA, rightB;
      bool longIR = false;
      if (mGrids[mEditGrid].stages[i].GetIRSourcesStopped(leftA, rightA, leftB, rightB, longIR))
      {
        mSlotIRPreview[i] = grid_response_fft::ComputeDualIRPreview(
          leftA.mRawAudio, rightA, leftA.mRawAudioSampleRate,
          leftB.mRawAudio, rightB, leftB.mRawAudioSampleRate,
          sampleRate, longIR, AdaptiveIR::maximumSeconds);
        ++mSlotIRPreviewRevisions[i];
        SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(i), kMsgTagLoadedModel);
      }
    }
  }
  mHighPass[mEditGrid].Prepare(sampleRate, kNumChannelsInternal, maxBlockSize);
  // Prepare the parameter snapshots before processing resumes. The first block
  // still refreshes any banks changed since this reset.
  _RefreshAudioGlobals();
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
    _RefreshAudioSlot(slot);
  _UpdateLatency();
}

std::vector<std::string>* NeuralAmpModeler::_LibraryFolders(nam_library::FileKind kind)
{
  switch (kind)
  {
    case nam_library::FileKind::NAM: return &mNamFolders;
    case nam_library::FileKind::IR: return &mIrFolders;
    case nam_library::FileKind::RigPreset: return &mPresetFolders;
    default: return nullptr;
  }
}

void NeuralAmpModeler::SetLibraryFolders(nam_library::FileKind kind, std::vector<std::string> folders, bool fromUI)
{
  const auto guard = _LockControls();
  auto* current = _LibraryFolders(kind);
  if (!current)
    return;
  auto normalized = nam_library::NormalizeFolders(folders);
  const bool needsIndex = normalized != *current || (!mLibraryIndexed && !mLibraryScanning);
  *current = std::move(normalized);
  if (needsIndex)
    RescanCaptureFolder(fromUI || mRescanOnStartup);
  if (fromUI)
  {
    auto settings = nam_library::ReadSettings(CaptureSettingsFile());
    // Other instances may have updated the folder lists this edit did not touch.
    switch (kind)
    {
      case nam_library::FileKind::NAM: settings.namFolders = *current; break;
      case nam_library::FileKind::IR: settings.irFolders = *current; break;
      case nam_library::FileKind::RigPreset: settings.presetFolders = *current; break;
      default: break;
    }
    mLibraryDefaultSaveFailed = !nam_library::WriteSettings(CaptureSettingsFile(), settings);
    _NotifyHostStateChanged();
  }
  _UpdateLibraryControls();
}

void NeuralAmpModeler::_ReloadLibraryFolders()
{
  const auto file = CaptureSettingsFile();
  std::error_code error;
  if (file.empty() || !std::filesystem::exists(file, error)) return; // Keep the folders prepared at startup.
  // Only lists the file holds: an unreadable file never empties the library.
  const auto settings = nam_library::ReadSettings(file);
  if (settings.namChosen) SetLibraryFolders(nam_library::FileKind::NAM, settings.namFolders);
  if (settings.irChosen) SetLibraryFolders(nam_library::FileKind::IR, settings.irFolders);
  if (settings.presetChosen) SetLibraryFolders(nam_library::FileKind::RigPreset, settings.presetFolders);
}

std::vector<std::string> NeuralAmpModeler::GetLibraryFolders(nam_library::FileKind kind) const
{
  const auto guard = _LockControls();
  return kind == nam_library::FileKind::NAM ? mNamFolders
         : kind == nam_library::FileKind::IR ? mIrFolders
         : kind == nam_library::FileKind::RigPreset ? mPresetFolders : std::vector<std::string>{};
}
void NeuralAmpModeler::AddLibraryFolder(nam_library::FileKind kind, const char* folder)
{
  auto folders = GetLibraryFolders(kind);
  if (folders.size() < 32)
    folders.emplace_back(folder);
  SetLibraryFolders(kind, std::move(folders), true);
}
void NeuralAmpModeler::RemoveLibraryFolder(nam_library::FileKind kind, size_t index)
{
  auto folders = GetLibraryFolders(kind);
  if (index >= folders.size())
    return;
  folders.erase(folders.begin() + index);
  SetLibraryFolders(kind, std::move(folders), true);
}
void NeuralAmpModeler::SelectSlot(size_t slot)
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots)
    return;
  CloseSignalMonitor();
  mSelectedSlot = slot;
  if (mRoutingOpen) SetRoutingOpen(false); // Choosing a slot shows its editor again.
  // The Tuner button works like selecting a module: choosing a slot leaves the tuner.
  if (IsTunerActive() && GetUI()) grid_ui::DisableTunerFromUI(GetUI());
  mSpectrumSlot.store(mShowVisualizations ? static_cast<int>(slot) : -1, std::memory_order_relaxed);
  if (auto* ui = GetUI())
    for (size_t i = 0; i < FixedNAMGrid::kSlots; ++i)
      if (auto* control = ui->GetControlWithTag(kCtrlTagGridSlotBase + static_cast<int>(i)))
        control->OnMsgFromDelegate(kMsgTagLoadedModel, 0, nullptr);
}

void NeuralAmpModeler::OpenLibraryBrowser(nam_library::BrowserContext context, nam_library::FileKind kind, size_t slot, bool secondaryIR)
{
  if (!nam_library::Allows(context, kind) || (context == nam_library::BrowserContext::Cell && slot >= FixedNAMGrid::kSlots)) return;
  std::error_code indexError;
  const bool hasUserFiles = std::any_of(mLibrary->captures.begin(), mLibrary->captures.end(), [&](const auto& file) {
    return std::none_of(mFactoryLibraryFiles.begin(), mFactoryLibraryFiles.end(), [&](const auto& factory) {
      return nam_library::SamePath(file.path, std::filesystem::u8path(factory));
    });
  });
  if (!mLibraryScanning && (!mLibraryIndexed || !hasUserFiles || !std::filesystem::exists(user_paths::IndexFile(), indexError)))
    RescanCaptureFolder();
  if (auto* ui = GetUI())
  {
    ui->GetControlWithTag(kCtrlTagSettingsBox)->Hide(true);
    ui->GetControlWithTag(kCtrlTagPerformance)->Hide(true);
    CloseSignalMonitor();
    ui->GetControlWithTag(kCtrlTagTuner)->Hide(true);
    ui->GetControlWithTag(kCtrlTagLibraryBrowser)->As<NAMLibraryBrowserControl>()->Open(context, kind, slot, secondaryIR);
  }
}

void NeuralAmpModeler::_NotifyHostStateChanged()
{
#ifdef CLAP_API
  const auto* host = _host.host();
  if (auto* state = static_cast<const clap_host_state*>(host->get_extension(host, CLAP_EXT_STATE)))
    state->mark_dirty(host);
#elif defined(VST3_API)
  Steinberg::FUnknownPtr<Steinberg::Vst::IComponentHandler2> handler(GetComponentHandler());
  if (handler)
    handler->setDirty(true);
#else
  DirtyParametersFromUI();
#endif
}

std::string NeuralAmpModeler::GetSlotPath(size_t slot) const
{
  const auto guard = _LockControls();
  return slot < mSlotPaths.size() ? mSlotPaths[slot].Get() : "";
}

std::string NeuralAmpModeler::GetSlotIR2Path(size_t slot) const
{
  const auto guard = _LockControls();
  return slot < mSlotIR2Paths.size() ? mSlotIR2Paths[slot].Get() : "";
}

bool NeuralAmpModeler::IsSlotLoaded(size_t slot) const
{
  const auto guard = _LockControls();
  return slot < mSlotInfo.size() && mSlotInfo[slot].loaded;
}

bool NeuralAmpModeler::IsSlotIR1Loaded(size_t slot) const
{
  const auto guard = _LockControls();
  return slot < mSlotIR1Loaded.size() && mSlotIR1Loaded[slot];
}

bool NeuralAmpModeler::IsSlotIR2Loaded(size_t slot) const
{
  const auto guard = _LockControls();
  return slot < mSlotIR2Loaded.size() && mSlotIR2Loaded[slot];
}

SlotEffect NeuralAmpModeler::GetSlotEffect(size_t slot) const
{
  const auto guard = _LockControls();
  return slot < mSlotEffects.size() ? mSlotEffects[slot] : SlotEffect::NAM;
}

nam_library::Gear NeuralAmpModeler::GetSlotGear(size_t slot) const
{
  const auto guard = _LockControls();
  return slot < mSlotGear.size() ? mSlotGear[slot] : nam_library::Gear::Unknown;
}

bool NeuralAmpModeler::CanToggleSlotQuality(size_t slot) const
{
  const auto guard = _LockControls();
  return slot < FixedNAMGrid::kSlots && mSlotEffects[slot] == SlotEffect::NAM && mSlotInfo[slot].slimmable;
}

void NeuralAmpModeler::ToggleSlotQuality(size_t slot)
{
  const auto guard = _LockControls();
  if (!CanToggleSlotQuality(slot))
    return;
  const int index = SlotFullParam(slot);
  const double value = GetParam(index)->Value() >= .5 ? 0. : 1.;
  BeginInformHostOfParamChangeFromUI(index);
  SendParameterValueFromUI(index, value);
  SendParameterValueFromDelegate(index, value, true);
  EndInformHostOfParamChangeFromUI(index);
  if (!mPreviewOriginal) _NotifyHostStateChanged();
}

void NeuralAmpModeler::SetSlotEffect(size_t slot, SlotEffect effect, bool fromUI)
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots || !IsValidSlotEffect(effect))
    return;
  std::optional<UndoEntry> undoBefore;
  if (fromUI && !mUndoRestoring && !mPreviewOriginal)
  {
    _CommitPendingGestureUndo();
    undoBefore = _CaptureUndoEntry();
  }
  try
  {
    SlotConfig config{effect};
    if (effect == SlotEffect::NoisePrint) config.noiseProfile = GetNoiseProfile(slot);
    _CommitSlot(slot, PrepareSlot(std::move(config), mSampleRatePrepared, mMaxBlockPrepared), true);
  }
  catch (const std::exception&)
  {
    SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadFailed);
    return;
  }
  if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
  if (fromUI)
    _NotifyHostStateChanged();
}

std::string NeuralAmpModeler::LoadSlot(size_t slot, const char* path)
{
  const auto guard = _LockControls();
  std::optional<UndoEntry> undoBefore;
  if (!mUndoRestoring && !mPreviewOriginal)
  {
    _CommitPendingGestureUndo();
    undoBefore = _CaptureUndoEntry();
  }
  const auto error = _StageSlot(slot, SlotEffect::NAM, path);
  if (error.empty())
  {
    if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
    _NotifyHostStateChanged();
  }
  return error;
}

std::string NeuralAmpModeler::LoadSlotIR(size_t slot, const char* path)
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots) return "Invalid grid slot";
  std::optional<UndoEntry> undoBefore;
  if (!mUndoRestoring && !mPreviewOriginal)
  {
    _CommitPendingGestureUndo();
    undoBefore = _CaptureUndoEntry();
  }
  const bool keepB = mSlotEffects[slot] == SlotEffect::CabinetIR && mSlotIR2Loaded[slot];
  const std::string pathB = keepB ? mSlotIR2Paths[slot].Get() : "";
  const std::string hashB = keepB ? mSlotIR2Hashes[slot] : "";
  const std::string missingPathB = mSlotEffects[slot] == SlotEffect::CabinetIR && !keepB ? mSlotIR2Paths[slot].Get() : "";
  const std::string missingHashB = mSlotEffects[slot] == SlotEffect::CabinetIR && !keepB ? mSlotIR2Hashes[slot] : "";
  const auto length = path && *path ? IRLengthChoice::Detect : IRLengthChoice::Keep;
  const auto error = _StageSlot(slot, SlotEffect::CabinetIR, path ? path : "", {}, pathB, hashB, length);
  if (error.empty())
  {
    if (!missingPathB.empty())
    {
      mSlotIR2Paths[slot].Set(missingPathB.c_str());
      mSlotIR2Hashes[slot] = missingHashB;
      SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
    }
    if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
    _NotifyHostStateChanged();
  }
  return error;
}

std::string NeuralAmpModeler::LoadSlotIR2(size_t slot, const char* path)
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots) return "Invalid grid slot";
  std::optional<UndoEntry> undoBefore;
  if (!mUndoRestoring && !mPreviewOriginal)
  {
    _CommitPendingGestureUndo();
    undoBefore = _CaptureUndoEntry();
  }
  const bool keepA = mSlotEffects[slot] == SlotEffect::CabinetIR && mSlotIR1Loaded[slot];
  const std::string pathA = keepA ? mSlotPaths[slot].Get() : "";
  const std::string hashA = keepA ? mSlotHashes[slot] : "";
  const std::string missingPathA = mSlotEffects[slot] == SlotEffect::CabinetIR && !keepA ? mSlotPaths[slot].Get() : "";
  const std::string missingHashA = mSlotEffects[slot] == SlotEffect::CabinetIR && !keepA ? mSlotHashes[slot] : "";
  const auto length = path && *path ? IRLengthChoice::Detect : IRLengthChoice::Keep;
  const auto error = _StageSlot(slot, SlotEffect::CabinetIR, pathA, hashA, path ? path : "", {}, length);
  if (error.empty())
  {
    if (!missingPathA.empty())
    {
      mSlotPaths[slot].Set(missingPathA.c_str());
      mSlotHashes[slot] = missingHashA;
      SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
    }
    if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
    _NotifyHostStateChanged();
  }
  return error;
}

std::string NeuralAmpModeler::ClearSlotIR2(size_t slot)
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots || mSlotEffects[slot] != SlotEffect::CabinetIR)
    return "Invalid Cabinet IR slot";
  return LoadSlotIR2(slot, "");
}

std::string NeuralAmpModeler::BeginSlotPreview(size_t slot)
{
  const auto guard = _LockControls();
  EndSlotPreview(false);
  if (slot >= FixedNAMGrid::kSlots) return "Invalid grid slot";
  try
  {
    // Prepare a rollback before auditioning: cancellation never needs to reopen a file.
    const auto original = _GetSlotConfig(slot);
    auto rollback = original;
    // Unresolved files already have an empty DSP; retain their path for cancellation.
    if (original.effect == SlotEffect::CabinetIR)
    {
      if (!mSlotIR1Loaded[slot]) rollback.path.clear();
      if (!mSlotIR2Loaded[slot]) rollback.pathB.clear();
    }
    else if (!IsSlotLoaded(slot))
      rollback.path.clear();
    // Capture the undo snapshot BEFORE publishing mPreviewOriginal/mPreviewSlot so SerializeState
    // reads the clean pre-preview rig without substituting into the previous mPreviewSlot.
    auto previewUndo = mUndoRestoring ? std::nullopt : std::optional(_CaptureUndoEntry());
    mPreviewOriginal = std::make_unique<PreparedSlot>(PrepareSlot(std::move(rollback), mSampleRatePrepared, mMaxBlockPrepared));
    mPreviewOriginal->config = original;
    mPreviewUndoBefore = std::move(previewUndo);
    mPreviewSlot = slot;
    mPreviewChoices.clear();
    SelectSlot(slot);
    return {};
  }
  catch (const std::exception& error) { return error.what(); }
}

std::string NeuralAmpModeler::PreviewSlot(SlotEffect effect, const std::string& path)
{
  return _PreviewSlot(effect, path, false);
}

std::string NeuralAmpModeler::PreviewSlotIR2(const std::string& path)
{
  return _PreviewSlot(SlotEffect::CabinetIR, path, true);
}

std::string NeuralAmpModeler::_PreviewSlot(SlotEffect effect, const std::string& path, bool secondaryIR)
{
  const auto guard = _LockControls();
  if (!mPreviewOriginal) return "Preview is unavailable";
  const auto current = _GetSlotConfig(mPreviewSlot);
  const bool cabinet = effect == SlotEffect::CabinetIR;
  const auto& original = *mPreviewOriginal;
  const bool restoreCabinet = cabinet && current.effect != effect && original.config.effect == effect;
  const auto& previous = restoreCabinet ? original.config : current;
  const bool keepOther = cabinet && previous.effect == effect;
  const std::string otherPath = keepOther ? (secondaryIR ? previous.path : previous.pathB) : "";
  const std::string otherHash = keepOther ? (secondaryIR ? previous.hash : previous.hashB) : "";
  const bool otherLoaded = keepOther && (restoreCabinet
    ? (secondaryIR ? original.dsp->ir != nullptr : original.dsp->irB != nullptr)
    : (secondaryIR ? mSlotIR1Loaded[mPreviewSlot] : mSlotIR2Loaded[mPreviewSlot]));
  const auto& currentPath = secondaryIR ? current.pathB : current.path;
  const bool selectedLoaded = secondaryIR ? mSlotIR2Loaded[mPreviewSlot] : mSlotIR1Loaded[mPreviewSlot];
  if (effect == current.effect && path == currentPath && (!cabinet || path.empty() || selectedLoaded))
    return {};
  mPreviewChoices[{current.effect, current.path, current.pathB}] = current;
  try
  {
    SlotConfig config{effect};
    config.path = secondaryIR ? otherPath : path;
    config.pathB = secondaryIR ? path : otherPath;
    const auto found = mPreviewChoices.find({effect, config.path, config.pathB});
    if (found != mPreviewChoices.end()) config = found->second;
    else if (previous.effect == effect) config.values = previous.values;

    // The untargeted IR keeps its identity even when its file is still missing.
    if (otherLoaded && !otherHash.empty() && nam_library::ContentHash(std::filesystem::u8path(otherPath)) != otherHash)
      return secondaryIR ? "IR A content changed; load the file again" : "IR B content changed; load the file again";
    const auto selectedHash = path.empty() ? std::string{} : nam_library::ContentHash(std::filesystem::u8path(path));
    (secondaryIR ? config.hashB : config.hash) = selectedHash;
    (secondaryIR ? config.hash : config.hashB) = otherHash;
    auto processing = config;
    if (!otherLoaded)
      (secondaryIR ? processing.path : processing.pathB).clear();
    const auto length = cabinet && !path.empty() && found == mPreviewChoices.end() ? IRLengthChoice::Detect : IRLengthChoice::Keep;
    auto prepared = PrepareSlot(std::move(processing), mSampleRatePrepared, mMaxBlockPrepared, length);
    config.values[17 + uIRLength] = prepared.config.values[17 + uIRLength];
    prepared.config = std::move(config);
    _CommitSlot(mPreviewSlot, std::move(prepared), true, false);
    return {};
  }
  catch (const std::exception& error) { return error.what(); }
}

void NeuralAmpModeler::EndSlotPreview(bool accept)
{
  const auto guard = _LockControls();
  if (!mPreviewOriginal) return;
  auto original = std::move(mPreviewOriginal);
  auto undoBefore = std::move(mPreviewUndoBefore);
  mPreviewChoices.clear();
  if (accept)
  {
    const auto indices = SlotParamIndices(mPreviewSlot);
    for (size_t i = 0; i < indices.size(); ++i)
      if (GetParam(indices[i])->Value() != original->config.values[i])
      {
        BeginInformHostOfParamChange(indices[i]);
        SetParameterValue(indices[i], GetParam(indices[i])->GetNormalized());
        EndInformHostOfParamChange(indices[i]);
      }
    if (undoBefore && !mUndoRestoring && _CurrentRig() != undoBefore->rig)
      _PushUndoEntry(std::move(*undoBefore));
    _NotifyHostStateChanged();
  }
  else _CommitSlot(mPreviewSlot, std::move(*original), true, false);
}

noise_print::Profile NeuralAmpModeler::GetNoiseProfile(size_t slot) const
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots || mSlotEffects[slot] != SlotEffect::NoisePrint)
    return {};
  return mGrids[mEditGrid].stages[slot].GetNoiseProfile(mNoiseEpochs[slot], mNoiseProfiles[slot]);
}

grid_response_fft::IRPreview NeuralAmpModeler::GetSlotIRPreview(size_t slot, uint64_t* revision) const
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots)
  {
    if (revision) *revision = 0;
    return {};
  }
  if (revision) *revision = mSlotIRPreviewRevisions[slot];
  if (mSlotEffects[slot] != SlotEffect::CabinetIR)
    return {};
  return mSlotIRPreview[slot];
}

SlotConfig NeuralAmpModeler::_GetSlotConfig(size_t slot) const
{
  SlotConfig result;
  result.effect = mSlotEffects[slot];
  result.noiseProfile = GetNoiseProfile(slot);
  result.path = mSlotPaths[slot].Get();
  result.hash = mSlotHashes[slot];
  result.pathB = mSlotIR2Paths[slot].Get();
  result.hashB = mSlotIR2Hashes[slot];
  const auto indices = SlotParamIndices(slot);
  for (size_t i = 0; i < indices.size(); ++i)
    result.values[i] = GetParam(indices[i])->Value();
  result.values[17 + uNoiseLearn] = 0.; // Never copy an in-progress capture.
  return result;
}

std::string NeuralAmpModeler::EditSlot(size_t source, size_t destination, SlotEditMode mode)
{
  const auto guard = _LockControls();
  if (source >= FixedNAMGrid::kSlots || destination >= FixedNAMGrid::kSlots)
    return "Invalid grid slot";
  if (source == destination)
    return "";
  try
  {
    const auto verify = [&](size_t slot) {
      if (!mSlotHashes[slot].empty()
          && nam_library::ContentHash(std::filesystem::u8path(mSlotPaths[slot].Get())) != mSlotHashes[slot])
        throw std::runtime_error("Capture/IR content changed; load the file again before copying or moving it");
      if (!mSlotIR2Hashes[slot].empty()
          && nam_library::ContentHash(std::filesystem::u8path(mSlotIR2Paths[slot].Get())) != mSlotIR2Hashes[slot])
        throw std::runtime_error("IR B content changed; load the file again before copying or moving it");
    };
    verify(source);
    if (mode == SlotEditMode::Swap) verify(destination);
    std::optional<UndoEntry> undoBefore;
    if (!mUndoRestoring && !mPreviewOriginal)
    {
      _CommitPendingGestureUndo();
      undoBefore = _CaptureUndoEntry();
    }
    auto edit = PrepareSlotEdit(
      _GetSlotConfig(source), _GetSlotConfig(destination), mode, mSampleRatePrepared, mMaxBlockPrepared);
    _CommitSlot(destination, std::move(edit.destination), true);
    if (edit.source)
      _CommitSlot(source, std::move(*edit.source), true);
    if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
    _NotifyHostStateChanged();
    return "";
  }
  catch (const std::exception& error)
  {
    return error.what();
  }
}

void NeuralAmpModeler::ClearSlot(size_t slot)
{
  const auto guard = _LockControls();
  if (slot < FixedNAMGrid::kSlots)
  {
    std::optional<UndoEntry> undoBefore;
    if (!mUndoRestoring && !mPreviewOriginal
        && (mSlotEffects[slot] != SlotEffect::NAM || mSlotPaths[slot].GetLength() > 0))
    {
      _CommitPendingGestureUndo();
      undoBefore = _CaptureUndoEntry();
    }
    _ClearModel(slot);
    if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
    _NotifyHostStateChanged();
  }
}

SlotValues NeuralAmpModeler::GetSlotValues(size_t slot) const
{
  SlotValues values{};
  if (slot >= FixedNAMGrid::kSlots) return values;
  const auto indices = SlotParamIndices(slot);
  for (size_t i = 0; i < indices.size(); ++i) values[i] = GetParam(indices[i])->Value();
  return values;
}

void NeuralAmpModeler::ApplyModulePreset(size_t slot, int preset)
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots) return;
  const auto presets = module_presets::For(GetSlotEffect(slot));
  if (preset >= 0 && preset < static_cast<int>(presets.size()))
  {
    const bool record = !mUndoRestoring && !mPreviewOriginal;
    std::vector<std::pair<int, double>> beforeParams;
    if (record)
    {
      _CommitPendingGestureUndo();
      for (int idx : SlotParamIndices(slot))
        if (!_IsUndoIgnoredParam(idx)) beforeParams.emplace_back(idx, GetParam(idx)->GetNormalized());
    }
    {
      UndoSuppressGuard suppress(mUndoRestoring);
      _ApplyModuleValues(slot, module_presets::Values(presets[preset]));
    }
    if (record)
    {
      UndoEntry delta;
      delta.isParamDelta = true;
      for (const auto& [idx, prevNorm] : beforeParams)
        if (GetParam(idx)->GetNormalized() != prevNorm) delta.paramChanges.emplace_back(idx, prevNorm);
      if (!delta.paramChanges.empty()) _PushUndoEntry(std::move(delta));
    }
  }
}

void NeuralAmpModeler::ApplyUserModulePreset(size_t slot, const module_presets::UserPreset& preset)
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots) return;
  std::optional<UndoEntry> undoBefore;
  if (!mUndoRestoring && !mPreviewOriginal)
  {
    _CommitPendingGestureUndo();
    undoBefore = _CaptureUndoEntry();
  }
  {
    UndoSuppressGuard suppress(mUndoRestoring);
    if (GetSlotEffect(slot) == SlotEffect::NoisePrint && preset.noiseProfile)
    {
      auto config = _GetSlotConfig(slot);
      config.values = module_presets::Apply(config.effect, preset.values, config.values);
      config.values[module_presets::U(uNoiseLearn)] = 0.; // Recall never starts a capture.
      config.noiseProfile = *preset.noiseProfile;
      // Prepare off the audio thread; publication advances the epoch so an older
      // live capture cannot overwrite the recalled profile.
      _CommitSlot(slot, PrepareSlot(std::move(config), mSampleRatePrepared, mMaxBlockPrepared), true);
      _NotifyHostStateChanged();
    }
    else _ApplyModuleValues(slot, preset.values);
  }
  if (undoBefore && _CurrentRig() != undoBefore->rig) _PushUndoEntry(std::move(*undoBefore));
}

void NeuralAmpModeler::_ApplyModuleValues(size_t slot, std::span<const module_presets::Value> values)
{
  const auto current = GetSlotValues(slot);
  const auto applied = module_presets::Apply(GetSlotEffect(slot), values, current);
  const auto indices = SlotParamIndices(slot);
  for (size_t i = 0; i < indices.size(); ++i)
    if (applied[i] != current[i]) SetParameterFromUI(indices[i], applied[i]);
  _NotifyHostStateChanged();
}

std::filesystem::path NeuralAmpModeler::GetModulePresetFolder(SlotEffect effect) const
{
  const auto folders = GetLibraryFolders(nam_library::FileKind::RigPreset);
  return folders.empty() ? std::filesystem::path{} : module_presets::UserFolder(std::filesystem::u8path(folders.front()), effect);
}

std::vector<module_presets::UserPreset> NeuralAmpModeler::GetUserModulePresets(SlotEffect effect, int* unreadable) const
{
  std::vector<std::filesystem::path> folders;
  for (const auto& folder : GetLibraryFolders(nam_library::FileKind::RigPreset)) folders.push_back(std::filesystem::u8path(folder));
  return module_presets::LoadUser(folders, effect, unreadable);
}

std::string NeuralAmpModeler::SaveUserModulePreset(size_t slot, const std::filesystem::path& file)
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots) return "Invalid grid slot";
  try
  {
    module_presets::SaveUser(file, GetSlotEffect(slot), GetSlotValues(slot), GetNoiseProfile(slot));
    return {};
  }
  catch (const std::exception& error)
  {
    return error.what();
  }
}

bool NeuralAmpModeler::IsPerformanceSceneParam(int index) const
{
  return performance_scenes::IsParameter(index);
}
void NeuralAmpModeler::StorePerformanceScene(size_t scene)
{
  const auto guard = _LockControls();
  if (scene >= mPerformanceScenes.size()) return;
  std::optional<UndoEntry> undoBefore;
  if (!mUndoRestoring) { _CommitPendingGestureUndo(); undoBefore = _CaptureUndoEntry(); }
  auto values = nlohmann::json::object();
  for (int i = 0; i < kNumParams; ++i) if (IsPerformanceSceneParam(i)) values[GetParam(i)->GetName()] = GetParam(i)->Value();
  mPerformanceScenes[scene] = std::move(values); mActiveScene = static_cast<int>(scene);
  if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
  _NotifyHostStateChanged();
}
void NeuralAmpModeler::ClearPerformanceScene(size_t scene)
{
  const auto guard = _LockControls();
  if (scene >= mPerformanceScenes.size() || mPerformanceScenes[scene].empty()) return;
  std::optional<UndoEntry> undoBefore;
  if (!mUndoRestoring) { _CommitPendingGestureUndo(); undoBefore = _CaptureUndoEntry(); }
  mPerformanceScenes[scene] = nlohmann::json::object();
  if (mActiveScene == static_cast<int>(scene)) mActiveScene = -1;
  if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
  _NotifyHostStateChanged();
}
void NeuralAmpModeler::RecallPerformanceScene(size_t scene)
{
  const auto guard = _LockControls();
  if (scene >= mPerformanceScenes.size()) return;
  const auto& values = mPerformanceScenes[scene];
  if (values.empty()) return;
  std::optional<UndoEntry> undoBefore;
  if (!mUndoRestoring) { _CommitPendingGestureUndo(); undoBefore = _CaptureUndoEntry(); }
  mActiveScene = static_cast<int>(scene);
  {
    UndoSuppressGuard suppress(mUndoRestoring);
    for (int i = 0; i < kNumParams; ++i)
    {
      if (!IsPerformanceSceneParam(i)) continue;
      const auto it = values.find(GetParam(i)->GetName());
      if (it == values.end() || GetParam(i)->Value() == it->get<double>()) continue;
      const double value = GetParam(i)->ToNormalized(it->get<double>());
      BeginInformHostOfParamChange(i); SetParameterValue(i, value);
      SendParameterValueFromDelegate(i, value, true); EndInformHostOfParamChange(i);
    }
  }
  if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
  _UpdateControlsFromModel(); _NotifyHostStateChanged();
  mPedalRelayEpoch.fetch_add(1, std::memory_order_release);
}
bool NeuralAmpModeler::HasPerformanceScene(size_t scene) const
{
  const auto guard = _LockControls();
  return scene < mPerformanceScenes.size() && !mPerformanceScenes[scene].empty();
}

void NeuralAmpModeler::SetParameterFromUI(int index, double value)
{
  if (index < 0 || index >= kNumParams) return;
  const double normalized = GetParam(index)->ToNormalized(value);
  BeginInformHostOfParamChangeFromUI(index);
  SendParameterValueFromUI(index, normalized);
  SendParameterValueFromDelegate(index, normalized, true);
  EndInformHostOfParamChangeFromUI(index);
}

grid_performance::Values NeuralAmpModeler::PerformanceValues() const
{
  grid_performance::Values values{};
  for (int i = 0; i < grid_performance::Count; ++i) values[i] = GetParam(PerformanceParam(i))->Value();
  return values;
}

std::string NeuralAmpModeler::GetMacroName(int macro) const
{
  const auto guard = _LockControls();
  return macro >= 0 && macro < static_cast<int>(mMacroNames.size()) ? mMacroNames[macro] : std::string{};
}

void NeuralAmpModeler::SetMacroName(int macro, std::string name)
{
  const auto guard = _LockControls();
  if (macro < 0 || macro >= static_cast<int>(mMacroNames.size()) || name.size() > 128) return;
  for (auto& c : name) if (static_cast<unsigned char>(c) < 32 || c == 127) c = ' ';
  const auto first = name.find_first_not_of(' '), last = name.find_last_not_of(' ');
  name = first == std::string::npos ? "Macro " + std::to_string(macro + 1) : name.substr(first, last - first + 1);
  if (mMacroNames[macro] == name) return;
  std::optional<UndoEntry> undoBefore;
  if (!mUndoRestoring) { _CommitPendingGestureUndo(); undoBefore = _CaptureUndoEntry(); }
  mMacroNames[macro] = std::move(name);
  if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
  if (auto* ui = GetUI()) ui->SetAllControlsDirty();
  _NotifyHostStateChanged();
}

bool NeuralAmpModeler::IsMacroAssigned(int macro) const
{
  using namespace grid_performance;
  if (macro < 0 || macro >= 4) return false;
  const int source = SourceMacro1 + macro;
  for (int row = 0; row < rows; ++row)
  {
    const int primary = GetParam(PerformanceParam(RowParam(row, RowSource)))->Int();
    if (primary != SourceNone && (primary == source || GetParam(PerformanceParam(RowParam(row, RowVia)))->Int() == source))
      return true;
  }
  return false;
}

int NeuralAmpModeler::AddModulation(int source, int slot, int control, double depth)
{
  const auto guard = _LockControls();
  using namespace grid_performance;
  if (source <= SourceNone || source >= SourceCount || !grid_modulation::ValidDestination(slot, control)) return -1;
  const auto row = [](int index, int field) { return PerformanceParam(RowParam(index, field)); };
  int free = -1;
  for (int index = 0; index < rows; ++index)
  {
    const auto value = [&](int field) { return static_cast<int>(GetParam(row(index, field))->Value()); };
    if (value(RowSource) == source && value(RowSlot) == slot && value(RowDestination) == control)
    {
      if (GetParam(row(index, RowDepth))->Value() == 0.) SetParameterFromUI(row(index, RowDepth), depth);
      return index;
    }
    if (free < 0 && value(RowSource) == SourceNone) free = index;
  }
  if (free < 0) return -1;
  UndoEntry delta;
  delta.isParamDelta = true;
  const std::array<int, 5> ids{row(free, RowSlot), row(free, RowDestination), row(free, RowVia), row(free, RowDepth), row(free, RowSource)};
  if (!mUndoRestoring)
  {
    _CommitPendingGestureUndo();
    for (int id : ids) delta.paramChanges.emplace_back(id, GetParam(id)->GetNormalized());
  }
  {
    UndoSuppressGuard suppress(mUndoRestoring);
    SetParameterFromUI(row(free, RowSlot), slot);
    SetParameterFromUI(row(free, RowDestination), control);
    SetParameterFromUI(row(free, RowVia), SourceNone);
    SetParameterFromUI(row(free, RowDepth), depth);
    SetParameterFromUI(row(free, RowSource), source); // Last: the row becomes active complete.
  }
  if (!delta.paramChanges.empty()) _PushUndoEntry(std::move(delta));
  return free;
}

void NeuralAmpModeler::ClearModulationRow(int row)
{
  const auto guard = _LockControls();
  using namespace grid_performance;
  if (row < 0 || row >= rows) return;
  UndoEntry delta;
  delta.isParamDelta = true;
  if (!mUndoRestoring)
  {
    _CommitPendingGestureUndo();
    for (const int field : {RowSource, RowDepth, RowVia, RowSlot, RowDestination})
    {
      const int id = PerformanceParam(RowParam(row, field));
      delta.paramChanges.emplace_back(id, GetParam(id)->GetNormalized());
    }
  }
  {
    UndoSuppressGuard suppress(mUndoRestoring);
    for (const int field : {RowSource, RowDepth, RowVia, RowSlot, RowDestination})
      SetParameterFromUI(PerformanceParam(RowParam(row, field)), grid_performance::parameters[RowParam(row, field)].initial);
  }
  if (!delta.paramChanges.empty()) _PushUndoEntry(std::move(delta));
}

void NeuralAmpModeler::SetPresetCrossfade(bool enabled)
{
  const auto guard = _LockControls();
  mPresetCrossfade = enabled;
  auto settings = nam_library::ReadSettings(CaptureSettingsFile());
  settings.presetCrossfade = enabled;
  mLibraryDefaultSaveFailed = !nam_library::WriteSettings(CaptureSettingsFile(), settings);
  _UpdateLibraryControls();
}

void NeuralAmpModeler::SetShowVisualizations(bool enabled)
{
  const auto guard = _LockControls();
  mShowVisualizations = enabled;
  mSpectrumSlot.store(enabled && !IsSignalMonitorOpen() ? static_cast<int>(mSelectedSlot) : -1, std::memory_order_relaxed);
  auto settings = nam_library::ReadSettings(CaptureSettingsFile());
  settings.showVisualizations = enabled;
  mLibraryDefaultSaveFailed = !nam_library::WriteSettings(CaptureSettingsFile(), settings);
  if (auto* ui = GetUI()) ui->SetAllControlsDirty();
}
void NeuralAmpModeler::SetShowMainMacros(bool enabled)
{
  const auto guard = _LockControls();
  mShowMainMacros = enabled;
  auto settings = nam_library::ReadSettings(CaptureSettingsFile());
  settings.showMainMacros = enabled;
  mLibraryDefaultSaveFailed = !nam_library::WriteSettings(CaptureSettingsFile(), settings);
  if (auto* ui = GetUI())
  {
    if (auto* macros = ui->GetControlWithTag(kCtrlTagMainMacros)) macros->Hide(!enabled);
    ui->SetAllControlsDirty();
  }
}
int NeuralAmpModeler::GetUiScalePercent() const
{
  const auto guard = _LockControls();
  return mUiScalePercent;
}
int NeuralAmpModeler::GetEffectiveUiScalePercent() const
{
  const auto guard = _LockControls();
  auto* ui = const_cast<IGraphics*>(GetUI());
  void* win = ui ? ui->GetWindow() : nullptr;
  const int maxPct = user_paths::MaxFittingUiScalePercent(PLUG_WIDTH, PLUG_HEIGHT, win);
  return std::min(mUiScalePercent, maxPct);
}
void NeuralAmpModeler::SetUiScalePercent(int percent)
{
  const auto guard = _LockControls();
  const int snapped = nam_library::SnapUiScalePercent(percent);
  void* win = GetUI() ? GetUI()->GetWindow() : nullptr;
  const int maxPct = user_paths::MaxFittingUiScalePercent(PLUG_WIDTH, PLUG_HEIGHT, win);
  const int effective = std::min(snapped, maxPct);
  mUiScalePercent = effective;
  auto settings = nam_library::ReadSettings(CaptureSettingsFile());
  settings.uiScalePercent = mUiScalePercent;
  mLibraryDefaultSaveFailed = !nam_library::WriteSettings(CaptureSettingsFile(), settings);
  if (auto* ui = GetUI())
  {
    ui->Resize(PLUG_WIDTH, PLUG_HEIGHT, static_cast<float>(effective) * 0.01f, true);
    ui->SetAllControlsDirty();
  }
}
int NeuralAmpModeler::GetBrowserTextSize() const
{
  const auto guard = _LockControls();
  return mBrowserTextSize;
}
void NeuralAmpModeler::SetBrowserTextSize(int size)
{
  const auto guard = _LockControls();
  mBrowserTextSize = std::clamp(size, -1, 2);
  auto settings = nam_library::ReadSettings(CaptureSettingsFile());
  settings.browserTextSize = mBrowserTextSize;
  mLibraryDefaultSaveFailed = !nam_library::WriteSettings(CaptureSettingsFile(), settings);
  if (auto* ui = GetUI())
    ui->SetAllControlsDirty();
}

bool NeuralAmpModeler::_IsUndoIgnoredParam(int paramIdx) const
{
  if (paramIdx == kTunerReference || paramIdx == kTunerMute || paramIdx == kTunerActive) return true;
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
  {
    if (paramIdx == SlotUtilityParam(slot, uFreezeHold)
        || paramIdx == SlotUtilityParam(slot, uShimmerFreeze)
        || paramIdx == SlotUtilityParam(slot, uGranulatorFreeze)
        || paramIdx == SlotUtilityParam(slot, uNoiseLearn))
      return true;
  }
  return false;
}

NeuralAmpModeler::UndoEntry NeuralAmpModeler::_CaptureUndoEntry() const
{
  UndoEntry e;
  e.isParamDelta = false;
  e.rig = _CurrentRig();
  e.name = mPresetName;
  e.directory = mPresetDirectory;
  return e;
}

void NeuralAmpModeler::_PushUndoEntry(UndoEntry before)
{
  if (mUndoRestoring) return;
  if (mUndoStack.size() >= kMaxUndoSteps) mUndoStack.erase(mUndoStack.begin());
  mUndoStack.push_back(std::move(before));
  mRedoStack.clear();
  mUndoCoalesceParam = -1;
  _UpdateUndoControls();
}

void NeuralAmpModeler::_CommitPendingGestureUndo()
{
  if (mActiveGestureBefore.empty()) return;
  if (mActiveGestureChanged && !mUndoRestoring)
  {
    UndoEntry delta;
    delta.isParamDelta = true;
    for (const auto& [idx, prevNorm] : mActiveGestureBefore)
      if (idx >= 0 && idx < NParams() && GetParam(idx)->GetNormalized() != prevNorm)
        delta.paramChanges.emplace_back(idx, prevNorm);
    if (!delta.paramChanges.empty()) _PushUndoEntry(std::move(delta));
  }
  mActiveGestureBefore.clear();
  mActiveGestureChanged = false;
}

void NeuralAmpModeler::_ClearUndoHistory()
{
  mUndoStack.clear();
  mRedoStack.clear();
  mActiveGestureBefore.clear();
  mActiveGestureChanged = false;
  mUndoCoalesceParam = -1;
  mPreviewUndoBefore.reset();
  _UpdateUndoControls();
}

void NeuralAmpModeler::_UpdateUndoControls()
{
  auto* ui = GetUI();
  if (!ui) return;
  if (auto* u = ui->GetControlWithTag(kCtrlTagUndo))
  {
    const bool dis = mUndoStack.empty();
    if (u->IsDisabled() != dis) u->SetDisabled(dis);
  }
  if (auto* r = ui->GetControlWithTag(kCtrlTagRedo))
  {
    const bool dis = mRedoStack.empty();
    if (r->IsDisabled() != dis) r->SetDisabled(dis);
  }
}

bool NeuralAmpModeler::_RestoreUndoEntry(const UndoEntry& target, UndoEntry& reverseOut)
{
  UndoSuppressGuard suppress(mUndoRestoring);
  mUndoCoalesceParam = -1;
  try
  {
    if (target.isParamDelta)
    {
      // Parameter-only delta restore: touches ONLY the recorded UI-edited parameters so
      // unrelated host automation on other parameters is never overwritten.
      reverseOut = UndoEntry{};
      reverseOut.isParamDelta = true;
      std::vector<std::pair<int, double>> toApply;
      toApply.reserve(target.paramChanges.size());
      for (const auto& [idx, wantNorm] : target.paramChanges)
      {
        if (idx < 0 || idx >= NParams() || _IsUndoIgnoredParam(idx)) continue;
        const double curNorm = GetParam(idx)->GetNormalized();
        reverseOut.paramChanges.emplace_back(idx, curNorm);
        if (curNorm != wantNorm) toApply.emplace_back(idx, wantNorm);
      }
      const bool bulk = toApply.size() > 16;
      for (const auto& [idx, norm] : toApply)
      {
        if (bulk)
        {
          GetParam(idx)->SetNormalized(norm);
          OnParamChange(idx);
          OnParamChangeUI(idx, EParamSource::kHost);
        }
        else
        {
          BeginInformHostOfParamChange(idx);
          SetParameterValue(idx, norm);
          SendParameterValueFromDelegate(idx, norm, true);
          EndInformHostOfParamChange(idx);
        }
      }
      if (bulk)
      {
        _SendAllParamValuesToUI();
#ifdef CLAP_API
        const auto* host = _host.host();
        if (auto* params = static_cast<const clap_host_params*>(host->get_extension(host, CLAP_EXT_PARAMS)))
          params->rescan(host, CLAP_PARAM_RESCAN_VALUES);
#else
        DirtyParametersFromUI();
#endif
      }
      _NotifyHostStateChanged();
      return true;
    }

    reverseOut = _CaptureUndoEntry();
    const auto& current = reverseOut.rig;
    static constexpr const char* kStructuralKeys[] = {
      "SlotEffects", "SlotPaths", "SlotHashes", "SlotIR2Paths", "SlotIR2Hashes",
      "SlotFullQuality", "SlotIRLength", "NoisePrintProfiles", "PerformanceScenes",
      "PerformanceSceneDeltas", "ActiveScene", "PresetName", "MacroNames"
    };
    bool structuralSame = (target.name == mPresetName && target.directory == mPresetDirectory);
    for (const char* key : kStructuralKeys)
    {
      if (!structuralSame) break;
      const auto a = current.find(key), b = target.rig.find(key);
      if ((a == current.end()) != (b == target.rig.end()) || (a != current.end() && *a != *b))
        structuralSame = false;
    }
    if (structuralSame)
    {
      std::vector<std::pair<int, double>> toApply;
      for (int i = 0; i < kNumParams; ++i)
      {
        if (_IsUndoIgnoredParam(i)) continue;
        const auto it = target.rig.find(GetParam(i)->GetName());
        if (it == target.rig.end() || !it->is_number()) continue;
        const double want = it->get<double>();
        if (GetParam(i)->Value() == want) continue;
        toApply.emplace_back(i, GetParam(i)->ToNormalized(want));
      }
      const bool bulk = toApply.size() > 16;
      for (const auto& [i, norm] : toApply)
      {
        if (bulk)
        {
          GetParam(i)->SetNormalized(norm);
          OnParamChange(i);
          OnParamChangeUI(i, EParamSource::kHost);
        }
        else
        {
          BeginInformHostOfParamChange(i);
          SetParameterValue(i, norm);
          SendParameterValueFromDelegate(i, norm, true);
          EndInformHostOfParamChange(i);
        }
      }
      _SendAllParamValuesToUI();
      if (bulk)
      {
#ifdef CLAP_API
        const auto* host = _host.host();
        if (auto* params = static_cast<const clap_host_params*>(host->get_extension(host, CLAP_EXT_PARAMS)))
          params->rescan(host, CLAP_PARAM_RESCAN_VALUES);
#else
        DirtyParametersFromUI();
#endif
      }
      _NotifyHostStateChanged();
    }
    else
    {
      _ApplyRig(target.rig, target.name, target.directory);
    }
    return true;
  }
  catch (...)
  {
    return false;
  }
}

bool NeuralAmpModeler::CanUndo() const
{
  const auto guard = _LockControls();
  return !mUndoStack.empty();
}

bool NeuralAmpModeler::CanRedo() const
{
  const auto guard = _LockControls();
  return !mRedoStack.empty();
}

void NeuralAmpModeler::Undo()
{
  const auto guard = _LockControls();
  _CommitPendingGestureUndo();
  if (mPreviewOriginal) EndSlotPreview(false);
  if (mUndoStack.empty()) return;
  const UndoEntry target = mUndoStack.back();
  UndoEntry reverse;
  if (!_RestoreUndoEntry(target, reverse)) return;
  mUndoStack.pop_back();
  if (mRedoStack.size() >= kMaxUndoSteps) mRedoStack.erase(mRedoStack.begin());
  mRedoStack.push_back(std::move(reverse));
  _UpdateUndoControls();
}

void NeuralAmpModeler::Redo()
{
  const auto guard = _LockControls();
  _CommitPendingGestureUndo();
  if (mPreviewOriginal) EndSlotPreview(false);
  if (mRedoStack.empty()) return;
  const UndoEntry target = mRedoStack.back();
  UndoEntry reverse;
  if (!_RestoreUndoEntry(target, reverse)) return;
  mRedoStack.pop_back();
  if (mUndoStack.size() >= kMaxUndoSteps) mUndoStack.erase(mUndoStack.begin());
  mUndoStack.push_back(std::move(reverse));
  _UpdateUndoControls();
}

std::string NeuralAmpModeler::HandleFileDrop(const std::vector<std::string>& paths, std::optional<size_t> targetSlot)
{
  const auto guard = _LockControls();
  if (paths.empty()) return {};
  auto lowerExt = [](const std::filesystem::path& p) {
    auto ext = nam_library::PathText(p.extension());
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return ext;
  };
  std::vector<std::filesystem::path> ngrids, nams, wavs;
  try
  {
    for (const auto& raw : paths)
    {
      if (raw.empty()) continue;
      const auto p = std::filesystem::u8path(raw);
      const auto ext = lowerExt(p);
      if (ext == ".ngrid") ngrids.push_back(p);
      else if (ext == ".nam") nams.push_back(p);
      else if (ext == ".wav") wavs.push_back(p);
    }
  }
  catch (const std::exception& error)
  {
    return error.what();
  }
  if (ngrids.empty() && nams.empty() && wavs.empty())
    return "Drop .nam, .wav, or .ngrid files.";

  // Only cancel an active browser preview once we have at least one supported file.
  _CancelSlotPreviewIfActive();
  if (!ngrids.empty())
    return LoadRigPreset(ngrids.front());

  const size_t slot = targetSlot && *targetSlot < FixedNAMGrid::kSlots ? *targetSlot : mSelectedSlot;
  if (!nams.empty())
  {
    SelectSlot(slot);
    return LoadSlot(slot, nam_library::PathText(nams.front()).c_str());
  }
  SelectSlot(slot);
  if (wavs.size() >= 2)
  {
    // Stage both IR A and IR B atomically so a failure in B never leaves A partially applied.
    std::optional<UndoEntry> undoBefore;
    if (!mUndoRestoring) { _CommitPendingGestureUndo(); undoBefore = _CaptureUndoEntry(); }
    const auto err = _StageSlot(slot, SlotEffect::CabinetIR,
                                nam_library::PathText(wavs[0]), {},
                                nam_library::PathText(wavs[1]), {},
                                IRLengthChoice::Detect);
    if (err.empty())
    {
      if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
      _NotifyHostStateChanged();
    }
    return err;
  }
  return LoadSlotIR(slot, nam_library::PathText(wavs.front()).c_str());
}
void NeuralAmpModeler::SetRescanOnStartup(bool enabled)
{
  const auto guard = _LockControls();
  mRescanOnStartup = enabled;
  auto settings = nam_library::ReadSettings(CaptureSettingsFile());
  settings.rescanOnStartup = enabled;
  mLibraryDefaultSaveFailed = !nam_library::WriteSettings(CaptureSettingsFile(), settings);
  if (enabled && !mLibraryIndexed && !mLibraryScanning)
    RescanCaptureFolder();
  _UpdateLibraryControls();
}

unsigned NeuralAmpModeler::MonitorGeneration() const
{
  const auto guard = _LockControls();
  return mMonitorGeneration;
}
int NeuralAmpModeler::GetActiveScene() const
{
  const auto guard = _LockControls();
  return mActiveScene;
}
bool NeuralAmpModeler::IsRoutingOpen() const
{
  const auto guard = _LockControls();
  return mRoutingOpen;
}
size_t NeuralAmpModeler::GetSelectedSlot() const
{
  const auto guard = _LockControls();
  return mSelectedSlot;
}
bool NeuralAmpModeler::GetRescanOnStartup() const
{
  const auto guard = _LockControls();
  return mRescanOnStartup;
}
bool NeuralAmpModeler::GetShowVisualizations() const
{
  const auto guard = _LockControls();
  return mShowVisualizations;
}
bool NeuralAmpModeler::GetShowMainMacros() const
{
  const auto guard = _LockControls();
  return mShowMainMacros;
}
bool NeuralAmpModeler::GetPresetCrossfade() const
{
  const auto guard = _LockControls();
  return mPresetCrossfade;
}
bool NeuralAmpModeler::IsLibraryScanning() const
{
  const auto guard = _LockControls();
  return mLibraryScanning;
}
NAMModelInfo NeuralAmpModeler::GetSlotModelInfo(size_t slot) const
{
  const auto guard = _LockControls();
  return slot < mSlotInfo.size() ? mSlotInfo[slot] : NAMModelInfo{};
}

void NeuralAmpModeler::RescanCaptureFolder(bool rescan)
{
  const auto guard = _LockControls();
  mLibrary = std::make_shared<nam_library::Snapshot>();
  mLibraryIndexed = false;
  mLibraryScanning = !mNamFolders.empty() || !mIrFolders.empty() || !mPresetFolders.empty();
  if (mLibraryScanning)
    mLibraryWorker.Request(mNamFolders, mIrFolders, mPresetFolders, rescan, mFactoryLibraryFiles);
  else
    mLibraryWorker.Cancel(); // An instance without sources must not clear another instance's cache.
  _UpdateLibraryControls();
}

std::shared_ptr<const nam_library::Snapshot> NeuralAmpModeler::GetCaptureLibrary() const
{
  const auto guard = _LockControls();
  return mLibrary;
}

int NeuralAmpModeler::GetLibraryStar(const std::string& key) const
{
  const auto guard = _LockControls();
  const auto star = mLibraryStars.find(key);
  return star == mLibraryStars.end() ? 0 : star->second.level;
}

nam_library::Stars NeuralAmpModeler::GetLibraryStars() const
{
  const auto guard = _LockControls();
  return mLibraryStars;
}

std::filesystem::path NeuralAmpModeler::GetFavoritesFolder() const
{
  const auto guard = _LockControls();
  return nam_library::FavoritesFolder(mPresetFolders);
}

nam_library::CustomTags NeuralAmpModeler::GetLibraryTags() const
{
  const auto guard = _LockControls();
  return mLibraryTags;
}

std::vector<std::string> NeuralAmpModeler::GetItemTags(const std::string& key) const
{
  const auto guard = _LockControls();
  if (auto it = mLibraryTags.find(key); it != mLibraryTags.end()) return it->second;
  return {};
}

static std::mutex sFavoritesIoMutex;

bool NeuralAmpModeler::AddLibraryTag(const std::string& key, const std::string& rawTag)
{
  const auto tag = nam_library::NormalizeTag(rawTag);
  if (key.empty() || tag.empty()) return true;
  std::filesystem::path file;
  {
    const auto guard = _LockControls();
    file = nam_library::FavoritesFile(mPresetFolders, user_paths::ConfigFolder());
  }
  auto applyTo = [&](nam_library::CustomTags& tags) {
    auto& list = tags[key];
    if (std::find(list.begin(), list.end(), tag) == list.end() && list.size() < nam_library::kMaxTagsPerItem)
      list.push_back(tag);
  };
  std::optional<nam_library::FavoritesData> data;
  bool saved = false;
  {
    std::lock_guard<std::mutex> ioLock(sFavoritesIoMutex);
    data = nam_library::ReadFavoritesData(file);
    if (data)
    {
      applyTo(data->tags);
      saved = nam_library::WriteFavoritesData(file, *data);
    }
  }
  const auto guard = _LockControls();
  if (saved) { mLibraryStars = std::move(data->stars); mLibraryTags = std::move(data->tags); }
  else applyTo(mLibraryTags);
  return saved;
}

bool NeuralAmpModeler::RemoveLibraryTag(const std::string& key, const std::string& tag)
{
  if (key.empty() || tag.empty()) return true;
  std::filesystem::path file;
  {
    const auto guard = _LockControls();
    file = nam_library::FavoritesFile(mPresetFolders, user_paths::ConfigFolder());
  }
  auto applyTo = [&](nam_library::CustomTags& tags) {
    if (auto it = tags.find(key); it != tags.end())
    {
      it->second.erase(std::remove(it->second.begin(), it->second.end(), tag), it->second.end());
      if (it->second.empty()) tags.erase(it);
    }
  };
  std::optional<nam_library::FavoritesData> data;
  bool saved = false;
  {
    std::lock_guard<std::mutex> ioLock(sFavoritesIoMutex);
    data = nam_library::ReadFavoritesData(file);
    if (data)
    {
      applyTo(data->tags);
      saved = nam_library::WriteFavoritesData(file, *data);
    }
  }
  const auto guard = _LockControls();
  if (saved) { mLibraryStars = std::move(data->stars); mLibraryTags = std::move(data->tags); }
  else applyTo(mLibraryTags);
  return saved;
}

std::string NeuralAmpModeler::GetSlotStarKey(size_t slot, bool secondaryIR) const
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots) return {};
  const auto effect = mSlotEffects[slot];
  if (effect == SlotEffect::NAM)
    return mSlotHashes[slot].empty() ? std::string{} : "NAM:" + mSlotHashes[slot];
  if (effect == SlotEffect::CabinetIR)
  {
    const auto& hash = secondaryIR ? mSlotIR2Hashes[slot] : mSlotHashes[slot];
    return hash.empty() ? std::string{} : "IR:" + hash;
  }
  return "Module:" + std::to_string(static_cast<int>(effect));
}

std::string NeuralAmpModeler::GetSlotStarName(size_t slot, bool secondaryIR) const
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots) return {};
  const auto effect = mSlotEffects[slot];
  if (effect == SlotEffect::NAM)
    return nam_library::PathText(std::filesystem::u8path(mSlotPaths[slot].Get()).filename());
  if (effect == SlotEffect::CabinetIR)
  {
    const auto& p = secondaryIR ? mSlotIR2Paths[slot] : mSlotPaths[slot];
    return nam_library::PathText(std::filesystem::u8path(p.Get()).filename());
  }
  return SlotEffectDisplayName(effect);
}

bool NeuralAmpModeler::CycleLibraryStar(const std::string& key, const std::string& name)
{
  if (key.empty()) return true;
  std::filesystem::path file;
  int fallbackLevel = 0;
  {
    const auto guard = _LockControls();
    file = nam_library::FavoritesFile(mPresetFolders, user_paths::ConfigFolder());
    fallbackLevel = nam_library::NextStar(GetLibraryStar(key));
  }
  std::optional<nam_library::FavoritesData> data;
  bool saved = false;
  int level = fallbackLevel;
  {
    std::lock_guard<std::mutex> ioLock(sFavoritesIoMutex);
    // Read first, so stars and tags changed by another instance survive and NextStar uses the latest level.
    data = nam_library::ReadFavoritesData(file);
    if (data)
    {
      const auto it = data->stars.find(key);
      level = nam_library::NextStar(it == data->stars.end() ? 0 : it->second.level);
      if (level == 0) data->stars.erase(key);
      else data->stars[key] = {level, name};
      saved = nam_library::WriteFavoritesData(file, *data);
    }
  }
  const auto guard = _LockControls();
  if (saved) { mLibraryStars = std::move(data->stars); mLibraryTags = std::move(data->tags); }
  else if (level == 0) mLibraryStars.erase(key);
  else mLibraryStars[key] = {level, name};
  return saved;
}

void NeuralAmpModeler::ReloadLibraryStars()
{
  std::filesystem::path file;
  {
    const auto guard = _LockControls();
    file = nam_library::FavoritesFile(mPresetFolders, user_paths::ConfigFolder());
  }
  std::optional<nam_library::FavoritesData> data;
  {
    std::lock_guard<std::mutex> ioLock(sFavoritesIoMutex);
    data = nam_library::ReadFavoritesData(file);
  }
  const auto guard = _LockControls();
  if (data) { mLibraryStars = std::move(data->stars); mLibraryTags = std::move(data->tags); }
}

nam_library::Filter NeuralAmpModeler::GetCaptureFilter() const
{
  const auto guard = _LockControls();
  return mCaptureFilter;
}

void NeuralAmpModeler::SetCaptureFilter(nam_library::Filter filter)
{
  const auto guard = _LockControls();
  mCaptureFilter = std::move(filter);
  _UpdateLibraryControls();
}

std::string NeuralAmpModeler::GetCaptureStatus() const
{
  const auto guard = _LockControls();
  if (mNamFolders.empty() && mIrFolders.empty() && mPresetFolders.empty())
    return "No library folders";
  if (mLibraryScanning)
    return "Scanning...";
  if (!mLibraryIndexed)
    return "Library not indexed";
  if (mLibraryDefaultSaveFailed)
    return "Folder saved in project; unable to save the default for new instances.";
  if (!mLibrary->error.empty())
    return mLibrary->error;
  size_t nams = 0, irs = 0, presets = 0;
  for (const auto& entry : mLibrary->captures)
  {
    nams += entry.kind == nam_library::FileKind::NAM;
    irs += entry.kind == nam_library::FileKind::IR;
    presets += entry.kind == nam_library::FileKind::RigPreset;
  }
  const auto folders = [](size_t count) { return std::to_string(count) + (count == 1 ? " folder" : " folders"); };
  return std::to_string(nams) + " NAM in " + folders(mNamFolders.size()) + " / " + std::to_string(irs) + " IR in "
         + folders(mIrFolders.size()) + " / " + std::to_string(presets) + " presets in " + folders(mPresetFolders.size()) + " / "
         + std::to_string(mLibrary->unreadable) + " unreadable";
}

void NeuralAmpModeler::_UpdateLibraryControls()
{
  if (auto* ui = GetUI())
    if (auto* control = ui->GetControlWithTag(kCtrlTagSettingsBox))
      control->SetDirty(false);
}

void NeuralAmpModeler::OnIdle()
{
  const auto guard = _LockControls();
  _UpdateLatency();
  // Tell VST3 hosts when any Volume Pedal or Wah CC mapping changes.
  std::array<int, FixedNAMGrid::kSlots> pedalCCs{};
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
  {
    if (mSlotEffects[slot] == SlotEffect::VolumePedal)
      pedalCCs[slot] = static_cast<int>(std::lround(GetParam(SlotUtilityParam(slot, uVolumeCC))->Value()));
    else if (mSlotEffects[slot] == SlotEffect::Wah)
      pedalCCs[slot] = 256 + static_cast<int>(std::lround(GetParam(SlotUtilityParam(slot, uWahCC))->Value()));
    else
      pedalCCs[slot] = -1;
  }
  if (pedalCCs != mPedalCCs)
  {
    mPedalCCs = pedalCCs;
#ifdef VST3_API
    Steinberg::FUnknownPtr<Steinberg::Vst::IComponentHandler> handler(GetComponentHandler());
    if (handler) handler->restartComponent(Steinberg::Vst::kMidiCCAssignmentChanged);
#endif
  }
  _UpdateTunerControls();
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
    if (mSlotEffects[slot] == SlotEffect::CabinetIR
        && GetParam(SlotUtilityParam(slot, uIRLength))->Value() != mPreparedIRLength[slot])
    {
      const std::string pathA = mSlotIR1Loaded[slot] ? mSlotPaths[slot].Get() : "";
      const std::string hashA = mSlotIR1Loaded[slot] ? mSlotHashes[slot] : "";
      const std::string pathB = mSlotIR2Loaded[slot] ? mSlotIR2Paths[slot].Get() : "";
      const std::string hashB = mSlotIR2Loaded[slot] ? mSlotIR2Hashes[slot] : "";
      const std::string missingPathA = !mSlotIR1Loaded[slot] ? mSlotPaths[slot].Get() : "";
      const std::string missingHashA = !mSlotIR1Loaded[slot] ? mSlotHashes[slot] : "";
      const std::string missingPathB = !mSlotIR2Loaded[slot] ? mSlotIR2Paths[slot].Get() : "";
      const std::string missingHashB = !mSlotIR2Loaded[slot] ? mSlotIR2Hashes[slot] : "";
      if (!_StageSlot(slot, SlotEffect::CabinetIR, pathA, hashA, pathB, hashB).empty())
      {
        const int index = SlotUtilityParam(slot, uIRLength);
        SetParameterValue(index, mPreparedIRLength[slot]);
        SendParameterValueFromDelegate(index, mPreparedIRLength[slot], true);
        SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
      }
      else if (!missingPathA.empty() || !missingPathB.empty())
      {
        if (!missingPathA.empty()) { mSlotPaths[slot].Set(missingPathA.c_str()); mSlotHashes[slot] = missingHashA; }
        if (!missingPathB.empty()) { mSlotIR2Paths[slot].Set(missingPathB.c_str()); mSlotIR2Hashes[slot] = missingHashB; }
        SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
      }
    }
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
    if (CanToggleSlotQuality(slot) && GetParam(SlotFullParam(slot))->Value() != mPreparedQuality[slot])
    {
      if (!_StageSlot(slot, SlotEffect::NAM, mSlotPaths[slot].Get(), mSlotHashes[slot]).empty())
      {
        // Keep the old processor if a selected file has disappeared since loading.
        const int index = SlotFullParam(slot);
        SetParameterValue(index, mPreparedQuality[slot]);
        SendParameterValueFromDelegate(index, mPreparedQuality[slot], true);
        SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
      }
    }
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
  {
    const auto sequence = mGrids[mEditGrid].stages[slot].NoiseSequence();
    if ((sequence & 1) == 0 && sequence != mNoiseSeen[mEditGrid][slot])
    {
      const auto profile = GetNoiseProfile(slot);
      mNoiseSeen[mEditGrid][slot] = sequence;
      if (!(profile == mNoiseProfiles[slot]))
      {
        mNoiseProfiles[slot] = profile;
        _NotifyHostStateChanged();
        SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
      }
    }
  }
  if (auto result = mLibraryWorker.TakeResult())
  {
    if (mLibraryScanning)
    {
      mLibrary = std::move(result);
      mLibraryScanning = false;
      mLibraryIndexed = true;
      _ResolveLibraryFiles();
      _UpdateLibraryControls();
    }
  }
  for (auto& grid : mGrids)
    for (auto& stage : grid.stages)
      stage.Collect();
  // After a rig switch, free the previous rig once audio has stopped using its grid.
  if (mInactiveGridUsed && mRigTransition.Idle())
  {
    mGrids[1 - mEditGrid].ClearStopped();
    mInactiveGridUsed = false;
  }
  mInputSender.TransmitData(*this);
  mOutputSender.TransmitData(*this);
  mSlotMeterSender.TransmitData(*this);
  mLoFiHistorySender.TransmitData(*this);
  mLaneMeterSender.TransmitData(*this);
  mSlotSignalSender.TransmitData(*this);
  mMonitorSender.TransmitData(*this);
}

// First state schema that saved a host parameter. Older states default it; a
// missing parameter that the saved schema already had makes the state invalid.
static int IntroducedIn(int index)
{
  if (const int utility = parameter_layout::UtilityControl(index); utility >= 0)
    return kEffectParameters[utility].introducedIn;
  if (const int performance = PerformanceIndex(index); performance >= 0)
    return grid_performance::parameters[performance].introducedIn;
  return kInitialEffectStateSchema;
}

static int ReadStateString(const IByteChunk& chunk, WDL_String& value, int pos)
{
  if (pos < 0 || pos > chunk.Size() - static_cast<int>(sizeof(int)))
    return -1;
  int length = 0;
  const int dataPos = chunk.Get(&length, pos);
  if (dataPos < 0 || length < 0 || length > chunk.Size() - dataPos
      || std::memchr(chunk.GetData() + dataPos, '\0', static_cast<size_t>(length)))
    return -1;
  return chunk.GetStr(value, pos);
}

bool NeuralAmpModeler::SerializeState(IByteChunk& chunk) const
{
  try
  {
    const auto guard = _LockControls();
    nlohmann::json config;
    config["schema"] = kEffectStateSchema;
    config["PresetName"] = mPresetName;
    config["PresetDirectory"] = mPresetDirectory;
    // Library folders are per-user settings (settings.json), never part of a project or rig.
    config["MacroNames"] = mMacroNames;
    config["SlotPaths"] = nlohmann::json::array();
    for (const auto& path : mSlotPaths)
      config["SlotPaths"].push_back(path.Get());
    config["SlotHashes"] = mSlotHashes;
    config["SlotIR2Paths"] = nlohmann::json::array();
    for (const auto& path : mSlotIR2Paths)
      config["SlotIR2Paths"].push_back(path.Get());
    config["SlotIR2Hashes"] = mSlotIR2Hashes;
    config["NoisePrintProfiles"] = nlohmann::json::array();
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
      config["NoisePrintProfiles"].push_back(noise_print::Save(GetNoiseProfile(slot)));
    config["SlotEffects"] = nlohmann::json::array();
    for (const auto effect : mSlotEffects)
      config["SlotEffects"].push_back(static_cast<int>(effect));
    for (int i = 0; i < kNumParams; ++i)
      config[GetParam(i)->GetName()] = GetParam(i)->Value();
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
      config[GetParam(SlotUtilityParam(slot, uNoiseLearn))->GetName()] = 0.; // Learning is transient.
    if (mPreviewOriginal)
    {
      // Host autosaves and rig exports retain the committed slot until acceptance.
      const auto& original = mPreviewOriginal->config;
      config["SlotPaths"][mPreviewSlot] = original.path;
      config["SlotHashes"][mPreviewSlot] = original.hash;
      config["SlotIR2Paths"][mPreviewSlot] = original.pathB;
      config["SlotIR2Hashes"][mPreviewSlot] = original.hashB;
      config["SlotEffects"][mPreviewSlot] = static_cast<int>(original.effect);
      config["NoisePrintProfiles"][mPreviewSlot] = noise_print::Save(original.noiseProfile);
      const auto indices = SlotParamIndices(mPreviewSlot);
      for (size_t i = 0; i < indices.size(); ++i)
        config[GetParam(indices[i])->GetName()] = original.values[i];
    }
    performance_scenes::Compact(config, mPerformanceScenes,
      performance_scenes::Baseline(config, [&](int i) { return GetParam(i)->GetName(); }));
    const auto dumped = config.dump();
    chunk.PutStr(kStateHeader);
    return chunk.PutStr(dumped.c_str()) > 0;
  }
  catch (const std::exception&)
  {
    return false;
  }
}

void NeuralAmpModeler::_UpdatePresetControls()
{
  if (auto* ui = GetUI())
    if (auto* label = ui->GetControlWithTag(kCtrlTagPresetName))
    {
      label->As<IVButtonControl>()->SetLabelStr(mPresetName.c_str());
      label->SetTooltip((mPresetName + " | Browse rig presets. Right-click for load / save actions.").c_str());
      const bool empty = GetRigPresetFiles().empty();
      ui->GetControlWithTag(kCtrlTagPresetPrevious)->SetDisabled(empty);
      ui->GetControlWithTag(kCtrlTagPresetNext)->SetDisabled(empty);
      const auto file = GetRigPresetFile();
      ui->GetControlWithTag(kCtrlTagPresetSave)->SetTooltip(file.empty()
        ? "Save this rig as a new preset file. Right-click for Save / Save as."
        : ("Save as a new preset file. Shift- or Alt-click saves over " + nam_library::PathText(file.filename())
           + " directly. Right-click for Save / Save as.").c_str());
    }
}

std::string NeuralAmpModeler::GetRigPresetName() const
{
  const auto guard = _LockControls();
  return mPresetName;
}
static bool HasRigPresetExtension(const std::filesystem::path& path)
{
  auto extension = nam_library::PathText(path.extension());
  std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
  return extension == ".ngrid";
}
std::vector<std::filesystem::path> NeuralAmpModeler::GetRigPresetFiles() const
{
  const auto guard = _LockControls();
  std::vector<std::filesystem::path> files;
  if (mPresetDirectory.empty()) return files;
  // The arrows skip presets that a containing preset folder's .ignore rules exclude.
  std::vector<nam_library::IgnoreRules> rules;
  for (const auto& folder : mPresetFolders)
    rules.emplace_back(std::filesystem::u8path(folder));
  std::error_code error;
  for (std::filesystem::directory_iterator it(std::filesystem::u8path(mPresetDirectory), error), end;
       !error && it != end; it.increment(error))
    if (HasRigPresetExtension(it->path()) && it->is_regular_file(error)
        && std::none_of(rules.begin(), rules.end(), [&](auto& rule) { return rule.Ignored(it->path(), false); }))
      files.push_back(it->path());
  std::sort(files.begin(), files.end(), [](const auto& a, const auto& b) { return a.filename() < b.filename(); });
  return files;
}
void NeuralAmpModeler::StepRigPreset(int direction)
{
  const auto files = GetRigPresetFiles();
  if (files.empty()) return;
  const auto name = GetRigPresetName();
  int current = -1;
  for (int i = 0; i < files.size(); ++i) if (nam_library::PathText(files[i].stem()) == name) current = i;
  const int count = static_cast<int>(files.size());
  const int next = current < 0 ? (direction > 0 ? 0 : count - 1) : (current + direction + count) % count;
  const auto error = LoadRigPreset(files[next]);
  if (!error.empty() && GetUI()) _ShowMessageBox(GetUI(), error.c_str(), "Rig preset", EMsgBoxType::kMB_OK);
}

// The rig part of the state: no instance folders, tuner choices or held audio.
nlohmann::json NeuralAmpModeler::_CurrentRig() const
{
  IByteChunk chunk;
  if (!SerializeState(chunk)) throw std::runtime_error("Cannot serialize this rig.");
  WDL_String header, text;
  const int pos = chunk.GetStr(header, 0);
  if (pos < 0 || chunk.GetStr(text, pos) < 0) throw std::runtime_error("Cannot read this rig's state.");
  auto rig = nlohmann::json::parse(text.Get());
  rig.erase("PresetDirectory");
  rig.erase(GetParam(kTunerReference)->GetName()); rig.erase(GetParam(kTunerMute)->GetName());
  rig.erase(GetParam(kTunerActive)->GetName());
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
  {
    rig[GetParam(SlotUtilityParam(slot, uFreezeHold))->GetName()] = 0.;
    rig[GetParam(SlotUtilityParam(slot, uShimmerFreeze))->GetName()] = 0.;
    rig[GetParam(SlotUtilityParam(slot, uGranulatorFreeze))->GetName()] = 0.;
    rig[GetParam(SlotUtilityParam(slot, uNoiseLearn))->GetName()] = 0.;
  }
  return rig;
}

std::string NeuralAmpModeler::SaveRigPreset(const std::filesystem::path& path)
{
  const auto guard = _LockControls();
  try
  {
    const auto name = nam_library::PathText(path.stem());
    if (name.empty() || name.size() > 512) throw std::runtime_error("Choose a shorter preset filename.");
    auto rig = _CurrentRig();
    rig["PresetName"] = name;
    rig_preset::Write(path, rig);
    mPresetName = name; mPresetDirectory = nam_library::PathText(path.parent_path());
    for (const auto& folder : mPresetFolders)
      if (nam_library::Within(path, std::filesystem::u8path(folder))) { RescanCaptureFolder(); break; }
    _UpdatePresetControls(); _NotifyHostStateChanged();
    return {};
  }
  catch (const std::exception& error) { return error.what(); }
}

void NeuralAmpModeler::_ApplyRig(nlohmann::json rig, const std::string& name, const std::string& directory)
{
  rig["PresetName"] = name;
  rig["PresetDirectory"] = directory;
  // Tuner choices belong to this instance, not the rig.
  rig[GetParam(kTunerReference)->GetName()] = GetParam(kTunerReference)->Value();
  rig[GetParam(kTunerMute)->GetName()] = GetParam(kTunerMute)->Value();
  rig[GetParam(kTunerActive)->GetName()] = GetParam(kTunerActive)->Value();
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
  {
    rig[GetParam(SlotUtilityParam(slot, uFreezeHold))->GetName()] = 0.;
    rig[GetParam(SlotUtilityParam(slot, uShimmerFreeze))->GetName()] = 0.;
    rig[GetParam(SlotUtilityParam(slot, uGranulatorFreeze))->GetName()] = 0.;
    rig[GetParam(SlotUtilityParam(slot, uNoiseLearn))->GetName()] = 0.;
  }
  IByteChunk chunk;
  chunk.PutStr(kStateHeader); chunk.PutStr(rig.dump().c_str());
  nlohmann::json config;
  if (_ValidateStateChunk(chunk, 0, config) < 0)
    throw std::runtime_error("Preset contains invalid or unsupported rig state.");
  _CancelSlotPreviewIfActive();
  // While audio holds the current rig, stage the new one in the other grid, then switch.
  // Without a running host there is nothing to fade: edit the audible grid directly.
  const uint64_t resetEpoch = mResetEpoch;
  const bool switching = mRigTransition.Hold(std::chrono::milliseconds(250));
  const int previousGrid = mEditGrid;
  if (switching)
    mEditGrid = 1 - mEditGrid;
  {
    LatencyDeferral deferLatency(*this);
    try
    {
      _UnserializeApplyConfig(config);
    }
    catch (...)
    {
      if (mResetEpoch == resetEpoch)
      {
        mEditGrid = previousGrid;
        if (switching)
          mRigTransition.Release();
      }
      mDeferredLatencyForceRestart = false;
      throw;
    }
    if (switching && mResetEpoch == resetEpoch)
    {
      mGrids[mEditGrid].ResetStopped(mSampleRatePrepared, mMaxBlockPrepared); // Audio does not use this grid yet.
      mHighPass[mEditGrid].Prepare(mSampleRatePrepared, kNumChannelsInternal, mMaxBlockPrepared);
      for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
        mNoiseSeen[mEditGrid][slot] = mGrids[mEditGrid].stages[slot].NoiseSequence();
      mInactiveGridUsed = true;
      mRigTransition.Start(mEditGrid, mPresetCrossfade ? RigTransition::Mode::Crossfade : RigTransition::Mode::Dip,
                           mSampleRatePrepared);
      mDeferredLatencyForceRestart = false;
    }
  }
  mPresetDirectory = directory;
  OnRestoreState();
#ifdef CLAP_API
  // A rig has more parameters than iPlug2's 512-event UI queue. Ask the host
  // to read all current values instead of enqueueing thousands of gestures.
  const auto* host = _host.host();
  if (auto* params = static_cast<const clap_host_params*>(host->get_extension(host, CLAP_EXT_PARAMS)))
    params->rescan(host, CLAP_PARAM_RESCAN_VALUES);
#else
  DirtyParametersFromUI();
#endif
  _UpdateControlsFromModel(); _NotifyHostStateChanged();
  mPedalRelayEpoch.fetch_add(1, std::memory_order_release);
}

std::string NeuralAmpModeler::LoadRigPreset(const std::filesystem::path& path)
{
  const auto guard = _LockControls();
  try
  {
    auto rig = rig_preset::Read(path);
    const auto name = nam_library::PathText(path.stem());
    if (name.empty() || name.size() > 512) throw std::runtime_error("Preset filename is too long.");
    std::optional<UndoEntry> undoBefore;
    if (!mUndoRestoring) { _CommitPendingGestureUndo(); undoBefore = _CaptureUndoEntry(); }
    _ApplyRig(std::move(rig), name, nam_library::PathText(path.parent_path()));
    if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
    return {};
  }
  catch (const std::exception& error) { return error.what(); }
}

bool NeuralAmpModeler::ConfirmNewRig()
{
  auto* ui = GetUI();
  return ui && _ShowMessageBox(ui, "Start a new empty rig?\n\nUnsaved changes to the current rig are lost.", "New rig",
                               EMsgBoxType::kMB_YESNO) == EMsgBoxResult::kYES;
}

std::string NeuralAmpModeler::NewRig()
{
  const auto guard = _LockControls();
  try
  {
    std::optional<UndoEntry> undoBefore;
    if (!mUndoRestoring) { _CommitPendingGestureUndo(); undoBefore = _CaptureUndoEntry(); }
    // Keep the preset folder so Save as and the arrows stay where the user works.
    _ApplyRig(mEmptyRig, "Untitled", mPresetDirectory);
    if (undoBefore) _PushUndoEntry(std::move(*undoBefore));
    return {};
  }
  catch (const std::exception& error) { return error.what(); }
}

std::filesystem::path NeuralAmpModeler::GetRigPresetFile() const
{
  const auto guard = _LockControls();
  if (mPresetDirectory.empty()) return {};
  const auto path = std::filesystem::u8path(mPresetDirectory) / std::filesystem::u8path(mPresetName + ".ngrid");
  std::error_code error;
  return std::filesystem::is_regular_file(path, error) ? path : std::filesystem::path{};
}

void NeuralAmpModeler::QuickSaveRigPreset()
{
  const auto path = GetRigPresetFile();
  if (path.empty()) { PromptRigPreset(true); return; }
  const auto error = SaveRigPreset(path);
  if (!error.empty() && GetUI()) _ShowMessageBox(GetUI(), error.c_str(), "Rig preset", EMsgBoxType::kMB_OK);
}

void NeuralAmpModeler::PromptRigPreset(bool save)
{
  if (auto* ui = GetUI())
  {
    WDL_String file, directory;
    {
      const auto guard = _LockControls();
      // Without a loaded preset, Save as / Open start in the first preset folder.
      directory.Set((mPresetDirectory.empty() && !mPresetFolders.empty() ? mPresetFolders.front() : mPresetDirectory).c_str());
      if (save) file.Set((mPresetName + ".ngrid").c_str());
    }
    ui->PromptForFile(file, directory, save ? EFileAction::Save : EFileAction::Open, "ngrid",
      [this, save, alive = std::weak_ptr<void>(mUILifetime)](const WDL_String& chosen, const WDL_String&) {
        const auto guard = alive.lock();
        if (!guard) return;
        if (!chosen.GetLength()) return;
        auto path = std::filesystem::u8path(chosen.Get());
        if (save && !path.has_extension()) path += ".ngrid";
        const auto error = save ? SaveRigPreset(path) : LoadRigPreset(path);
        if (!error.empty() && GetUI()) _ShowMessageBox(GetUI(), error.c_str(), "Rig preset", EMsgBoxType::kMB_OK);
        else if (auto* ui = GetUI())
          if (auto* control = ui->GetControlWithTag(kCtrlTagLibraryBrowser); control && !control->IsHidden())
          {
            if (save) control->As<NAMLibraryBrowserControl>()->FocusCurrent();
            else control->Hide(true);
          }
      });
  }
}

bool NeuralAmpModeler::ConfirmDeleteRigPreset(const std::filesystem::path& path)
{
  auto* ui = GetUI();
  if (!ui) return false;
  const auto message = "Delete \"" + nam_library::PathText(path.stem()) + "\" from disk?\n\n" + nam_library::PathText(path)
                       + "\n\nThis cannot be undone. The current rig stays loaded.";
  return _ShowMessageBox(ui, message.c_str(), "Delete preset", EMsgBoxType::kMB_YESNO) == EMsgBoxResult::kYES;
}

std::string NeuralAmpModeler::DeleteRigPreset(const std::filesystem::path& path)
{
  const auto guard = _LockControls();
  std::error_code error;
  if (!HasRigPresetExtension(path) || !std::filesystem::is_regular_file(path, error))
    return "Only existing .ngrid preset files can be deleted.";
  if (!std::filesystem::remove(path, error))
    return "Cannot delete the preset file.";
  // Drop the entry without re-hashing every capture; a running scan may already have listed it.
  if (mLibraryScanning) RescanCaptureFolder();
  else
  {
    auto library = std::make_shared<nam_library::Snapshot>(*mLibrary);
    library->captures.erase(std::remove_if(library->captures.begin(), library->captures.end(),
      [&](const auto& entry) { return nam_library::SamePath(entry.path, path); }), library->captures.end());
    mLibrary = library;
    _UpdateLibraryControls();
  }
  _UpdatePresetControls();
  return {};
}

void NeuralAmpModeler::_CancelSlotPreviewIfActive()
{
  if (mPreviewOriginal)
    if (auto* ui = GetUI())
      if (auto* browser = ui->GetControlWithTag(kCtrlTagLibraryBrowser))
        browser->Hide(true);
  EndSlotPreview(false);
}

int NeuralAmpModeler::_ValidateStateChunk(const IByteChunk& chunk, int startPos, nlohmann::json& configOut) const
{
  try
  {
    if (chunk.Size() > static_cast<int>(rig_preset::kMaximumBytes) || startPos < 0)
      return -1;
    WDL_String header;
    int pos = ReadStateString(chunk, header, startPos);
    if (pos < 0)
      return -1;
    if (strcmp(header.Get(), kStateHeader) != 0)
      return -1;
    WDL_String serialized;
    pos = ReadStateString(chunk, serialized, pos);
    if (pos < 0)
      return -1;
    auto config = nlohmann::json::parse(serialized.Get(), [](int depth, nlohmann::json::parse_event_t, nlohmann::json&) {
      if (depth > 128) throw std::runtime_error("State nesting exceeds the supported limit.");
      return true;
    });
    // Check integer domains on the JSON value itself: get<int>() would wrap out-of-range values.
    const auto integerIn = [](const nlohmann::json& value, int64_t minimum, int64_t maximum) {
      if (value.is_number_unsigned())
        return value.get<uint64_t>() <= static_cast<uint64_t>(maximum)
               && static_cast<int64_t>(value.get<uint64_t>()) >= minimum;
      return value.is_number_integer() && value.get<int64_t>() >= minimum && value.get<int64_t>() <= maximum;
    };
    if (!config.is_object() || !config.contains("schema")
        || !integerIn(config["schema"], kInitialEffectStateSchema, kEffectStateSchema))
      return -1;
    // Newer states are rejected. Older schemas default only controls introduced after them.
    const int schema = config["schema"].get<int>();
    const auto validText = [](const nlohmann::json& value, size_t limit) {
      return value.is_string() && value.get<std::string>().size() <= limit
             && value.get<std::string>().find('\0') == std::string::npos;
    };
    const auto slotArray = [&](const char* field) {
      return config.contains(field) && config[field].is_array() && config[field].size() == FixedNAMGrid::kSlots;
    };
    if (config.contains("PresetName") && !validText(config["PresetName"], 512)) return -1;
    if (config.contains("PresetDirectory") && !validText(config["PresetDirectory"], 32768)) return -1;
    if (config.contains("MacroNames"))
    {
      const auto& names = config["MacroNames"];
      if (!names.is_array() || names.size() != mMacroNames.size()) return -1;
      for (const auto& name : names)
      {
        if (!validText(name, 128)) return -1;
        for (const unsigned char c : name.get<std::string>()) if (c < 32 || c == 127) return -1;
      }
    }
    if (!config.contains("PerformanceScenes") || !config["PerformanceScenes"].is_array()
        || config["PerformanceScenes"].size() != mPerformanceScenes.size())
      return -1;
    if (!slotArray("SlotPaths") || !slotArray("SlotEffects") || !slotArray("SlotHashes") || !slotArray("NoisePrintProfiles"))
      return -1;
    if (schema < kEffectParameters[uIRBalance].introducedIn)
    {
      if (!config.contains("SlotIR2Paths"))
        config["SlotIR2Paths"] = std::vector<std::string>(FixedNAMGrid::kSlots);
      if (!config.contains("SlotIR2Hashes"))
        config["SlotIR2Hashes"] = std::vector<std::string>(FixedNAMGrid::kSlots);
    }
    if (!slotArray("SlotIR2Paths") || !slotArray("SlotIR2Hashes"))
      return -1;
    const auto validHash = [](const nlohmann::json& hash) {
      if (!hash.is_string()) return false;
      const auto value = hash.get<std::string>();
      return value.empty() || (value.size() == 40 && std::all_of(value.begin(), value.end(), [](char ch) {
        return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f'); }));
    };
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
    {
      const auto& path = config["SlotPaths"][slot];
      const auto& effect = config["SlotEffects"][slot];
      if (!validText(path, 32768) || !integerIn(effect, 0, static_cast<int>(SlotEffect::Last))
          || !IsValidSlotEffect(static_cast<SlotEffect>(effect.get<int>())))
        return -1;
      const auto type = static_cast<SlotEffect>(effect.get<int>());
      if (type != SlotEffect::NAM && type != SlotEffect::CabinetIR && path != "")
        return -1;
      if (!validHash(config["SlotHashes"][slot])) return -1;
      const auto& pathB = config["SlotIR2Paths"][slot];
      if (!validText(pathB, 32768)) return -1;
      if (type != SlotEffect::CabinetIR && pathB != "")
        return -1;
      if (!validHash(config["SlotIR2Hashes"][slot])) return -1;
      if (type != SlotEffect::CabinetIR && !config["SlotIR2Hashes"][slot].get<std::string>().empty())
        return -1;
      if (noise_print::Load(config["NoisePrintProfiles"][slot]).valid && type != SlotEffect::NoisePrint)
        return -1;
    }
    for (int i = 0; i < kNumParams; ++i)
    {
      const char* name = GetParam(i)->GetName();
      if (schema < IntroducedIn(i) && !config.contains(name))
      {
        const int performance = PerformanceIndex(i);
        config[name] = performance >= 0 ? grid_performance::StateDefault(performance, schema) : GetParam(i)->GetDefault();
      }
      if (!config.contains(name) || !config[name].is_number() || !std::isfinite(config[name].get<double>()))
        return -1;
      // An unknown algorithm must fail before applying any state, rather than
      // silently clamp to a different sound. Native mode IDs never normalize.
      const bool laneBalance = i == PerformanceParam(grid_performance::LaneABalance)
                               || i == PerformanceParam(grid_performance::LaneBBalance);
      if (IsStateOnlyParam(i) || laneBalance)
      {
        const double value = config[name].get<double>();
        if ((!laneBalance && std::floor(value) != value) || value < GetParam(i)->GetMin() || value > GetParam(i)->GetMax())
          return -1;
      }
    }
    if (!performance_scenes::Expand(config,
          performance_scenes::Baseline(config, [&](int i) { return GetParam(i)->GetName(); }))) return -1;
    for (const auto& scene : config["PerformanceScenes"])
    {
      if (!scene.is_object() || scene.size() > kNumParams) return -1;
      size_t recognized = 0;
      for (int i = 0; i < kNumParams; ++i)
      {
        const auto it = scene.find(GetParam(i)->GetName());
        if (it == scene.end()) continue;
        if (!IsPerformanceSceneParam(i) || !it->is_number() || !std::isfinite(it->get<double>())) return -1;
        const bool laneBalance = i == PerformanceParam(grid_performance::LaneABalance)
                                 || i == PerformanceParam(grid_performance::LaneBBalance);
        if (IsStateOnlyParam(i) || laneBalance)
        {
          const double value = it->get<double>();
          if ((!laneBalance && std::floor(value) != value) || value < GetParam(i)->GetMin() || value > GetParam(i)->GetMax())
            return -1;
        }
        ++recognized;
      }
      if (recognized != scene.size()) return -1;
    }
    // Before schema 32, Digital Delay ignored the shared Modulation control. Older rigs
    // and their scenes keep unmodulated repeats, whatever value that control held.
    if (schema < kEffectParameters[uDigitalDelayVoice].introducedIn)
      for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
        if (config["SlotEffects"][slot].get<int>() == static_cast<int>(SlotEffect::DigitalDelay))
        {
          const auto name = GridSlotName(slot) + " " + kEffectParameters[uDelayMotion].name;
          config[name] = 0.;
          for (auto& scene : config["PerformanceScenes"])
            if (scene.contains(name)) scene[name] = 0.;
        }
    configOut = std::move(config);
    return pos;
  }
  catch (const std::exception&)
  {
    return -1;
  }
}

int NeuralAmpModeler::UnserializeState(const IByteChunk& chunk, int startPos)
{
  const auto guard = _LockControls();
  nlohmann::json config;
  const int pos = _ValidateStateChunk(chunk, startPos, config);
  if (pos < 0)
    return -1;
  _CancelSlotPreviewIfActive();
  _UnserializeApplyConfig(config);
  _ClearUndoHistory();
  return pos;
}

void NeuralAmpModeler::OnUIOpen()
{
  ReloadLibraryStars();
  const auto guard = _LockControls();
  if (!mUILifetime) mUILifetime = std::make_shared<int>(0);
  _SendAllParamValuesToUI();
  _UpdateLibraryControls();
  mEditorOpen.store(true, std::memory_order_relaxed);
}

// iPlug2's default full sync sends each parameter separately: a scan of every control plus
// OnParamChangeUI per parameter, which took seconds with this many parameters and controls.
// One pass over the controls sets the same values; the dependent UI refresh then runs once.
void NeuralAmpModeler::_SendAllParamValuesToUI()
{
  auto* ui = GetUI();
  if (!ui)
    return;
  for (int c = 0; c < ui->NControls(); ++c)
  {
    auto* control = ui->GetControl(c);
    for (int v = 0; v < control->NVals(); ++v)
      if (const int index = control->GetParamIdx(v); index > kNoParameter && index < NParams())
        control->SetValueFromDelegate(GetParam(index)->GetNormalized(), v);
  }
  _RefreshParamDependentUI(true);
}

// iPlug2's default also runs OnParamChangeUI for every parameter after a state load.
void NeuralAmpModeler::OnParamReset(iplug::EParamSource)
{
  for (int i = 0; i < NParams(); ++i)
    OnParamChange(i);
  _RefreshParamDependentUI(true);
}

void NeuralAmpModeler::OnUIClose()
{
  mUILifetime.reset();
  CloseSignalMonitor();
  mEditorOpen.store(false, std::memory_order_relaxed);
  _CommitPendingGestureUndo();
  EndSlotPreview(false);
  iplug::Plugin::OnUIClose();
}

void NeuralAmpModeler::BeginInformHostOfParamChangeFromUI(int paramIdx)
{
  const auto guard = _LockControls();
  if (!mUndoRestoring && !mPreviewOriginal && !_IsUndoIgnoredParam(paramIdx)
      && paramIdx >= 0 && paramIdx < NParams())
  {
    mActiveGestureBefore.emplace(paramIdx, GetParam(paramIdx)->GetNormalized());
  }
  if (!mPreviewOriginal || SlotControlOwner(paramIdx) != static_cast<int>(mPreviewSlot))
    iplug::Plugin::BeginInformHostOfParamChangeFromUI(paramIdx);
}

void NeuralAmpModeler::SendParameterValueFromUI(int paramIdx, double value)
{
  const auto guard = _LockControls();
  if (!mUndoRestoring && !mPreviewOriginal && !_IsUndoIgnoredParam(paramIdx)
      && paramIdx >= 0 && paramIdx < NParams())
  {
    const double prevNorm = GetParam(paramIdx)->GetNormalized();
    if (prevNorm != value)
    {
      if (mActiveGestureBefore.count(paramIdx))
        mActiveGestureChanged = true;
      else
      {
        const auto now = std::chrono::steady_clock::now();
        const bool coalesce = (paramIdx == mUndoCoalesceParam)
          && !mUndoStack.empty() && mUndoStack.back().isParamDelta
          && std::chrono::duration_cast<std::chrono::milliseconds>(now - mUndoCoalesceTime).count() <= 600;
        if (!coalesce)
        {
          UndoEntry delta;
          delta.isParamDelta = true;
          delta.paramChanges.emplace_back(paramIdx, prevNorm);
          _PushUndoEntry(std::move(delta));
        }
        mUndoCoalesceParam = paramIdx;
        mUndoCoalesceTime = now;
      }
    }
  }
  if (!mPreviewOriginal || SlotControlOwner(paramIdx) != static_cast<int>(mPreviewSlot))
    iplug::Plugin::SendParameterValueFromUI(paramIdx, value);
  else
  {
    GetParam(paramIdx)->SetNormalized(value);
    OnParamChange(paramIdx);
    OnParamChangeUI(paramIdx, EParamSource::kUI);
  }
}

void NeuralAmpModeler::EndInformHostOfParamChangeFromUI(int paramIdx)
{
  const auto guard = _LockControls();
  if (!mUndoRestoring && mActiveGestureBefore.count(paramIdx))
  {
    // If this was the last open gesture param, commit the recorded delta; otherwise wait for sibling gestures (e.g. 2D drag).
    const double prevNorm = mActiveGestureBefore[paramIdx];
    const bool changed = paramIdx >= 0 && paramIdx < NParams() && GetParam(paramIdx)->GetNormalized() != prevNorm;
    if (mActiveGestureBefore.size() == 1)
    {
      if (changed || mActiveGestureChanged) _CommitPendingGestureUndo();
      else { mActiveGestureBefore.clear(); mActiveGestureChanged = false; }
    }
    else if (!changed)
    {
      mActiveGestureBefore.erase(paramIdx);
    }
  }
  if (!mPreviewOriginal || SlotControlOwner(paramIdx) != static_cast<int>(mPreviewSlot))
    iplug::Plugin::EndInformHostOfParamChangeFromUI(paramIdx);
}

void NeuralAmpModeler::ProcessMidiMsg(const IMidiMsg& msg)
{
  // Hosts deliver notes before processing their block (or, while not processing, from
  // a parameter flush), so this list belongs to the processing context, like ProcessBlock.
  if (msg.StatusMsg() == IMidiMsg::kNoteOn && msg.Velocity() > 0 && mNoteCount < kMaxNotesPerBlock)
    mNoteFrames[mNoteCount++] = std::max(0, msg.mOffset);
  // Controller values on any channel drive Volume Pedals set to that CC (CLAP and
  // standalone; VST3 hosts map CCs to Position through getMidiControllerAssignment).
  if (msg.StatusMsg() == IMidiMsg::kControlChange && msg.mData1 >= 0 && msg.mData1 < 128)
  {
    mMidiCCValue[msg.mData1] = std::clamp(static_cast<int>(msg.mData2), 0, 127);
    mMidiCCChanged[msg.mData1] = true;
  }
}

int NeuralAmpModeler::_PedalParamForCC(int cc) const
{
  if (cc < 1 || cc > 127) return -1;
  const auto guard = _LockControls();
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
  {
    if (mSlotEffects[slot] == SlotEffect::VolumePedal
        && static_cast<int>(std::lround(GetParam(SlotUtilityParam(slot, uVolumeCC))->Value())) == cc)
      return SlotUtilityParam(slot, uVolumePosition);
    if (mSlotEffects[slot] == SlotEffect::Wah
        && static_cast<int>(std::lround(GetParam(SlotUtilityParam(slot, uWahCC))->Value())) == cc)
      return SlotUtilityParam(slot, uWahPosition);
  }
  return -1;
}

#ifdef VST3_API
// VST3 delivers controllers only through this mapping: the host turns the CC into
// changes of the first matching Volume Pedal or Wah slot's Position.
Steinberg::tresult PLUGIN_API NeuralAmpModeler::getMidiControllerAssignment(Steinberg::int32 busIndex, Steinberg::int16,
                                                                           Steinberg::Vst::CtrlNumber cc, Steinberg::Vst::ParamID& tag)
{
  const int param = busIndex == 0 ? _PedalParamForCC(cc) : -1;
  if (param < 0) return Steinberg::kResultFalse;
  tag = static_cast<Steinberg::Vst::ParamID>(param);
  return Steinberg::kResultTrue;
}
#endif

void NeuralAmpModeler::ShowSignalMonitor(int point)
{
  const auto guard = _LockControls();
  if (point < -1 || point > 16) return;
  auto* ui = GetUI();
  if (!ui) return;
  if (IsSignalMonitorOpen() && mMonitorPoint.load(std::memory_order_relaxed) == point)
  { CloseSignalMonitor(); return; }
  if (IsTunerActive()) grid_ui::DisableTunerFromUI(ui);
  if (mRoutingOpen) SetRoutingOpen(false);
  mMonitorPoint.store(point, std::memory_order_relaxed);
  mSpectrumSlot.store(-1, std::memory_order_relaxed);
  ++mMonitorGeneration;
  auto* monitor = ui->GetControlWithTag(kCtrlTagSignalMonitor)->As<NAMGridSignalMonitorControl>();
  monitor->Reset(point); monitor->Hide(false);
  mMonitorRequest.store((mMonitorGeneration << 5) | static_cast<unsigned>(point + 3), std::memory_order_release);
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
    ui->GetControlWithTag(kCtrlTagGridSlotBase + static_cast<int>(slot))->OnMsgFromDelegate(kMsgTagLoadedModel, 0, nullptr);
  ui->SetAllControlsDirty();
}

void NeuralAmpModeler::CloseSignalMonitor()
{
  const auto guard = _LockControls();
  if (!IsSignalMonitorOpen()) return;
  mMonitorPoint.store(-3, std::memory_order_relaxed);
  mSpectrumSlot.store(mShowVisualizations ? static_cast<int>(mSelectedSlot) : -1, std::memory_order_relaxed);
  mMonitorRequest.store(++mMonitorGeneration << 5, std::memory_order_release);
  if (auto* ui = GetUI())
  {
    ui->GetControlWithTag(kCtrlTagSignalMonitor)->Hide(true);
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
      ui->GetControlWithTag(kCtrlTagGridSlotBase + static_cast<int>(slot))->OnMsgFromDelegate(kMsgTagLoadedModel, 0, nullptr);
    ui->SetAllControlsDirty();
  }
}

void NeuralAmpModeler::SetRoutingOpen(bool open)
{
  const auto guard = _LockControls();
  auto* ui = GetUI();
  if (open) CloseSignalMonitor();
  if (open && IsTunerActive() && ui) grid_ui::DisableTunerFromUI(ui);
  mRoutingOpen = open;
  if (!ui) return;
  ui->GetControlWithTag(kCtrlTagRouting)->Hide(!open);
  _RefreshParamDependentUI(false);
}

void NeuralAmpModeler::OnParamChange(int paramIdx)
{
  if (const int slot = SlotControlOwner(paramIdx); slot >= 0)
    mAudioControls.Invalidate(static_cast<size_t>(slot));
  else if (paramIdx == kOutputLevel || paramIdx == kParallelBlend || PerformanceIndex(paramIdx) >= 0)
    mHeldGlobals.Invalidate(0);
  // Enabling detection only publishes atomics; worker/DSP state stays on its owning thread.
  if (paramIdx == kTunerActive) mTuner.Enable(IsTunerActive());
  // Changed slot banks are read at audio block boundaries.
}

void NeuralAmpModeler::OnParamChangeUI(int paramIdx, EParamSource source)
{
  const auto guard = _LockControls();
  const int slot = SlotControlOwner(paramIdx);
  if (source == EParamSource::kUI && IsStateOnlyParam(paramIdx)
      && (!mPreviewOriginal || slot != static_cast<int>(mPreviewSlot)))
    _NotifyHostStateChanged(); // Algorithm and matrix selections are saved state, not automation gestures.
  auto* ui = GetUI();
  if (!ui) return;

  if (slot >= 0)
  {
    if (auto* control = ui->GetControlWithTag(kCtrlTagGridSlotBase + slot))
    {
      const int utility = parameter_layout::UtilityControl(paramIdx);
      if (effect_presentation::ChangesSlotLayout(utility) || paramIdx == SlotFullParam(slot))
      {
        control->OnMsgFromDelegate(kMsgTagLoadedModel, 0, nullptr);
        // The modulation page also shows mode-dependent destination labels.
        if (auto* performance = ui->GetControlWithTag(kCtrlTagPerformance); performance && !performance->IsHidden())
          performance->SetDirty(false);
      }
      else
      {
        if (paramIdx == SlotActiveParam(slot)) control->SetDirty(false);
        control->As<NAMGridSlotControl>()->RedrawEditor();
      }
    }
    return;
  }
  if (paramIdx == kTunerActive || paramIdx == PerformanceParam(grid_performance::LaneMode)
      || paramIdx == PerformanceParam(grid_performance::Crossover))
    _RefreshParamDependentUI(paramIdx == kTunerActive);
  else if (paramIdx == kTunerReference || paramIdx == kTunerMute)
    _UpdateTunerControls();
  else if (PerformanceIndex(paramIdx) >= 0)
  {
    // Source displays and matrix labels can depend on more than their bound parameter.
    if (auto* performance = ui->GetControlWithTag(kCtrlTagPerformance); performance && !performance->IsHidden())
      performance->SetDirty(false);
  }
}

void NeuralAmpModeler::_RefreshParamDependentUI(bool tunerChanged)
{
  if (tunerChanged && IsTunerActive()) CloseSignalMonitor();
  if (tunerChanged && IsTunerActive())
    if (auto* ui = GetUI())
    {
      ui->GetControlWithTag(kCtrlTagSettingsBox)->Hide(true);
      ui->GetControlWithTag(kCtrlTagPerformance)->Hide(true);
      if (mRoutingOpen) SetRoutingOpen(false); // The tuner takes the editor area.
    }
  _UpdateTunerControls();
  // Refresh labels/quality and selected-module controls after automation or preset recall.
  if (auto* ui = GetUI())
  {
    const bool sequential = GetParam(PerformanceParam(grid_performance::LaneMode))->Int() == grid_performance::Sequential;
    const bool split = GetParam(PerformanceParam(grid_performance::Crossover))->Bool();
    ui->ForAllControlsFunc([&](IControl* control) {
      if (control->GetTag() == kCtrlTagRoutingView) return;
      const int id = control->GetParamIdx();
      const int performance = PerformanceIndex(id);
      if (id == kParallelBlend || (performance >= 0 && grid_performance::ParallelOnly(performance)))
      {
        const auto* parent = control->GetParent();
        control->Hide(sequential || (parent && parent->IsHidden()));
        control->SetDisabled(sequential || (!split && (performance == grid_performance::CrossoverFrequency
                                                     || performance == grid_performance::CrossoverSlope)));
      }
    });
    ui->SetAllControlsDirty();
  }
  if (auto* ui = GetUI())
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
      if (auto* control = ui->GetControlWithTag(kCtrlTagGridSlotBase + static_cast<int>(slot)))
        control->OnMsgFromDelegate(kMsgTagLoadedModel, 0, nullptr);
}

// Private methods ============================================================

void NeuralAmpModeler::_AllocateIOPointers(const size_t nChans)
{
  if (mInputPointers != nullptr)
    throw std::runtime_error("Tried to re-allocate mInputPointers without freeing");
  mInputPointers = new sample*[nChans];
  if (mInputPointers == nullptr)
    throw std::runtime_error("Failed to allocate pointer to input buffer!\n");
  if (mOutputPointers != nullptr)
    throw std::runtime_error("Tried to re-allocate mOutputPointers without freeing");
  mOutputPointers = new sample*[nChans];
  if (mOutputPointers == nullptr)
    throw std::runtime_error("Failed to allocate pointer to output buffer!\n");
}

void NeuralAmpModeler::_DeallocateIOPointers()
{
  if (mInputPointers != nullptr)
  {
    delete[] mInputPointers;
    mInputPointers = nullptr;
  }
  if (mInputPointers != nullptr)
    throw std::runtime_error("Failed to deallocate pointer to input buffer!\n");
  if (mOutputPointers != nullptr)
  {
    delete[] mOutputPointers;
    mOutputPointers = nullptr;
  }
  if (mOutputPointers != nullptr)
    throw std::runtime_error("Failed to deallocate pointer to output buffer!\n");
}

void NeuralAmpModeler::_ResolveLibraryFiles()
{
  const auto guard = _LockControls();
  if (!mLibrary) return;
  bool changed = false;
  const auto needsRelink = [&](const WDL_String& currentPath, const std::string& expectedHash, bool loaded,
                               bool isIR, std::string& resolvedPath, nam_library::Gear& gearOut) -> bool {
    if (expectedHash.empty()) return false;
    const auto* capture = nam_library::FindHash(*mLibrary, expectedHash, isIR);
    if (!capture) return false;
    const auto path = nam_library::PathText(capture->path);
    if (loaded && path == currentPath.Get()) return false;
    // Prefer the saved path if it still holds the remembered content. A slot
    // that was empty when the project loaded still needs its processor prepared.
    if (currentPath.GetLength())
      try
      {
        if (nam_library::ContentHash(std::filesystem::u8path(currentPath.Get())) == expectedHash)
        {
          if (loaded) return false;
          resolvedPath = currentPath.Get();
          return true;
        }
      }
      catch (const std::exception&) {}
    try { if (nam_library::ContentHash(capture->path) != expectedHash) return false; }
    catch (const std::exception&) { return false; } // File changed/disappeared after scanning.
    resolvedPath = path;
    gearOut = capture->gear;
    return true;
  };
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
  {
    const auto effect = mSlotEffects[slot];
    if (effect != SlotEffect::NAM && effect != SlotEffect::CabinetIR) continue;
    const bool isIR = effect == SlotEffect::CabinetIR;
    std::string resolvedA, resolvedB;
    nam_library::Gear gearA = mSlotGear[slot], gearB = nam_library::Gear::Unknown;
    const bool loadedA = isIR ? mSlotIR1Loaded[slot] : IsSlotLoaded(slot);
    const bool relinkA = needsRelink(mSlotPaths[slot], mSlotHashes[slot], loadedA, isIR, resolvedA, gearA);
    const bool relinkB = isIR && needsRelink(mSlotIR2Paths[slot], mSlotIR2Hashes[slot], mSlotIR2Loaded[slot], true, resolvedB, gearB);
    if (!relinkA && !relinkB) continue;
    const bool needStageA = relinkA && !loadedA;
    const bool needStageB = relinkB && !mSlotIR2Loaded[slot];
    if (!needStageA && !needStageB)
    {
      // Identical content is already processing: only update its canonical file reference(s).
      if (relinkA) { mSlotPaths[slot].Set(resolvedA.c_str()); mSlotGear[slot] = gearA; }
      if (relinkB) { mSlotIR2Paths[slot].Set(resolvedB.c_str()); }
      SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
      changed = true;
      continue;
    }
    const std::string stagePathA = relinkA ? resolvedA : (loadedA ? std::string(mSlotPaths[slot].Get()) : std::string{});
    const std::string stageHashA = (relinkA || loadedA) ? mSlotHashes[slot] : std::string{};
    const std::string stagePathB = isIR ? (relinkB ? resolvedB : (mSlotIR2Loaded[slot] ? std::string(mSlotIR2Paths[slot].Get()) : std::string{})) : std::string{};
    const std::string stageHashB = isIR && (relinkB || mSlotIR2Loaded[slot]) ? mSlotIR2Hashes[slot] : std::string{};
    const std::string keepMissingPathA = (!relinkA && !loadedA) ? std::string(mSlotPaths[slot].Get()) : std::string{};
    const std::string keepMissingHashA = (!relinkA && !loadedA) ? mSlotHashes[slot] : std::string{};
    const std::string keepMissingPathB = (isIR && !relinkB && !mSlotIR2Loaded[slot]) ? std::string(mSlotIR2Paths[slot].Get()) : std::string{};
    const std::string keepMissingHashB = (isIR && !relinkB && !mSlotIR2Loaded[slot]) ? mSlotIR2Hashes[slot] : std::string{};
    if (_StageSlot(slot, effect, stagePathA, stageHashA, stagePathB, stageHashB).empty())
    {
      if (!keepMissingPathA.empty()) { mSlotPaths[slot].Set(keepMissingPathA.c_str()); mSlotHashes[slot] = keepMissingHashA; }
      if (!keepMissingPathB.empty()) { mSlotIR2Paths[slot].Set(keepMissingPathB.c_str()); mSlotIR2Hashes[slot] = keepMissingHashB; }
      if (!keepMissingPathA.empty() || !keepMissingPathB.empty())
        SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
      changed = true;
    }
  }
  if (changed) _NotifyHostStateChanged();
}
std::string NeuralAmpModeler::_StageSlot(size_t slot, SlotEffect effect, const std::string& path, const std::string& expectedHash,
                                         const std::string& pathB, const std::string& expectedHashB, IRLengthChoice irLength)
{
  const auto guard = _LockControls();
  if (slot >= FixedNAMGrid::kSlots)
    return "Invalid grid slot";
  const int tag = kCtrlTagGridSlotBase + static_cast<int>(slot);
  try
  {
    auto config = _GetSlotConfig(slot);
    config.effect = effect;
    config.noiseProfile = effect == SlotEffect::NoisePrint ? mNoiseProfiles[slot] : noise_print::Profile{};
    config.path = path;
    config.hash.clear();
    config.pathB = effect == SlotEffect::CabinetIR ? pathB : std::string{};
    config.hashB.clear();
    const auto resolveFile = [&](std::string& filePath, const std::string& expected, bool isIR, std::string& hashOut) {
      if (filePath.empty()) return;
      const auto file = std::filesystem::u8path(filePath);
      const auto hashOf = [](const std::filesystem::path& candidate) {
        try { return nam_library::ContentHash(candidate); }
        catch (const std::exception&) { return std::string{}; }
      };
      // A saved or explicitly chosen path keeps its own file while that file still holds the
      // remembered content. The content hash only takes over when the file was renamed, moved
      // or replaced, so choosing one of several identical captures is never redirected.
      auto chosenHash = hashOf(file);
      if (!expected.empty() && chosenHash != expected && mLibrary)
        if (const auto* known = nam_library::FindHash(*mLibrary, expected, isIR))
          if (const auto knownHash = hashOf(known->path); knownHash == expected)
          {
            filePath = nam_library::PathText(known->path);
            chosenHash = knownHash;
          }
      if (chosenHash.empty()) chosenHash = nam_library::ContentHash(file); // Surface the read error.
      if (!expected.empty() && chosenHash != expected)
        throw std::runtime_error("The capture/IR at this path has different content");
      hashOut = std::move(chosenHash);
    };
    if (effect == SlotEffect::NAM || effect == SlotEffect::CabinetIR)
      resolveFile(config.path, expectedHash, effect == SlotEffect::CabinetIR, config.hash);
    if (effect == SlotEffect::CabinetIR)
      resolveFile(config.pathB, expectedHashB, true, config.hashB);
    _CommitSlot(slot, PrepareSlot(std::move(config), mSampleRatePrepared, mMaxBlockPrepared, irLength), irLength == IRLengthChoice::Detect);
  }
  catch (const std::exception& error)
  {
    SendControlMsgFromDelegate(tag, kMsgTagLoadFailed);
    return error.what();
  }
  return "";
}

void NeuralAmpModeler::_CommitSlot(size_t slot, PreparedSlot prepared, bool updateParameters, bool notifyHost)
{
  const auto& config = prepared.config;
  const auto info = prepared.dsp->Info();
  const bool latencyChanged = prepared.dsp->latency != mRequestedLatencies[slot];
  mRequestedLatencies[slot] = prepared.dsp->latency;
  mNoiseProfiles[slot] = config.effect == SlotEffect::NoisePrint ? config.noiseProfile : noise_print::Profile{};
  mNoiseEpochs[slot] = ++mNextNoiseEpoch;
  prepared.dsp->noiseEpoch = mNoiseEpochs[slot];
  const bool hasIR1 = prepared.dsp->ir != nullptr;
  const bool hasIR2 = prepared.dsp->irB != nullptr;
  size_t maxIRLength = std::max(hasIR1 ? prepared.dsp->ir->Length() : 0, hasIR2 ? prepared.dsp->irB->Length() : 0);
  if (hasIR1 && hasIR2)
    maxIRLength += DualIRCombiner::MaxDelaySamples(mSampleRatePrepared);
  mPreparedIRTail[slot] = maxIRLength ? maxIRLength / mSampleRatePrepared + .5 : 0.;
  mNoiseSeen[mEditGrid][slot] = mGrids[mEditGrid].stages[slot].NoiseSequence();
#ifdef CLAP_API
  const auto* host = _host.host();
  const auto* latencyExt = host && host->get_extension
    ? static_cast<const clap_host_latency*>(host->get_extension(host, CLAP_EXT_LATENCY)) : nullptr;
  mGrids[mEditGrid].stages[slot].Publish(std::move(prepared.dsp), isActive() && latencyExt && latencyExt->changed);
#else
  mGrids[mEditGrid].stages[slot].Publish(std::move(prepared.dsp));
#endif
  if (updateParameters)
  {
    const auto indices = SlotParamIndices(slot);
    for (size_t i = 0; i < indices.size(); ++i)
    {
      const int index = indices[i];
      if (GetParam(index)->Value() == config.values[i])
        continue;
      const double normalized = GetParam(index)->ToNormalized(config.values[i]);
      if (notifyHost)
      {
        BeginInformHostOfParamChange(index);
        SetParameterValue(index, normalized);
      }
      else
      {
        GetParam(index)->SetNormalized(normalized);
        OnParamChange(index);
      }
      SendParameterValueFromDelegate(index, normalized, true);
      if (notifyHost) EndInformHostOfParamChange(index);
    }
  }
  mSlotPaths[slot].Set(config.path.c_str());
  mSlotHashes[slot] = config.hash;
  mSlotIR2Paths[slot].Set(config.effect == SlotEffect::CabinetIR ? config.pathB.c_str() : "");
  mSlotIR2Hashes[slot] = config.effect == SlotEffect::CabinetIR ? config.hashB : std::string{};
  mSlotIR1Loaded[slot] = config.effect == SlotEffect::CabinetIR && hasIR1;
  mSlotIR2Loaded[slot] = config.effect == SlotEffect::CabinetIR && hasIR2;
  mSlotEffects[slot] = config.effect;
  uint32_t freezeMask = 0, stutterMask = 0, pedalMask = 0;
  for (size_t i = 0; i < mSlotEffects.size(); ++i)
  {
    if (mSlotEffects[i] == SlotEffect::Stutter) stutterMask |= 1u << i;
    if (mSlotEffects[i] == SlotEffect::Granulator) stutterMask |= 1u << (i + FixedNAMGrid::kSlots);
    if (mSlotEffects[i] == SlotEffect::Freeze) freezeMask |= 1u << i;
    if (mSlotEffects[i] == SlotEffect::ShimmerReverb) freezeMask |= 1u << (i + FixedNAMGrid::kSlots);
    if (mSlotEffects[i] == SlotEffect::VolumePedal) pedalMask |= 1u << i;
    if (mSlotEffects[i] == SlotEffect::Wah) pedalMask |= 1u << (i + FixedNAMGrid::kSlots);
  }
  mFreezeMask.store(freezeMask); mStutterMask.store(stutterMask);
  mPedalMask.store(pedalMask, std::memory_order_release);
  // Preserve main's finite 60 s render policy; active Freeze/Shimmer holds are
  // reported separately as infinite by the processing callback.
  std::array<double, 4> rowTails{};
  for (size_t i = 0; i < mSlotEffects.size(); ++i)
    rowTails[i / 4] += mSlotEffects[i] == SlotEffect::DualDelay ? 1200.
                      : IsDelay(mSlotEffects[i]) ? 560. : IsAirReverb(mSlotEffects[i]) ? 60. : IsReverb(mSlotEffects[i]) ? 45.
                      : mSlotEffects[i] == SlotEffect::CosmicEcho ? 60. : mSlotEffects[i] == SlotEffect::ShimmerReverb ? 30.
                      : mSlotEffects[i] == SlotEffect::Granulator ? 30.
                      : mSlotEffects[i] == SlotEffect::FrequencyShifter ? 560.
                      : mSlotEffects[i] == SlotEffect::StereoModule ? .25
                      : mSlotEffects[i] == SlotEffect::PitchShift ? .1
                      : mSlotEffects[i] == SlotEffect::CabinetIR ? mPreparedIRTail[i]
                      : mSlotEffects[i] == SlotEffect::Stutter ? 33. : mSlotEffects[i] == SlotEffect::Freeze ? 4. : 0.;
  mEffectTailSeconds.store(std::min(60., 2. + rowTails[0] + std::max(rowTails[1], rowTails[2]) + rowTails[3]));
  mSequentialTailSeconds.store(std::min(60., 2. + rowTails[0] + rowTails[1] + rowTails[2] + rowTails[3]));

  mSlotInfo[slot] = info;
  mSlotIRPreview[slot] = config.effect == SlotEffect::CabinetIR ? prepared.irPreview : grid_response_fft::IRPreview{};
  ++mSlotIRPreviewRevisions[slot];
  mSlotGear[slot] = config.effect == SlotEffect::CabinetIR ? nam_library::Gear::Cabinet : nam_library::Gear::Unknown;
  if (config.effect == SlotEffect::NAM && !config.path.empty())
  {
    try
    {
      const auto path = std::filesystem::u8path(config.path);
      mSlotGear[slot] = nam_library::Inspect(path, path.root_path()).gear; // Metadata/path hints, control thread only.
    }
    catch (const std::exception&)
    {
    } // Missing files retain a neutral color, never guess cabinet inclusion.
  }
  mPreparedQuality[slot] = config.values[16];
  mPreparedIRLength[slot] = config.values[17 + uIRLength];
  if (mDeferLatencyDepth > 0)
    mDeferredLatencyForceRestart |= latencyChanged;
  else
    _UpdateLatency(latencyChanged);
  SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
}

size_t NeuralAmpModeler::_GetBufferNumChannels() const
{
  // Assumes input=output (no mono->stereo effects)
  return mInputArray.size();
}

size_t NeuralAmpModeler::_GetBufferNumFrames() const
{
  if (_GetBufferNumChannels() == 0)
    return 0;
  return mInputArray[0].size();
}

void NeuralAmpModeler::_PrepareBuffers(const size_t numChannels, const size_t numFrames)
{
  const bool updateChannels = numChannels != _GetBufferNumChannels();
  const bool updateFrames = updateChannels || (_GetBufferNumFrames() != numFrames);
  //  if (!updateChannels && !updateFrames)  // Could we do this?
  //    return;

  if (updateChannels)
  {
    _PrepareIOPointers(numChannels);
    mInputArray.resize(numChannels);
    mOutputArray.resize(numChannels);
  }
  if (updateFrames)
  {
    for (auto c = 0; c < mInputArray.size(); c++)
    {
      mInputArray[c].resize(numFrames);
      std::fill(mInputArray[c].begin(), mInputArray[c].end(), 0.0);
    }
    for (auto c = 0; c < mOutputArray.size(); c++)
    {
      mOutputArray[c].resize(numFrames);
      std::fill(mOutputArray[c].begin(), mOutputArray[c].end(), 0.0);
    }
  }
  // Would these ever get changed by something?
  for (auto c = 0; c < mInputArray.size(); c++)
    mInputPointers[c] = mInputArray[c].data();
  for (auto c = 0; c < mOutputArray.size(); c++)
    mOutputPointers[c] = mOutputArray[c].data();
}

void NeuralAmpModeler::_PrepareIOPointers(const size_t numChannels)
{
  _DeallocateIOPointers();
  _AllocateIOPointers(numChannels);
}

void NeuralAmpModeler::_ProcessInput(iplug::sample** inputs, const size_t nFrames, const size_t nChansIn,
                                     const size_t nChansOut, double target)
{
  for (size_t s = 0; s < nFrames; ++s)
  {
    mGlobalInputGain = target + mMasterCoefficient * (mGlobalInputGain - target);
    for (size_t c = 0; c < nChansOut; ++c)
    {
      const double v = nChansIn ? inputs[std::min(c, nChansIn - 1)][s] * mGlobalInputGain : 0.;
      mInputArray[c][s] = std::abs(v) < 1.e-30 ? 0. : v;
    }
  }
}

void NeuralAmpModeler::_ProcessOutput(iplug::sample** inputs, iplug::sample** outputs, const size_t nFrames,
                                      const size_t nChansIn, const size_t nChansOut, double gain, bool applyMasterGain)
{
  const double rawSampleRate = GetSampleRate();
  const double sampleRate = std::isfinite(rawSampleRate) && rawSampleRate > 0. ? rawSampleRate : mSampleRatePrepared;
  const double target = mTuner.Enabled() && GetParam(kTunerMute)->Bool() ? 0. : 1.;
  const double step = 1. / std::max(1., sampleRate * .005);
  for (size_t s = 0; s < nFrames; ++s)
  {
    mTunerGain += std::clamp(target - mTunerGain, -step, step);
    if (applyMasterGain)
      mMasterGain = gain + mMasterCoefficient * (mMasterGain - gain);
    for (size_t c = 0; c < nChansOut; ++c)
    {
      const double value = nChansOut == 1 ? .5 * (inputs[0][s] + inputs[1][s]) : inputs[std::min(c, nChansIn - 1)][s];
      double out = applyMasterGain ? mMasterGain * mTunerGain * value : mTunerGain * value;
      if (std::abs(out) < 1.e-30) out = 0.;
      outputs[c][s] = out;
#ifdef APP_API
      outputs[c][s] = std::clamp(outputs[c][s], -1., 1.);
#endif
    }
  }
}

void NeuralAmpModeler::_UpdateTunerControls()
{
  if (auto* ui = GetUI())
  {
    auto* tuner = ui->GetControlWithTag(kCtrlTagTuner);
    if (!tuner) return;
    ui->GetControlWithTag(kCtrlTagTunerButton)->SetValueFromDelegate(GetParam(kTunerActive)->GetNormalized());
    static_cast<NAMGridTunerControl*>(tuner)->Refresh();
    const bool visible = IsTunerActive() && ui->GetControlWithTag(kCtrlTagSettingsBox)->IsHidden()
                         && ui->GetControlWithTag(kCtrlTagPerformance)->IsHidden();
    if (tuner->IsHidden() == visible)
    {
      tuner->Hide(!visible);
      for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
        ui->GetControlWithTag(kCtrlTagGridSlotBase + static_cast<int>(slot))->OnMsgFromDelegate(kMsgTagLoadedModel, 0, nullptr);
      ui->SetAllControlsDirty();
    }
  }
}

void NeuralAmpModeler::_UpdateControlsFromModel()
{
  _UpdateTunerControls();
  if (auto* ui = GetUI())
  {
    for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
      if (auto* control = ui->GetControlWithTag(kCtrlTagGridSlotBase + static_cast<int>(slot)))
        control->OnMsgFromDelegate(kMsgTagLoadedModel, 0, nullptr);
  }
}

void NeuralAmpModeler::_UpdateTailSize()
{
  bool holding = false;
  const auto mask = mFreezeMask.load();
  const auto stutterMask = mStutterMask.load();
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots && (mask || stutterMask); ++slot)
    holding |=
      (((mask & (1u << slot)) && GetParam(SlotUtilityParam(slot, uFreezeHold))->Bool())
       || ((mask & (1u << (slot + FixedNAMGrid::kSlots))) && GetParam(SlotUtilityParam(slot, uShimmerFreeze))->Bool())
       || ((stutterMask & (1u << slot)) && GetParam(SlotUtilityParam(slot, uStutterHold))->Bool())
       || ((stutterMask & (1u << (slot + FixedNAMGrid::kSlots))) && GetParam(SlotUtilityParam(slot, uGranulatorFreeze))->Bool()))
      && GetParam(SlotActiveParam(slot))->Bool();
  const double rawSampleRate = GetSampleRate();
  const double sampleRate = std::isfinite(rawSampleRate) && rawSampleRate > 0. ? rawSampleRate : mSampleRatePrepared;
  const int tail = holding
                     ? kTailInfinite
                     : static_cast<int>(std::min(2147483646., std::ceil(sampleRate
                         * (GetParam(PerformanceParam(grid_performance::LaneMode))->Int() == grid_performance::Sequential
                              ? mSequentialTailSeconds.load() : mEffectTailSeconds.load()))));
  if (GetTailSize() != tail)
    SetTailSize(tail);
}

void NeuralAmpModeler::_UpdateLatency(bool forceRestart)
{
  const int latency = FixedNAMGrid::TotalLatency(mRequestedLatencies,
    GetParam(PerformanceParam(grid_performance::LaneMode))->Int() == grid_performance::Sequential);
  // A lane's delay can change while the longer lane and total host latency remain the same.
  // CLAP must still reactivate to adopt/reset the pending model and alignment buffers.
#ifdef CLAP_API
  if (GetLatency() != latency || forceRestart)
    SetLatency(latency);
#else
  (void)forceRestart;
  if (GetLatency() != latency)
    SetLatency(latency);
#endif
}

// Applies a state that UnserializeState has completely validated.
void NeuralAmpModeler::_UnserializeApplyConfig(nlohmann::json& config)
{
  LatencyDeferral deferLatency(*this);
  mPresetName = config.value("PresetName", std::string("Untitled"));
  mPresetDirectory = config.value("PresetDirectory", std::string{});
  for (size_t i = 0; i < mMacroNames.size(); ++i)
    mMacroNames[i] = config.contains("MacroNames") && !config["MacroNames"][i].get<std::string>().empty()
      ? config["MacroNames"][i].get<std::string>() : "Macro " + std::to_string(i + 1);
  _UpdatePresetControls();
  for (size_t i = 0; i < mPerformanceScenes.size(); ++i)
    mPerformanceScenes[i] = config["PerformanceScenes"][i];
  mActiveScene = -1;
  ENTER_PARAMS_MUTEX
  // JSON object lookup avoids a full parameter-name scan for every saved value.
  for (int i = 0; i < kNumParams; ++i)
    GetParam(i)->Set(config[GetParam(i)->GetName()].get<double>());
  for (int i = 0; i < NParams(); ++i)
    OnParamChange(i);
  LEAVE_PARAMS_MUTEX
  _RefreshParamDependentUI(true);

  // Library folders come from this user's settings, not from the state: a project never
  // replaces them, and every instance picks up folders another instance changed.
  _ReloadLibraryFolders();
  for (size_t slot = 0; slot < FixedNAMGrid::kSlots; ++slot)
  {
    const auto path = config["SlotPaths"][slot].get<std::string>();
    const auto effect = static_cast<SlotEffect>(config["SlotEffects"][slot].get<int>());
    const auto hash = config["SlotHashes"][slot].get<std::string>();
    const auto pathB = config["SlotIR2Paths"][slot].get<std::string>();
    const auto hashB = config["SlotIR2Hashes"][slot].get<std::string>();
    mNoiseProfiles[slot] = noise_print::Load(config["NoisePrintProfiles"][slot]);
    if (!_StageSlot(slot, effect, path, hash, pathB, hashB).empty())
    {
      if (effect == SlotEffect::CabinetIR && !path.empty() && _StageSlot(slot, effect, path, hash).empty())
      {
        // IR A loaded; retain missing IR B for relinking.
        mSlotIR2Paths[slot].Set(pathB.c_str());
        mSlotIR2Hashes[slot] = hashB;
        SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
      }
      else if (effect == SlotEffect::CabinetIR && !pathB.empty() && _StageSlot(slot, effect, "", "", pathB, hashB).empty())
      {
        // IR B loaded; retain missing IR A for relinking.
        mSlotPaths[slot].Set(path.c_str());
        mSlotHashes[slot] = hash;
        SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
      }
      else
      {
        // A missing file remains selected for relinking, with a safely empty processor.
        _ClearModel(slot, effect);
        mSlotPaths[slot].Set(path.c_str());
        mSlotHashes[slot] = hash;
        if (effect == SlotEffect::CabinetIR)
        {
          mSlotIR2Paths[slot].Set(pathB.c_str());
          mSlotIR2Hashes[slot] = hashB;
        }
        SendControlMsgFromDelegate(kCtrlTagGridSlotBase + static_cast<int>(slot), kMsgTagLoadedModel);
      }
    }
  }
  mPedalRelayEpoch.fetch_add(1, std::memory_order_release);
}

void NeuralAmpModeler::_ClearModel(size_t slot, SlotEffect effect)
{ _StageSlot(slot, effect, ""); }
