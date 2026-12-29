#pragma once
#include "CaptureArtwork.h"
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <span>
#include <unordered_map>
#include "LibraryBrowser.h"
#include "ToneMapAnalyzer.h"
#include "ITextEntryControl.h"
#include "json.hpp"
#include "nanovg.h"
#include <cmath>

// Inline text entry helper for adding a custom #tag in the Details pane.
class NAMTagEntryControl : public IEditableTextControl
{
public:
  NAMTagEntryControl(std::function<void(const std::string&, const std::string&)> onCommit)
  : IEditableTextControl(IRECT(), "", grid_ui::Text(12.f), grid_ui::surface), mOnCommit(std::move(onCommit))
  {
    SetTextEntryLength(40);
    mText.mTextEntryBGColor = grid_ui::surface;
    mText.mTextEntryFGColor = grid_ui::text;
    SetIgnoreMouse(true);
    Hide(true);
  }
  void BeginAdd(const IRECT& bounds, std::string key)
  {
    mKey = std::move(key);
    SetTargetAndDrawRECTs(bounds);
    SetStr("");
    GetUI()->CreateTextEntry(*this, mText, bounds, "");
  }
  void ResetTarget()
  {
    mKey.clear();
    SetTargetAndDrawRECTs(IRECT());
  }
  void Draw(IGraphics&) override {}
  void OnTextEntryCompletion(const char* text, int) override
  {
    const auto key = std::move(mKey);
    ResetTarget();
    if (text && *text && !key.empty()) mOnCommit(key, text);
  }
private:
  std::string mKey;
  std::function<void(const std::string&, const std::string&)> mOnCommit;
};

class NAMBrowserTab : public grid_ui::Button
{
public:
  using grid_ui::Button::Button;
  void SetActive(bool active) { if (mActive != active) { mActive = active; SetDirty(false); } }
  bool IsActive() const { return mActive; }
  void Draw(IGraphics& g) override
  {
    g.FillRoundRect(mActive ? grid_ui::accent.WithOpacity(.15f) : grid_ui::surface, mRECT, 3.f);
    g.DrawRoundRect(mActive ? grid_ui::accent : grid_ui::border, mRECT, 3.f);
    g.DrawText(grid_ui::Text(14.f, mActive ? grid_ui::accent : grid_ui::text, EAlign::Center), GetLabelStr(), mRECT);
  }
private:
  bool mActive = false;
};

// The results header's Starred toggle: a star and its label, lit like an active tab when on.
class NAMBrowserStarFilter : public NAMBrowserTab
{
public:
  using NAMBrowserTab::NAMBrowserTab;
  void Draw(IGraphics& g) override
  {
    g.FillRoundRect(IsActive() ? grid_ui::accent.WithOpacity(.15f) : grid_ui::surface, mRECT, 3.f);
    g.DrawRoundRect(IsActive() ? grid_ui::accent : mMouseIsOver ? grid_ui::muted : grid_ui::border, mRECT, 3.f);
    grid_ui::DrawBrowserStar(g, mRECT.L + 15.f, mRECT.MH(), 6.5f, IsActive() ? 1 : 0);
    g.DrawText(grid_ui::Text(14.f, IsActive() ? grid_ui::accent : grid_ui::text, EAlign::Near), GetLabelStr(),
               IRECT(mRECT.L + 27.f, mRECT.T, mRECT.R - 4.f, mRECT.B));
  }
};

// Unified two-segment List | Map button group with one shared outer border and center divider.
class NAMBrowserViewGroup : public IControl
{
public:
  NAMBrowserViewGroup(const IRECT& r, std::function<void(bool)> onSelect)
  : IControl(r), mOnSelect(std::move(onSelect))
  {}
  void SetMapActive(bool mapActive)
  {
    if (mMapActive != mapActive) { mMapActive = mapActive; SetDirty(false); }
  }
  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    const float mid = std::round(mRECT.MW());
    const IRECT left(mRECT.L, mRECT.T, mid, mRECT.B);
    const IRECT right(mid, mRECT.T, mRECT.R, mRECT.B);
    g.FillRoundRect(surface, mRECT, 3.f);
    if (mMouseIsOver && mHoverSide >= 0 && (mHoverSide == 1) != mMapActive)
    {
      g.PathClipRegion(mHoverSide == 0 ? left : right);
      g.FillRoundRect(IColor(255, 36, 40, 47), mRECT, 3.f);
      g.PathClipRegion();
    }
    const IRECT activeRect = mMapActive ? right : left;
    g.PathClipRegion(activeRect);
    g.FillRoundRect(accent.WithOpacity(.18f), mRECT, 3.f);
    g.PathClipRegion();
    g.DrawRoundRect(mMouseIsOver ? muted : border, mRECT, 3.f);
    g.DrawLine(border, mid, mRECT.T + 1.f, mid, mRECT.B - 1.f);
    g.PathClipRegion(activeRect);
    g.DrawRoundRect(accent.WithOpacity(.9f), mRECT, 3.f);
    g.PathClipRegion();
    g.DrawLine(accent.WithOpacity(.9f), mid, mRECT.T + .5f, mid, mRECT.B - .5f);
    g.DrawText(Text(13.5f, !mMapActive ? accent : muted, EAlign::Center), "List", left);
    g.DrawText(Text(13.5f, mMapActive ? accent : muted, EAlign::Center), "Map", right);
  }
  void OnMouseDown(float x, float, const IMouseMod& mod) override
  {
    if (!mod.L) return;
    if (mOnSelect) mOnSelect(x >= mRECT.MW());
  }
  void OnMouseOver(float x, float, const IMouseMod&) override
  {
    const int side = x >= mRECT.MW() ? 1 : 0;
    if (mHoverSide != side) { mHoverSide = side; SetDirty(false); }
  }
  void OnMouseOut() override
  {
    mHoverSide = -1;
    IControl::OnMouseOut();
  }
private:
  bool mMapActive = false;
  int mHoverSide = -1;
  std::function<void(bool)> mOnSelect;
};

// Dropdown menu button for browser sort modes (Relevance, Name, Gain, Length).
class NAMBrowserSortMenu : public IControl
{
public:
  NAMBrowserSortMenu(const IRECT& r, std::function<void(IPopupMenu&)> populate,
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
  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    g.FillRoundRect(surface, mRECT, 3.f);
    g.DrawRoundRect(mMouseIsOver && !IsDisabled() ? muted : border, mRECT, 3.f);
    FittedText(g, Text(13.5f, IsDisabled() ? muted : text, EAlign::Center), mLabel,
               IRECT(mRECT.L + 6.f, mRECT.T, mRECT.R - 20.f, mRECT.B));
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

// Use iPlug's existing editor for Unicode entry, selection, clipboard and undo.
// Read its public text view while editing so filtering does not wait for Enter.
class NAMBrowserSearchControl : public IEditableTextControl
{
public:
  NAMBrowserSearchControl(const IRECT& r, std::function<void(const std::string&)> changed, std::function<void()> cancelled)
  : IEditableTextControl(r, "", grid_ui::Text(14.f), grid_ui::surface), mChanged(std::move(changed)), mCancelled(std::move(cancelled))
  {
    SetTextEntryLength(512);
    mText.mTextEntryBGColor = grid_ui::surface;
    mText.mTextEntryFGColor = grid_ui::text;
  }
  void Focus()
  {
    mFocused = true;
    SetDirty(false);
    GetUI()->ReleaseMouseCapture();
#ifdef _WIN32
    // Bitwig on Windows can keep its own window in the foreground over a plugin window; SetFocus
    // alone then leaves the keyboard with the host, and typed letters trigger host shortcuts.
    // The click or shortcut that starts editing allows this process to raise its window first.
    const auto view = static_cast<HWND>(GetUI()->GetWindow());
    const auto root = GetAncestor(view, GA_ROOT);
    if (GetForegroundWindow() != root) SetForegroundWindow(root);
    SetFocus(view);
#endif
  }
  void Blur() { mFocused = mEditing = false; SetDirty(false); }
  void BeginEdit()
  {
    Focus();
    mEditing = true;
    // The editor stops short of the clear button, so it stays clickable while typing.
    GetUI()->CreateTextEntry(*this, mText, mRECT.GetHPadded(-12).GetVPadded(-3).GetReducedFromRight(24), GetStr());
  }
  bool StartTyping(const IKeyPress& key)
  {
    if (!mFocused || (key.C && key.VK != 'V')
        || (!key.C && static_cast<unsigned char>(key.utf8[0]) < 32)) return false;
    // Defer the modal text editor until typing begins: it consumes outside clicks,
    // so opening it immediately would swallow the first tab/result/button click.
    BeginEdit();
    GetUI()->GetTextEntryControl()->OnKeyDown(mRECT.MW(), mRECT.MH(), key);
    return true;
  }
  void OnMouseDown(float x, float, const IMouseMod&) override
  {
    if (mLive.empty() || x < ClearButton().L) { BeginEdit(); return; }
    auto* entry = GetUI()->GetTextEntryControl();
    if (entry && entry->EditInProgress() && GetUI()->GetControlInTextEntry() == this) entry->CommitEdit();
    SetQuery(""); mChanged(""); Focus();
  }
  void Draw(IGraphics& g) override
  {
    g.FillRoundRect(grid_ui::surface, mRECT, 4.f);
    auto* entry = GetUI()->GetTextEntryControl();
    const bool editing = entry && entry->EditInProgress() && GetUI()->GetControlInTextEntry() == this;
    g.DrawRoundRect(editing || mFocused ? grid_ui::accent : grid_ui::border, mRECT, 4.f);
    if (!mLive.empty())
    {
      const auto x = ClearButton().MW(), y = ClearButton().MH();
      g.DrawLine(grid_ui::muted, x - 5, y - 5, x + 5, y + 5, nullptr, 1.5f);
      g.DrawLine(grid_ui::muted, x - 5, y + 5, x + 5, y - 5, nullptr, 1.5f);
    }
    if (editing) return;
    grid_ui::FittedText(g, grid_ui::Text(14.f, GetStr()[0] ? grid_ui::text : grid_ui::muted),
                       GetStr()[0] ? GetStr() : "Search...", mRECT.GetHPadded(-12).GetReducedFromRight(24));
    if (mFocused && !GetStr()[0])
      g.DrawLine(grid_ui::text, mRECT.L + 12, mRECT.MH() - 7, mRECT.L + 12, mRECT.MH() + 7);
  }
  bool IsDirty() override
  {
    if (IsHidden()) return false;
    auto* entry = GetUI()->GetTextEntryControl();
    // DismissEdit (Escape) has no completion callback. Close the browser on that
    // transition too, so a search does not require a second Escape to cancel.
    if (mEditing && (!entry || !entry->EditInProgress() || GetUI()->GetControlInTextEntry() != this))
    {
      mEditing = false;
      mCancelled();
    }
    std::string value = GetStr();
    if (entry && entry->EditInProgress() && GetUI()->GetControlInTextEntry() == this)
    {
      std::u16string text;
      const int length = std::min(512, ITextEntryControl::GetLength(entry));
      for (int i = 0; i < length; ++i) text += ITextEntryControl::GetChar(entry, i);
      if (!text.empty() && text.back() >= 0xd800 && text.back() <= 0xdbff) text.pop_back();
      value = UTF16ToUTF8String(text);
    }
    value = nam_library::BoundedQuery(std::move(value));
    if (value != mLive) { mLive = value; mChanged(value); }
    return IEditableTextControl::IsDirty();
  }
  void SetQuery(const std::string& value)
  { mLive = value; SetStr(value.c_str()); SetDirty(false); }
  void OnTextEntryCompletion(const char* text, int) override
  { mEditing = false; SetQuery(nam_library::BoundedQuery(text)); mChanged(mLive); }
private:
  IRECT ClearButton() const { return IRECT(mRECT.R - 34, mRECT.T, mRECT.R - 4, mRECT.B); }
  std::string mLive;
  bool mFocused = false, mEditing = false;
  std::function<void(const std::string&)> mChanged;
  std::function<void()> mCancelled;
};

class NAMBrowserResultHoverControl : public IControl
{
public:
  using Click = std::function<void(float, float, const IMouseMod&)>;
  NAMBrowserResultHoverControl(Click click, Click doubleClick, std::function<void(float, float, const IMouseMod&, float)> wheel)
  : IControl(IRECT()), mClick(std::move(click)), mDoubleClick(std::move(doubleClick)), mWheel(std::move(wheel)) { Hide(true); }
  void Draw(IGraphics&) override {}
  void OnMouseDown(float x, float y, const IMouseMod& mod) override { mClick(x, y, mod); }
  void OnMouseDblClick(float x, float y, const IMouseMod& mod) override { mDoubleClick(x, y, mod); }
  void OnMouseWheel(float x, float y, const IMouseMod& mod, float delta) override { mWheel(x, y, mod, delta); }
private:
  Click mClick, mDoubleClick;
  std::function<void(float, float, const IMouseMod&, float)> mWheel;
};

class NAMLibraryBrowserControl : public IContainerBase
{
public:
  explicit NAMLibraryBrowserControl(const IRECT& r) : IContainerBase(r) {}
  ~NAMLibraryBrowserControl() override { mLifetime.reset(); }
  void OnAttached() override
  {
    using namespace grid_ui;
    // The title names the target, so the tabs share its row.
    mTitle = new HintLabel(IRECT(kFolderL, 4, kListL - 8, 44), "Library browser", Text(24.f),
      "Select to inspect. Double-click or Enter to load. Up/Down and Page Up/Down browse; Ctrl/Cmd+F searches; Escape closes.", Icon::Browse);
    AddChildControl(mTitle);
    mDetailsHeading = new HintLabel(IRECT(kDetailsTextL, kPanelTop, kDetailsRight, kListTop), "", Text(), "");
    AddChildControl(mDetailsHeading);
    auto modules = std::make_shared<nam_library::Snapshot>();
    for (const auto& group : nam_library::kModuleGroups)
      for (const auto effect : group.effects)
      {
        nam_library::Capture item;
        item.path = std::filesystem::u8path(group.name) / SlotEffectDisplayName(effect);
        item.relative = item.path;
        item.kind = nam_library::FileKind::Module;
        item.module = static_cast<int>(effect);
        item.name = effect_presentation::Sound(effect);
        // The editor's EQ caption describes its plot; the browser describes the sound.
        if (effect == SlotEffect::ToneEQ) item.name = "Three-band guitar EQ. Shape bass, mids and treble after a capture or elsewhere in the grid.";
        if (effect == SlotEffect::CutEQ) item.name = "Remove low-end rumble and high-end fizz with low and high cuts.";
        if (effect == SlotEffect::ParametricEQ) item.name = "Boost or cut a focused band, or switch to a notch to tame a resonance.";
        if (effect == SlotEffect::ConsoleEQ) item.name = "Three-band console EQ with smooth low and high cuts.";
        item.model = grid_ui::Tone(effect, nam_library::Gear::Unknown).label;
        modules->captures.push_back(std::move(item));
      }
    mModules = modules;
    for (int row = 0; row < (grid_layout::height - grid_layout::pageGap - static_cast<int>(kListTop)) / static_cast<int>(kMinRowHeight); ++row)
    {
      auto* hint = new NAMBrowserResultHoverControl(
        [this](float x, float y, const IMouseMod& mod) { OnMouseDown(x, y, mod); },
        [this](float x, float y, const IMouseMod& mod) { OnMouseDblClick(x, y, mod); },
        [this](float x, float y, const IMouseMod& mod, float delta) { OnMouseWheel(x, y, mod, delta); });
      AddChildControl(hint); mResultHints.push_back(hint);
    }
    // "..." marks the actions that open a file dialog. Save as is a rig action, top right;
    // Open file is the alternative to searching, so it sits beside the search field.
    mSave = new Button(IRECT(kDetailsR - 200, grid_layout::pageHeaderTop, kDetailsR - 88, grid_layout::pageHeaderBottom), [this](IControl*) { PLUG()->PromptRigPreset(true); }, "Save as...", Icon::Save);
    mSave->SetTooltip("Save the current rig as a new preset file.");
    AddChildControl(mSave);
    mFile = new Button(IRECT(kDetailsR - 112, kSearchTop, kDetailsR, kSearchBottom), [this](IControl*) { ChooseFile(); }, "Open file...");
    mFile->SetTooltip("Choose a file outside the library folders.");
    AddChildControl(mFile);
    for (int i = 0; i < 4; ++i)
    {
      mTabs[i] = new NAMBrowserTab(TabBounds(i), [this, i](IControl*) {
        SwitchKind(kTabs[i]);
      }, i == 0 ? "Modules" : i == 1 ? "NAM captures" : i == 2 ? "IR files" : "Presets");
      AddChildControl(mTabs[i]);
    }
    mSearch = new NAMBrowserSearchControl(IRECT(kFolderL, kSearchTop, kSearchRight, kSearchBottom), [this](const std::string& text) {
      if (View().query != text) { View().selected.clear(); View().scroll = 0; }
      View().query = text; Rebuild();
    }, [this] { Hide(true); });
    AddChildControl(mSearch);
    mSearch->SetTooltip("Match names, paths, metadata, #tags and inferred filename tags. Use quoted phrases, -exclude, #tag, maker:vox, creator:amalgam, eq:balanced, gain:clean or speaker:celestion. Ctrl/Cmd+F focuses search; the cross clears it.");
    mTagEntry = new NAMTagEntryControl([this](const std::string& key, const std::string& raw) {
      if (!PLUG()->AddLibraryTag(key, raw))
        mStatus = "Unable to save favorites.json in your preset folder; this tag lasts until NAM Grid closes.";
      ++mDetailsCacheGeneration;
      Rebuild();
      mSearch->Focus();
    });
    AddChildControl(mTagEntry);
    mSort = new NAMBrowserSortMenu(IRECT(kListR - 146, kPanelTop + 2, kListR - 10, kListTop - 2),
      [this](IPopupMenu& menu) { PopulateSortMenu(menu); },
      [this](int tag) {
        View().sort = static_cast<SortMode>(tag);
        View().scroll = 0;
        Rebuild();
      }, "Sort: relevance");
    mSort->SetTooltip("Sort results by relevance, name, gain (NAM captures), or decay length (IR files).");
    AddChildControl(mSort);
    mMapRescan = new Button(IRECT(kListR - 146, kPanelTop + 2, kListR - 10, kListTop - 2), [this](IControl*) {
      if (mToneMapWorker.Running())
      {
        mToneMapWorker.CancelActive();
        mToneMapRequestedLib = nullptr;
      }
      else RequestToneMap(true);
      SetDirty(false);
    }, "Analyze");
    mMapRescan->SetTooltip("Analyze unprofiled captures or IRs in the background for the 2D Tone Map. Results are cached on disk.");
    AddChildControl(mMapRescan);
    mStarred = new NAMBrowserStarFilter(IRECT(kListR - 248, kPanelTop + 2, kListR - 154, kListTop - 2), [this](IControl*) {
      View().starred = !View().starred; View().scroll = 0; Rebuild();
    }, "Starred");
    mStarred->SetTooltip("Show only starred results. Search and folders still apply; the browser opens showing everything.");
    AddChildControl(mStarred);
    mViewGroup = new NAMBrowserViewGroup(IRECT(kListR - 342, kPanelTop + 2, kListR - 256, kListTop - 2), [this](bool map) {
      SetMapMode(map);
    });
    mViewGroup->SetTooltip("Switch between the folder/file list and the 2D Tone Map.");
    AddChildControl(mViewGroup);
    mToneMapWorker.Configure(user_paths::ToneMapCacheFile(), nam_library::AnalyzeNamFast, nam_library::AnalyzeIrFast);
    mDelete = new Button(IRECT(), [this](IControl*) { DeleteSelectedPreset(); }, "Delete...");
    mDelete->SetTooltip("Delete the selected preset file from disk after confirmation. The current rig stays loaded.");
    AddChildControl(mDelete);
    // Source folders belong to the folder column. They are managed only in Settings,
    // one list per file type; "Manage folders" opens that page rather than a dialog.
    mFoldersButton = new Button(IRECT(), [this](IControl*) {
      Hide(true);
      GetUI()->GetControlWithTag(kCtrlTagSettingsBox)->Hide(false);
    }, "Manage folders");
    mFoldersButton->SetTooltip("Add or remove NAM, IR and preset folders in Settings.");
    AddChildControl(mFoldersButton);
    mRescan = new Button(IRECT(), [this](IControl*) {
      PLUG()->RescanCaptureFolder();
      if (!mContextRoot.empty()) RequestContextScan();
      if (MapMode()) RequestToneMap(true);
    }, "Rescan");
    mRescan->SetTooltip("Index changes made outside NAM Grid in every library folder.");
    AddChildControl(mRescan);
    // Dialog convention: the secondary action left of the primary one, bottom right.
    mCancel = new Button(IRECT(), [this](IControl*) { Hide(true); }, "Cancel");
    AddChildControl(mCancel);
    // The same action top right, where every full page has its Close.
    mTopCancel = new Button(IRECT(kDetailsR - 80, grid_layout::pageHeaderTop, kDetailsR, grid_layout::pageHeaderBottom), [this](IControl*) { Hide(true); }, "Cancel", Icon::Close);
    AddChildControl(mTopCancel);
    mApply = new Button(IRECT(), [this](IControl*) { LoadSelected(); }, "Apply");
    AddChildControl(mApply);
  }

  void Open(nam_library::BrowserContext context, nam_library::FileKind kind, size_t slot, bool secondaryIR = false)
  {
    Hide(true);
    mPreviewSelection.clear();
    PLUG()->ReloadLibraryStars(); // Another instance or a synced copy may have changed favorites.json.
    LoadToneMapRowCache();
    mRowPreviews.clear();
    mContext = context;
    mSecondaryIR = secondaryIR && kind == nam_library::FileKind::IR;
    mContextKind = kind;
    mSlot = context == nam_library::BrowserContext::Library ? PLUG()->GetSelectedSlot() : slot;
    mPreview = context != nam_library::BrowserContext::Rig && kind != nam_library::FileKind::RigPreset;
    mTitle->SetTooltip(mPreview
      ? "Select to audition; adjust parameters below. Double-click or Enter keeps the module and edits. Close or Escape restores the original. Up/Down browses; click a star to mark a module, capture or IR, and Starred to list only those; Ctrl/Cmd+F searches."
      : "Select to inspect. Double-click or Enter to load. Up/Down and Page Up/Down browse; click a star to mark a preset, and Starred to list only those; Ctrl/Cmd+F searches; Escape closes.");
    SetTargetAndDrawRECTs(IRECT(0, 0, grid_layout::width, mPreview ? grid_layout::editorTop : grid_layout::height));
    if (mPreview) mStatus = PLUG()->BeginSlotPreview(mSlot);
    mContextWorker.Request(std::vector<std::string>{});
    mContextLibrary.reset(); mContextRoot.clear(); mPendingSelection = false; mScanLibrary.reset();
    mLoadedSlotPath = mSecondaryIR ? PLUG()->GetSlotIR2Path(mSlot) : PLUG()->GetSlotPath(mSlot);
    ResetMapView();
    ClearMapSimilar();
    mMapGearFilter = 0;
    SwitchKind(kind);
    auto& view = View();
    view.selected.clear();
    view.query.clear(); view.folder.clear(); view.scroll = view.folderScroll = 0; view.starred = false;
    mSearch->SetQuery("");
    if (kind == nam_library::FileKind::Module)
    {
      const auto effect = PLUG()->GetSlotEffect(mSlot);
      if (const auto* group = nam_library::ModuleGroupFor(effect))
      {
        view.folder = std::filesystem::u8path(group->name);
        view.selected = nam_library::PathText(view.folder / SlotEffectDisplayName(effect));
      }
    }
    else if (mSecondaryIR)
    {
      view.selected = PLUG()->GetSlotIR2Path(mSlot);
      if (view.selected.empty())
      {
        const auto primary = PLUG()->GetSlotPath(mSlot);
        if (!primary.empty())
          view.folder = std::filesystem::u8path(primary).parent_path();
      }
    }
    else if (kind != nam_library::FileKind::RigPreset) view.selected = PLUG()->GetSlotPath(mSlot);
    else
    {
      const auto files = PLUG()->GetRigPresetFiles();
      for (const auto& file : files)
        if (nam_library::PathText(file.stem()) == PLUG()->GetRigPresetName()) view.selected = nam_library::PathText(file);
    }
    if (kind != nam_library::FileKind::Module && (!view.selected.empty() || !view.folder.empty()))
    {
      if (!view.selected.empty())
        view.folder = std::filesystem::u8path(view.selected).parent_path();
      const auto roots = Roots();
      const auto library = PLUG()->GetCaptureLibrary();
      const bool indexed = view.selected.empty() || std::any_of(library->captures.begin(), library->captures.end(), [&](const auto& file) {
        return nam_library::SamePath(file.path, std::filesystem::u8path(view.selected)) && file.kind == kind;
      });
      if (!indexed || std::none_of(roots.begin(), roots.end(), [&](const auto& root) { return nam_library::Within(view.folder, std::filesystem::u8path(root)); }))
      {
        mContextRoot = view.folder;
        mPendingSelection = !view.selected.empty();
        RequestContextScan();
      }
    }
    mFolderKind = nam_library::FileKind::SlotPreset; // Opening may add a temporary current folder.
    Hide(false); Rebuild(); RevealSelection();
    mSearch->Focus();
  }
  void Hide(bool hide) override
  {
    if (hide)
    {
      FinishSearch();
      if (mSearch) mSearch->Blur();
      if (mTagEntry) mTagEntry->ResetTarget();
      mDrag = 0;
      mMapDragMode = MapDragMode::None;
      mMapHoveredIdx = nam_library::kToneMapNoPoint;
      mMapPendingAudition = false;
      mToneMapWorker.CancelActive();
      mToneMapRequestedLib = nullptr;
      PLUG()->EndSlotPreview(false);
      mPreview = false;
      mSecondaryIR = false;
    }
    IContainerBase::Hide(hide);
    // This composite page and the live text editor share a single redraw region.
    if (GetUI()) GetUI()->SetStrictDrawing(!hide);
    if (!hide)
    {
      nam_library::SharedToneCache::Instance().EnsureLoaded(user_paths::ToneMapCacheFile());
      mLastToneCacheGen = nam_library::SharedToneCache::Instance().Generation();
      mDetailsCacheValid = false;
      Layout();
    }
    if (GetUI()) GetUI()->SetAllControlsDirty();
  }
  bool IsDirty() override
  {
    if (!IsHidden())
    {
      const bool scanning = PLUG()->IsLibraryScanning();
      if (scanning != mLastScanning) { mLastScanning = scanning; SetDirty(false); }
      if (auto result = mContextWorker.TakeResult()) { mContextLibrary = result; mPendingSelection = false; mScanLibrary.reset(); SetDirty(false); }
      const auto snapshot = PLUG()->GetCaptureLibrary();
      const auto roots = Roots();
      if (snapshot != mScanLibrary || roots != mRoots) Rebuild();
      if (MapMode() || mToneMapWorker.Running()) PollToneMap();
      if (!MapMode()) LoadVisibleRowPreviews();
      const uint64_t cacheGen = nam_library::SharedToneCache::Instance().Generation();
      if (cacheGen != mLastToneCacheGen)
      {
        mLastToneCacheGen = cacheGen;
        ++mDetailsCacheGeneration;
        mRowPreviews.clear();
        const auto s = EffectiveSort();
        if (s == SortMode::GainAsc || s == SortMode::GainDesc || s == SortMode::LengthAsc || s == SortMode::LengthDesc)
          Rebuild();
        else
          SetDirty(false);
      }
      if (mPreview)
      {
        if (mMapPendingAudition)
        {
          const auto now = std::chrono::steady_clock::now();
          if (std::chrono::duration_cast<std::chrono::milliseconds>(now - mLastMapAuditionTime).count() >= 120)
          {
            mMapPendingAudition = false;
            mLastMapAuditionTime = now;
            PreviewSelected();
          }
        }
        else if (mMapDragMode != MapDragMode::Scrub)
          PreviewSelected();
      }
      const auto* selected = Selected();
      std::string tip = selected
        ? (selected->kind == nam_library::FileKind::Module
            ? selected->name + " New FX start with musical defaults; the current FX keeps its edits."
            : nam_library::HintText(*selected) + "\n" + nam_library::PathText(selected->path))
        : std::string{};
      if (selected && mDetailsCacheValid && mDetailsCachePath == selected->path
          && mDetailsCacheKind == selected->kind && mDetailsBuiltGeneration == mDetailsCacheGeneration)
        tip += mDetailsProfileTooltip;
      if (tip != mLastDetailsTooltip)
      {
        mLastDetailsTooltip = tip;
        mDetailsHeading->SetTooltip(tip.c_str());
      }
      Disabled(mDelete, !selected || selected->kind != nam_library::FileKind::RigPreset);
      const bool mapEligible = !MapMode() || !HasValidToneMap() || (mMapSelectedIdx < mMapEffectiveMask.size() && mMapEffectiveMask[mMapSelectedIdx]);
      Disabled(mApply, !selected || !mapEligible);
    }
    return IContainerBase::IsDirty();
  }
  void FocusCurrent() { Open(mContext, mKind, mSlot); }
  bool SupportsMap() const { return mKind == nam_library::FileKind::NAM || mKind == nam_library::FileKind::IR; }
  bool MapMode() const { return SupportsMap() && mMapModeEnabled; }
  void SetMapMode(bool enabled)
  {
    const bool next = enabled && SupportsMap();
    if (mMapModeEnabled == next) return;
    mMapModeEnabled = next;
    mDrag = 0;
    mMapDragMode = MapDragMode::None;
    mMapHoveredIdx = nam_library::kToneMapNoPoint;
    mMapPendingAudition = false;
    mMapLayerDirty = true;
    if (mMapModeEnabled) EnsureToneMapLoaded();
    else { mToneMapWorker.CancelActive(); mToneMapRequestedLib = nullptr; }
    if (!IsHidden()) { Layout(); Rebuild(); GetUI()->SetAllControlsDirty(); }
  }

  void Draw(IGraphics& g) override
  {
    using namespace grid_ui;
    g.FillRect(background, mRECT);
    for (int i = 0; i < 4; ++i)
      if (mKind == kTabs[i] && !mTabs[i]->IsHidden())
      { const auto r = mTabs[i]->GetRECT(); g.FillRect(accent, IRECT(r.L, r.B + 2, r.R, r.B + 4)); }
    DrawFilterChips(g);
    const bool mapMode = MapMode();
    if (mapMode)
    {
      g.FillRoundRect(surface.WithOpacity(.5f), IRECT(kFolderL, kPanelTop, kListR, ListBottom()), 4);
      g.FillRoundRect(surface.WithOpacity(.5f), IRECT(kDetailsL, kPanelTop, kDetailsR, ListBottom()), 4);
      DrawToneMap(g);
    }
    else
    {
      g.FillRoundRect(surface.WithOpacity(.5f), IRECT(kFolderL, kPanelTop, kFolderR, ListBottom()), 4);
      g.FillRoundRect(surface.WithOpacity(.5f), IRECT(kListL, kPanelTop, kListR, ListBottom()), 4);
      g.FillRoundRect(surface.WithOpacity(.5f), IRECT(kDetailsL, kPanelTop, kDetailsR, ListBottom()), 4);
      const char* folders = mKind == nam_library::FileKind::Module ? "FX CATEGORIES"
                          : mKind == nam_library::FileKind::RigPreset ? "PRESET FOLDERS"
                          : mKind == nam_library::FileKind::IR ? "IR FOLDERS" : "NAM FOLDERS";
      g.DrawText(Text(13.f, muted), folders, IRECT(kFolderTextL, kPanelTop, kFolderR - 10.f, kListTop));
      std::string count = std::to_string(mResults.size()) + (mResults.size() == 1 ? " RESULT" : " RESULTS");
      if (mToneMapWorker.Running() && mToneMapWorker.ProgressTotal() > 0)
        count += " · ANALYZING " + std::to_string(mToneMapWorker.ProgressDone()) + "/" + std::to_string(mToneMapWorker.ProgressTotal());
      const float countRight = SupportsMap() ? kListR - 350.f : kListR - 256.f;
      g.DrawText(Text(13.f, muted), PLUG()->IsLibraryScanning() ? "SCANNING..." : count.c_str(), IRECT(kListL + 12.f, kPanelTop, countRight, kListTop));
      if (HasSources()) g.DrawLine(border.WithOpacity(.6f), kFolderTextL, FolderBottom() + 2, kFolderR - 12.f, FolderBottom() + 2);
      const float rowH = RowHeight();
      const float fontSize = ListFontSize();
      const float starRadius = std::min(8.f, rowH * .34f);
      for (int row = 0; row < FolderRows() && View().folderScroll + row < mFolders.size(); ++row)
      {
        const auto& folder = mFolders[View().folderScroll + row];
        const float y = kListTop + row * rowH;
        const bool selected = nam_library::SamePath(folder.path, View().folder);
        if (selected) g.FillRect(accent.WithOpacity(.14f), IRECT(kFolderL + 2.f, y, kFolderScrollL, y + rowH));
        if (!folder.path.empty() && mExpandableFolders.count(folder.path))
        {
          // Open folders point down, folded folders point at their hidden children.
          const bool open = !mCollapsedFolders.count(folder.path);
          const float cx = kFolderTextL + std::min(folder.depth, 7) * 12.f - 9.f, cy = y + rowH * .5f;
          g.PathMoveTo(cx + (open ? -3.5f : -2.5f), cy + (open ? -2.5f : -3.5f));
          g.PathLineTo(cx + (open ? 3.5f : 2.5f), cy + (open ? -2.5f : 0.f));
          g.PathLineTo(cx + (open ? 0.f : -2.5f), cy + (open ? 2.5f : 3.5f));
          g.PathClose();
          g.PathFill(muted);
        }
        const std::string countText = std::to_string(folder.count);
        IRECT countMeasured;
        g.MeasureText(Text(11.f, muted), countText.c_str(), countMeasured);
        const float countW = std::ceil(countMeasured.W()) + 4.f;
        g.DrawText(Text(11.f, selected ? accent.WithOpacity(.85f) : muted.WithOpacity(.72f), EAlign::Far),
                   countText.c_str(), IRECT(kFolderTextR - countW, y, kFolderTextR, y + rowH));
        FittedText(g, Text(fontSize, selected ? accent : text), folder.label.c_str(),
                   IRECT(kFolderTextL + std::min(folder.depth, 7) * 12.f, y, kFolderTextR - countW - 4.f, y + rowH));
      }
      for (int row = 0; row < Rows() && View().scroll + row < mResults.size(); ++row)
      {
        const auto& file = mLibrary->captures[mResults[View().scroll + row]];
        const float y = kListTop + row * rowH;
        const bool selected = View().scroll + row == mSelectedRow;
        if (selected) g.FillRect(accent.WithOpacity(.14f), IRECT(kListL + 2, y, kListR - 10, y + rowH));
        const bool module = file.kind == nam_library::FileKind::Module;
        // Stars mark results for this user only, never for a rig or host. Every row keeps the
        // star column so names align, even a file the scan has not hashed yet.
        const auto key = nam_library::StarKey(file, mFavoritesFolder);
        if (!key.empty()) grid_ui::DrawBrowserStar(g, kStarCenter, y + rowH * .5f, starRadius, PLUG()->GetLibraryStar(key));
        float nameRight = module ? (kListR - 130.f) : kNameR;
        if (file.kind == nam_library::FileKind::NAM || file.kind == nam_library::FileKind::IR)
        {
          if (const auto* prev = LookupRowPreview(file))
            nameRight = DrawRowPreview(g, file.kind, *prev, y, rowH);
        }
        FittedText(g, Text(fontSize, selected ? accent : text), nam_library::PathText(file.path.stem()).c_str(), IRECT(kNameL, y, nameRight, y + rowH));
        if (module) FittedText(g, Text(std::max(11.f, fontSize - 2.f), muted, EAlign::Far), nam_library::PathText(file.relative.parent_path()).c_str(), IRECT(kListR - 122, y, kNameR, y + rowH));
      }
      Scrollbar(g, kFolderScrollL, FolderBottom(), View().folderScroll, mFolders.size(), FolderRows());
      Scrollbar(g, kListScrollL, ListBottom(), View().scroll, mResults.size(), Rows());
      if (mResults.empty())
      {
        const char* message = PLUG()->IsLibraryScanning() ? "Scanning..."
          : View().starred ? "No starred matches.\nClick the star beside a result to mark it."
          : !mRoots.empty() ? "No matches"
          : mKind == nam_library::FileKind::RigPreset ? "No preset folders yet.\nAdd one with Manage folders."
          : mKind == nam_library::FileKind::IR ? "No IR folders yet.\nAdd one with Manage folders."
          : "No NAM folders yet.\nAdd one with Manage folders.";
        DrawClippedText(g, Text(14.f, muted), message, IRECT(kListL + 32, kListTop + 60, kListR - 32, kListTop + 180));
      }
    }
    DrawDetails(g);
    // Errors and load results sit just above the action they concern.
    if (!mStatus.empty())
      DrawClippedText(g, Text(12.f, IColor(255, 238, 147, 122)).WithVAlign(EVAlign::Bottom), mStatus.c_str(),
                          IRECT(kDetailsTextL, FooterTop() - 44, kDetailsRight, FooterTop() - 6));
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    for (const auto& chip : mFilterChips)
      if (chip.bounds.Contains(x, y))
      {
        FinishSearch();
        ToggleQueryToken(chip.token);
        mSearch->Focus();
        return;
      }
    if (y < kListTop || y >= ListBottom()) return;
    if (x >= kDetailsScrollX && x <= kDetailsScrollX + 7.f && y < FooterTop() - 6 && mDetailsMaximum > 0)
    { mDrag = 3; DragScroll(y); return; }
    for (const auto& link : mDetailLinks)
      if (link.bounds.Contains(x, y))
      {
        if (link.addTag)
        {
          if (!mDetailsStarKey.empty())
          {
            FinishSearch();
            const IRECT entryRect(std::min(link.bounds.L, kDetailsRight - 96.f), link.bounds.T - 1.f,
                                  kDetailsRight, link.bounds.B + 1.f);
            mTagEntry->BeginAdd(entryRect, mDetailsStarKey);
          }
          return;
        }
        if (!link.removeTag.empty())
        {
          if (!mDetailsStarKey.empty())
          {
            if (!PLUG()->RemoveLibraryTag(mDetailsStarKey, link.removeTag))
              mStatus = "Unable to save favorites.json in your preset folder; this change lasts until NAM Grid closes.";
            ++mDetailsCacheGeneration;
            Rebuild();
          }
          return;
        }
        const auto query = link.query;
        const auto target = link.file;
        FinishSearch(); View().folder.clear();
        View().starred = false; View().scroll = View().folderScroll = 0;
        if (!target.empty()) { View().folder = target.parent_path(); View().selected = nam_library::PathText(target); }
        View().query = target.empty() ? query : ""; mSearch->SetQuery(View().query); Rebuild();
        if (!target.empty())
          for (int i = 0; i < mFolders.size(); ++i)
            if (nam_library::SamePath(mFolders[i].path, View().folder))
            { View().folderScroll = std::max(0, i - FolderRows() + 1); break; }
        mSearch->Focus(); return;
      }
    if (MapMode() && x >= kFolderL && x <= kListR)
    {
      HandleMapMouseDown(x, y, mod);
      return;
    }
    const bool folderColumn = x >= kFolderL && x <= kFolderR && y < FolderBottom();
    if (folderColumn && x >= kFolderScrollL) { mDrag = 1; DragScroll(y); return; }
    if (x >= kListScrollL && x <= kListR) { mDrag = 2; DragScroll(y); return; }
    if (folderColumn)
    {
      const int localRow = static_cast<int>((y - kListTop) / RowHeight());
      const int index = View().folderScroll + localRow;
      if (localRow >= 0 && localRow < FolderRows() && index < static_cast<int>(mFolders.size())) {
        View().folder = mFolders[index].path; View().scroll = 0; Rebuild();
      }
    }
    else if (x >= kListL && x < kListScrollL)
    {
      const int localRow = static_cast<int>((y - kListTop) / RowHeight());
      const int index = View().scroll + localRow;
      if (localRow >= 0 && localRow < Rows() && index < static_cast<int>(mResults.size()))
      {
        const auto& file = mLibrary->captures[mResults[index]];
        // The star is its own target: marking a row keeps the selection and the audition.
        if (x >= kStarLeft && x < kStarRight) { CycleStar(file); return; }
        mSelectedRow = index; View().selected = nam_library::PathText(file.path); mStatus.clear(); SetDirty(false);
      }
    }
  }
  void OnMouseDblClick(float x, float y, const IMouseMod& mod) override
  {
    if (MapMode() && x >= kFolderL && x <= kListR && y >= kListTop && y < ListBottom())
    {
      if (MapCanvasRect().Contains(x, y))
      {
        const size_t hit = HitTestMapPoint(x, y, 22.f);
        if (hit != nam_library::kToneMapNoPoint)
        {
          SelectMapPoint(hit, true);
          LoadSelected();
        }
      }
      else
        HandleMapMouseDown(x, y, mod);
      return;
    }
    if (y >= kListTop && y < FolderBottom() && x >= kFolderL && x <= kFolderScrollL)
    {
      // Double-click folds a folder row, hiding or restoring its descendants.
      const int localRow = static_cast<int>((y - kListTop) / RowHeight());
      const int index = View().folderScroll + localRow;
      if (localRow >= 0 && localRow < FolderRows() && index >= 0 && index < static_cast<int>(mFolders.size()) && mExpandableFolders.count(mFolders[index].path))
      {
        const auto path = mFolders[index].path;
        if (!mCollapsedFolders.erase(path))
        {
          mCollapsedFolders.insert(path);
          // Keep the filter consistent with the rows that remain visible.
          if (nam_library::Within(View().folder, path)) { View().folder = path; View().scroll = 0; }
        }
        Rebuild(true);
      }
      return;
    }
    // iPlug2 reports a fast second click as a double-click instead of a mouse-down, so a star
    // cycles once more here; it must never also load the row.
    if (y >= kListTop && y < ListBottom() && x >= kStarLeft && x < kStarRight) { OnMouseDown(x, y, mod); return; }
    OnMouseDown(x, y, mod);
    const int localRow = static_cast<int>((y - kListTop) / RowHeight());
    const int row = View().scroll + localRow;
    if (x >= kListL && x < kListScrollL && y >= kListTop && y < ListBottom() && localRow >= 0 && localRow < Rows() && row < static_cast<int>(mResults.size())) LoadSelected();
  }
  void OnMouseDrag(float x, float y, float dX, float dY, const IMouseMod& mod) override
  {
    if (mMapDragMode != MapDragMode::None) { HandleMapMouseDrag(x, y, dX, dY, mod); return; }
    if (mDrag) DragScroll(y);
  }
  void OnMouseUp(float, float, const IMouseMod&) override
  {
    if (mMapDragMode != MapDragMode::None)
    {
      mMapDragMode = MapDragMode::None;
      if (mMapPendingAudition && mPreview)
      {
        mMapPendingAudition = false;
        mLastMapAuditionTime = std::chrono::steady_clock::now();
        PreviewSelected();
      }
      SetDirty(false);
    }
    mDrag = 0;
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    IContainerBase::OnMouseOver(x, y, mod);
    if (!MapMode()) return;
    int hoverBtn = -1;
    for (int i = 0; i < static_cast<int>(mMapButtons.size()); ++i)
      if (mMapButtons[static_cast<size_t>(i)].bounds.Contains(x, y)) { hoverBtn = i; break; }
    size_t hoverPt = nam_library::kToneMapNoPoint;
    if (MapCanvasRect().Contains(x, y)) hoverPt = HitTestMapPoint(x, y, 16.f);
    if (hoverBtn != mMapHoverButton || hoverPt != mMapHoveredIdx)
    {
      mMapHoverButton = hoverBtn;
      mMapHoveredIdx = hoverPt;
      SetDirty(false);
    }
  }
  void OnMouseOut() override
  {
    IContainerBase::OnMouseOut();
    if (mMapHoverButton != -1 || mMapHoveredIdx != nam_library::kToneMapNoPoint)
    {
      mMapHoverButton = -1;
      mMapHoveredIdx = nam_library::kToneMapNoPoint;
      SetDirty(false);
    }
  }
  void OnMouseWheel(float x, float y, const IMouseMod&, float delta) override
  {
    if (y < kListTop || y >= ListBottom()) return;
    if (x >= kDetailsL)
    {
      mDetailsScroll = std::clamp(mDetailsScroll + (delta < 0 ? 66 : -66), 0, mDetailsMaximum);
      SetDirty(false); return;
    }
    if (MapMode() && MapCanvasRect().Contains(x, y))
    {
      ZoomToneMapAt(x, y, delta > 0 ? 1.25f : 0.8f);
      return;
    }
    if (MapMode()) return;
    const bool folders = x < kListL;
    auto& scroll = folders ? View().folderScroll : View().scroll;
    const int maximum = std::max(0, static_cast<int>(folders ? mFolders.size() : mResults.size()) - (folders ? FolderRows() : Rows()));
    scroll = std::clamp(scroll + (delta < 0 ? 3 : -3), 0, maximum);
    if (!folders) SyncResultHints();
    SetDirty(false);
  }
  bool OnKeyDown(float, float, const IKeyPress& key) override { return HandleKey(key); }
  bool HandleKey(const IKeyPress& key)
  {
    if (key.VK == kVK_ESCAPE) Hide(true);
    else if (key.C && key.VK == 'F') mSearch->BeginEdit();
    else if (key.VK == kVK_RETURN) LoadSelected();
    else if (MapMode() && HasValidToneMap() && (key.VK == kVK_UP || key.VK == kVK_DOWN || key.VK == kVK_PRIOR || key.VK == kVK_NEXT || key.VK == kVK_HOME || key.VK == kVK_END))
    {
      const auto& order = !mMapSimilarOrder.empty() ? mMapSimilarOrder : mMapEligibleOrder;
      if (!order.empty())
      {
        int pos = -1;
        for (int i = 0; i < static_cast<int>(order.size()); ++i)
          if (order[static_cast<size_t>(i)] == mMapSelectedIdx) { pos = i; break; }
        const int n = static_cast<int>(order.size());
        int next = pos;
        if (key.VK == kVK_HOME) next = 0;
        else if (key.VK == kVK_END) next = n - 1;
        else
        {
          const int step = (key.VK == kVK_UP || key.VK == kVK_PRIOR ? -1 : 1) * (key.VK == kVK_PRIOR || key.VK == kVK_NEXT ? 8 : 1);
          next = pos < 0 ? (step > 0 ? 0 : n - 1) : std::clamp(pos + step, 0, n - 1);
        }
        SelectMapPoint(order[static_cast<size_t>(next)], true);
      }
    }
    else if (key.VK == kVK_UP || key.VK == kVK_DOWN || key.VK == kVK_PRIOR || key.VK == kVK_NEXT || key.VK == kVK_HOME || key.VK == kVK_END)
    {
      int index = SelectedRow();
      if (key.VK == kVK_HOME) index = 0;
      else if (key.VK == kVK_END) index = static_cast<int>(mResults.size()) - 1;
      else index += (key.VK == kVK_UP || key.VK == kVK_PRIOR ? -1 : 1) * (key.VK == kVK_PRIOR || key.VK == kVK_NEXT ? Rows() : 1);
      if (!mResults.empty())
      {
        mSelectedRow = std::clamp(index, 0, static_cast<int>(mResults.size()) - 1);
        View().selected = nam_library::PathText(mLibrary->captures[mResults[mSelectedRow]].path);
        SyncMapSelectionFromView();
      }
      RevealSelection(); SyncResultHints(); SetDirty(false);
    }
    else mSearch->StartTyping(key);
    return true; // Modal page: never pass keys to controls beneath it.
  }

private:
  // Panels share one header row; lists start below it. Footer buttons pin to the panel bottom,
  // which moves with the page height (audition above the editor, or full-height presets).
  static constexpr float kRowHeight = 25.f;
  static constexpr float kSearchTop = grid_layout::pageHeaderBottom + grid_layout::pageGap;
  static constexpr float kSearchBottom = kSearchTop + 32.f;
  static constexpr float kSearchRight = 416.f;
  static constexpr float kChipLeft = kSearchRight + 8.f;
  static constexpr float kPanelTop = kSearchBottom + grid_layout::pageGap;
  static constexpr float kListTop = kPanelTop + 28.f;
  // Columns: folders, results and details. Outer margins match full pages; pane gaps use pageGap.
  static constexpr float kFolderL = grid_layout::pageLeft, kFolderR = kFolderL + 220.f;
  static constexpr float kFolderScrollL = kFolderR - 9.f, kFolderTextL = kFolderL + 12.f, kFolderTextR = kFolderR - 16.f;
  static constexpr float kListL = kFolderR + grid_layout::pageGap;
  static constexpr float kDetailsR = grid_layout::pageRight, kDetailsL = kDetailsR - 272.f;
  static constexpr float kListR = kDetailsL - grid_layout::pageGap;
  static constexpr float kListScrollL = kListR - 9.f, kNameL = kListL + 36.f, kNameR = kListR - 20.f;
  static constexpr float kDetailsTextL = kDetailsL + 12.f, kDetailsValueL = kDetailsL + 84.f;
  // Details content keeps the same inset on both sides; the scrollbar sits inside
  // the right inset, level with the footer actions.
  static constexpr float kDetailsRight = kDetailsR - 12.f;
  static constexpr float kDetailsScrollX = kDetailsR - 9.f;
  // The star sits in the row's left margin, clear of the name text.
  static constexpr float kStarLeft = kListL + 6.f, kStarCenter = kListL + 20.f, kStarRight = kListL + 34.f;
  static constexpr float kMinRowHeight = 21.f;
  float RowHeight() const
  {
    static constexpr float kHeights[4]{21.f, 25.f, 29.f, 33.f};
    auto* self = const_cast<NAMLibraryBrowserControl*>(this);
    const int sz = self->GetDelegate() ? std::clamp(static_cast<PLUG_CLASS_NAME*>(self->GetDelegate())->GetBrowserTextSize(), -1, 2) : 0;
    return kHeights[sz + 1];
  }
  float ListFontSize() const
  {
    static constexpr float kSizes[4]{12.f, 14.f, 16.f, 18.f};
    auto* self = const_cast<NAMLibraryBrowserControl*>(this);
    const int sz = self->GetDelegate() ? std::clamp(static_cast<PLUG_CLASS_NAME*>(self->GetDelegate())->GetBrowserTextSize(), -1, 2) : 0;
    return kSizes[sz + 1];
  }
  int Rows() const { return static_cast<int>((ListBottom() - kListTop) / RowHeight()); }
  int FolderRows() const { return static_cast<int>((FolderBottom() - kListTop) / RowHeight()); }
  float ListBottom() const { return mRECT.B - grid_layout::pageGap; }
  float FooterTop() const { return ListBottom() - 40.f; }
  bool HasSources() const { return mKind != nam_library::FileKind::Module; }
  float FolderBottom() const { return HasSources() ? FooterTop() - 6.f : ListBottom(); }
  static IRECT TabBounds(int position)
  {
    return IRECT(kListL + position * 124.f, grid_layout::pageHeaderTop,
                 kListL + 116.f + position * 124.f, grid_layout::pageHeaderBottom);
  }
  void Layout()
  {
    const bool preset = mKind == nam_library::FileKind::RigPreset;
    if (preset) mTitle->SetStr("Rig presets");
    else
    {
      auto slot = GridSlotName(mSlot);
      slot.erase(std::remove(slot.begin(), slot.end(), ' '), slot.end()); // Matches the tile ID.
      const char* prefix = mSecondaryIR ? "IR B for " : mContextKind == nam_library::FileKind::IR ? "IR A for " : "Browse for ";
      mTitle->SetStr((prefix + slot).c_str());
    }
    int allowed = 0;
    for (int i = 0; i < 4; ++i) allowed += !mSecondaryIR && nam_library::Allows(mContext, kTabs[i]);
    int position = 0;
    for (int i = 0; i < 4; ++i)
    {
      // A single tab is not a choice: the title already says what is listed.
      const bool shown = !mSecondaryIR && allowed > 1 && nam_library::Allows(mContext, kTabs[i]);
      mTabs[i]->Hide(!shown);
      if (shown) mTabs[i]->SetTargetAndDrawRECTs(TabBounds(position++));
    }
    const bool mapMode = MapMode();
    const bool supportsMap = SupportsMap();
    mSave->Hide(!preset);
    mFile->Hide(!HasSources());
    mDelete->Hide(!preset);
    mFoldersButton->Hide(!HasSources() || mapMode);
    mRescan->Hide(!HasSources() || mapMode);
    mSort->Hide(mapMode);
    mMapRescan->Hide(!mapMode);
    mViewGroup->Hide(!supportsMap);
    mViewGroup->SetMapActive(mapMode);
    const float top = FooterTop() + 6.f, bottom = ListBottom() - 6.f;
    mFoldersButton->SetTargetAndDrawRECTs(IRECT(kFolderL + 8.f, top, kFolderR - 90.f, bottom));
    mRescan->SetTargetAndDrawRECTs(IRECT(kFolderR - 82.f, top, kFolderR - 8.f, bottom));
    mSearch->SetTargetAndDrawRECTs(IRECT(kFolderL, kSearchTop, kSearchRight, kSearchBottom));
    // Presets add Delete to the footer actions, left of Close and Load.
    const float detailsMid = (kDetailsL + kDetailsR) * .5f;
    mDelete->SetTargetAndDrawRECTs(IRECT(kDetailsL + 8.f, top, kDetailsL + 88.f, bottom));
    mCancel->SetTargetAndDrawRECTs(preset ? IRECT(kDetailsL + 96.f, top, kDetailsR - 96.f, bottom)
                                          : IRECT(kDetailsL + 8.f, top, detailsMid - 4.f, bottom));
    mApply->SetTargetAndDrawRECTs(preset ? IRECT(kDetailsR - 88.f, top, kDetailsR - 8.f, bottom)
                                         : IRECT(detailsMid + 4.f, top, kDetailsR - 8.f, bottom));
    mMapLayerDirty = true;
    SyncResultHints();
  }
  void SyncResultHints()
  {
    if (!mLibrary) return;
    const bool mapMode = MapMode();
    const int rows = Rows();
    const int scroll = View().scroll;
    for (int row = 0; row < static_cast<int>(mResultHints.size()); ++row)
    {
      const bool shown = !mapMode && row < rows && scroll + row < static_cast<int>(mResults.size());
      if (mResultHints[row]->IsHidden() == shown) mResultHints[row]->Hide(!shown);
      if (shown)
      {
        const float rowH = RowHeight();
        const float y = kListTop + row * rowH;
        const IRECT bounds(kNameL, y, kNameR, y + rowH);
        if (mResultHints[row]->GetRECT() != bounds) mResultHints[row]->SetTargetAndDrawRECTs(bounds);
        const auto& cap = mLibrary->captures[mResults[scroll + row]];
        std::string tip = nam_library::PathText(cap.path.filename());
        if (const auto* prev = LookupRowPreview(cap))
        {
          char buf[96]{};
          if (cap.kind == nam_library::FileKind::NAM
              && (prev->thdLevels[0] >= 0. || prev->thdLevels[1] >= 0. || prev->thdLevels[2] >= 0.))
          {
            std::snprintf(buf, sizeof(buf), "\nTHD (-42 / -30 / -12 dBFS): %s / %s / %s",
                          FormatThd(prev->thdLevels[0]).c_str(),
                          FormatThd(prev->thdLevels[1]).c_str(),
                          FormatThd(prev->thdLevels[2]).c_str());
            tip += buf;
          }
          else if (cap.kind == nam_library::FileKind::IR && prev->decayMs > 0.)
          {
            std::snprintf(buf, sizeof(buf), "\n95%% energy decay: %s", FormatDecay(prev->decayMs).c_str());
            tip += buf;
          }
        }
        if (tip != mResultHints[row]->GetTooltip()) mResultHints[row]->SetTooltip(tip.c_str());
      }
    }
  }
  enum class SortMode { Relevance, Name, GainAsc, GainDesc, LengthAsc, LengthDesc };
  struct State { std::string query, selected; std::filesystem::path folder; int scroll = 0, folderScroll = 0; bool starred = false; SortMode sort = SortMode::Relevance; };
  State& View() { return mViews[static_cast<int>(mKind)]; }
  SortMode EffectiveSort() const
  {
    const auto s = mViews[static_cast<int>(mKind)].sort;
    if ((s == SortMode::GainAsc || s == SortMode::GainDesc) && mKind != nam_library::FileKind::NAM) return SortMode::Relevance;
    if ((s == SortMode::LengthAsc || s == SortMode::LengthDesc) && mKind != nam_library::FileKind::IR) return SortMode::Relevance;
    return s;
  }
  static const char* SortLabel(SortMode mode)
  {
    switch (mode)
    {
      case SortMode::Name: return "Sort: name";
      case SortMode::GainAsc: return "Sort: gain (low)";
      case SortMode::GainDesc: return "Sort: gain (high)";
      case SortMode::LengthAsc: return "Sort: short first";
      case SortMode::LengthDesc: return "Sort: long first";
      default: return "Sort: relevance";
    }
  }
  void PopulateSortMenu(IPopupMenu& menu) const
  {
    const auto cur = EffectiveSort();
    auto add = [&](const char* title, SortMode mode) {
      menu.AddItem(new IPopupMenu::Item(title, cur == mode ? IPopupMenu::Item::kChecked : 0, static_cast<int>(mode)));
    };
    add("Relevance", SortMode::Relevance);
    add("Name", SortMode::Name);
    if (mKind == nam_library::FileKind::NAM)
    {
      menu.AddSeparator();
      add("Gain: clean to high", SortMode::GainAsc);
      add("Gain: high to clean", SortMode::GainDesc);
    }
    else if (mKind == nam_library::FileKind::IR)
    {
      menu.AddSeparator();
      add("Length: short to long", SortMode::LengthAsc);
      add("Length: long to short", SortMode::LengthDesc);
    }
  }
  std::vector<std::string> ConfiguredRoots()
  {
    return PLUG()->GetLibraryFolders(mKind);
  }
  std::vector<std::string> Roots()
  {
    auto roots = ConfiguredRoots();
    if (ContextApplies() && !mContextRoot.empty())
    {
      if (std::none_of(roots.begin(), roots.end(), [this](const auto& root) { return nam_library::Within(mContextRoot, std::filesystem::u8path(root)); }))
        roots.push_back(nam_library::PathText(mContextRoot));
    }
    return roots;
  }
  bool ContextApplies() const { return mKind != nam_library::FileKind::Module && mKind == mContextKind; }
  // Index the current file's folder temporarily, for its own kind only.
  void RequestContextScan()
  {
    const std::vector<std::string> root{nam_library::PathText(mContextRoot)}, none;
    mContextWorker.Request(mContextKind == nam_library::FileKind::NAM ? root : none,
                           mContextKind == nam_library::FileKind::IR ? root : none,
                           mContextKind == nam_library::FileKind::RigPreset ? root : none);
  }
  static void Disabled(IControl* control, bool value)
  { if (control->IsDisabled() != value) control->SetDisabled(value); }
  void FinishSearch()
  {
    if (!mSearch || !GetUI()) return;
    auto* entry = GetUI()->GetTextEntryControl();
    if (entry && entry->EditInProgress() && GetUI()->GetControlInTextEntry() == mSearch) entry->CommitEdit();
  }
  void SwitchKind(nam_library::FileKind kind)
  {
    if (!nam_library::Allows(mContext, kind)) return;
    FinishSearch(); mKind = kind; mStatus.clear();
    const bool preview = mContext != nam_library::BrowserContext::Rig && kind != nam_library::FileKind::RigPreset;
    if (preview != mPreview)
    {
      PLUG()->EndSlotPreview(false);
      mPreview = preview;
      mPreviewSelection.clear();
      if (mPreview) mStatus = PLUG()->BeginSlotPreview(mSlot);
      SetTargetAndDrawRECTs(IRECT(0, 0, grid_layout::width, mPreview ? grid_layout::editorTop : grid_layout::height));
    }
    mTitle->SetTooltip(mPreview
      ? "Select to audition; adjust parameters below. Double-click or Enter keeps the module and edits. Close or Escape restores the original. Up/Down browses; click a star to mark a module, capture or IR, and Starred to list only those; Ctrl/Cmd+F searches."
      : "Select to inspect. Double-click or Enter to load. Up/Down and Page Up/Down browse; click a star to mark a preset, and Starred to list only those; Ctrl/Cmd+F searches; Escape closes.");
    for (int i = 0; i < 4; ++i) mTabs[i]->SetActive(kind == kTabs[i]);
    mSearch->SetQuery(View().query);
    ResetMapView();
    ClearMapSimilar();
    InvalidateToneMap();
    mMapGearFilter = 0;
    mMapHoveredIdx = nam_library::kToneMapNoPoint;
    if (!SupportsMap()) { mToneMapWorker.CancelActive(); mToneMapRequestedLib = nullptr; }
    if (!IsHidden()) { Layout(); GetUI()->SetAllControlsDirty(); }
    Rebuild();
    if (!IsHidden() && MapMode()) EnsureToneMapLoaded();
    if (!IsHidden()) mSearch->Focus();
  }
  void Rebuild(bool folderFoldChanged = false)
  {
    mDetailLinks.clear();
    const auto snapshot = PLUG()->GetCaptureLibrary();
    const auto roots = Roots();
    const bool refreshFolders = snapshot != mScanLibrary || roots != mRoots || mFolderKind != mKind;
    if (snapshot != mScanLibrary)
    {
      mScanLibrary = snapshot;
      mCombined = snapshot;
      if (mContextLibrary && !mContextLibrary->captures.empty())
      {
        auto combined = std::make_shared<nam_library::Snapshot>(*snapshot);
        std::set<std::filesystem::path> paths;
        for (const auto& file : combined->captures) paths.insert(file.path);
        for (const auto& file : mContextLibrary->captures)
          if (paths.insert(file.path).second) combined->captures.push_back(file);
        mCombined = combined;
      }
    }
    const auto previousLibrary = mLibrary.get();
    mLibrary = mKind == nam_library::FileKind::Module ? mModules : mCombined;
    if (mLibrary.get() != previousLibrary)
    {
      ++mDetailsCacheGeneration;
      mRowPreviews.clear();
      if (mToneMap && mToneMap->sourceLibrary.get() != mLibrary.get()) InvalidateToneMap();
    }
    mRoots = roots;
    if (refreshFolders)
    {
      mFolderKind = mKind;
      if (mKind == nam_library::FileKind::Module)
      {
        size_t totalModules = 0;
        for (const auto& group : nam_library::kModuleGroups) totalModules += group.effects.size();
        mUnfilteredFolders = {{{}, "All categories", 0, -1, totalModules}};
        for (const auto& group : nam_library::kModuleGroups)
          mUnfilteredFolders.push_back({std::filesystem::u8path(group.name), group.name, 0, -1, group.effects.size()});
      }
      else mUnfilteredFolders = nam_library::BrowserFolders(*mLibrary, mKind, mRoots);
      if (ContextApplies() && !mContextRoot.empty()
          && std::none_of(mUnfilteredFolders.begin(), mUnfilteredFolders.end(), [this](const auto& f) { return nam_library::SamePath(f.path, mContextRoot); }))
      {
        size_t contextCount = 0;
        for (const auto& file : mLibrary->captures)
          if (file.kind == mKind && nam_library::Within(file.path, mContextRoot)) ++contextCount;
        mUnfilteredFolders.push_back({mContextRoot, "Current folder", 0, -1, contextCount});
      }
      mExpandableFolders.clear();
      for (const auto& folder : mUnfilteredFolders)
      {
        const auto parent = folder.path.parent_path();
        if (!parent.empty() && parent != folder.path) mExpandableFolders.insert(parent);
      }
    }
    if (refreshFolders || folderFoldChanged)
    {
      // Keep the full list cached so toggling a fold only updates the visible rows.
      mFolders.clear();
      std::copy_if(mUnfilteredFolders.begin(), mUnfilteredFolders.end(), std::back_inserter(mFolders), [this](const auto& folder) {
        for (auto child = folder.path; !child.empty();)
        {
          auto parent = child.parent_path();
          // A filesystem root is its own parent.
          if (parent.empty() || parent == child) break;
          if (mCollapsedFolders.count(parent)) return false;
          child = std::move(parent);
        }
        return true;
      });
    }
    if (std::none_of(mFolders.begin(), mFolders.end(), [this](const auto& f) {
      return nam_library::SamePath(f.path, View().folder);
    })) { View().folder.clear(); }
    const auto sortMode = EffectiveSort();
    mFavoritesFolder = PLUG()->GetFavoritesFolder();
    mLibraryTagsSnapshot = PLUG()->GetLibraryTags();
    mCachedTopTags = ComputeTopCustomTags(6);
    mResults = nam_library::Browse(*mLibrary, mKind, View().query, View().folder, -1, sortMode != SortMode::Name, &mLibraryTagsSnapshot, mFavoritesFolder);
    // A star cleared under the filter keeps its row until the next rebuild, so it can be cycled on.
    if (View().starred)
      mResults = nam_library::KeepStarred(*mLibrary, std::move(mResults), PLUG()->GetLibraryStars(), mFavoritesFolder);
    if ((sortMode == SortMode::GainAsc || sortMode == SortMode::GainDesc) && mKind == nam_library::FileKind::NAM)
    {
      auto& cache = nam_library::SharedToneCache::Instance();
      cache.EnsureLoaded(user_paths::ToneMapCacheFile());
      std::unordered_map<size_t, double> metrics;
      metrics.reserve(mResults.size());
      bool anyMissing = false;
      for (size_t idx : mResults)
      {
        const auto& c = mLibrary->captures[idx];
        auto feat = cache.LookupNam(c.hash, nam_library::PathText(c.path));
        if (!feat)
          if (const auto* pt = FindToneMapPointForPath(c.path)) feat = pt->nam;
        if (feat && feat->hasGain)
          metrics.emplace(idx, feat->hasMeasuredThd ? feat->gainThd30 : (feat->gain01 * 100.));
        else
          anyMissing = true;
      }
      const bool asc = sortMode == SortMode::GainAsc;
      std::stable_sort(mResults.begin(), mResults.end(), [&](size_t a, size_t b) {
        const auto ia = metrics.find(a), ib = metrics.find(b);
        const bool ha = ia != metrics.end(), hb = ib != metrics.end();
        if (ha != hb) return ha;
        if (!ha) return false;
        return asc ? (ia->second < ib->second) : (ia->second > ib->second);
      });
      if (anyMissing && !mToneMapWorker.Running()) EnsureToneMapLoaded();
    }
    else if ((sortMode == SortMode::LengthAsc || sortMode == SortMode::LengthDesc) && mKind == nam_library::FileKind::IR)
    {
      auto& cache = nam_library::SharedToneCache::Instance();
      cache.EnsureLoaded(user_paths::ToneMapCacheFile());
      std::unordered_map<size_t, double> metrics;
      metrics.reserve(mResults.size());
      bool anyMissing = false;
      for (size_t idx : mResults)
      {
        const auto& c = mLibrary->captures[idx];
        auto feat = cache.LookupIr(c.hash, nam_library::PathText(c.path));
        if (!feat)
          if (const auto* pt = FindToneMapPointForPath(c.path)) feat = pt->ir;
        if (feat && feat->hasDecay)
          metrics.emplace(idx, feat->decayMs);
        else
          anyMissing = true;
      }
      const bool asc = sortMode == SortMode::LengthAsc;
      std::stable_sort(mResults.begin(), mResults.end(), [&](size_t a, size_t b) {
        const auto ia = metrics.find(a), ib = metrics.find(b);
        const bool ha = ia != metrics.end(), hb = ib != metrics.end();
        if (ha != hb) return ha;
        if (!ha) return false;
        return asc ? (ia->second < ib->second) : (ia->second > ib->second);
      });
      if (anyMissing && !mToneMapWorker.Running()) EnsureToneMapLoaded();
    }
    mStarred->SetActive(View().starred);
    mSelectedRow = -1;
    const auto selected = std::filesystem::u8path(View().selected);
    for (int i = 0; i < mResults.size(); ++i)
      if (nam_library::SamePath(mLibrary->captures[mResults[i]].path, selected)) { mSelectedRow = i; break; }
    if (mSelectedRow < 0 && !mResults.empty() && !mPendingSelection)
    { mSelectedRow = 0; View().selected = nam_library::PathText(mLibrary->captures[mResults.front()].path); }
    View().scroll = std::clamp(View().scroll, 0, std::max(0, static_cast<int>(mResults.size()) - Rows()));
    View().folderScroll = std::clamp(View().folderScroll, 0, std::max(0, static_cast<int>(mFolders.size()) - FolderRows()));
    mSort->SetLabelStr(SortLabel(sortMode));
    const bool preset = mKind == nam_library::FileKind::RigPreset;
    mApply->SetLabelStr(preset ? "Load" : "Apply");
    mApply->SetTooltip(preset ? "Load the selected rig preset (Enter or double-click)."
                              : "Keep the auditioned selection in this slot (Enter or double-click). Cancel restores the original.");
    for (auto* cancel : {mCancel, mTopCancel})
    {
      cancel->SetLabelStr(mPreview ? "Cancel" : "Close");
      cancel->SetTooltip(mPreview ? "Restore the original module and parameters, then close (Escape)." : "Close the browser (Escape).");
    }
    RevealSelection();
    SyncResultHints();
    if (MapMode())
    {
      EnsureToneMapLoaded();
      RebuildToneMapFilter();
    }
    SetDirty(false);
  }
  int SelectedRow() const { return mSelectedRow; }
  const nam_library::Capture* Selected()
  { const int index = SelectedRow(); return index < 0 ? nullptr : &mLibrary->captures[mResults[index]]; }
  void CycleStar(const nam_library::Capture& file)
  {
    const auto key = nam_library::StarKey(file, mFavoritesFolder);
    if (key.empty()) return;
    // A module's path ends in its name; files keep theirs. Either way the name is only a hint.
    if (!PLUG()->CycleLibraryStar(key, nam_library::PathText(file.path.filename())))
      mStatus = "Unable to save favorites.json in your preset folder (damaged or read-only?); this star lasts until NAM Grid closes.";
    else
    {
      mLibraryTagsSnapshot = PLUG()->GetLibraryTags();
      mCachedTopTags = ComputeTopCustomTags(6);
      ++mDetailsCacheGeneration;
    }
    SetDirty(false);
  }
  void RevealSelection()
  {
    const int index = SelectedRow();
    if (index < 0) return;
    if (index < View().scroll) View().scroll = index;
    if (index >= View().scroll + Rows()) View().scroll = index - Rows() + 1;
  }
  void LoadSelected()
  {
    FinishSearch();
    const auto* file = Selected();
    if (!file || !nam_library::Allows(mContext, file->kind)) return;
    if (mPreview)
    {
      PreviewSelected(true);
      if (!mStatus.empty()) return;
      PLUG()->EndSlotPreview(true);
      Hide(true);
      return;
    }
    // Copy before a rig recall can replace the snapshot and refresh controls.
    const auto path = file->path;
    if (file->kind == nam_library::FileKind::Module)
    {
      const auto effect = static_cast<SlotEffect>(file->module);
      const auto current = PLUG()->GetSlotEffect(mSlot);
      if (effect != current) PLUG()->SetSlotEffect(mSlot, effect);
      Hide(true); return;
    }
    const auto error = file->kind == nam_library::FileKind::RigPreset ? PLUG()->LoadRigPreset(path)
                       : file->kind == nam_library::FileKind::IR
                         ? (mSecondaryIR ? PLUG()->LoadSlotIR2(mSlot, nam_library::PathText(path).c_str())
                                         : PLUG()->LoadSlotIR(mSlot, nam_library::PathText(path).c_str()))
                       : PLUG()->LoadSlot(mSlot, nam_library::PathText(path).c_str());
    mStatus = error.empty() ? "Loaded " + nam_library::PathText(path.stem()) : error;
    if (error.empty()) Hide(true);
    SetDirty(false);
  }
  void DeleteSelectedPreset()
  {
    FinishSearch();
    const auto* file = Selected();
    if (!file || file->kind != nam_library::FileKind::RigPreset) return;
    const auto path = file->path;
    if (!PLUG()->ConfirmDeleteRigPreset(path)) return;
    // Keep the selection in place: the following preset, or the previous one at the end.
    const int row = SelectedRow();
    const int neighbour = row + 1 < static_cast<int>(mResults.size()) ? row + 1 : row - 1;
    const auto next = neighbour >= 0 ? nam_library::PathText(mLibrary->captures[mResults[neighbour]].path) : std::string{};
    const auto error = PLUG()->DeleteRigPreset(path);
    mStatus = error.empty() ? "Deleted " + nam_library::PathText(path.stem()) : error;
    if (error.empty())
    {
      View().selected = next;
      if (mContextLibrary)
      {
        auto context = std::make_shared<nam_library::Snapshot>(*mContextLibrary);
        context->captures.erase(std::remove_if(context->captures.begin(), context->captures.end(),
          [&](const auto& entry) { return nam_library::SamePath(entry.path, path); }), context->captures.end());
        mContextLibrary = context;
      }
      mScanLibrary.reset();
    }
    Rebuild();
  }
  void PreviewSelected(bool force = false)
  {
    const auto* file = Selected();
    if (!file) return;
    const auto key = std::to_string(static_cast<int>(file->kind)) + ":" + (mSecondaryIR ? "B:" : "A:") + nam_library::PathText(file->path);
    if (!force && key == mPreviewSelection) return;
    mPreviewSelection = key;
    if (mSecondaryIR)
      mStatus = PLUG()->PreviewSlotIR2(nam_library::PathText(file->path));
    else
    {
      const auto effect = file->kind == nam_library::FileKind::Module ? static_cast<SlotEffect>(file->module)
        : file->kind == nam_library::FileKind::IR ? SlotEffect::CabinetIR : SlotEffect::NAM;
      mStatus = PLUG()->PreviewSlot(effect, file->kind == nam_library::FileKind::Module ? "" : nam_library::PathText(file->path));
    }
    SetDirty(false);
  }
  void ChooseFile()
  {
    FinishSearch();
    if (mKind == nam_library::FileKind::RigPreset) { PLUG()->PromptRigPreset(false); return; }
    WDL_String file, directory;
    const bool ir = mKind == nam_library::FileKind::IR;
    const bool secondary = mSecondaryIR;
    GetUI()->PromptForFile(file, directory, EFileAction::Open, ir ? "wav" : "nam",
      [this, ir, secondary, slot = mSlot, alive = std::weak_ptr<void>(mLifetime)](const WDL_String& chosen, const WDL_String&) {
        const auto guard = alive.lock();
        if (!guard) return;
        if (!chosen.GetLength()) return;
        const auto error = mPreview
          ? (secondary ? PLUG()->PreviewSlotIR2(chosen.Get())
                       : PLUG()->PreviewSlot(ir ? SlotEffect::CabinetIR : SlotEffect::NAM, chosen.Get()))
          : ir ? (secondary ? PLUG()->LoadSlotIR2(slot, chosen.Get()) : PLUG()->LoadSlotIR(slot, chosen.Get()))
               : PLUG()->LoadSlot(slot, chosen.Get());
        mStatus = error.empty() ? "Loaded " + nam_library::PathText(std::filesystem::u8path(chosen.Get()).stem()) : error;
        if (error.empty()) { PLUG()->EndSlotPreview(true); Hide(true); }
        SetDirty(false);
      });
  }
  static void DrawClippedText(IGraphics& g, const IText& text, const char* content, const IRECT& bounds)
  {
    // NanoVG wraps to the width but does not enforce the requested height.
    // Restore the control's original drawing clip after each text block.
    g.PathClipRegion(bounds);
    g.DrawMultiLineText(text, content, bounds);
    g.PathClipRegion();
  }
  using ProfileCurve = std::vector<nam_library::CaptureProfilePoint>;
  static constexpr int kProfileResponseHeight = 54, kProfileGainHeight = 48, kProfileAxisHeight = 14, kProfileGap = 8;
  static constexpr double kProfileGainLowDb = -12., kProfileGainHighDb = 36.;

  static bool HasProfileSamples(const ProfileCurve& curve)
  {
    return std::any_of(curve.begin(), curve.end(), [](const auto& point) { return point.gainDb.has_value(); });
  }

  static bool HasPickDistortion(const std::optional<nam_library::CaptureCharacter>& character)
  {
    return character && std::any_of(character->thdPercent.begin(), character->thdPercent.end(),
                                    [](const auto& value) { return value.has_value(); });
  }

  static int CaptureProfileHeight(const nam_library::CaptureProfile& profile,
                                  const std::optional<nam_library::CaptureCharacter>& character)
  {
    const bool frequency = std::any_of(profile.response.begin(), profile.response.end(), HasProfileSamples);
    const bool dynamics = HasProfileSamples(profile.gainSweep) || HasPickDistortion(character);
    if (!frequency && !dynamics) return 0;
    return 26 + (frequency ? kProfileResponseHeight + kProfileAxisHeight : 0)
      + (frequency && dynamics ? kProfileGap : 0) + (dynamics ? kProfileGainHeight + kProfileAxisHeight : 0);
  }

  static float ProfileLevelX(float left, float right, double inputDbfs)
  {
    return left + (right - left) * static_cast<float>((inputDbfs + 42.) / 42.);
  }

  static std::string CharacterTooltip(const nam_library::CaptureCharacter& character)
  {
    std::string text = "\n\nMeasured character";
    const std::array<std::pair<const char*, const std::string*>, 5> rows{{
      {"Gain", &character.gain}, {"Pick response", &character.pickResponse}, {"Compression", &character.compression},
      {"Tone", &character.tone}, {"Midrange", &character.midrange}}};
    for (const auto& [label, value] : rows)
      if (!value->empty()) text += "\n" + std::string(label) + "  " + *value;
    for (size_t i = 0; i < character.thdPercent.size(); ++i)
      if (const auto& thd = character.thdPercent[i])
      {
        char line[48];
        std::snprintf(line, sizeof(line), "\nTHD at %.0f dBFS  %.3g%%", character.kPickLevels[i], *thd);
        text += line;
      }
    return text;
  }

  enum class ProfileAxis { Frequency, InputLevel, IRFrequency, Decay };

  static std::string ProfileTime(double seconds, double duration)
  {
    char text[24];
    if (duration < 1.) std::snprintf(text, sizeof(text), "%.3g ms", seconds * 1000.);
    else std::snprintf(text, sizeof(text), "%.3g s", seconds);
    return text;
  }

  static std::string IRProfileTooltip(const nam_library::IRProfile& profile)
  {
    const auto duration = profile.sourceDuration;
    std::string tooltip = "\n\n" + std::to_string(std::lround(profile.rate)) + " Hz" + (profile.stereo ? " stereo" : " mono");
    tooltip += "\nWAV duration  " + ProfileTime(duration, duration);
    tooltip += "\nPeak arrival  " + ProfileTime(profile.peakTime, duration);
    tooltip += "\n95% energy elapsed  " + ProfileTime(profile.energy95Time, duration);
    if (profile.duration < duration) tooltip += "\nAnalyzed first " + ProfileTime(profile.duration, duration);
    return tooltip;
  }

  // Plot bounds, their labels and the space those labels need. Callers share one
  // gutter between stacked plots so their axes stay aligned.
  struct ProfileBounds { double low, high, minHz; };

  static ProfileBounds ProfileAxisBounds(std::span<const ProfileCurve> curves, ProfileAxis axis)
  {
    ProfileBounds bounds{0., 0., 30.};
    for (const auto& curve : curves)
      for (const auto& point : curve)
        if (point.gainDb)
        {
          bounds.low = std::min(bounds.low, *point.gainDb);
          bounds.high = std::max(bounds.high, *point.gainDb);
          bounds.minHz = std::min(bounds.minHz, point.input);
        }
    if (axis == ProfileAxis::IRFrequency || axis == ProfileAxis::Decay)
    {
      bounds.low = std::min(-6., 6. * std::floor(bounds.low / 6.));
      bounds.high = 0.;
    }
    else if (axis == ProfileAxis::InputLevel)
    {
      // Fixed absolute gain ruler so clean, crunch and high-gain captures compare directly.
      bounds.low = kProfileGainLowDb;
      bounds.high = kProfileGainHighDb;
    }
    else
    {
      const auto step = std::max(3., std::ceil((bounds.high - bounds.low) / 12.) * 6.);
      bounds.low = step * std::floor(bounds.low / step);
      bounds.high = std::max(bounds.low + 2. * step, step * std::ceil(bounds.high / step));
    }
    return bounds;
  }

  // The lowest and highest gridline carry a label, with zero when the data crosses
  // it. Only the top label names the unit, so the gutter stays narrow.
  static std::vector<std::pair<double, std::string>> ProfileDbLabels(const ProfileBounds& bounds)
  {
    const auto tick = [](double db, const char* units = "") { return std::to_string(std::lround(db)) + units; };
    std::vector<std::pair<double, std::string>> labels{{bounds.low, tick(bounds.low)}};
    if (bounds.low < 0. && bounds.high > 0.) labels.push_back({0., tick(0.)});
    labels.push_back({bounds.high, tick(bounds.high, " dB")});
    return labels;
  }

  static float ProfileGutter(IGraphics& g, std::span<const ProfileCurve> curves, ProfileAxis axis)
  {
    using namespace grid_ui;
    const auto label = Text(11.f, muted);
    float width = 0.f;
    for (const auto& [value, text] : ProfileDbLabels(ProfileAxisBounds(curves, axis)))
    {
      IRECT measured;
      g.MeasureText(label, text.c_str(), measured);
      width = std::max(width, measured.W());
    }
    return std::ceil(width) + 5.f;
  }

  static void DrawProfilePlot(IGraphics& g, const IRECT& plot, std::span<const ProfileCurve> curves, ProfileAxis axis,
                              double upper = 20000., const std::optional<std::array<double, 2>>& band = std::nullopt)
  {
    using namespace grid_ui;
    const bool frequency = axis == ProfileAxis::Frequency || axis == ProfileAxis::IRFrequency;
    const auto label = Text(11.f, muted);
    const auto bounds = ProfileAxisBounds(curves, axis);
    const double low = bounds.low, high = bounds.high, minHz = bounds.minHz;
    const auto plotX = [&](double input) {
      if (axis == ProfileAxis::InputLevel) return ProfileLevelX(plot.L, plot.R, input);
      const auto fraction = frequency ? std::log(input / minHz) / std::log(upper / minHz) : input / upper;
      return plot.L + plot.W() * static_cast<float>(fraction);
    };
    const auto plotY = [&](double db) {
      const double clamped = std::clamp(db, low, high);
      return plot.B - plot.H() * static_cast<float>((clamped - low) / (high - low));
    };
    if (band)
    {
      const auto x1 = std::max(plot.L, plotX((*band)[0])), x2 = plotX((*band)[1]);
      if (x2 >= x1) g.FillRect(neutralColor.WithOpacity(.2f), IRECT(x1, plot.T, std::max(x1 + 1.f, x2), plot.B));
    }
    const auto grid = border.WithOpacity(.5f);
    for (const auto& [db, tick] : ProfileDbLabels(bounds))
    {
      const auto gy = plotY(db);
      g.DrawLine(grid, plot.L, gy, plot.R, gy);
      g.DrawText(label.WithAlign(EAlign::Far), tick.c_str(), IRECT(kDetailsTextL, gy - 7.f, plot.L - 5.f, gy + 7.f));
    }
    const auto markInput = [&](double value, const char* tick) {
      const auto x = plotX(value);
      g.DrawLine(grid, x, plot.T, x, plot.B);
      // Keep the end ticks inside the plot instead of centring them into the margins.
      IRECT box(x - 16.f, plot.B + 1.f, x + 16.f, plot.B + 15.f);
      auto align = EAlign::Center;
      if (box.L < plot.L) { box.L = plot.L; align = EAlign::Near; }
      else if (box.R > plot.R) { box.R = plot.R; align = EAlign::Far; }
      g.DrawText(label.WithAlign(align), tick, box);
    };
    if (frequency)
    {
      markInput(30., "30"); markInput(100., "100");
      markInput(1000., upper < 10000. ? "1k Hz" : "1k");
      if (upper >= 10000.) markInput(10000., "10k Hz");
    }
    else if (axis == ProfileAxis::InputLevel)
    {
      markInput(-42., "-42"); markInput(-30., "-30"); markInput(-12., "-12"); markInput(0., "0 dBFS");
    }
    else
    {
      markInput(0., "0");
      markInput(upper / 2., ProfileTime(upper / 2., upper).c_str());
      markInput(upper, ProfileTime(upper, upper).c_str());
    }
    const std::array<IColor, 2> colors{tuneColor, delayColor};
    for (size_t i = 0; i < curves.size(); ++i)
    {
      g.PathClear();
      bool drawing = false, hasPoints = false;
      const auto& curve = curves[i];
      for (size_t j = 0; j < curve.size(); ++j)
      {
        const auto& point = curve[j];
        if (!point.gainDb) { drawing = false; continue; }
        const auto x = plotX(point.input), gy = plotY(*point.gainDb);
        if (drawing) g.PathLineTo(x, gy);
        else
        {
          g.PathMoveTo(x, gy);
          if (j + 1 == curve.size() || !curve[j + 1].gainDb) g.PathLineTo(x + 1.f, gy);
        }
        drawing = hasPoints = true;
      }
      if (hasPoints) g.PathStroke(frequency ? colors[i] : axis == ProfileAxis::Decay ? reverbColor : ampColor, 1.6f);
    }
  }

  static void DrawCaptureProfile(IGraphics& g, const nam_library::CaptureProfile& profile,
                                 const std::optional<nam_library::CaptureCharacter>& character, float y, float right)
  {
    using namespace grid_ui;
    const bool pickDistortion = HasPickDistortion(character);
    const bool frequency = std::any_of(profile.response.begin(), profile.response.end(), HasProfileSamples);
    const bool gain = HasProfileSamples(profile.gainSweep);
    const bool dynamics = gain || pickDistortion;
    g.FillRoundRect(surface.WithOpacity(.55f), IRECT(kDetailsTextL - 4.f, y + 2.f, right, y + CaptureProfileHeight(profile, character) - 4.f), 4.f);
    y += 8.f;
    // The curves take the width their y-axis labels do not need, leaving only a
    // hairline gap inside the panel border.
    const float plotRight = right - 6.f;
    const float left = kDetailsTextL + std::max(frequency ? ProfileGutter(g, profile.response, ProfileAxis::Frequency) : 0.f,
                                                dynamics ? ProfileGutter(g, {&profile.gainSweep, 1}, ProfileAxis::InputLevel) : 0.f);
    if (frequency)
    {
      DrawProfilePlot(g, IRECT(left, y, plotRight, y + kProfileResponseHeight), profile.response,
                      ProfileAxis::Frequency, 20000., profile.lowLevelBandHz);
      y += kProfileResponseHeight + kProfileAxisHeight + (dynamics ? kProfileGap : 0);
    }
    const auto style = Text(11.f, muted);
    if (dynamics)
    {
      const IRECT plot(left, y, plotRight, y + kProfileGainHeight);
      // Draw fixed-scale 0..100% THD bars and sweep curve inside the same dynamics box, behind the gain line.
      if (pickDistortion)
      {
        // Mid reference line (50% THD / +12 dB gain) aids reading both fixed scales at a glance.
        g.DrawLine(border.WithOpacity(.3f), plot.L, plot.MH(), plot.R, plot.MH());
        const auto thdY = [&](double percent) {
          return plot.B - plot.H() * static_cast<float>(std::clamp(percent, 0., 100.) / 100.);
        };
        for (size_t i = 0; i < character->thdPercent.size(); ++i)
          if (const auto& thd = character->thdPercent[i])
          {
            const float x = ProfileLevelX(plot.L, plot.R, character->kPickLevels[i]);
            const float barL = std::max(plot.L, x - 4.5f), barR = std::min(plot.R, x + 4.5f);
            g.FillRect(border.WithOpacity(.2f), IRECT(barL, plot.T, barR, plot.B));
            if (*thd > 0.)
            {
              const float top = std::min(plot.B - 1.f, thdY(*thd));
              g.FillRect(reverbColor.WithOpacity(.42f), IRECT(barL, top, barR, plot.B));
              g.DrawLine(reverbColor, barL, top, barR, top, nullptr, 1.5f);
            }
          }
        // When the sweep has multiple THD steps, trace the distortion rise smoothly across input levels.
        g.PathClear();
        bool drawing = false, hasCurve = false;
        int thdCount = 0;
        for (const auto& step : profile.characterSweep) thdCount += step.thdPercent.has_value();
        if (thdCount >= 2)
        {
          for (const auto& step : profile.characterSweep)
          {
            if (!step.thdPercent) { drawing = false; continue; }
            const float x = ProfileLevelX(plot.L, plot.R, step.inputDbfs), ty = thdY(*step.thdPercent);
            if (drawing) g.PathLineTo(x, ty);
            else g.PathMoveTo(x, ty);
            drawing = hasCurve = true;
          }
          if (hasCurve) g.PathStroke(reverbColor.WithOpacity(.85f), 1.3f);
        }
      }
      if (gain)
        DrawProfilePlot(g, plot, {&profile.gainSweep, 1}, ProfileAxis::InputLevel);
      else
      {
        const ProfileCurve empty;
        DrawProfilePlot(g, plot, {&empty, 1}, ProfileAxis::InputLevel);
      }
      if (pickDistortion)
        g.DrawText(Text(10.f, reverbColor.WithOpacity(.85f), EAlign::Far), "100% THD",
                   IRECT(plot.L, plot.T + 1.f, plot.R - 3.f, plot.T + 12.f));
      y += kProfileGainHeight + kProfileAxisHeight;
    }
    float x = kDetailsTextL + 2.f;
    const auto drawLegend = [&](const IColor& color, const char* name, bool fill = false) {
      if (fill) g.FillRect(color, IRECT(x + 1.f, y + 3.f, x + 7.f, y + 11.f));
      else g.DrawLine(color, x, y + 7.f, x + 8.f, y + 7.f, nullptr, 2.f);
      g.DrawText(style, name, IRECT(x + 11.f, y, right, y + 14.f));
      IRECT measured;
      g.MeasureText(style, name, measured);
      x += measured.W() + 16.f;
    };
    const std::array<IColor, 2> colors{tuneColor, delayColor};
    for (size_t i = 0; i < profile.response.size(); ++i)
    {
      if (!HasProfileSamples(profile.response[i])) continue;
      const auto legend = std::to_string(std::lround(profile.kInputLevels[i])) + " dBFS";
      drawLegend(colors[i], legend.c_str());
    }
    if (frequency && profile.lowLevelBandHz) drawLegend(neutralColor.WithOpacity(.55f), "Band");
    if (gain) drawLegend(ampColor, pickDistortion ? "Gain" : "1 kHz gain");
    if (pickDistortion) drawLegend(reverbColor, "THD", true);
    if (profile.multipleOutputs && x + 25.f <= right) g.DrawText(style, "Out 1", IRECT(x, y, right, y + 14.f));
  }

  static int IRProfileHeight(const nam_library::IRProfile& profile)
  {
    return 36 + kProfileGainHeight + kProfileAxisHeight
      + (profile.response[0].empty() ? 0 : kProfileResponseHeight + kProfileAxisHeight + kProfileGap);
  }

  static void DrawIRProfile(IGraphics& g, const nam_library::IRProfile& profile, float y, float right)
  {
    using namespace grid_ui;
    g.FillRoundRect(surface.WithOpacity(.55f), IRECT(kDetailsTextL - 4.f, y + 3.f, right, y + IRProfileHeight(profile) - 7.f), 4.f);
    y += 12.f;
    const bool frequency = !profile.response[0].empty();
    const float plotRight = right - 6.f;
    const float left = kDetailsTextL + std::max(frequency ? ProfileGutter(g, profile.response, ProfileAxis::IRFrequency) : 0.f,
                                                ProfileGutter(g, {&profile.decay, 1}, ProfileAxis::Decay));
    if (frequency)
    {
      DrawProfilePlot(g, IRECT(left, y, plotRight, y + kProfileResponseHeight), profile.response,
                      ProfileAxis::IRFrequency, std::min(20000., profile.rate / 2.));
      y += kProfileResponseHeight + kProfileAxisHeight + kProfileGap;
    }
    DrawProfilePlot(g, IRECT(left, y, plotRight, y + kProfileGainHeight), {&profile.decay, 1}, ProfileAxis::Decay, profile.duration);
    y += kProfileGainHeight + kProfileAxisHeight;
    float x = kDetailsTextL + 2.f;
    const auto legend = [&](const IColor& color, const char* text) {
      g.DrawLine(color, x, y + 8.f, x + 8.f, y + 8.f, nullptr, 2.f);
      const auto style = Text(11.f, muted);
      g.DrawText(style, text, IRECT(x + 11.f, y, right, y + 16.f));
      IRECT measured;
      g.MeasureText(style, text, measured);
      x += measured.W() + 18.f;
    };
    if (frequency) legend(tuneColor, profile.stereo ? "Left" : "Response");
    if (frequency && profile.stereo) legend(delayColor, "Right");
    legend(reverbColor, "Energy decay");
  }

  void DrawDetails(IGraphics& g)
  {
    using namespace grid_ui;
    mDetailLinks.clear();
    const auto* file = Selected();
    if (!file) { mDetailsCacheValid = false; return; }
    // Content flows from the header down; the actions stay pinned to the footer.
    const float bottom = FooterTop() - (mStatus.empty() ? 6.f : 48.f);
    const float scrollX = kDetailsScrollX, right = kDetailsRight;
    const auto valueStyle = Text(13.f, text).WithVAlign(EVAlign::Top);
    const auto labelStyle = Text(12.f, muted).WithVAlign(EVAlign::Top);
    auto* context = static_cast<NVGcontext*>(g.GetDrawContext());
    const bool rebuildLayout = !mDetailsCacheValid || mDetailsCachePath != file->path
      || mDetailsCacheGeneration != mDetailsBuiltGeneration || mDetailsCacheKind != file->kind
      || mDetailsCacheRight != right || mArtworkContext != context;
    if (rebuildLayout)
    {
      mCaptureProfile = nam_library::ReadCaptureProfile(*mLibrary, *file);
      mIRProfile = nam_library::ReadIRProfile(*mLibrary, *file);
      if (file->kind == nam_library::FileKind::NAM && !mCaptureProfile)
      {
        auto& cache = nam_library::SharedToneCache::Instance();
        cache.EnsureLoaded(user_paths::ToneMapCacheFile());
        const auto pathKey = nam_library::PathText(file->path);
        auto feat = cache.LookupNam(file->hash, pathKey);
        if (!feat)
          if (const auto* pt = FindToneMapPointForPath(file->path)) feat = pt->nam;
        if (feat) mCaptureProfile = nam_library::BuildCaptureProfile(*feat);
        else nam_library::SharedSingleToneAnalyzer(user_paths::ToneMapCacheFile()).Request(file->path, file->hash, nam_library::FileKind::NAM);
      }
      else if (file->kind == nam_library::FileKind::IR && !mIRProfile)
      {
        auto& cache = nam_library::SharedToneCache::Instance();
        cache.EnsureLoaded(user_paths::ToneMapCacheFile());
        const auto pathKey = nam_library::PathText(file->path);
        auto feat = cache.LookupIr(file->hash, pathKey);
        if (!feat)
          if (const auto* pt = FindToneMapPointForPath(file->path)) feat = pt->ir;
        if (feat) mIRProfile = nam_library::BuildIrProfile(*feat);
        else nam_library::SharedSingleToneAnalyzer(user_paths::ToneMapCacheFile()).Request(file->path, file->hash, nam_library::FileKind::IR);
      }
      mCaptureCharacter = mCaptureProfile ? nam_library::DeriveCharacter(*mCaptureProfile) : std::nullopt;
      mDetailsProfileTooltip = mCaptureCharacter ? CharacterTooltip(*mCaptureCharacter)
                             : mIRProfile ? IRProfileTooltip(*mIRProfile) : std::string{};
      mDetailsHeadingText = nam_library::PathText(file->path.stem());
      // NanoVG images belong to the editor's graphics context. Keep at most
      // one sidebar image there; the context releases it when the editor closes.
      if (mArtworkImage && context == mArtworkContext)
        nvgDeleteImage(context, mArtworkImage);
      mArtworkContext = context;
      mArtworkImage = 0;
      mArtworkWidth = mArtworkHeight = 0;
      if (context)
      {
        auto bytes = nam_library::ReadCaptureArtwork(*mLibrary, *file);
        if (!bytes.empty())
        {
          mArtworkImage = nvgCreateImageMem(context, 0, bytes.data(), static_cast<int>(bytes.size()));
          if (mArtworkImage) nvgImageSize(context, mArtworkImage, &mArtworkWidth, &mArtworkHeight);
        }
      }
      const auto kind = file->kind == nam_library::FileKind::NAM ? nam_library::GearName(file->gear)
        : file->kind == nam_library::FileKind::IR ? "Impulse response" : file->kind == nam_library::FileKind::Module ? "Module" : "Rig preset";
      struct Row { std::string label, key; std::vector<std::string> values; bool secondary = false; };
      std::vector<Row> rows{{"Type", file->kind == nam_library::FileKind::NAM ? "gear" : "", {kind}}};
      size_t primaryRows = rows.size();
      const auto useful = [](const std::string& value) {
        const auto lower = nam_library::SearchText(value);
        return !value.empty() && lower != "misc" && lower != "unknown" && lower != "t3k-unset" && lower != "t3k-null";
      };
      const auto add = [&](const std::string& key, const std::string& fallback = "") {
        const auto values = useful(fallback) ? std::vector<std::string>{fallback} : nam_library::DetailValues(*file, key);
        if (!values.empty()) rows.push_back({nam_library::HintLabel(key), key, values});
      };
      if (file->kind == nam_library::FileKind::Module)
      {
        rows.push_back({"Sound", "", {file->name}});
        rows.push_back({"Controls", "", {ModuleParameters(static_cast<SlotEffect>(file->module))}});
        primaryRows = rows.size();
      }
      else
      {
        add("vendor", file->maker); add("model", file->model);
        for (const auto& key : {"gain", "channel", "speaker", "mic/cab"}) add(key);
        if (!file->modeledBy.empty()) rows.push_back({"Modeled by", "creator", {file->modeledBy}});
        else add("creator");
        primaryRows = rows.size();
        for (const auto& key : {"eq", "chain", "settings", "collection", "platform", "category"}) add(key);
        // Type already describes the format when NAM metadata agrees.
        if (file->gear != nam_library::Gear::AmpCab && file->gear != nam_library::Gear::AmpHead) add("format");
        if (useful(file->name)) rows.push_back({"Name", "", {file->name}, true});
        rows.push_back({"Folders", "path", nam_library::ContentFolders(*mLibrary, *file)});
      }

      mDetailsLines.clear();
      const auto appendRow = [&](const Row& row) {
        DetailLine line{row.label, {}, row.secondary, true};
        float x = kDetailsValueL;
        for (const auto& rawValue : row.values)
        {
          auto value = rawValue;
          if (row.key == "path" && !file->source.empty())
          {
            const auto folder = std::filesystem::u8path(rawValue);
            if (nam_library::Within(folder, file->source))
            {
              const auto relative = folder.lexically_relative(file->source);
              value = nam_library::PathText(relative == "." ? file->source.filename() : relative);
            }
          }
          IRECT measured;
          g.MeasureText(valueStyle, value.c_str(), measured);
          if (!line.runs.empty() && ((row.key == "model" || row.key == "path") || x + measured.W() > right))
          { mDetailsLines.push_back(line); line = {"", {}, row.secondary, false}; x = kDetailsValueL; }
          const auto target = row.key == "path" ? nam_library::ContentCopyInFolder(*mLibrary, *file, std::filesystem::u8path(rawValue)) : std::filesystem::path{};
          const auto query = row.secondary || row.key.empty() || row.key == "path" ? "" : nam_library::DetailQuery(row.key, rawValue);
          for (size_t start = 0; start < value.size();)
          {
            size_t end = start, space = std::string::npos;
            while (end < value.size() && value[end] != '\n')
            {
              size_t next = end + 1;
              while (next < value.size() && (static_cast<unsigned char>(value[next]) & 0xc0) == 0x80) ++next;
              g.MeasureText(valueStyle, value.substr(start, next - start).c_str(), measured);
              if (measured.W() > right - x && end > start) break;
              if (value[end] == ' ') space = end;
              end = next;
            }
            if (end < value.size() && value[end] != '\n' && space != std::string::npos && space > start) end = space;
            const auto part = value.substr(start, end - start);
            g.MeasureText(valueStyle, part.c_str(), measured);
            line.runs.push_back({part, query, x, measured.W(), target});
            start = end;
            if (start < value.size() && (value[start] == '\n' || value[start] == ' ')) ++start;
            if (start < value.size())
            { mDetailsLines.push_back(line); line = {"", {}, row.secondary, false}; x = kDetailsValueL; }
            else x += measured.W() + 10;
          }
        }
        if (!line.runs.empty()) mDetailsLines.push_back(line);
      };
      // Artwork identifies the file at a glance, so it leads everything below the heading.
      if (mArtworkWidth > 0 && mArtworkHeight > 0 && right > kDetailsTextL)
      {
        const auto scale = std::min((right - kDetailsTextL) / mArtworkWidth, 124.f / mArtworkHeight);
        mDetailsLines.push_back({"", {}, false, false, static_cast<int>(std::ceil(scale * mArtworkHeight)) + 8, DetailVisual::Artwork});
      }
      for (size_t i = 0; i < primaryRows; ++i) appendRow(rows[i]);
      if (mCaptureProfile)
      {
        const auto height = CaptureProfileHeight(*mCaptureProfile, mCaptureCharacter);
        if (height > 0) mDetailsLines.push_back({"", {}, false, false, height, DetailVisual::Profile});
      }
      else if (mIRProfile)
        mDetailsLines.push_back({"", {}, false, false, IRProfileHeight(*mIRProfile), DetailVisual::Profile});
      else if (const auto* pt = FindToneMapPointForPath(file->path))
      {
        char summary[160]{};
        if (pt->kind == nam_library::FileKind::IR)
        {
          const char* tone = pt->ir.tiltDb >= 2.5 ? "Bright" : pt->ir.tiltDb <= -2.5 ? "Dark" : "Balanced";
          const char* len = pt->ir.decayMs >= 250. ? "Long" : pt->ir.decayMs >= 45. ? "Medium" : "Short";
          std::snprintf(summary, sizeof(summary), "%s (%+.1f dB)  |  %s (%.0f ms)", tone, pt->ir.tiltDb, len, pt->ir.decayMs);
        }
        else
        {
          const char* tone = pt->nam.tiltDb >= 2.0 ? "Bright" : pt->nam.tiltDb <= -2.0 ? "Dark" : "Balanced";
          const char* gain = pt->nam.gainThd30 >= 25. ? "High gain" : pt->nam.gainThd30 >= 6. ? "Crunch" : "Clean";
          if (pt->nam.hasMeasuredThd)
            std::snprintf(summary, sizeof(summary), "%s (%+.1f dB)  |  %s (%.1f%% THD)", tone, pt->nam.tiltDb, gain, pt->nam.gainThd30);
          else if (pt->nam.hasGain)
            std::snprintf(summary, sizeof(summary), "%s (%+.1f dB)  |  %s (est.)", tone, pt->nam.tiltDb, gain);
          else
            std::snprintf(summary, sizeof(summary), "%s (%+.1f dB)", tone, pt->nam.tiltDb);
        }
        appendRow({"Tone map", "", {summary}, false});
      }
      mDetailsStarKey = nam_library::StarKey(*file, mFavoritesFolder);
      mDetailsItemTags = mDetailsStarKey.empty() ? std::vector<std::string>{} : PLUG()->GetItemTags(mDetailsStarKey);
      if (!mDetailsStarKey.empty())
      {
        const int tagRows = MeasureTagRows(g, mDetailsItemTags, right);
        mDetailsLines.push_back({"Tags", {}, false, true, std::max(24, tagRows * 22 + 4), DetailVisual::Tags});
      }
      for (size_t i = primaryRows; i < rows.size(); ++i) appendRow(rows[i]);
      mDetailsContentHeight = 0;
      for (const auto& line : mDetailsLines) mDetailsContentHeight += line.height;
      mDetailsCachePath = file->path;
      mDetailsBuiltGeneration = mDetailsCacheGeneration;
      mDetailsCacheKind = file->kind;
      mDetailsCacheRight = right;
      mDetailsCacheValid = true;
    }
    FittedText(g, Text(16.f, accent), mDetailsHeadingText, mDetailsHeading->GetRECT());
    const float top = kListTop + 6;
    const int visible = std::max(1, static_cast<int>(bottom - top));
    const int contentHeight = mDetailsContentHeight;
    mDetailsVisible = visible;
    mDetailsMaximum = std::max(0, contentHeight - visible);
    if (mDetailsPath != file->path) { mDetailsPath = file->path; mDetailsScroll = 0; }
    mDetailsScroll = std::clamp(mDetailsScroll, 0, mDetailsMaximum);
    g.PathClipRegion(IRECT(kDetailsL + 8, top, right + 1, bottom));
    float y = top - mDetailsScroll;
    for (const auto& line : mDetailsLines)
    {
      if (y + line.height > top && y < bottom)
      {
        if (line.visual == DetailVisual::Artwork)
        {
          const auto scale = std::min((right - kDetailsTextL) / mArtworkWidth, 124.f / mArtworkHeight);
          const float width = scale * mArtworkWidth, height = scale * mArtworkHeight;
          const float x = kDetailsTextL + .5f * (right - kDetailsTextL - width);
          nvgSave(context);
          nvgBeginPath(context);
          nvgRect(context, x, y, width, height);
          nvgFillPaint(context, nvgImagePattern(context, x, y, width, height, 0.f, mArtworkImage, 1.f));
          nvgFill(context);
          nvgRestore(context);
          y += line.height;
          continue;
        }
        if (line.visual == DetailVisual::Profile)
        {
          if (mIRProfile) DrawIRProfile(g, *mIRProfile, y, right);
          else DrawCaptureProfile(g, *mCaptureProfile, mCaptureCharacter, y, right);
          y += line.height;
          continue;
        }
        if (line.visual == DetailVisual::Tags)
        {
          if (line.separator) g.DrawLine(border.WithOpacity(.35f), kDetailsTextL, y - 4, right, y - 4);
          g.DrawText(labelStyle, line.label.c_str(), IRECT(kDetailsTextL, y + 2.f, kDetailsL + 78, y + line.height));
          DrawDetailTags(g, mDetailsItemTags, y, top, bottom, right);
          y += line.height;
          continue;
        }
        if (line.separator) g.DrawLine(border.WithOpacity(.35f), kDetailsTextL, y - 4, right, y - 4);
        g.DrawText(labelStyle, line.label.c_str(), IRECT(kDetailsTextL, y, kDetailsL + 78, y + line.height));
        for (const auto& run : line.runs)
        {
          const auto style = line.secondary ? Text(12.f, muted).WithVAlign(EVAlign::Top)
            : Text(13.f, run.query.empty() && run.file.empty() ? text : accent).WithVAlign(EVAlign::Top);
          g.DrawText(style, run.value.c_str(), IRECT(run.x, y, right, y + line.height));
          if (!run.query.empty() || !run.file.empty())
          {
            g.DrawLine(accent.WithOpacity(.35f), run.x, y + 15, run.x + run.width, y + 15);
            mDetailLinks.push_back({IRECT(run.x, std::max(top, y), std::min(right, run.x + run.width + 3), std::min(bottom, y + line.height)), run.query, run.file});
          }
        }
      }
      y += line.height;
    }
    g.PathClipRegion();
    Scrollbar(g, scrollX, bottom, mDetailsScroll, contentHeight, visible, top);
  }

  static std::string ModuleParameters(SlotEffect effect)
  {
    std::string result;
    switch (effect)
    {
      case SlotEffect::NoiseGate: result = "Threshold, Release, Reduction"; break;
      case SlotEffect::SmoothComp: case SlotEffect::PunchComp: case SlotEffect::OptoComp: result = "Threshold, Release, Makeup"; break;
      case SlotEffect::ToneEQ: result = "Bass, Mid, Treble"; break;
      case SlotEffect::CutEQ: result = "Low cut, High cut, Presence"; break;
      default: break;
    }
    for (int p = 0; p < kUtilityControls; ++p)
      if (effect_presentation::Visible(effect, p))
      {
        if (!result.empty()) result += ", ";
        result += effect_presentation::Label(effect, p);
      }
    return result;
  }
  void Scrollbar(IGraphics& g, float x, float bottom, int offset, int count, int visible, float top = kListTop)
  {
    if (count <= visible) return;
    g.FillRect(grid_ui::border.WithOpacity(.3f), IRECT(x, top, x + 7, bottom));
    const float height = std::max(24.f, (bottom - top) * visible / count);
    const float y = top + ((bottom - top) - height) * offset / (count - visible);
    g.FillRoundRect(grid_ui::muted.WithOpacity(.6f), IRECT(x, y, x + 7, y + height), 3);
  }
  void DragScroll(float y)
  {
    if (mDrag == 3)
    {
      const float top = kListTop + 6, bottom = FooterTop() - (mStatus.empty() ? 6.f : 48.f);
      const float thumb = std::max(24.f, (bottom - top) * mDetailsVisible / std::max(1, mDetailsVisible + mDetailsMaximum));
      mDetailsScroll = static_cast<int>(std::clamp((y - top - thumb * .5f) / std::max(1.f, bottom - top - thumb), 0.f, 1.f) * mDetailsMaximum);
      SetDirty(false); return;
    }
    auto& offset = mDrag == 1 ? View().folderScroll : View().scroll;
    const int maximum = std::max(0, static_cast<int>(mDrag == 1 ? mFolders.size() : mResults.size()) - (mDrag == 1 ? FolderRows() : Rows()));
    const float bottom = mDrag == 1 ? FolderBottom() : ListBottom();
    offset = static_cast<int>(std::clamp((y - kListTop) / (bottom - kListTop), 0.f, 1.f) * maximum);
    if (mDrag == 2) SyncResultHints();
    SetDirty(false);
  }
  // --- Inline Row Previews (EQ Sparkline + Side-by-Side Gain Numbers), Filter Chips & Custom Tags ---
  struct RowPreview
  {
    static constexpr size_t kCurveBins = 16;
    bool hasCurve = false;
    std::array<float, kCurveBins> curveNorm{}; // [0..1]
    std::array<double, 3> thdLevels{-1., -1., -1.}; // -42, -30, -12 dBFS THD %
    double decayMs = -1.;
  };
  struct FilterChip { IRECT bounds; std::string label, token; bool active = false; };

  static std::string FormatThd(double thd)
  {
    if (!(thd >= 0.) || !std::isfinite(thd)) return "-";
    char buf[16]{};
    if (thd < 1.) std::snprintf(buf, sizeof(buf), "%.1f%%", thd);
    else if (thd < 10.) std::snprintf(buf, sizeof(buf), "%.1f%%", thd);
    else std::snprintf(buf, sizeof(buf), "%.0f%%", std::min(thd, 999.));
    return buf;
  }
  static std::string FormatDecay(double ms)
  {
    if (!(ms >= 0.) || !std::isfinite(ms)) return "";
    if (ms < 1.) return "<1ms";
    char buf[16]{};
    if (ms >= 1000.) std::snprintf(buf, sizeof(buf), "%.1fs", ms * 0.001);
    else std::snprintf(buf, sizeof(buf), "%.0fms", ms);
    return buf;
  }
  static bool ResampleSparkline(const std::vector<nam_library::CaptureProfilePoint>& curve,
                                double loHz, double hiHz,
                                std::array<float, RowPreview::kCurveBins>& out)
  {
    std::vector<std::pair<double, double>> pts;
    pts.reserve(curve.size());
    for (const auto& p : curve)
      if (p.gainDb && std::isfinite(*p.gainDb) && p.input > 1.)
        pts.emplace_back(std::log(p.input), *p.gainDb);
    if (pts.size() < 4) return false;
    std::sort(pts.begin(), pts.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    const double logLo = std::log(loHz), logHi = std::log(hiHz);
    std::array<double, RowPreview::kCurveBins> raw{};
    double mean = 0.;
    for (size_t i = 0; i < RowPreview::kCurveBins; ++i)
    {
      const double target = logLo + (static_cast<double>(i) / static_cast<double>(RowPreview::kCurveBins - 1)) * (logHi - logLo);
      auto it = std::lower_bound(pts.begin(), pts.end(), target, [](const auto& p, double v) { return p.first < v; });
      double val = 0.;
      if (it == pts.begin()) val = it->second;
      else if (it == pts.end()) val = pts.back().second;
      else
      {
        const auto prev = std::prev(it);
        const double f = std::clamp((target - prev->first) / std::max(1e-9, it->first - prev->first), 0., 1.);
        val = prev->second + f * (it->second - prev->second);
      }
      raw[i] = val;
      mean += val;
    }
    mean /= static_cast<double>(RowPreview::kCurveBins);
    double maxDev = 6.;
    for (double v : raw) maxDev = std::max(maxDev, std::abs(v - mean));
    maxDev = std::min(maxDev, 24.);
    for (size_t i = 0; i < RowPreview::kCurveBins; ++i)
      out[i] = static_cast<float>(std::clamp(0.5 + ((raw[i] - mean) / (2. * maxDev)), 0.04, 0.96));
    return true;
  }
  static std::optional<RowPreview> BuildNamRowPreview(const nam_library::CaptureProfile& prof)
  {
    RowPreview prev;
    const auto& curve = !prof.response[0].empty() ? prof.response[0] : prof.response[1];
    if (!curve.empty()) prev.hasCurve = ResampleSparkline(curve, 60., 8000., prev.curveNorm);
    if (const auto ch = nam_library::DeriveCharacter(prof))
    {
      for (size_t i = 0; i < 3; ++i)
        if (ch->thdPercent[i] && std::isfinite(*ch->thdPercent[i]))
          prev.thdLevels[i] = std::max(0., *ch->thdPercent[i]);
    }
    const bool hasThd = prev.thdLevels[0] >= 0. || prev.thdLevels[1] >= 0. || prev.thdLevels[2] >= 0.;
    if (!prev.hasCurve && !hasThd) return std::nullopt;
    return prev;
  }
  static std::optional<RowPreview> BuildIrRowPreview(const nam_library::IRProfile& prof)
  {
    RowPreview prev;
    if (!prof.response[0].empty()) prev.hasCurve = ResampleSparkline(prof.response[0], 60., 10000., prev.curveNorm);
    if (std::isfinite(prof.energy95Time) && prof.energy95Time >= 0.)
      prev.decayMs = prof.energy95Time * 1000.;
    else if (std::isfinite(prof.duration) && prof.duration > 0.)
      prev.decayMs = prof.duration * 1000.;
    if (!prev.hasCurve && !(prev.decayMs >= 0.)) return std::nullopt;
    return prev;
  }
  // Optionally reads tone-map-cache.json (if created by Tone Map) so cached rows show sparklines & gain numbers immediately.
  void LoadToneMapRowCache()
  {
    mToneMapRowCacheNam.clear();
    mToneMapRowCacheIr.clear();
    const auto cacheFolder = user_paths::CacheFolder();
    if (cacheFolder.empty()) return;
    const auto file = cacheFolder / "tone-map-cache.json";
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file, ec)) return;
    const auto bytes = std::filesystem::file_size(file, ec);
    if (ec || bytes == 0 || bytes > 32u * 1024u * 1024u) return;
    std::ifstream in(file, std::ios::binary);
    if (!in) return;
    std::string raw(static_cast<size_t>(bytes), '\0');
    if (!in.read(raw.data(), static_cast<std::streamsize>(bytes))) return;
    nlohmann::json doc;
    try
    {
      doc = nlohmann::json::parse(raw, [](int depth, nlohmann::json::parse_event_t, nlohmann::json&) {
        return depth <= 32;
      });
    }
    catch (...) { return; }
    if (!doc.is_object()) return;
    auto readBands = [](const nlohmann::json& o, std::array<float, RowPreview::kCurveBins>& out) {
      auto it = o.find("b");
      if (it == o.end() || !it->is_array() || it->size() < 4 || it->size() > 64) return false;
      const size_t n = it->size();
      std::vector<double> vals(n);
      double maxDev = 6.;
      for (size_t i = 0; i < n; ++i)
      {
        if (!(*it)[i].is_number()) return false;
        vals[i] = (*it)[i].get<double>();
        if (!std::isfinite(vals[i])) return false;
        maxDev = std::max(maxDev, std::abs(vals[i]));
      }
      maxDev = std::min(maxDev, 24.);
      for (size_t i = 0; i < RowPreview::kCurveBins; ++i)
      {
        const double pos = static_cast<double>(i) * static_cast<double>(n - 1) / static_cast<double>(RowPreview::kCurveBins - 1);
        const size_t a = static_cast<size_t>(pos), b = std::min(n - 1, a + 1);
        const double v = vals[a] + (pos - static_cast<double>(a)) * (vals[b] - vals[a]);
        out[i] = static_cast<float>(std::clamp(0.5 + v / (2. * maxDev), 0.04, 0.96));
      }
      return true;
    };
    if (auto nam = doc.find("NAM"); nam != doc.end() && nam->is_object())
    {
      for (auto it = nam->begin(); it != nam->end(); ++it)
      {
        if (!it.value().is_object()) continue;
        RowPreview p;
        p.hasCurve = readBands(it.value(), p.curveNorm);
        if (auto tl = it.value().find("tl"); tl != it.value().end() && tl->is_array() && tl->size() == 3)
          for (size_t i = 0; i < 3; ++i)
            if ((*tl)[i].is_number() && std::isfinite((*tl)[i].get<double>())) p.thdLevels[i] = (*tl)[i].get<double>();
        if (p.hasCurve || p.thdLevels[0] >= 0. || p.thdLevels[1] >= 0. || p.thdLevels[2] >= 0.)
          mToneMapRowCacheNam.emplace(it.key(), p);
      }
    }
    if (auto ir = doc.find("IR"); ir != doc.end() && ir->is_object())
    {
      for (auto it = ir->begin(); it != ir->end(); ++it)
      {
        if (!it.value().is_object()) continue;
        RowPreview p;
        p.hasCurve = readBands(it.value(), p.curveNorm);
        if (auto dm = it.value().find("dm"); dm != it.value().end() && dm->is_number() && std::isfinite(dm->get<double>()))
          p.decayMs = dm->get<double>();
        if (p.hasCurve || p.decayMs > 0.)
          mToneMapRowCacheIr.emplace(it.key(), p);
      }
    }
  }
  const RowPreview* LookupRowPreview(const nam_library::Capture& file) const
  {
    const auto key = nam_library::PathText(file.path);
    if (auto it = mRowPreviews.find(key); it != mRowPreviews.end())
      return it->second ? &*it->second : nullptr;
    if (!file.hash.empty())
    {
      if (file.kind == nam_library::FileKind::NAM)
      {
        if (auto it = mToneMapRowCacheNam.find(file.hash); it != mToneMapRowCacheNam.end()) return &it->second;
      }
      else if (file.kind == nam_library::FileKind::IR)
      {
        if (auto it = mToneMapRowCacheIr.find(file.hash); it != mToneMapRowCacheIr.end()) return &it->second;
      }
    }
    return nullptr;
  }
  void LoadVisibleRowPreviews()
  {
    if (!mLibrary || (mKind != nam_library::FileKind::NAM && mKind != nam_library::FileKind::IR)) return;
    int budget = 6;
    bool updated = false;
    const int scroll = View().scroll, rows = Rows();
    for (int row = 0; row < rows && scroll + row < static_cast<int>(mResults.size()) && budget > 0; ++row)
    {
      const auto& file = mLibrary->captures[mResults[scroll + row]];
      const auto key = nam_library::PathText(file.path);
      if (mRowPreviews.count(key)) continue;
      --budget;
      std::optional<RowPreview> prev;
      if (file.kind == nam_library::FileKind::NAM)
      {
        if (const auto prof = nam_library::ReadCaptureProfile(*mLibrary, file))
          prev = BuildNamRowPreview(*prof);
        if (!prev)
        {
          if (const auto feat = nam_library::SharedToneCache::Instance().LookupNam(file.hash, key))
            if (const auto built = nam_library::BuildCaptureProfile(*feat)) prev = BuildNamRowPreview(*built);
        }
        if (!prev && !file.hash.empty())
          if (auto it = mToneMapRowCacheNam.find(file.hash); it != mToneMapRowCacheNam.end()) prev = it->second;
      }
      else if (file.kind == nam_library::FileKind::IR)
      {
        if (const auto prof = nam_library::ReadIRProfile(*mLibrary, file))
          prev = BuildIrRowPreview(*prof);
        if (!prev)
        {
          if (const auto feat = nam_library::SharedToneCache::Instance().LookupIr(file.hash, key))
            if (const auto built = nam_library::BuildIrProfile(*feat)) prev = BuildIrRowPreview(*built);
        }
        if (!prev && !file.hash.empty())
          if (auto it = mToneMapRowCacheIr.find(file.hash); it != mToneMapRowCacheIr.end()) prev = it->second;
      }
      if (prev) updated = true;
      mRowPreviews.emplace(key, std::move(prev));
    }
    if (updated) { SyncResultHints(); SetDirty(false); }
  }
  static IColor GainColorForThd(double thd)
  {
    using namespace grid_ui;
    if (!(thd >= 0.)) return muted.WithOpacity(.45f);
    if (thd < 3.) return tuneColor.WithOpacity(.9f);
    if (thd < 18.) return ampColor.WithOpacity(.95f);
    return boostColor.WithOpacity(.95f);
  }
  // Draws inline EQ sparkline + independent horizontal side-by-side gain numbers (NAM) or decay (IR)
  // in fixed columns so partially profiled rows keep aligned sparklines.
  float DrawRowPreview(IGraphics& g, nam_library::FileKind kind, const RowPreview& prev, float y, float rowH) const
  {
    using namespace grid_ui;
    const float padY = std::min(4.f, rowH * .15f);
    if (kind == nam_library::FileKind::IR)
    {
      const float decayL = kNameR - 46.f;
      if (prev.decayMs >= 0.)
      {
        const auto textStr = FormatDecay(prev.decayMs);
        g.DrawText(Text(11.f, reverbColor.WithOpacity(.9f), EAlign::Far), textStr.c_str(),
                   IRECT(decayL, y, kNameR, y + rowH));
      }
      const IRECT box(decayL - 6.f - 58.f, y + padY, decayL - 6.f, y + rowH - padY);
      if (prev.hasCurve) DrawSparkline(g, box, prev.curveNorm, cabColor);
      return box.L - 8.f;
    }
    // NAM: fixed 3-cell horizontal gain/THD readout (-42, -30, -12 dBFS) + fixed sparkline column.
    constexpr float kCellW = 33.f, kCellGap = 3.f;
    const float baseL = kNameR - (3.f * kCellW + 2.f * kCellGap);
    for (int i = 0; i < 3; ++i)
    {
      const float cellL = baseL + i * (kCellW + kCellGap);
      const auto label = FormatThd(prev.thdLevels[static_cast<size_t>(i)]);
      g.DrawText(Text(11.f, GainColorForThd(prev.thdLevels[static_cast<size_t>(i)]), EAlign::Far),
                 label.c_str(), IRECT(cellL, y, cellL + kCellW, y + rowH));
    }
    const IRECT box(baseL - 8.f - 56.f, y + padY, baseL - 8.f, y + rowH - padY);
    if (prev.hasCurve) DrawSparkline(g, box, prev.curveNorm, tuneColor);
    return box.L - 8.f;
  }
  static void DrawSparkline(IGraphics& g, const IRECT& box, const std::array<float, RowPreview::kCurveBins>& norm, IColor color)
  {
    using namespace grid_ui;
    g.FillRoundRect(IColor(160, 10, 12, 15), box, 2.f);
    g.DrawLine(border.WithOpacity(.3f), box.L + 1.f, box.MH(), box.R - 1.f, box.MH());
    g.PathClear();
    const float w = std::max(1.f, box.W() - 4.f), h = std::max(1.f, box.H() - 3.f);
    for (size_t i = 0; i < norm.size(); ++i)
    {
      const float px = box.L + 2.f + w * static_cast<float>(i) / static_cast<float>(norm.size() - 1);
      const float py = box.B - 1.5f - h * norm[i];
      if (i == 0) g.PathMoveTo(px, py);
      else g.PathLineTo(px, py);
    }
    g.PathStroke(color.WithOpacity(.9f), 1.35f);
  }
  // Tokenizes the original UTF-8 query preserving exact byte spans so chip toggling never
  // corrupts multi-byte UTF-8 characters or alters text inside quoted phrases.
  struct QuerySpan { size_t start, end; std::string folded; };
  static std::vector<QuerySpan> SplitQuerySpans(const std::string& q)
  {
    std::vector<QuerySpan> spans;
    for (size_t i = 0; i < q.size();)
    {
      while (i < q.size() && std::isspace(static_cast<unsigned char>(q[i]))) ++i;
      if (i >= q.size()) break;
      const size_t start = i;
      bool quoted = false;
      while (i < q.size())
      {
        const char c = q[i++];
        if (c == '\\' && i < q.size() && (q[i] == '"' || q[i] == '\\')) { ++i; continue; }
        if (c == '"') { quoted = !quoted; continue; }
        if (!quoted && std::isspace(static_cast<unsigned char>(c))) { --i; break; }
      }
      spans.push_back({start, i, nam_library::SearchText(q.substr(start, i - start))});
    }
    return spans;
  }
  bool QueryHasToken(const std::string& query, const std::string& token) const
  {
    const auto want = nam_library::SearchText(token);
    if (want.empty()) return false;
    for (const auto& sp : SplitQuerySpans(query))
      if (sp.folded == want) return true;
    return false;
  }
  void ToggleQueryToken(const std::string& token)
  {
    std::string q = View().query;
    const auto want = nam_library::SearchText(token);
    const auto spans = SplitQuerySpans(q);
    bool removed = false;
    for (const auto& sp : spans)
    {
      if (sp.folded != want) continue;
      size_t end = sp.end;
      while (end < q.size() && std::isspace(static_cast<unsigned char>(q[end]))) ++end;
      q.erase(sp.start, end - sp.start);
      while (!q.empty() && std::isspace(static_cast<unsigned char>(q.back()))) q.pop_back();
      removed = true;
      break;
    }
    if (!removed)
    {
      if (!q.empty() && !std::isspace(static_cast<unsigned char>(q.back()))) q += ' ';
      q += token;
    }
    View().query = nam_library::BoundedQuery(std::move(q));
    View().selected.clear();
    View().scroll = 0;
    mSearch->SetQuery(View().query);
    Rebuild();
  }
  std::vector<std::string> ComputeTopCustomTags(size_t limit) const
  {
    std::map<std::string, size_t> freq;
    for (const auto& [key, tags] : mLibraryTagsSnapshot)
      for (const auto& t : tags) ++freq[t];
    std::vector<std::pair<std::string, size_t>> ordered(freq.begin(), freq.end());
    std::sort(ordered.begin(), ordered.end(), [](const auto& a, const auto& b) {
      return a.second != b.second ? a.second > b.second : a.first < b.first;
    });
    std::vector<std::string> out;
    for (size_t i = 0; i < std::min(limit, ordered.size()); ++i) out.push_back(ordered[i].first);
    return out;
  }
  void DrawFilterChips(IGraphics& g)
  {
    using namespace grid_ui;
    mFilterChips.clear();
    const float maxR = HasSources() ? (kDetailsR - 120.f) : kDetailsR;
    const float top = kSearchTop + 3.f, bottom = kSearchBottom - 3.f;
    std::vector<std::pair<std::string, std::string>> defs;
    if (mKind == nam_library::FileKind::NAM)
    {
      defs = {
        {"Clean", "gain:clean"}, {"Crunch", "gain:crunch"}, {"High Gain", "gain:\"high gain\""},
        {"Amp+Cab", "gear:\"amp + cab\""}, {"Head", "gear:\"amp head\""}, {"Pedal", "gear:pedal"},
        {"Bright", "eq:bright"}, {"Warm", "eq:warm"}
      };
    }
    else if (mKind == nam_library::FileKind::IR)
    {
      defs = {
        {"Cab", "category:cabinet"}, {"Hall", "category:hall"}, {"Room", "category:room"},
        {"Plate", "category:plate"}, {"Spring", "category:spring"}, {"Stereo", "format:stereo"}
      };
    }
    const size_t maxTags = mKind == nam_library::FileKind::NAM || mKind == nam_library::FileKind::IR ? 3 : 6;
    for (size_t i = 0; i < std::min(maxTags, mCachedTopTags.size()); ++i)
      defs.emplace_back("#" + mCachedTopTags[i], "#" + mCachedTopTags[i]);

    float x = kChipLeft;
    for (const auto& [label, token] : defs)
    {
      IRECT m;
      g.MeasureText(Text(11.5f), label.c_str(), m);
      const float w = std::ceil(m.W()) + 14.f;
      if (x + w > maxR) break;
      const IRECT r(x, top, x + w, bottom);
      const bool active = QueryHasToken(View().query, token);
      const bool isTag = !label.empty() && label[0] == '#';
      const IColor col = isTag ? tuneColor : accent;
      g.FillRoundRect(active ? col.WithOpacity(.18f) : surface, r, 3.f);
      g.DrawRoundRect(active ? col : border.WithOpacity(.75f), r, 3.f);
      g.DrawText(Text(11.5f, active ? col : text, EAlign::Center), label.c_str(), r);
      mFilterChips.push_back({r, label, token, active});
      x = r.R + 4.f;
    }
  }
  int MeasureTagRows(IGraphics& g, const std::vector<std::string>& tags, float right) const
  {
    using namespace grid_ui;
    int rows = 1;
    float x = kDetailsValueL;
    for (const auto& t : tags)
    {
      IRECT m;
      g.MeasureText(Text(11.5f), ("#" + t).c_str(), m);
      const float w = std::ceil(m.W()) + 22.f;
      if (x > kDetailsValueL && x + w > right) { ++rows; x = kDetailsValueL; }
      x += w + 4.f;
    }
    if (x > kDetailsValueL && x + 46.f > right) ++rows;
    return rows;
  }
  void DrawDetailTags(IGraphics& g, const std::vector<std::string>& tags, float y, float clipTop, float clipBottom, float right)
  {
    using namespace grid_ui;
    float x = kDetailsValueL, rowY = y + 1.f;
    constexpr float kPillH = 19.f;
    for (const auto& t : tags)
    {
      const std::string label = "#" + t;
      IRECT m;
      g.MeasureText(Text(11.5f), label.c_str(), m);
      const float textW = std::ceil(m.W());
      const float w = textW + 22.f;
      if (x > kDetailsValueL && x + w > right) { rowY += 22.f; x = kDetailsValueL; }
      const IRECT pill(x, rowY, std::min(right, x + w), rowY + kPillH);
      g.FillRoundRect(tuneColor.WithOpacity(.15f), pill, 3.f);
      g.DrawRoundRect(tuneColor.WithOpacity(.65f), pill, 3.f);
      FittedText(g, Text(11.5f, tuneColor), label, IRECT(pill.L + 5.f, pill.T, pill.R - 14.f, pill.B));
      const IRECT xBtn(pill.R - 14.f, pill.T, pill.R, pill.B);
      g.DrawText(Text(11.f, muted, EAlign::Center), "x", xBtn);
      if (pill.B > clipTop && pill.T < clipBottom)
      {
        mDetailLinks.push_back({IRECT(pill.L, std::max(clipTop, pill.T), xBtn.L, std::min(clipBottom, pill.B)), "#" + t, {}, {}, false});
        mDetailLinks.push_back({IRECT(xBtn.L, std::max(clipTop, pill.T), xBtn.R, std::min(clipBottom, pill.B)), {}, {}, t, false});
      }
      x = pill.R + 4.f;
    }
    if (tags.size() < nam_library::kMaxTagsPerItem)
    {
      constexpr float addW = 46.f;
      if (x > kDetailsValueL && x + addW > right) { rowY += 22.f; x = kDetailsValueL; }
      const IRECT addBtn(x, rowY, std::min(right, x + addW), rowY + kPillH);
      g.FillRoundRect(surface, addBtn, 3.f);
      g.DrawRoundRect(border.WithOpacity(.85f), addBtn, 3.f);
      g.DrawText(Text(11.5f, muted, EAlign::Center), "+ Tag", addBtn);
      if (addBtn.B > clipTop && addBtn.T < clipBottom)
        mDetailLinks.push_back({IRECT(addBtn.L, std::max(clipTop, addBtn.T), addBtn.R, std::min(clipBottom, addBtn.B)), {}, {}, {}, true});
    }
  }
  // --- 2D Tone Map & Find Similar ---
  static constexpr float kMapToolbarTop = kListTop + 2.f;
  static constexpr float kMapToolbarBottom = kListTop + 26.f;
  static constexpr float kMapPad = 18.f;
  enum class MapDragMode { None, Scrub, Pan };
  enum MapAction { kMapActGear = 1, kMapActClearFolder, kMapActCycleView, kMapActToggleSimilar, kMapActSimPrev, kMapActSimNext, kMapActResetZoom, kMapActAnalyze, kMapActClearFilters };
  struct MapButton { IRECT bounds; int action; int param; };

  IRECT MapCanvasRect() const
  {
    return IRECT(kFolderL + 8.f, kMapToolbarBottom + 4.f, kListR - 8.f, ListBottom() - 8.f);
  }
  float MapToScreenX(float nx) const
  {
    const auto c = MapCanvasRect();
    const float w = std::max(1.f, c.W() - 2.f * kMapPad);
    return c.L + kMapPad + (nx - mMapPanX) * mMapZoom * w;
  }
  float MapToScreenY(float ny) const
  {
    const auto c = MapCanvasRect();
    const float h = std::max(1.f, c.H() - 2.f * kMapPad);
    return c.T + kMapPad + (ny - mMapPanY) * mMapZoom * h;
  }
  float ScreenToMapX(float sx) const
  {
    const auto c = MapCanvasRect();
    const float w = std::max(1.f, c.W() - 2.f * kMapPad);
    return mMapPanX + (sx - (c.L + kMapPad)) / (w * mMapZoom);
  }
  float ScreenToMapY(float sy) const
  {
    const auto c = MapCanvasRect();
    const float h = std::max(1.f, c.H() - 2.f * kMapPad);
    return mMapPanY + (sy - (c.T + kMapPad)) / (h * mMapZoom);
  }
  void ClampMapPan()
  {
    mMapZoom = std::clamp(mMapZoom, 1.f, 16.f);
    const float maxPan = std::max(0.f, 1.f - 1.f / mMapZoom);
    mMapPanX = std::clamp(mMapPanX, 0.f, maxPan);
    mMapPanY = std::clamp(mMapPanY, 0.f, maxPan);
  }
  bool HasValidToneMap() const
  {
    return mToneMap && mToneMap->kind == mKind && mToneMap->sourceLibrary.get() == mLibrary.get()
        && mMapCoords.size() == mToneMap->points.size();
  }
  void InvalidateToneMap()
  {
    mToneMap.reset();
    mMapCoords.clear();
    mMapActiveMask.clear();
    mMapEffectiveMask.clear();
    mMapEligibleOrder.clear();
    mMapActiveCount = 0;
    mMapSelectedIdx = nam_library::kToneMapNoPoint;
    mMapHoveredIdx = nam_library::kToneMapNoPoint;
    mMapLoadedIdx = nam_library::kToneMapNoPoint;
    mMapSimilarAnchor = nam_library::kToneMapNoPoint;
    mMapSimilarOrder.clear();
    mMapSimilarRank.clear();
    mMapLayerDirty = true;
  }
  void ResetMapView()
  {
    mMapZoom = 1.f; mMapPanX = 0.f; mMapPanY = 0.f;
    mMapLayerDirty = true;
  }
  void ZoomToneMapAt(float sx, float sy, float factor)
  {
    const float mx = ScreenToMapX(sx), my = ScreenToMapY(sy);
    const float oldZoom = mMapZoom;
    mMapZoom = std::clamp(mMapZoom * factor, 1.f, 16.f);
    if (std::abs(mMapZoom - oldZoom) < 1e-4f) return;
    const auto c = MapCanvasRect();
    const float w = std::max(1.f, c.W() - 2.f * kMapPad);
    const float h = std::max(1.f, c.H() - 2.f * kMapPad);
    mMapPanX = mx - (sx - (c.L + kMapPad)) / (w * mMapZoom);
    mMapPanY = my - (sy - (c.T + kMapPad)) / (h * mMapZoom);
    ClampMapPan();
    mMapLayerDirty = true;
    SetDirty(false);
  }
  void ClearMapSimilar()
  {
    mMapSimilarAnchor = nam_library::kToneMapNoPoint;
    mMapSimilarAnchorPath.clear();
    mMapSimilarOrder.clear();
    mMapSimilarRank.clear();
    mMapLayerDirty = true;
  }
  void RequestToneMap(bool analyzeMissing)
  {
    if (!SupportsMap() || !mLibrary) return;
    mToneMapRequestedLib = mLibrary.get();
    mToneMapRequestedKind = mKind;
    mToneMapRequestId = mToneMapWorker.Request(mLibrary, mKind, analyzeMissing);
    if (mMapRescan) mMapRescan->SetLabelStr("Stop");
  }
  void EnsureToneMapLoaded()
  {
    if (!SupportsMap() || !mLibrary) return;
    if (mToneMapRequestedLib != mLibrary.get() || mToneMapRequestedKind != mKind)
      RequestToneMap(true);
  }
  void PollToneMap()
  {
    const bool running = mToneMapWorker.Running();
    const size_t done = mToneMapWorker.ProgressDone();
    const size_t total = mToneMapWorker.ProgressTotal();
    if (mMapRescan)
    {
      const char* want = running ? "Stop" : "Analyze";
      if (std::string(mMapRescan->GetLabelStr()) != want) { mMapRescan->SetLabelStr(want); mMapRescan->SetDirty(false); }
    }
    if (auto built = mToneMapWorker.TakeResult())
    {
      if (built->kind == mKind && built->generation == mToneMapRequestId
          && built->sourceLibrary.get() == mLibrary.get())
      {
        mToneMap = std::move(built);
        mMapHoveredIdx = nam_library::kToneMapNoPoint;
        RebuildToneMapProjection();
        ++mDetailsCacheGeneration;
        SetDirty(false);
      }
    }
    if (running != mLastToneMapRunning || (running && (done != mLastToneMapDone || total != mLastToneMapTotal)))
    {
      mLastToneMapRunning = running;
      mLastToneMapDone = done;
      mLastToneMapTotal = total;
      SetDirty(false);
    }
  }
  int MapViewIndex() const { return mMapView[mKind == nam_library::FileKind::IR ? 1 : 0]; }
  void CycleMapView()
  {
    int& v = mMapView[mKind == nam_library::FileKind::IR ? 1 : 0];
    v = (v + 1) % nam_library::kToneMapViews;
    RebuildToneMapProjection();
    SetDirty(false);
  }
  void RebuildToneMapProjection()
  {
    mMapCoords.clear();
    mMapLayerDirty = true;
    if (!mToneMap || mToneMap->kind != mKind || mToneMap->sourceLibrary.get() != mLibrary.get())
    {
      InvalidateToneMap();
      return;
    }
    nam_library::ProjectToneMap(*mToneMap, MapViewIndex(), mMapCoords);
    mMapSpatialGrid.Build(mMapCoords, mToneMap->points);
    // Re-resolve Find Similar anchor by path so background insertions never silently switch it.
    mMapSimilarAnchor = nam_library::kToneMapNoPoint;
    if (!mMapSimilarAnchorPath.empty())
    {
      const auto anchorPath = std::filesystem::u8path(mMapSimilarAnchorPath);
      for (size_t i = 0; i < mToneMap->points.size(); ++i)
        if (nam_library::SamePath(std::filesystem::u8path(mToneMap->points[i].pathKey), anchorPath))
        { mMapSimilarAnchor = i; break; }
      if (mMapSimilarAnchor == nam_library::kToneMapNoPoint) ClearMapSimilar();
    }
    RebuildToneMapFilter();
  }
  bool MatchesMapGearPill(const nam_library::ToneMapPoint& pt) const
  {
    if (mMapGearFilter == 0) return true;
    if (pt.kind == nam_library::FileKind::IR)
    {
      const bool isCab = nam_library::detail::IsCabIrCategory(pt.irCategory)
        || (pt.irCategory == "other" && pt.ir.hasDecay && pt.ir.decayMs < 150.);
      const bool isSpace = nam_library::detail::IsSpaceIrCategory(pt.irCategory)
        || (!isCab && pt.ir.hasDecay && pt.ir.decayMs >= 150.);
      if (mMapGearFilter == 1) return isCab;
      if (mMapGearFilter == 2) return isSpace;
      return !isCab && !isSpace;
    }
    switch (mMapGearFilter)
    {
      case 1: return pt.gear == nam_library::Gear::AmpCab;
      case 2: return pt.gear == nam_library::Gear::AmpHead;
      case 3: return pt.gear == nam_library::Gear::Cabinet;
      case 4: return pt.gear == nam_library::Gear::Pedal;
      default: return pt.gear != nam_library::Gear::AmpCab && pt.gear != nam_library::Gear::AmpHead
                   && pt.gear != nam_library::Gear::Cabinet && pt.gear != nam_library::Gear::Pedal;
    }
  }
  void RebuildToneMapFilter()
  {
    mMapLayerDirty = true;
    mMapActiveMask.clear();
    mMapEffectiveMask.clear();
    mMapEligibleOrder.clear();
    mMapActiveCount = 0;
    mMapLoadedIdx = nam_library::kToneMapNoPoint;
    if (!HasValidToneMap()) return;
    std::vector<uint8_t> inResults(mLibrary ? mLibrary->captures.size() : 0, 0);
    for (size_t idx : mResults)
      if (idx < inResults.size()) inResults[idx] = 1;
    mMapActiveMask.assign(mToneMap->points.size(), 0);
    const auto loadedPath = mLoadedSlotPath.empty() ? std::filesystem::path{} : std::filesystem::u8path(mLoadedSlotPath);
    for (size_t i = 0; i < mToneMap->points.size(); ++i)
    {
      const auto& pt = mToneMap->points[i];
      const bool ok = pt.captureIndex < inResults.size() && inResults[pt.captureIndex] && MatchesMapGearPill(pt);
      mMapActiveMask[i] = ok ? 1 : 0;
      if (ok) { ++mMapActiveCount; mMapEligibleOrder.push_back(i); }
      if (mMapLoadedIdx == nam_library::kToneMapNoPoint && !loadedPath.empty()
          && nam_library::SamePath(std::filesystem::u8path(pt.pathKey), loadedPath))
        mMapLoadedIdx = i;
    }
    SyncMapSelectionFromView();
    if (mMapSimilarAnchor != nam_library::kToneMapNoPoint)
      RecomputeMapSimilar(mMapSimilarAnchor);
    else
      mMapEffectiveMask = mMapActiveMask;
  }
  void SyncMapSelectionFromView()
  {
    mMapSelectedIdx = nam_library::kToneMapNoPoint;
    if (!HasValidToneMap() || View().selected.empty()) return;
    const auto target = std::filesystem::u8path(View().selected);
    for (size_t i = 0; i < mToneMap->points.size(); ++i)
      if (nam_library::SamePath(std::filesystem::u8path(mToneMap->points[i].pathKey), target))
      { mMapSelectedIdx = i; break; }
  }
  const nam_library::ToneMapPoint* FindToneMapPointForPath(const std::filesystem::path& path) const
  {
    if (!HasValidToneMap()) return nullptr;
    for (const auto& pt : mToneMap->points)
      if (nam_library::SamePath(std::filesystem::u8path(pt.pathKey), path)) return &pt;
    return nullptr;
  }
  void RecomputeMapSimilar(size_t anchor)
  {
    if (!HasValidToneMap() || anchor >= mToneMap->points.size()) { ClearMapSimilar(); return; }
    mMapSimilarAnchor = anchor;
    mMapSimilarAnchorPath = mToneMap->points[anchor].pathKey;
    mMapSimilarOrder = nam_library::FindSimilarTonePoints(*mToneMap, anchor, mMapActiveMask, 24);
    mMapSimilarRank.assign(mToneMap->points.size(), -1);
    mMapSimilarRank[anchor] = 0;
    for (size_t r = 0; r < mMapSimilarOrder.size(); ++r)
      mMapSimilarRank[mMapSimilarOrder[r]] = static_cast<int>(r + 1);
    mMapEffectiveMask.assign(mToneMap->points.size(), 0);
    for (size_t i = 0; i < mToneMap->points.size(); ++i)
      if (mMapSimilarRank[i] >= 0) mMapEffectiveMask[i] = 1;
    mMapLayerDirty = true;
  }
  void StepMapSimilar(int delta)
  {
    if (mMapSimilarOrder.empty() || !HasValidToneMap()) return;
    int pos = -1;
    for (int i = 0; i < static_cast<int>(mMapSimilarOrder.size()); ++i)
      if (mMapSimilarOrder[static_cast<size_t>(i)] == mMapSelectedIdx) { pos = i; break; }
    const int n = static_cast<int>(mMapSimilarOrder.size());
    const int next = pos < 0 ? (delta > 0 ? 0 : n - 1) : ((pos + delta) % n + n) % n;
    SelectMapPoint(mMapSimilarOrder[static_cast<size_t>(next)], true);
  }
  size_t HitTestMapPoint(float sx, float sy, float radiusPx) const
  {
    if (!HasValidToneMap() || mMapCoords.empty()) return nam_library::kToneMapNoPoint;
    const auto c = MapCanvasRect();
    return mMapSpatialGrid.FindNearest(
      mMapCoords, sx, sy, radiusPx, c.L, c.T, c.R, c.B,
      [this](float nx) { return MapToScreenX(nx); },
      [this](float ny) { return MapToScreenY(ny); },
      mMapEffectiveMask);
  }
  void SelectMapPoint(size_t ptIdx, bool immediateAudition)
  {
    if (!HasValidToneMap() || ptIdx >= mToneMap->points.size()) return;
    mMapSelectedIdx = ptIdx;
    const auto& pt = mToneMap->points[ptIdx];
    View().selected = pt.pathKey;
    mSelectedRow = -1;
    const auto target = std::filesystem::u8path(pt.pathKey);
    for (int i = 0; i < static_cast<int>(mResults.size()); ++i)
      if (nam_library::SamePath(mLibrary->captures[mResults[static_cast<size_t>(i)]].path, target))
      { mSelectedRow = i; break; }
    mStatus.clear();
    if (immediateAudition)
    {
      mMapPendingAudition = false;
      mLastMapAuditionTime = std::chrono::steady_clock::now();
    }
    else
      mMapPendingAudition = true;
    SetDirty(false);
  }
  void HandleMapMouseDown(float x, float y, const IMouseMod& mod)
  {
    for (const auto& btn : mMapButtons)
    {
      if (!btn.bounds.Contains(x, y)) continue;
      switch (btn.action)
      {
        case kMapActGear:
          mMapGearFilter = btn.param;
          RebuildToneMapFilter();
          SetDirty(false);
          return;
        case kMapActClearFolder:
          View().folder.clear();
          View().scroll = 0;
          Rebuild();
          return;
        case kMapActCycleView:
          CycleMapView();
          return;
        case kMapActToggleSimilar:
          if (mMapSimilarAnchor != nam_library::kToneMapNoPoint) ClearMapSimilar();
          else if (mMapSelectedIdx != nam_library::kToneMapNoPoint) RecomputeMapSimilar(mMapSelectedIdx);
          SetDirty(false);
          return;
        case kMapActSimPrev: StepMapSimilar(-1); return;
        case kMapActSimNext: StepMapSimilar(1); return;
        case kMapActResetZoom: ResetMapView(); SetDirty(false); return;
        case kMapActAnalyze: RequestToneMap(true); SetDirty(false); return;
        case kMapActClearFilters:
          View().query.clear(); mSearch->SetQuery("");
          View().folder.clear(); View().starred = false;
          mMapGearFilter = 0; ClearMapSimilar();
          Rebuild();
          return;
      }
    }
    if (!MapCanvasRect().Contains(x, y)) return;
    if (mod.R || mod.A)
    {
      mMapDragMode = MapDragMode::Pan;
      mMapDragStartX = x; mMapDragStartY = y;
      mMapDragPanX = mMapPanX; mMapDragPanY = mMapPanY;
      return;
    }
    mMapDragMode = MapDragMode::Scrub;
    const size_t hit = HitTestMapPoint(x, y, 22.f);
    if (hit != nam_library::kToneMapNoPoint) SelectMapPoint(hit, true);
  }
  void HandleMapMouseDrag(float x, float y, float, float, const IMouseMod&)
  {
    if (mMapDragMode == MapDragMode::Pan)
    {
      const auto c = MapCanvasRect();
      const float w = std::max(1.f, c.W() - 2.f * kMapPad);
      const float h = std::max(1.f, c.H() - 2.f * kMapPad);
      mMapPanX = mMapDragPanX - (x - mMapDragStartX) / (w * mMapZoom);
      mMapPanY = mMapDragPanY - (y - mMapDragStartY) / (h * mMapZoom);
      ClampMapPan();
      mMapLayerDirty = true;
      SetDirty(false);
      return;
    }
    if (mMapDragMode == MapDragMode::Scrub)
    {
      size_t hit = HitTestMapPoint(x, y, 36.f);
      if (hit == nam_library::kToneMapNoPoint) hit = HitTestMapPoint(x, y, 96.f);
      if (hit != nam_library::kToneMapNoPoint && hit != mMapSelectedIdx)
        SelectMapPoint(hit, false);
    }
  }
  static int TonePointColorBucket(const nam_library::ToneMapPoint& pt)
  {
    if (pt.kind == nam_library::FileKind::IR)
    {
      if (nam_library::detail::IsCabIrCategory(pt.irCategory)
          || (pt.irCategory == "other" && pt.ir.hasDecay && pt.ir.decayMs < 150.))
        return 0;
      if (nam_library::detail::IsSpaceIrCategory(pt.irCategory)
          || (pt.ir.hasDecay && pt.ir.decayMs >= 150.))
        return 1;
      return 2;
    }
    switch (pt.gear)
    {
      case nam_library::Gear::AmpCab: return 0;
      case nam_library::Gear::AmpHead: return 1;
      case nam_library::Gear::Cabinet: return 2;
      case nam_library::Gear::Pedal: return 3;
      case nam_library::Gear::Spaces: return 4;
      default: return 5;
    }
  }
  static IColor ToneBucketColor(nam_library::FileKind kind, int bucket)
  {
    using namespace grid_ui;
    if (kind == nam_library::FileKind::IR)
    {
      static const IColor kIr[3] = {cabColor, reverbColor, tuneColor};
      return kIr[std::clamp(bucket, 0, 2)];
    }
    static const IColor kNam[6] = {ampColor, boostColor, cabColor, pedalColor, reverbColor, neutralColor};
    return kNam[std::clamp(bucket, 0, 5)];
  }
  void DrawMapPill(IGraphics& g, const IRECT& r, const char* label, bool active, bool hovered, IColor activeColor = grid_ui::accent)
  {
    using namespace grid_ui;
    g.FillRoundRect(active ? activeColor.WithOpacity(.18f) : hovered ? surface.WithOpacity(.95f) : surface.WithOpacity(.7f), r, 3.f);
    g.DrawRoundRect(active ? activeColor : hovered ? muted : border.WithOpacity(.75f), r, 3.f);
    g.DrawText(Text(11.5f, active ? activeColor : text, EAlign::Center), label, r);
  }
  void DrawToneMap(IGraphics& g)
  {
    using namespace grid_ui;
    mMapButtons.clear();

    // Header status line (left of List|Map toggle).
    const bool running = mToneMapWorker.Running();
    const size_t done = mToneMapWorker.ProgressDone();
    const size_t total = mToneMapWorker.ProgressTotal();
    std::string hdr;
    if (running && total > 0)
      hdr = "ANALYZING " + std::to_string(done) + " / " + std::to_string(total) + "...";
    else if (mToneMap && mToneMap->kind == mKind)
    {
      const size_t shown = mMapSimilarAnchor != nam_library::kToneMapNoPoint ? mMapSimilarOrder.size() : mMapActiveCount;
      hdr = std::to_string(shown) + " / " + std::to_string(mToneMap->points.size())
          + (mKind == nam_library::FileKind::IR ? " IRS ON MAP" : " CAPTURES ON MAP");
    }
    else
      hdr = mKind == nam_library::FileKind::IR ? "IR TONE MAP" : "NAM TONE MAP";
    g.DrawText(Text(13.f, muted), hdr.c_str(), IRECT(kFolderL + 12.f, kPanelTop, kListR - 350.f, kListTop));

    // Toolbar row: gear pills on the left, View / Similar / Zoom buttons on the right.
    float leftX = kFolderL + 8.f;
    const auto addLeftPill = [&](const char* label, int action, int param, bool active, IColor activeCol = accent) {
      IRECT measured;
      g.MeasureText(Text(11.5f), label, measured);
      const float w = std::ceil(measured.W()) + 14.f;
      const IRECT r(leftX, kMapToolbarTop, leftX + w, kMapToolbarBottom);
      const int idx = static_cast<int>(mMapButtons.size());
      mMapButtons.push_back({r, action, param});
      DrawMapPill(g, r, label, active, idx == mMapHoverButton, activeCol);
      leftX = r.R + 4.f;
    };
    if (mKind == nam_library::FileKind::IR)
    {
      static const char* kPills[4] = {"All", "Cab", "Space", "Other"};
      for (int i = 0; i < 4; ++i)
        addLeftPill(kPills[i], kMapActGear, i, mMapGearFilter == i, i == 0 ? accent : ToneBucketColor(mKind, i - 1));
    }
    else
    {
      static const char* kPills[6] = {"All", "Amp+Cab", "Head", "Cab", "Pedal", "Other"};
      for (int i = 0; i < 6; ++i)
        addLeftPill(kPills[i], kMapActGear, i, mMapGearFilter == i, i == 0 ? accent : ToneBucketColor(mKind, i == 5 ? 5 : i - 1));
    }
    if (!View().folder.empty())
    {
      std::string fname = nam_library::PathText(View().folder.filename());
      if (fname.size() > 14) fname = fname.substr(0, 12) + "..";
      addLeftPill((fname + " x").c_str(), kMapActClearFolder, 0, true, tuneColor);
    }

    float rightX = kListR - 8.f;
    const auto addRightPill = [&](const char* label, int action, bool active, IColor activeCol = accent) {
      IRECT measured;
      g.MeasureText(Text(11.5f), label, measured);
      const float w = std::ceil(measured.W()) + 14.f;
      const IRECT r(rightX - w, kMapToolbarTop, rightX, kMapToolbarBottom);
      if (r.L < leftX + 6.f) return;
      const int idx = static_cast<int>(mMapButtons.size());
      mMapButtons.push_back({r, action, 0});
      DrawMapPill(g, r, label, active, idx == mMapHoverButton, activeCol);
      rightX = r.L - 4.f;
    };
    const auto axes = nam_library::ToneMapAxes(mKind, MapViewIndex());
    addRightPill(axes.name, kMapActCycleView, false);
    const bool simActive = mMapSimilarAnchor != nam_library::kToneMapNoPoint;
    if (simActive || mMapSelectedIdx != nam_library::kToneMapNoPoint)
      addRightPill(simActive ? "Clear Similar" : "Find Similar", kMapActToggleSimilar, simActive, tuneColor);
    if (simActive && !mMapSimilarOrder.empty())
    {
      addRightPill("Next", kMapActSimNext, false);
      addRightPill("Prev", kMapActSimPrev, false);
    }
    if (mMapZoom > 1.001f || std::abs(mMapPanX) > 1e-4f || std::abs(mMapPanY) > 1e-4f)
      addRightPill("Reset", kMapActResetZoom, false);

    // Canvas frame.
    const IRECT canvas = MapCanvasRect();
    g.FillRoundRect(IColor(255, 7, 9, 11), canvas, 4.f);
    g.DrawRoundRect(border.WithOpacity(.55f), canvas, 4.f);

    // Subtle gridlines and center crosshair.
    const IColor gridCol = border.WithOpacity(.18f);
    for (float t : {0.25f, 0.5f, 0.75f})
    {
      const float gx = MapToScreenX(t), gy = MapToScreenY(t);
      if (gx > canvas.L + 2.f && gx < canvas.R - 2.f)
        g.DrawLine(t == 0.5f ? border.WithOpacity(.28f) : gridCol, gx, canvas.T + 2.f, gx, canvas.B - 2.f);
      if (gy > canvas.T + 2.f && gy < canvas.B - 2.f)
        g.DrawLine(t == 0.5f ? border.WithOpacity(.28f) : gridCol, canvas.L + 2.f, gy, canvas.R - 2.f, gy);
    }

    // Empty / initial scanning states.
    const bool hasPoints = HasValidToneMap() && !mToneMap->points.empty();
    if (!hasPoints)
    {
      const float cx = canvas.MW(), cy = canvas.MH();
      if (running)
      {
        const std::string msg = total > 0
          ? ("Analyzing " + std::to_string(done) + " of " + std::to_string(total) + " files for Tone Map...\nResults are cached for instant reload.")
          : "Preparing Tone Map...";
        DrawClippedText(g, Text(13.5f, text, EAlign::Center), msg.c_str(), IRECT(cx - 210.f, cy - 36.f, cx + 210.f, cy + 4.f));
        const IRECT bar(cx - 140.f, cy + 12.f, cx + 140.f, cy + 20.f);
        g.FillRoundRect(surface, bar, 4.f);
        const float frac = total > 0 ? std::clamp(static_cast<float>(done) / static_cast<float>(total), 0.04f, 1.f) : 0.25f;
        g.FillRoundRect(tuneColor, IRECT(bar.L, bar.T, bar.L + bar.W() * frac, bar.B), 4.f);
      }
      else if (mRoots.empty())
      {
        const char* msg = mKind == nam_library::FileKind::IR
          ? "No IR folders configured yet.\nSwitch to List or open Settings to add a folder."
          : "No NAM folders configured yet.\nSwitch to List or open Settings to add a folder.";
        DrawClippedText(g, Text(13.5f, muted, EAlign::Center), msg, IRECT(cx - 210.f, cy - 28.f, cx + 210.f, cy + 28.f));
      }
      else
      {
        DrawClippedText(g, Text(13.5f, muted, EAlign::Center), "No tone data loaded yet.", IRECT(cx - 180.f, cy - 34.f, cx + 180.f, cy - 8.f));
        const IRECT btn(cx - 66.f, cy + 2.f, cx + 66.f, cy + 28.f);
        const int idx = static_cast<int>(mMapButtons.size());
        mMapButtons.push_back({btn, kMapActAnalyze, 0});
        DrawMapPill(g, btn, "Analyze library", true, idx == mMapHoverButton, tuneColor);
      }
      return;
    }

    // Cached static point layer (rebuilt only inside Draw when active GL context is bound).
    if (mMapLayerDirty || !g.CheckLayer(mMapLayer))
    {
      mMapLayerDirty = false;
      g.StartLayer(this, canvas);
      g.PathClipRegion(canvas.GetPadded(-2.f));
      const float rMatch = std::clamp(3.6f + std::log2(std::max(1.f, mMapZoom)) * 0.65f, 3.6f, 5.8f);
      const float rDim = std::max(2.1f, rMatch * 0.62f);

      // 1. Dimmed non-matching points.
      g.PathClear();
      bool hasDim = false;
      for (size_t i = 0; i < mToneMap->points.size(); ++i)
      {
        const bool active = i < mMapActiveMask.size() && mMapActiveMask[i];
        const bool inSim = !simActive || (i < mMapSimilarRank.size() && mMapSimilarRank[i] >= 0);
        if (active && inSim) continue;
        const float sx = MapToScreenX(mMapCoords[i][0]), sy = MapToScreenY(mMapCoords[i][1]);
        if (sx < canvas.L - rDim || sx > canvas.R + rDim || sy < canvas.T - rDim || sy > canvas.B + rDim) continue;
        g.PathCircle(sx, sy, rDim);
        hasDim = true;
      }
      if (hasDim) g.PathFill(muted.WithOpacity(.15f));

      // 2. Active points batched by color bucket.
      const int buckets = mKind == nam_library::FileKind::IR ? 3 : 6;
      for (int b = 0; b < buckets; ++b)
      {
        g.PathClear();
        bool any = false;
        for (size_t i = 0; i < mToneMap->points.size(); ++i)
        {
          if (i >= mMapActiveMask.size() || !mMapActiveMask[i]) continue;
          if (simActive && (i >= mMapSimilarRank.size() || mMapSimilarRank[i] < 0)) continue;
          if (TonePointColorBucket(mToneMap->points[i]) != b) continue;
          const float sx = MapToScreenX(mMapCoords[i][0]), sy = MapToScreenY(mMapCoords[i][1]);
          if (sx < canvas.L - rMatch || sx > canvas.R + rMatch || sy < canvas.T - rMatch || sy > canvas.B + rMatch) continue;
          g.PathCircle(sx, sy, rMatch);
          any = true;
        }
        if (any) g.PathFill(ToneBucketColor(mKind, b).WithOpacity(.88f));
      }
      g.PathClipRegion();
      mMapLayer = g.EndLayer();
    }
    g.DrawLayer(mMapLayer);

    // Dynamic foreground overlay (clipped to canvas).
    g.PathClipRegion(canvas.GetPadded(-1.f));

    // Find Similar connecting lines + anchor/match rings.
    if (simActive && mMapSimilarAnchor < mMapCoords.size())
    {
      const float ax = MapToScreenX(mMapCoords[mMapSimilarAnchor][0]);
      const float ay = MapToScreenY(mMapCoords[mMapSimilarAnchor][1]);
      const size_t linkCount = std::min<size_t>(mMapSimilarOrder.size(), 8);
      for (size_t r = 0; r < linkCount; ++r)
      {
        const size_t idx = mMapSimilarOrder[r];
        if (idx >= mMapCoords.size()) continue;
        const float tx = MapToScreenX(mMapCoords[idx][0]), ty = MapToScreenY(mMapCoords[idx][1]);
        g.DrawLine(tuneColor.WithOpacity(.32f), ax, ay, tx, ty, nullptr, 1.1f);
      }
      for (size_t idx : mMapSimilarOrder)
      {
        if (idx >= mMapCoords.size()) continue;
        const float tx = MapToScreenX(mMapCoords[idx][0]), ty = MapToScreenY(mMapCoords[idx][1]);
        g.DrawCircle(tuneColor.WithOpacity(.65f), tx, ty, 5.5f, nullptr, 1.2f);
      }
      g.DrawCircle(tuneColor, ax, ay, 8.5f, nullptr, 1.8f);
      g.DrawCircle(tuneColor.WithOpacity(.35f), ax, ay, 12.f, nullptr, 1.f);
    }

    // Loaded-slot halo (O(1) cached index).
    if (mMapLoadedIdx < mMapCoords.size())
    {
      const float lx = MapToScreenX(mMapCoords[mMapLoadedIdx][0]), ly = MapToScreenY(mMapCoords[mMapLoadedIdx][1]);
      g.DrawCircle(accent.WithOpacity(.55f), lx, ly, 7.2f, nullptr, 1.3f);
    }

    // Hovered & selected highlights.
    if (mMapHoveredIdx < mMapCoords.size() && mMapHoveredIdx != mMapSelectedIdx)
    {
      const float hx = MapToScreenX(mMapCoords[mMapHoveredIdx][0]), hy = MapToScreenY(mMapCoords[mMapHoveredIdx][1]);
      g.DrawCircle(accent.WithOpacity(.85f), hx, hy, 6.2f, nullptr, 1.4f);
    }
    if (mMapSelectedIdx < mMapCoords.size())
    {
      const float sx = MapToScreenX(mMapCoords[mMapSelectedIdx][0]), sy = MapToScreenY(mMapCoords[mMapSelectedIdx][1]);
      const IColor col = ToneBucketColor(mKind, TonePointColorBucket(mToneMap->points[mMapSelectedIdx]));
      g.FillCircle(Brighten(col, .35f), sx, sy, 5.2f);
      g.DrawCircle(accent, sx, sy, 7.5f, nullptr, 1.8f);
    }

    // Edge-hugging axis labels with dark pill backing.
    const auto drawAxisTag = [&](const char* label, float cx, float cy, EAlign align) {
      IRECT m;
      g.MeasureText(Text(10.5f, muted), label, m);
      const float pw = std::ceil(m.W()) + 10.f, ph = 15.f;
      float x0 = align == EAlign::Near ? cx : align == EAlign::Far ? (cx - pw) : (cx - pw * .5f);
      const IRECT box(x0, cy - ph * .5f, x0 + pw, cy + ph * .5f);
      g.FillRoundRect(IColor(210, 7, 9, 11), box, 3.f);
      g.DrawText(Text(10.5f, muted.WithOpacity(.85f), EAlign::Center), label, box);
    };
    drawAxisTag(axes.left, canvas.L + 6.f, canvas.MH(), EAlign::Near);
    drawAxisTag(axes.right, canvas.R - 6.f, canvas.MH(), EAlign::Far);
    drawAxisTag(axes.top, canvas.MW(), canvas.T + 12.f, EAlign::Center);
    drawAxisTag(axes.bottom, canvas.MW(), canvas.B - 12.f, EAlign::Center);

    // Compact color legend (top-left).
    {
      float lx = canvas.L + 10.f;
      const float ly = canvas.T + 12.f;
      const auto drawLegendDot = [&](IColor c, const char* name) {
        g.FillCircle(c, lx + 3.5f, ly, 3.2f);
        IRECT m;
        g.MeasureText(Text(10.5f, muted), name, m);
        g.DrawText(Text(10.5f, muted.WithOpacity(.85f)), name, IRECT(lx + 9.f, ly - 7.f, lx + 9.f + m.W() + 4.f, ly + 7.f));
        lx += m.W() + 18.f;
      };
      if (mKind == nam_library::FileKind::IR)
      {
        drawLegendDot(cabColor, "Cab");
        drawLegendDot(reverbColor, "Space");
        drawLegendDot(tuneColor, "Other");
      }
      else
      {
        drawLegendDot(ampColor, "Amp+Cab");
        drawLegendDot(boostColor, "Head");
        drawLegendDot(cabColor, "Cab");
        drawLegendDot(pedalColor, "Pedal");
      }
    }

    // Find Similar status badge (top-right).
    if (simActive && mMapSimilarAnchor < mToneMap->points.size())
    {
      std::string tag = "Similar to " + mToneMap->points[mMapSimilarAnchor].name;
      if (tag.size() > 30) tag = tag.substr(0, 28) + "..";
      if (mMapSelectedIdx < mMapSimilarRank.size() && mMapSimilarRank[mMapSelectedIdx] > 0)
        tag += "  #" + std::to_string(mMapSimilarRank[mMapSelectedIdx]) + "/" + std::to_string(mMapSimilarOrder.size());
      else
        tag += "  (" + std::to_string(mMapSimilarOrder.size()) + ")";
      IRECT m;
      g.MeasureText(Text(11.f, tuneColor), tag.c_str(), m);
      const IRECT badge(canvas.R - m.W() - 20.f, canvas.T + 5.f, canvas.R - 6.f, canvas.T + 22.f);
      g.FillRoundRect(IColor(225, 10, 14, 16), badge, 3.f);
      g.DrawRoundRect(tuneColor.WithOpacity(.65f), badge, 3.f);
      g.DrawText(Text(11.f, tuneColor, EAlign::Center), tag.c_str(), badge);
    }

    // Floating point label pill for hovered (or selected) dot.
    const size_t focusIdx = mMapHoveredIdx < mMapCoords.size() ? mMapHoveredIdx : mMapSelectedIdx;
    if (focusIdx < mMapCoords.size())
    {
      const auto& pt = mToneMap->points[focusIdx];
      const float px = MapToScreenX(mMapCoords[focusIdx][0]);
      const float py = MapToScreenY(mMapCoords[focusIdx][1]);
      if (px >= canvas.L && px <= canvas.R && py >= canvas.T && py <= canvas.B)
      {
        std::string label = pt.name;
        if (label.size() > 34) label = label.substr(0, 32) + "..";
        char metric[48]{};
        if (pt.kind == nam_library::FileKind::IR)
          std::snprintf(metric, sizeof(metric), "  %.0f ms", pt.ir.decayMs);
        else if (pt.nam.hasMeasuredThd)
          std::snprintf(metric, sizeof(metric), "  %.0f%% THD", pt.nam.gainThd30);
        else if (pt.nam.hasGain)
          std::snprintf(metric, sizeof(metric), "  est. gain");
        label += metric;
        IRECT m;
        g.MeasureText(Text(11.5f, text), label.c_str(), m);
        const float pw = std::min(canvas.W() - 16.f, std::ceil(m.W()) + 14.f);
        const float ph = 20.f;
        float bx = std::clamp(px - pw * .5f, canvas.L + 6.f, canvas.R - pw - 6.f);
        float by = py - ph - 10.f;
        if (by < canvas.T + 24.f) by = py + 12.f;
        const IRECT pill(bx, by, bx + pw, by + ph);
        g.FillRoundRect(IColor(235, 16, 19, 23), pill, 4.f);
        g.DrawRoundRect(accent.WithOpacity(.6f), pill, 4.f);
        FittedText(g, Text(11.5f, text, EAlign::Center), label, pill.GetHPadded(-5.f));
      }
    }

    // Background analysis progress chip (bottom-left while analyzing more files).
    if (running && total > 0 && done < total)
    {
      const std::string prog = "Analyzing " + std::to_string(done) + " / " + std::to_string(total) + "...";
      IRECT m;
      g.MeasureText(Text(11.f, tuneColor), prog.c_str(), m);
      const IRECT chip(canvas.L + 8.f, canvas.B - 24.f, canvas.L + m.W() + 24.f, canvas.B - 6.f);
      g.FillRoundRect(IColor(225, 10, 14, 16), chip, 3.f);
      g.DrawRoundRect(tuneColor.WithOpacity(.55f), chip, 3.f);
      g.DrawText(Text(11.f, tuneColor, EAlign::Center), prog.c_str(), chip);
    }

    // 0-filter-matches overlay.
    if (mMapActiveCount == 0)
    {
      const float cx = canvas.MW(), cy = canvas.MH();
      const IRECT card(cx - 125.f, cy - 34.f, cx + 125.f, cy + 34.f);
      g.FillRoundRect(IColor(230, 14, 17, 21), card, 5.f);
      g.DrawRoundRect(border.WithOpacity(.7f), card, 5.f);
      g.DrawText(Text(12.5f, muted, EAlign::Center), "No matches for current filters", IRECT(card.L + 8.f, card.T + 8.f, card.R - 8.f, card.T + 28.f));
      const IRECT btn(cx - 52.f, card.B - 30.f, cx + 52.f, card.B - 8.f);
      const int idx = static_cast<int>(mMapButtons.size());
      mMapButtons.push_back({btn, kMapActClearFilters, 0});
      DrawMapPill(g, btn, "Clear filters", true, idx == mMapHoverButton, accent);
    }

    g.PathClipRegion();
  }

  nam_library::BrowserContext mContext = nam_library::BrowserContext::Library;
  nam_library::FileKind mKind = nam_library::FileKind::NAM;
  nam_library::FileKind mContextKind = nam_library::FileKind::NAM;
  nam_library::FileKind mFolderKind = nam_library::FileKind::SlotPreset;
  static constexpr std::array<nam_library::FileKind, 4> kTabs{nam_library::FileKind::Module, nam_library::FileKind::NAM, nam_library::FileKind::IR, nam_library::FileKind::RigPreset};
  size_t mSlot = 0;
  bool mPreview = false;
  bool mSecondaryIR = false;
  std::string mPreviewSelection;
  std::string mLoadedSlotPath;
  bool mMapModeEnabled = false;
  std::array<int, 2> mMapView{0, 0}; // [0]=NAM, [1]=IR
  int mMapGearFilter = 0;
  float mMapZoom = 1.f, mMapPanX = 0.f, mMapPanY = 0.f;
  MapDragMode mMapDragMode = MapDragMode::None;
  float mMapDragStartX = 0.f, mMapDragStartY = 0.f, mMapDragPanX = 0.f, mMapDragPanY = 0.f;
  size_t mMapSelectedIdx = nam_library::kToneMapNoPoint;
  size_t mMapHoveredIdx = nam_library::kToneMapNoPoint;
  size_t mMapLoadedIdx = nam_library::kToneMapNoPoint;
  size_t mMapSimilarAnchor = nam_library::kToneMapNoPoint;
  std::string mMapSimilarAnchorPath;
  std::vector<size_t> mMapSimilarOrder;
  std::vector<int> mMapSimilarRank;
  std::vector<uint8_t> mMapActiveMask, mMapEffectiveMask;
  std::vector<size_t> mMapEligibleOrder;
  size_t mMapActiveCount = 0;
  std::vector<std::array<float, 2>> mMapCoords;
  nam_library::ToneMapSpatialGrid mMapSpatialGrid;
  nam_library::ToneMapWorker mToneMapWorker;
  std::shared_ptr<const nam_library::ToneMapSnapshot> mToneMap;
  const nam_library::Snapshot* mToneMapRequestedLib = nullptr;
  nam_library::FileKind mToneMapRequestedKind = nam_library::FileKind::SlotPreset;
  uint64_t mToneMapRequestId = 0;
  bool mLastToneMapRunning = false;
  size_t mLastToneMapDone = 0, mLastToneMapTotal = 0;
  bool mMapPendingAudition = false;
  std::chrono::steady_clock::time_point mLastMapAuditionTime{};
  std::vector<MapButton> mMapButtons;
  int mMapHoverButton = -1;
  ILayerPtr mMapLayer;
  bool mMapLayerDirty = true;
  std::array<State, 5> mViews;
  std::shared_ptr<const nam_library::Snapshot> mLibrary;
  std::shared_ptr<const nam_library::Snapshot> mModules, mCombined, mScanLibrary, mContextLibrary;
  nam_library::Worker mContextWorker;
  std::filesystem::path mContextRoot;
  bool mPendingSelection = false;
  std::vector<size_t> mResults;
  std::vector<nam_library::BrowserFolder> mUnfilteredFolders, mFolders;
  // Folded and expandable folder rows, keyed by path so they survive tab switches.
  std::set<std::filesystem::path> mCollapsedFolders, mExpandableFolders;
  std::vector<std::string> mRoots;
  std::string mStatus;
  std::string mLastDetailsTooltip, mDetailsHeadingText, mDetailsProfileTooltip;
  bool mLastScanning = false;
  int mDrag = 0;
  int mSelectedRow = -1;
  struct DetailLink { IRECT bounds; std::string query; std::filesystem::path file; std::string removeTag; bool addTag = false; };
  struct DetailRun { std::string value, query; float x, width; std::filesystem::path file; };
  enum class DetailVisual { Text, Artwork, Profile, Tags };
  struct DetailLine { std::string label; std::vector<DetailRun> runs; bool secondary, separator; int height = 22; DetailVisual visual = DetailVisual::Text; };
  std::vector<DetailLink> mDetailLinks;
  std::vector<DetailLine> mDetailsLines;
  std::vector<FilterChip> mFilterChips;
  std::unordered_map<std::string, std::optional<RowPreview>> mRowPreviews;
  std::unordered_map<std::string, RowPreview> mToneMapRowCacheNam, mToneMapRowCacheIr;
  nam_library::CustomTags mLibraryTagsSnapshot;
  std::vector<std::string> mCachedTopTags;
  std::string mDetailsStarKey;
  std::vector<std::string> mDetailsItemTags;
  std::optional<nam_library::CaptureProfile> mCaptureProfile;
  std::optional<nam_library::IRProfile> mIRProfile;
  std::optional<nam_library::CaptureCharacter> mCaptureCharacter;
  NVGcontext* mArtworkContext = nullptr;
  int mArtworkImage = 0, mArtworkWidth = 0, mArtworkHeight = 0;
  int mDetailsContentHeight = 0;
  std::filesystem::path mDetailsCachePath;
  uint64_t mDetailsCacheGeneration = 0, mDetailsBuiltGeneration = 0;
  nam_library::FileKind mDetailsCacheKind = nam_library::FileKind::SlotPreset;
  float mDetailsCacheRight = 0.f;
  bool mDetailsCacheValid = false;
  int mDetailsScroll = 0, mDetailsMaximum = 0, mDetailsVisible = 0;
  std::filesystem::path mDetailsPath;
  std::vector<NAMBrowserResultHoverControl*> mResultHints;
  NAMBrowserSearchControl* mSearch = nullptr;
  NAMTagEntryControl* mTagEntry = nullptr;
  grid_ui::HintLabel* mTitle = nullptr;
  grid_ui::HintLabel* mDetailsHeading = nullptr;
  NAMBrowserStarFilter* mStarred = nullptr;
  NAMBrowserViewGroup* mViewGroup = nullptr;
  NAMBrowserSortMenu* mSort = nullptr;
  uint64_t mLastToneCacheGen = 0;
  std::filesystem::path mFavoritesFolder; // Rig preset star keys are relative to it.
  grid_ui::Button *mFoldersButton = nullptr, *mRescan = nullptr, *mMapRescan = nullptr, *mDelete = nullptr, *mSave = nullptr,
                  *mCancel = nullptr, *mTopCancel = nullptr, *mApply = nullptr, *mFile = nullptr;
  std::array<NAMBrowserTab*, 4> mTabs{};
  std::shared_ptr<void> mLifetime = std::make_shared<int>(0);
};
