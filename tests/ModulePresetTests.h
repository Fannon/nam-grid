#pragma once
#include "ModulePresets.h"
#include "RoadmapEffects.h"
#ifndef _WIN32
#include <sys/stat.h>
#include <unistd.h>
#endif

void TestModulePresetSharedControls()
{
  using namespace parameter_layout;
  using namespace module_presets;
  // Independent list of the shared knobs actually shown by these editors. A
  // round trip based only on ModuleControl would also pass when a knob is missing.
  for (const auto& [effect, controls] : std::initializer_list<std::pair<SlotEffect, std::vector<int>>>{
    {SlotEffect::ToneEQ, {kSlotEQBass, kSlotEQMid, kSlotEQTreble}},
    {SlotEffect::CutEQ, {kSlotEQHighPass, kSlotEQLowPass, kSlotEQPresence}},
    {SlotEffect::ParametricEQ, {kSlotEQHighPass, kSlotEQLowPass}},
    {SlotEffect::Boost, {kSlotEQHighPass}}, {SlotEffect::TubeBoost, {kSlotEQHighPass}}})
  {
    auto edited = SlotDefaultValues(effect);
    for (const int control : controls) edited[control] = RangeOf(control).maximum;
    const auto document = ToJson(effect, edited);
    std::vector<Value> parsed;
    assert(Parse(document, effect, parsed).empty());
    const auto restored = Apply(effect, parsed, SlotDefaultValues(effect));
    for (const int control : controls)
    {
      assert(document["values"].contains(ControlName(control)));
      assert(restored[control] == edited[control]);
    }
    // Resetting a partial preset also resets these knobs, not unrelated state.
    const auto reset = Apply(effect, std::span<const Value>{}, edited);
    for (const int control : controls) assert(reset[control] == SlotDefaultValues(effect)[control]);
  }
}

void TestModulePresetCoverage()
{
  using namespace module_presets;
  for (auto effect : {SlotEffect::AirPlate, SlotEffect::AirHall, SlotEffect::GalacticSpace,
                      SlotEffect::OutboardChannel, SlotEffect::ConsoleEQ, SlotEffect::ConsoleColour,
                      SlotEffect::LoFiTape, SlotEffect::SpaceTapeEcho})
  {
    const auto presets = For(effect);
    assert(presets.size() >= 6);
    const auto defaults = SlotDefaultValues(effect);
    for (size_t i = 0; i < presets.size(); ++i)
    {
      for (const auto& value : presets[i].values)
        assert(ModuleControl(effect, value.control));
      assert(Matching(effect, Apply(effect, presets[i], defaults)) == static_cast<int>(i));
    }
  }
  for (int id = 0; id <= static_cast<int>(SlotEffect::Last); ++id)
  {
    const auto effect = static_cast<SlotEffect>(id);
    const bool supported = IsValidSlotEffect(effect) && effect != SlotEffect::NAM && effect != SlotEffect::CabinetIR;
    assert(Supported(effect) == supported);
    assert(!supported || !ToJson(effect, SlotDefaultValues(effect))["values"].empty());
    // Deliberate selection policy: gates need input calibration and Utility needs
    // routing/phase context. Others have factory recipes only for established uses
    // suited to the module (docs/presets.md). Delays also cover shared beat-synced roles.
    // The AI gate adapts by itself. Dark Gate has tonal starting points; its Threshold still needs calibration.
    const bool calibrated = effect == SlotEffect::NoiseGate || effect == SlotEffect::NoisePrint
                            || effect == SlotEffect::AIGate
                            || effect == SlotEffect::Utility;
    const auto presets = For(effect);
    assert(!calibrated || presets.empty());
    // Cosmic Echo covers both echo patterns and a range of room, hall and ambient decays.
    assert(presets.size() <= (effect == SlotEffect::CosmicEcho ? 27u : 16u));
    // Digital Delay also carries the Rack and Lo-fi voice recipes.
    if (IsDelay(effect)) assert(presets.size() >= 4u && presets.size() <= (effect == SlotEffect::DigitalDelay ? 10u : 8u));
    for (const auto& preset : presets)
    {
      std::vector<int> seen;
      for (const auto& v : preset.values)
      {
        assert(v.control >= 0 && v.control < static_cast<int>(SlotValues{}.size()));
        assert(std::find(seen.begin(), seen.end(), v.control) == seen.end());
        seen.push_back(v.control);
        const auto range = RangeOf(v.control);
        assert(std::isfinite(v.value) && v.value >= range.minimum && v.value <= range.maximum);
      }
      const auto applied = Apply(effect, preset, SlotDefaultValues(effect));
      // Browsing factory recipes must never trigger a live capture/learn/latch.
      for (int p : {uFreezeHold, uShimmerFreeze, uGranulatorFreeze, uStutterHold, uNoiseLearn})
        assert(applied[U(p)] == 0.);
      std::vector<Value> saved;
      assert(Parse(ToJson(effect, applied), effect, saved).empty());
      assert(Apply(effect, saved, SlotDefaultValues(effect)) == applied);
    }
  }
  // Selecting a factory recipe restores its complete graph setup, even after
  // another recipe or a manual edit. User files restore all three controls too.
  const auto multiband = SlotEffect::Multiband;
  auto calibrated = SlotDefaultValues(multiband);
  const std::array<int, 3> setup{U(uMultibandThreshold), U(uMultibandLowSplit), U(uMultibandHighSplit)};
  calibrated[setup[0]] = -18.; calibrated[setup[1]] = 90.; calibrated[setup[2]] = 4000.;
  for (const auto& preset : For(multiband))
  {
    const auto applied = Apply(multiband, preset, calibrated);
    for (int control : setup)
    {
      double expected = SlotDefaultValues(multiband)[control];
      for (const auto& v : preset.values) if (v.control == control) expected = v.value;
      assert(applied[control] == expected);
      for (const auto& previous : For(multiband))
      {
        const auto other = Apply(multiband, previous, calibrated);
        assert(Apply(multiband, preset, other)[control] == expected);
      }
    }
  }
  assert(Matching(multiband, calibrated) == -1);
  const auto savedSetup = ToJson(multiband, calibrated);
  std::vector<Value> restoredSetup;
  assert(Parse(savedSetup, multiband, restoredSetup).empty());
  for (int control : setup) assert(savedSetup["values"].contains(ControlName(control)));
  assert(Apply(multiband, restoredSetup, SlotDefaultValues(multiband)) == calibrated);
  assert(!Supported(static_cast<SlotEffect>(-1)) && !Supported(static_cast<SlotEffect>(999)));
}

void TestFactoryVibeVibrato()
{
  using namespace module_presets;
  for (const auto& preset : For(SlotEffect::UniVibe))
  {
    const auto values = Apply(SlotEffect::UniVibe, preset, SlotDefaultValues(SlotEffect::UniVibe));
    if (values[U(uVibeMode)] < .5) continue;
    UtilityControls c;
    c.vibeMode = values[U(uVibeMode)];
    for (size_t i = 0; i < c.modulation.size(); ++i) c.modulation[i] = values[U(uModRate) + i];
    auto wet = c; wet.modulation[4] = 100.;
    grid_roadmap::Vibe actual, reference;
    actual.Reset(48000.); reference.Reset(48000.);
    // Vibrato must contain only the phase-shifted signal. A hidden 50% Mix
    // would instead reproduce chorus, even though the mode says Vibrato.
    std::array<double, 512> a{}, b{};
    for (int block = 0; block < 60; ++block)
    {
      for (int i = 0; i < 512; ++i) a[i] = b[i] = .2 * std::sin((block * 512 + i) * .071);
      actual.Process(a.data(), 512, c); reference.Process(b.data(), 512, wet);
      for (int i = 0; i < 512; ++i) assert(std::abs(a[i] - b[i]) < 1.e-12);
    }
  }
}

void TestSmartGateUserPreset()
{
  using namespace module_presets;
  auto values = SlotDefaultValues(SlotEffect::NoisePrint);
  // An untrained user preset must explicitly remember the absence of a profile.
  const auto document = ToJson(SlotEffect::NoisePrint, values);
  assert(document.contains("noiseProfile") && document["noiseProfile"].is_null());
  noise_print::Profile learned;
  learned.valid = true;
  for (int i = 0; i < noise_print::bands; ++i) learned.power[i] = 1.e-6 * (i + 1);
  values[U(uNoiseSensitivity)] = 7.7;
  std::vector<Value> parsed;
  std::optional<noise_print::Profile> profile;
  auto learning = values;
  learning[U(uNoiseLearn)] = 1.;
  const auto trained = ToJson(SlotEffect::NoisePrint, learning, learned);
  assert(trained["values"]["Noise Learn"] == 0.);
  assert(Parse(nlohmann::json::parse(trained.dump()), SlotEffect::NoisePrint, parsed, &profile).empty());
  assert(profile && *profile == learned);
  assert(Apply(SlotEffect::NoisePrint, parsed, SlotDefaultValues(SlotEffect::NoisePrint)) == values);
  UserPreset preset{"Learned", {}, parsed, learned};
  assert(MatchesUser(SlotEffect::NoisePrint, preset, values, learned));
  auto anotherProfile = learned;
  anotherProfile.power[0] *= 2.;
  assert(!MatchesUser(SlotEffect::NoisePrint, preset, values, anotherProfile));
  assert(!MatchesUser(SlotEffect::NoisePrint, preset, values, {}));
  preset.noiseProfile = noise_print::Profile{};
  assert(MatchesUser(SlotEffect::NoisePrint, preset, values, {}));
  assert(!MatchesUser(SlotEffect::NoisePrint, preset, values, learned));
  preset.noiseProfile.reset(); // Legacy files match controls regardless of the live profile.
  assert(MatchesUser(SlotEffect::NoisePrint, preset, values, learned));
  auto changedValues = values;
  changedValues[U(uNoiseSensitivity)] = 12.;
  assert(!MatchesUser(SlotEffect::NoisePrint, preset, changedValues, learned));
  assert(Parse(document, SlotEffect::NoisePrint, parsed, &profile).empty());
  assert(profile && !profile->valid); // Explicitly untrained, distinct from legacy omission.
  auto legacy = trained;
  legacy["version"] = 1;
  legacy.erase("noiseProfile");
  legacy["values"]["Noise Learn"] = 1.; // Version 1 could save a live recording toggle.
  assert(Parse(legacy, SlotEffect::NoisePrint, parsed, &profile).empty() && !profile);
  assert(Apply(SlotEffect::NoisePrint, parsed, SlotDefaultValues(SlotEffect::NoisePrint)) == values);
  // Presets saved before Tracking existed keep Fixed; newer ones keep their saved choice.
  assert(values[U(uNoiseTrackingMode)] == 1.);
  auto beforeTracking = trained;
  beforeTracking["schema"] = kEffectParameters[uNoiseTrackingMode].introducedIn - 1;
  beforeTracking["values"].erase("Noise Tracking");
  beforeTracking["values"].erase("Noise Protect Attack");
  assert(Parse(beforeTracking, SlotEffect::NoisePrint, parsed, &profile).empty());
  auto fixedValues = values;
  fixedValues[U(uNoiseTrackingMode)] = 0.;
  assert(Apply(SlotEffect::NoisePrint, parsed, SlotDefaultValues(SlotEffect::NoisePrint)) == fixedValues);
  auto savedFixed = trained;
  savedFixed["values"]["Noise Tracking"] = 0.;
  assert(Parse(savedFixed, SlotEffect::NoisePrint, parsed, &profile).empty());
  assert(Apply(SlotEffect::NoisePrint, parsed, SlotDefaultValues(SlotEffect::NoisePrint)) == fixedValues);
  const auto rejected = [&](const nlohmann::json& data) {
    return !Parse(data, SlotEffect::NoisePrint, parsed, &profile).empty();
  };
  auto invalid = trained;
  invalid.erase("noiseProfile");
  assert(rejected(invalid));
  for (const auto& bad : std::vector<nlohmann::json>{
         42, {{"version", 2}, {"power", learned.power}},
         {{"version", 1}, {"power", {1.e-6}}}})
  {
    invalid = trained;
    invalid["noiseProfile"] = bad;
    assert(rejected(invalid));
  }
  for (double bad : {-1., 0., 1.e7})
  {
    invalid = trained;
    invalid["noiseProfile"]["power"] = std::vector<double>(noise_print::bands, bad);
    assert(rejected(invalid));
  }
  auto other = ToJson(SlotEffect::PedalComp, SlotDefaultValues(SlotEffect::PedalComp), learned);
  assert(!other.contains("noiseProfile"));
  other["noiseProfile"] = trained["noiseProfile"];
  assert(!Parse(other, SlotEffect::PedalComp, parsed).empty());
  assert(For(SlotEffect::NoisePrint).empty()); // Profiles never enter factory recipes.

  // A schema-28 user preset lacks Protect attack and gains the module's 100% default.
  auto predecessor = trained;
  predecessor["schema"] = 28;
  predecessor["values"].erase("Noise Protect Attack");
  std::vector<Value> predecessorValues;
  std::optional<noise_print::Profile> predecessorProfile;
  assert(Parse(predecessor, SlotEffect::NoisePrint, predecessorValues, &predecessorProfile).empty());
  auto expectedPredecessor = values;
  assert(expectedPredecessor[U(uNoiseProtectAttack)] == 100.);
  const auto restoredPredecessor = Apply(SlotEffect::NoisePrint, predecessorValues, values);
  assert(restoredPredecessor == expectedPredecessor);
  assert(predecessorProfile && *predecessorProfile == learned);

  const auto root = std::filesystem::current_path() / "smart-gate-user-preset-fixture";
  const auto file = UserFolder(root, SlotEffect::NoisePrint) / "Learned.json";
  SaveUser(file, SlotEffect::NoisePrint, values, learned);
  SaveUser(file.parent_path() / "Untrained.json", SlotEffect::NoisePrint, values);
  rig_preset::WriteAtomically(file.parent_path() / "Legacy.json", legacy.dump());
  rig_preset::WriteAtomically(file.parent_path() / "Invalid.json", invalid.dump());
  int unreadable = 0;
  const auto listed = LoadUser({root}, SlotEffect::NoisePrint, &unreadable);
  assert(listed.size() == 3 && unreadable == 1);
  assert(listed[0].name == "Learned" && listed[0].noiseProfile && *listed[0].noiseProfile == learned);
  assert(listed[1].name == "Legacy" && !listed[1].noiseProfile);
  assert(listed[2].name == "Untrained" && listed[2].noiseProfile && !listed[2].noiseProfile->valid);
  std::filesystem::remove_all(root);
}

void TestNamedUserPreset()
{
  using namespace module_presets;
  const auto root = std::filesystem::current_path() / "named-module-preset-fixture";
  const auto folder = UserFolder(root, SlotEffect::Bitcrusher);
  assert(NamedUserFile(folder, "  My crusher  ") == folder / "My crusher.json");
  assert(NamedUserFile(folder, "My crusher.JSON") == folder / "My crusher.json");
  assert(NamedUserFile(folder, "Warm.v2") == folder / "Warm.v2.json");
  const auto freeze = UserFolder(root, SlotEffect::Freeze);
  assert(NamedUserFile(freeze, "My " + Utf8(freeze.filename())) == freeze / "My Freeze - Hold.json");
  assert(NamedUserFile(folder, "\xc3\x89" "cho \xe6\x9d\xb1\xe4\xba\xac") == folder / user_paths::FromUtf8("\xc3\x89" "cho \xe6\x9d\xb1\xe4\xba\xac.json"));
  for (const std::string name : {"", " ", ".", "..", ".json", "../outside", "/outside", "C:\\outside", "a/b", "a\\b",
                                 "a:b", "a*", "a?", "a\"", "a<", "a>", "a|", "a.", "CON", "aux.json", "COM1", "lpt9.txt"})
  {
    bool rejected = false;
    try { NamedUserFile(folder, name); } catch (const std::exception&) { rejected = true; }
    assert(rejected);
  }
  bool rejected = false;
  try { NamedUserFile({}, "My crusher"); } catch (const std::exception&) { rejected = true; }
  assert(rejected);
  const auto file = NamedUserFile(folder, "My crusher");
  const auto values = SlotDefaultValues(SlotEffect::Bitcrusher);
  SaveUser(file, SlotEffect::Bitcrusher, values);
  // The same disk read the menu performs must find the new preset without a library scan.
  const auto presets = LoadUser({root}, SlotEffect::Bitcrusher);
  assert(presets.size() == 1 && presets[0].name == "My crusher" && presets[0].path == file);
  assert(Matches(SlotEffect::Bitcrusher, presets[0].values, values));

  // Deeply nested JSON inside unknown fields must be rejected instead of risking stack overflow.
  {
    const auto deepFile = folder / "Deep.json";
    auto doc = ToJson(SlotEffect::Bitcrusher, values);
    std::string deep = doc.dump();
    assert(!deep.empty() && deep.back() == '}');
    deep.pop_back();
    deep += R"(,"extra":)" + std::string(140, '[') + "0" + std::string(140, ']') + "}";
    assert(deep.size() < kUserMaximumBytes);
    rig_preset::WriteAtomically(deepFile, deep);
    int unreadable = 0;
    const auto loaded = LoadUser({root}, SlotEffect::Bitcrusher, &unreadable);
    assert(unreadable == 1 && loaded.size() == 1 && loaded[0].name == "My crusher");
    std::filesystem::remove(deepFile);
  }

#ifndef _WIN32
  // Dangling symlinks and unreadable subdirectories must not stop LoadUser from loading valid presets.
  {
    const auto alpha = NamedUserFile(folder, "Alpha");
    SaveUser(alpha, SlotEffect::Bitcrusher, values);
    std::error_code ec;
    std::filesystem::create_symlink(folder / "nonexistent.json", folder / "broken.json", ec);
    assert(!ec);
    const auto locked = folder / "locked";
    if (::geteuid() != 0)
    {
      std::filesystem::create_directories(locked);
      SaveUser(locked / "Hidden.json", SlotEffect::Bitcrusher, values);
      assert(::chmod(locked.c_str(), 0000) == 0);
    }
    int unreadable = 0;
    const auto loaded = LoadUser({root}, SlotEffect::Bitcrusher, &unreadable);
    if (::geteuid() != 0)
      assert(::chmod(locked.c_str(), 0755) == 0);
    assert(unreadable == 0 && loaded.size() == 2 && loaded[0].name == "Alpha" && loaded[1].name == "My crusher");
    std::filesystem::remove(folder / "broken.json", ec);
    std::filesystem::remove_all(locked, ec);
    std::filesystem::remove(alpha, ec);
  }
#endif

  // Bare relative filenames have an empty parent_path(); SaveUser must not throw on create_directories("").
  {
    struct CwdGuard
    {
      std::filesystem::path previous = std::filesystem::current_path();
      ~CwdGuard() { std::filesystem::current_path(previous); }
    } cwdGuard;
    std::filesystem::current_path(root);
    SaveUser("bare-preset.json", SlotEffect::Bitcrusher, values);
    assert(std::filesystem::is_regular_file(root / "bare-preset.json"));
    std::filesystem::remove(root / "bare-preset.json");
  }

  std::filesystem::remove_all(root);
}
