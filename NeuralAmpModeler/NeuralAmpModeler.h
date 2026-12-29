#pragma once

// AudioDSPTools resampling and IGraphics menus expect these iPlug2/WDL headers first.
#include "IGraphicsStructs.h"
#include "../AudioDSPTools/dsp/ImpulseResponse.h"
#include "../AudioDSPTools/dsp/dsp.h"
#include "../AudioDSPTools/dsp/wav.h"
#include "../AudioDSPTools/dsp/ResamplingContainer/ResamplingContainer.h"
#include "../NeuralAmpModelerCore/NAM/dsp.h"
#include "../NeuralAmpModelerCore/NAM/slimmable.h"

#include "NAMStage.h"
#include "FixedNAMGrid.h"
#include "GridDCBlocker.h"
#include "RigTransition.h"
#include "AudioControlCache.h"
#include "SlotOperations.h"
#include "ImpulseProbe.h"
#include "LibraryBrowser.h"
#include "LevelAnalysis.h"
#include "GridTuner.h"
#include "PedalCCRelay.h"
#include "UserPaths.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <map>

#include "IPlug_include_in_plug_hdr.h"
#include "ISender.h"


const int kNumPresets = 1;
// Stereo grid; mono NAM slots deliberately collapse to mono for one inference pass.
constexpr size_t kNumChannelsInternal = 2;

// Left/right sample peaks per UI frame for the grid IN/OUT meters; a mono source feeds both.
class NAMSender : public iplug::ISender<1, 64, std::pair<float, float>>
{
public:
  void Reset(double rate) { for (auto& analysis : mAnalysis) analysis.Reset(rate); }
  void ProcessBlock(iplug::sample** inputs, int frames, int tag, int channels)
  {
    if (channels <= 0) return;
    for (int i = 0; i < frames; ++i)
    {
      // Both channels share one window position, so they report together.
      const bool ready = mAnalysis[0].Push(inputs[0][i]);
      mAnalysis[1].Push(inputs[channels > 1 ? 1 : 0][i]);
      if (ready)
      {
        iplug::ISenderData<1, std::pair<float, float>> packet(tag, 1, 0);
        packet.vals[0] = {static_cast<float>(mAnalysis[0].peak), static_cast<float>(mAnalysis[1].peak)};
        PushData(packet);
      }
    }
  }
private:
  std::array<LevelAnalysis, 2> mAnalysis;
};

#include "ParameterLayout.h"
#include "ModulationMatrix.h"
#include "ModulePresets.h"

enum ECtrlTags
{
  kCtrlTagInputMeter = 0,
  kCtrlTagOutputMeter,
  kCtrlTagSettingsBox,
  kCtrlTagTuner,
  kCtrlTagTunerButton,
  kCtrlTagPerformance,
  kCtrlTagPresetName,
  kCtrlTagPresetPrevious,
  kCtrlTagPresetNext,
  kCtrlTagPresetSave,
  kCtrlTagPresetNew,
  kCtrlTagUndo,
  kCtrlTagRedo,
  kCtrlTagLibraryBrowser,
  kCtrlTagRouting,
  kCtrlTagRoutingButton,
  kCtrlTagMainMacros,
  kCtrlTagSignalMonitor,
  kCtrlTagModulePresetName,
  kCtrlTagRoutingView,
  kCtrlTagSignalMonitorPlotHelp,
  kCtrlTagGridSlotBase = 100,
  kCtrlTagPlotHelpBase = 200,
  kNumCtrlTags = kCtrlTagPlotHelpBase + 16
};

// Delegate -> slot control messages.
enum EMsgTags
{
  kMsgTagLoadFailed = 0,
  kMsgTagLoadedModel,
  kNumMsgTags
};

static_assert(GridDCBlocker::kChannels == kNumChannelsInternal);

class NeuralAmpModeler final : public iplug::Plugin
{
public:
  NeuralAmpModeler(const iplug::InstanceInfo& info);
  ~NeuralAmpModeler();

  void ProcessBlock(iplug::sample** inputs, iplug::sample** outputs, int nFrames) override;
  void OnReset() override;
  void OnIdle() override;

  bool SerializeState(iplug::IByteChunk& chunk) const override;
  int UnserializeState(const iplug::IByteChunk& chunk, int startPos) override;
  void OnUIOpen() override;
  void OnUIClose() override;
  void OnRestoreState() override { _SendAllParamValuesToUI(); }
  void OnParamReset(iplug::EParamSource source) override;
  void BeginInformHostOfParamChangeFromUI(int paramIdx) override;
  void SendParameterValueFromUI(int paramIdx, double value) override;
  void EndInformHostOfParamChangeFromUI(int paramIdx) override;
  void ShowSignalMonitor(int point);
  void CloseSignalMonitor();
  int SignalMonitorPoint() const { return mMonitorPoint.load(std::memory_order_relaxed); }
  bool IsSignalMonitorOpen() const { return SignalMonitorPoint() != -3; }
  unsigned MonitorGeneration() const;
  bool IsTunerActive() const { return GetParam(kTunerActive)->Bool(); }
  // Editor only: measures built-in modules' impulse responses on a worker thread.
  ImpulseProbe& GetImpulseProbe() { return mImpulseProbe; }
  auto TunerHistory() const { return mTuner.ReadHistory(); }
  double TunerFrequency() const { return mTuner.Frequency(); }
  void SetChordAnalyzerActive(bool active) { mTuner.SetChordActive(active); }
  bool IsChordAnalyzerActive() const { return mTuner.ChordActive(); }
  void SetChordDetectionMode(grid_chord::Mode mode) { mTuner.SetChordMode(mode); }
  grid_chord::Mode ChordDetectionMode() const { return mTuner.ChordMode(); }
  void SetChordHold(bool hold) { mTuner.SetChordHold(hold); }
  bool IsChordHold() const { return mTuner.ChordHold(); }
  void SetChordReference(double referenceHz) { mTuner.SetChordReference(referenceHz); }
  void ClearChords() { mTuner.ClearChords(); }
  grid_chord::Snapshot ReadChords() const { return mTuner.ReadChords(); }
  void StorePerformanceScene(size_t scene);
  void RecallPerformanceScene(size_t scene);
  void ClearPerformanceScene(size_t scene);
  bool HasPerformanceScene(size_t scene) const;
  // Last stored or recalled scene for the header buttons, or -1. Editor state only.
  int GetActiveScene() const;
  // The routing panel replaces the module editor below the grid. Editor state only.
  bool IsRoutingOpen() const;
  void SetRoutingOpen(bool open);
  bool IsPerformanceSceneParam(int index) const;
  // Modulation matrix editing on the control/UI thread. Values are plain (not normalized).
  void SetParameterFromUI(int index, double value);
  // Adds or finds a row from `source` to a destination; returns the row, or -1 when all are used.
  int AddModulation(int source, int slot, int control, double depth = 25.);
  void ClearModulationRow(int row);
  grid_performance::Values PerformanceValues() const;
  grid_performance::Modulation::Monitor ModulationMonitor() const { return mModulation.Read(); }
  bool OnHostRequestingSupportedViewConfiguration(int width, int height) override { return true; }

  void OnParamChange(int paramIdx) override;
  // Note-ons retrigger the LFO and sequencer when their Retrigger is MIDI note.
  void ProcessMidiMsg(const iplug::IMidiMsg& msg) override;
#ifdef VST3_API
  Steinberg::tresult PLUGIN_API getMidiControllerAssignment(Steinberg::int32 busIndex, Steinberg::int16 channel,
                                                            Steinberg::Vst::CtrlNumber midiCCNumber,
                                                            Steinberg::Vst::ParamID& tag) override;
#endif
  void OnParamChangeUI(int paramIdx, iplug::EParamSource source) override;
  // Keep the existing parameter handles for editor/state compatibility, but do
  // not emit automation gestures or values for expandable selectors (IsStateOnlyParam).
  void BeginInformHostOfParamChange(int index) override
  {
    if (!IsStateOnlyParam(index))
      iplug::Plugin::BeginInformHostOfParamChange(index);
  }
  void InformHostOfParamChange(int index, double value) override
  {
    if (!IsStateOnlyParam(index))
      iplug::Plugin::InformHostOfParamChange(index, value);
  }
  void EndInformHostOfParamChange(int index) override
  {
    if (!IsStateOnlyParam(index))
      iplug::Plugin::EndInformHostOfParamChange(index);
  }

  // Native library controls; all called on the control/UI thread.
  // NAM, IR and RigPreset each have their own source list, scanned only for that kind.
  void SetLibraryFolders(nam_library::FileKind kind, std::vector<std::string> folders, bool fromUI = false);
  std::vector<std::string> GetLibraryFolders(nam_library::FileKind kind) const;
  void AddLibraryFolder(nam_library::FileKind kind, const char* folder);
  void RemoveLibraryFolder(nam_library::FileKind kind, size_t index);
  void OpenLibraryBrowser(nam_library::BrowserContext context, nam_library::FileKind kind, size_t slot = 0, bool secondaryIR = false);
  size_t GetSelectedSlot() const;
  void SelectSlot(size_t slot);
  void RescanCaptureFolder(bool rescan = true);
  bool GetRescanOnStartup() const;
  bool GetShowVisualizations() const;
  bool GetShowMainMacros() const;
  void SetShowMainMacros(bool enabled);
  int GetUiScalePercent() const;
  int GetEffectiveUiScalePercent() const;
  void SetUiScalePercent(int percent);
  int GetBrowserTextSize() const;
  void SetBrowserTextSize(int size);
  bool CanUndo() const;
  bool CanRedo() const;
  void Undo();
  void Redo();
  // Drops external .nam, .wav, or .ngrid files onto a slot (or the main surface).
  std::string HandleFileDrop(const std::vector<std::string>& paths, std::optional<size_t> targetSlot = std::nullopt);
  std::string GetMacroName(int macro) const;
  void SetMacroName(int macro, std::string name);
  bool IsMacroAssigned(int macro) const;
  void SetShowVisualizations(bool enabled);
  // Rig preset switches crossfade both rigs, or dip (old out, then new in) to spare CPU.
  bool GetPresetCrossfade() const;
  void SetPresetCrossfade(bool enabled);
  void SetRescanOnStartup(bool enabled);
  bool IsLibraryScanning() const;
  std::string GetCaptureStatus() const;
  std::shared_ptr<const nam_library::Snapshot> GetCaptureLibrary() const;
  // Browser stars are a personal mark in favorites.json beside the user's presets; they never
  // touch parameters, rig state or audio. Unrated keys read 0; Cycle cycles 0 -> 1 -> 2 -> 3 -> 0
  // and returns false when favorites.json cannot be written (the star still holds in memory).
  int GetLibraryStar(const std::string& key) const;
  nam_library::Stars GetLibraryStars() const;
  nam_library::CustomTags GetLibraryTags() const;
  std::vector<std::string> GetItemTags(const std::string& key) const;
  bool AddLibraryTag(const std::string& key, const std::string& rawTag);
  bool RemoveLibraryTag(const std::string& key, const std::string& tag);
  std::string GetSlotStarKey(size_t slot, bool secondaryIR = false) const;
  std::string GetSlotStarName(size_t slot, bool secondaryIR = false) const;
  std::filesystem::path GetFavoritesFolder() const;
  bool CycleLibraryStar(const std::string& key, const std::string& name);
  void ReloadLibraryStars();
  nam_library::Filter GetCaptureFilter() const;
  void SetCaptureFilter(nam_library::Filter filter);
  std::string GetSlotPath(size_t slot) const;
  std::string GetSlotIR2Path(size_t slot) const;
  bool IsSlotLoaded(size_t slot) const;
  bool IsSlotIR1Loaded(size_t slot) const;
  bool IsSlotIR2Loaded(size_t slot) const;
  NAMModelInfo GetSlotModelInfo(size_t slot) const;
  grid_response_fft::IRPreview GetSlotIRPreview(size_t slot, uint64_t* revision = nullptr) const;
  SlotEffect GetSlotEffect(size_t slot) const;
  nam_library::Gear GetSlotGear(size_t slot) const;
  bool CanToggleSlotQuality(size_t slot) const;
  noise_print::Profile GetNoiseProfile(size_t slot) const;
  void ToggleSlotQuality(size_t slot);
  void SetSlotEffect(size_t slot, SlotEffect effect, bool fromUI = true);
  std::string LoadSlot(size_t slot, const char* path);
  std::string LoadSlotIR(size_t slot, const char* path);
  std::string LoadSlotIR2(size_t slot, const char* path);
  std::string ClearSlotIR2(size_t slot);
  std::string BeginSlotPreview(size_t slot);
  std::string PreviewSlot(SlotEffect effect, const std::string& path);
  std::string PreviewSlotIR2(const std::string& path);
  void EndSlotPreview(bool accept);
  std::string EditSlot(size_t source, size_t destination, SlotEditMode mode);
  void ClearSlot(size_t slot);
  // Current values of one slot's controls, in SlotValues order.
  SlotValues GetSlotValues(size_t slot) const;
  // Sets the slot's module controls to one of its factory module presets (ModulePresets.h)
  // as ordinary host parameter changes; the module keeps running.
  void ApplyModulePreset(size_t slot, int preset);
  // User module presets: JSON files under each preset folder's "Module Presets". The
  // folder for saving this module's presets is empty when no preset folder is configured.
  std::filesystem::path GetModulePresetFolder(SlotEffect effect) const;
  std::vector<module_presets::UserPreset> GetUserModulePresets(SlotEffect effect, int* unreadable = nullptr) const;
  std::string SaveUserModulePreset(size_t slot, const std::filesystem::path& file);
  void ApplyUserModulePreset(size_t slot, const module_presets::UserPreset& preset);
  std::string SaveRigPreset(const std::filesystem::path& path);
  std::string LoadRigPreset(const std::filesystem::path& path);
  void PromptRigPreset(bool save);
  // Saves over the loaded preset file, or prompts Save as when there is none.
  void QuickSaveRigPreset();
  // The loaded preset's existing file, or empty for an unsaved rig.
  std::filesystem::path GetRigPresetFile() const;
  // Replaces the rig with a fresh instance's empty grid; folders and tuner stay.
  bool ConfirmNewRig();
  std::string NewRig();
  // Deletes the .ngrid file only; the loaded rig and its name are unchanged.
  bool ConfirmDeleteRigPreset(const std::filesystem::path& path);
  std::string DeleteRigPreset(const std::filesystem::path& path);
  std::vector<std::filesystem::path> GetRigPresetFiles() const;
  std::string GetRigPresetName() const;
  void StepRigPreset(int direction);

private:
  friend struct PluginLifecycleTestAccessor;
  struct LatencyDeferral
  {
    NeuralAmpModeler& plugin;
    explicit LatencyDeferral(NeuralAmpModeler& p) : plugin(p) { ++plugin.mDeferLatencyDepth; }
    ~LatencyDeferral()
    {
      if (--plugin.mDeferLatencyDepth == 0)
      {
        const bool forceRestart = plugin.mDeferredLatencyForceRestart;
        plugin.mDeferredLatencyForceRestart = false;
        plugin._UpdateLatency(forceRestart);
      }
    }
    LatencyDeferral(const LatencyDeferral&) = delete;
    LatencyDeferral& operator=(const LatencyDeferral&) = delete;
  };
  int _ValidateStateChunk(const iplug::IByteChunk& chunk, int startPos, nlohmann::json& config) const;
  void _CancelSlotPreviewIfActive();
  // Allocates mInputPointers and mOutputPointers
  void _AllocateIOPointers(const size_t nChans);
  void _UpdatePresetControls();
  void _SendAllParamValuesToUI();
  void _RefreshParamDependentUI(bool tunerChanged);
  nlohmann::json _CurrentRig() const;
  void _ApplyRig(nlohmann::json rig, const std::string& name, const std::string& directory);
  nlohmann::json mEmptyRig;
  std::string mPresetName = "Untitled", mPresetDirectory;
  // Deallocates mInputPointers and mOutputPointers
  void _DeallocateIOPointers();
  // Sizes based on mInputArray
  size_t _GetBufferNumChannels() const;
  size_t _GetBufferNumFrames() const;
  std::atomic<double> mEffectTailSeconds{2.};
  std::atomic<double> mSequentialTailSeconds{2.};
  // Loads/prepares a slot on the control thread, then publishes it to the audio thread.
  // Returns an empty string on success, or an error message on failure.
  std::string _StageSlot(size_t slot, SlotEffect effect, const std::string& path, const std::string& expectedHash = {},
                        const std::string& pathB = {}, const std::string& expectedHashB = {},
                        IRLengthChoice irLength = IRLengthChoice::Keep);
  void _ResolveLibraryFiles();
  std::string _PreviewSlot(SlotEffect effect, const std::string& path, bool secondaryIR);
  SlotConfig _GetSlotConfig(size_t slot) const;
  void _CommitSlot(size_t slot, PreparedSlot prepared, bool updateParameters, bool notifyHost = true);
  void _ClearModel(size_t slot, SlotEffect effect = SlotEffect::NAM);
  // Prepare the input & output buffers
  void _PrepareBuffers(const size_t numChannels, const size_t numFrames);
  // Manage pointers
  void _PrepareIOPointers(const size_t nChans);
  // Copy the input buffer to the object, applying input level.
  // :param nChansIn: In from external
  // :param nChansOut: Out to the internal of the DSP routine
  void _ProcessInput(iplug::sample** inputs, const size_t nFrames, const size_t nChansIn, const size_t nChansOut,
                     double gain);
  // Copy the output to the output buffer, applying output level.
  // :param nChansIn: In from internal
  // :param nChansOut: Out to external
  void _ProcessOutput(iplug::sample** inputs, iplug::sample** outputs, const size_t nFrames, const size_t nChansIn,
                      const size_t nChansOut, double gain, bool applyMasterGain = true);
  void _UnserializeApplyConfig(nlohmann::json& config);
  // Library folders from this user's settings.json (control thread).
  void _ReloadLibraryFolders();

  // Update all controls that depend on a model
  void _UpdateControlsFromModel();
  void _UpdateTunerControls();

  // Make sure that the latency is reported correctly.
  void _RefreshAudioGlobals();
  void _RefreshAudioSlot(size_t slot);
  void _UpdateTailSize();
  void _UpdateLatency(bool forceRestart = false);
  void _UpdateLibraryControls();
  void _NotifyHostStateChanged();
  void _ApplyModuleValues(size_t slot, std::span<const module_presets::Value> values);

  // Member data

  // Input arrays to NAM
  std::vector<std::vector<iplug::sample>> mInputArray;
  // Output from NAM
  std::vector<std::vector<iplug::sample>> mOutputArray;
  // Pointer versions
  iplug::sample** mInputPointers = nullptr;
  iplug::sample** mOutputPointers = nullptr;

  // Two grids let a rig preset switch prepare the next rig while the current one plays.
  std::array<FixedNAMGrid, 2> mGrids;
  int mEditGrid = 0;              // control thread: receives slot edits and staged rigs
  bool mInactiveGridUsed = false; // control thread: the other grid still holds an old rig
  int mAudibleGrid = 0, mOutgoingGrid = 0; // audio thread, or host stopped
  RigTransition mRigTransition;
  // Audio only: the held rig's controls, and the frozen outgoing rig during a switch.
  struct HeldGlobals
  {
    grid_performance::Values performance{};
    double blend = .5, inputGain = 1., outputGain = 1.;
  };
  AudioControlCache<HeldGlobals, 1> mHeldGlobals;
  double mOutgoingInputGain = 1., mOutgoingOutputGain = 1.;
  std::array<FixedNAMGrid::Controls, FixedNAMGrid::kSlots> mOutgoingControls{};
  grid_performance::Routing mOutgoingRouting{};
  double mOutgoingBlend = .5;
  bool mLastModulated = false;
  uint16_t mLastModulatedSlots = 0;
  std::array<std::vector<double>, 2> mOutgoingBuffers;
  AudioControlCache<FixedNAMGrid::Controls, FixedNAMGrid::kSlots> mAudioControls;
  std::array<FixedNAMGrid::Controls, FixedNAMGrid::kSlots> mAnimatedControls{}; // audio only
  grid_tuner::Tuner mTuner;
  grid_performance::Modulation mModulation;
  grid_modulation::Matrix mModulationMatrix;
  // MIDI note-on frames of the current block; later notes beyond the limit are ignored.
  static constexpr int kMaxNotesPerBlock = 128;
  std::array<int, kMaxNotesPerBlock> mNoteFrames{};
  int mNoteCount = 0;
  // Latest MIDI controller values (-1 before the first) and this block's changes, audio context.
  std::array<int, 128> mMidiCCValue = [] { std::array<int, 128> v; v.fill(-1); return v; }();
  std::array<bool, 128> mMidiCCChanged{};
  // Per slot: Position last seen, and the active MIDI CC (0 means follow Position).
  std::array<double, FixedNAMGrid::kSlots> mPedalKnob = [] {
    std::array<double, FixedNAMGrid::kSlots> v; v.fill(-1.); return v; }();
  std::array<int, FixedNAMGrid::kSlots> mPedalActiveCC{};
  std::array<double, FixedNAMGrid::kSlots> mWahKnob = [] {
    std::array<double, FixedNAMGrid::kSlots> v; v.fill(-1.); return v; }();
  std::array<int, FixedNAMGrid::kSlots> mWahActiveCC{};
  std::array<int, FixedNAMGrid::kSlots> mPedalCCs = [] {
    std::array<int, FixedNAMGrid::kSlots> v; v.fill(-1); return v; }();
  // First Volume Pedal or Wah Position parameter set to `cc` (1..127), or -1. Control/UI thread.
  int _PedalParamForCC(int cc) const;
  int mActiveScene = -1;
  bool mRoutingOpen = false;
  // Low 16 bits: Freeze slots; high 16 bits: Shimmer slots. One control/audio snapshot.
  // Stutter slots in bits 0-15, Granulator slots (Freeze) in bits 16-31.
  // Pedal mask: VolumePedal slots in bits 0-15, Wah slots in bits 16-31.
  std::atomic<uint32_t> mFreezeMask{0}, mStutterMask{0}, mPedalMask{0};
  std::atomic<uint32_t> mPedalRelayEpoch{0};
  uint32_t mLastPedalRelayEpoch = 0;
  grid_midi::Vst3PedalRelay<FixedNAMGrid::kSlots> mVst3Relay;
  bool mHadPedalSlots = false;
  std::array<nlohmann::json, 3> mPerformanceScenes{nlohmann::json::object(), nlohmann::json::object(), nlohmann::json::object()};
  std::array<std::string, 4> mMacroNames{"Macro 1", "Macro 2", "Macro 3", "Macro 4"};
  double mTunerGain = 1., mMasterGain = 1., mMasterCoefficient = 0.;
  double mGlobalInputGain = 1.;
  std::array<WDL_String, FixedNAMGrid::kSlots> mSlotPaths;
  std::array<std::string, FixedNAMGrid::kSlots> mSlotHashes;
  std::array<WDL_String, FixedNAMGrid::kSlots> mSlotIR2Paths;
  std::array<std::string, FixedNAMGrid::kSlots> mSlotIR2Hashes;
  std::array<bool, FixedNAMGrid::kSlots> mSlotIR1Loaded{};
  std::array<bool, FixedNAMGrid::kSlots> mSlotIR2Loaded{};
  std::array<NAMModelInfo, FixedNAMGrid::kSlots> mSlotInfo;
  std::array<grid_response_fft::IRPreview, FixedNAMGrid::kSlots> mSlotIRPreview{};
  std::array<uint64_t, FixedNAMGrid::kSlots> mSlotIRPreviewRevisions{};
  std::array<SlotEffect, FixedNAMGrid::kSlots> mSlotEffects{};
  std::array<noise_print::Profile, FixedNAMGrid::kSlots> mNoiseProfiles{};
  std::array<uint64_t, FixedNAMGrid::kSlots> mNoiseEpochs{};
  std::array<std::array<uint64_t, FixedNAMGrid::kSlots>, 2> mNoiseSeen{};
  uint64_t mNextNoiseEpoch = 0;
  uint64_t mResetEpoch = 0;
  int mDeferLatencyDepth = 0;
  bool mDeferredLatencyForceRestart = false;
  std::array<nam_library::Gear, FixedNAMGrid::kSlots> mSlotGear{};
  std::array<double, FixedNAMGrid::kSlots> mPreparedQuality{};
  std::array<double, FixedNAMGrid::kSlots> mPreparedIRLength{};
  std::array<double, FixedNAMGrid::kSlots> mPreparedIRTail{};
  mutable std::recursive_mutex mControlMutex; // never taken in ProcessBlock
  // Every control-state section locks through this. On Linux, iPlug2 draws and runs OnIdle on
  // threads of its own and holds its graphics mutex while calling the plugin, so take both
  // together: one lock order on every thread, and no deadlock with plugin-to-UI messages.
#ifdef OS_LINUX
  [[nodiscard]] std::scoped_lock<std::recursive_mutex, std::recursive_mutex> _LockControls() const
  {
    return std::scoped_lock(const_cast<NeuralAmpModeler*>(this)->GfxMutex(), mControlMutex);
  }
#else
  [[nodiscard]] std::lock_guard<std::recursive_mutex> _LockControls() const { return std::lock_guard(mControlMutex); }
#endif
  nam_library::Worker mLibraryWorker{user_paths::IndexFile()};
  std::vector<std::string> mFactoryLibraryFiles;
  std::shared_ptr<const nam_library::Snapshot> mLibrary = std::make_shared<nam_library::Snapshot>();
  std::vector<std::string> mNamFolders, mIrFolders, mPresetFolders;
  std::vector<std::string>* _LibraryFolders(nam_library::FileKind kind);
  size_t mSelectedSlot = 0; // Editor selection only; never read by the audio thread.
  std::unique_ptr<PreparedSlot> mPreviewOriginal;
  size_t mPreviewSlot = 0;
  std::map<std::tuple<SlotEffect, std::string, std::string>, SlotConfig> mPreviewChoices;
  nam_library::Filter mCaptureFilter;
  nam_library::Stars mLibraryStars;
  nam_library::CustomTags mLibraryTags;
  bool mLibraryScanning = false;
  bool mLibraryIndexed = false;
  bool mRescanOnStartup = true;
  struct UndoEntry
  {
    bool isParamDelta = false;
    std::vector<std::pair<int, double>> paramChanges; // (paramIdx, normalizedValue) when isParamDelta
    nlohmann::json rig;
    std::string name;
    std::string directory;
  };
  struct UndoSuppressGuard
  {
    bool& flag;
    bool prev;
    explicit UndoSuppressGuard(bool& f) : flag(f), prev(f) { flag = true; }
    ~UndoSuppressGuard() { flag = prev; }
    UndoSuppressGuard(const UndoSuppressGuard&) = delete;
    UndoSuppressGuard& operator=(const UndoSuppressGuard&) = delete;
  };
  static constexpr size_t kMaxUndoSteps = 24;
  bool _IsUndoIgnoredParam(int paramIdx) const;
  UndoEntry _CaptureUndoEntry() const;
  void _PushUndoEntry(UndoEntry before);
  void _CommitPendingGestureUndo();
  void _ClearUndoHistory();
  bool _RestoreUndoEntry(const UndoEntry& target, UndoEntry& reverseOut);
  void _UpdateUndoControls();
  std::vector<UndoEntry> mUndoStack, mRedoStack;
  bool mUndoRestoring = false;
  std::map<int, double> mActiveGestureBefore; // paramIdx -> initial normalized value
  bool mActiveGestureChanged = false;
  int mUndoCoalesceParam = -1;
  std::chrono::steady_clock::time_point mUndoCoalesceTime{};
  std::optional<UndoEntry> mPreviewUndoBefore;
  bool mShowVisualizations = true;
  bool mShowMainMacros = true;
  int mUiScalePercent = 100;
  int mBrowserTextSize = 0;
  bool mPresetCrossfade = false;
  bool mLibraryDefaultSaveFailed = false;
  double mSampleRatePrepared = 48000.0;
  int mMaxBlockPrepared = 2048;
  std::array<int, FixedNAMGrid::kSlots> mRequestedLatencies{};
  std::array<GridDCBlocker, 2> mHighPass; // Each rig retains its DC history during a switch.
  NAMSender mInputSender, mOutputSender;
  iplug::ISender<1, 128, SlotMeterData> mSlotMeterSender;
  iplug::ISender<1, 64, FixedNAMGrid::LanePeaks> mLaneMeterSender;
  // One output window for the selected spectrum view only. Its packet size
  // differs from the meter packet, which is how slot controls tell them apart.
  iplug::ISender<1, 4, grid_eq_signal::Window> mSlotSignalSender;
  iplug::ISenderData<1, grid_eq_signal::Window> mSignalPacket{iplug::kNoTag, 1, 0}; // Audio thread only.
  iplug::ISender<1, 16, LoFiTapeHistory> mLoFiHistorySender;
  iplug::ISenderData<1, LoFiTapeHistory> mLoFiPacket{iplug::kNoTag, 1, 0}; // Audio thread only.
  std::atomic<int> mMonitorPoint{-3};
  unsigned mMonitorGeneration = 0; // UI-owned packet generation, published with the point.
  std::atomic<unsigned> mMonitorRequest{0};
  unsigned mAudioMonitorGeneration = 0;
  int mAudioMonitorPoint = -3, mAudioMonitorGrid = -1;
  SignalCapture mMonitorCapture;
  signal_monitor::Accumulator mMonitorAccumulator;
  iplug::ISender<1, 4, signal_monitor::Packet> mMonitorSender;
  iplug::ISenderData<1, signal_monitor::Packet> mMonitorPacket{kCtrlTagSignalMonitor, 1, 0};
  SignalCapture mSignalCapture; // Audio thread only; attached to the selected slot's stage.
  ImpulseProbe mImpulseProbe;
  int mCaptureSlot = -2, mCaptureGrid = -1;
  static_assert(sizeof(iplug::ISenderData<1, grid_eq_signal::Window>) != sizeof(iplug::ISenderData<1, SlotMeterData>));
  static_assert(sizeof(iplug::ISenderData<1, LoFiTapeHistory>) != sizeof(iplug::ISenderData<1, SlotMeterData>));
  static_assert(sizeof(iplug::ISenderData<1, LoFiTapeHistory>) != sizeof(iplug::ISenderData<1, grid_eq_signal::Window>));
  std::atomic<int> mSpectrumSlot{0}; // Selected slot while visualizations are shown, else -1.
  std::shared_ptr<void> mUILifetime;
  std::atomic<bool> mEditorOpen{false};
  bool mMetering = true; // Audio-owned; first callback disables telemetry if the editor is closed.
  int mMeterFrames = 0;
};
