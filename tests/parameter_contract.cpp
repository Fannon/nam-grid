#include "IsolatedUserHome.h"
#include "ClapTestHost.h"
#include "ClapHostContractTests.h"
#include "../NeuralAmpModeler/ParameterLayout.h"
#include "../NeuralAmpModeler/ModuleCatalog.h"
#include <set>
#include "ModuleControlMetadata.h"
#include "../NeuralAmpModeler/PerformanceSceneState.h"

// Simulate future growth with hypothetical segment tables: appending controls to
// the last segment, then a global segment, then more slot controls, must never
// move an existing ID or change which slot/control owns it.
namespace future_layout
{
using parameter_layout::Segment;
inline constexpr int g = parameter_layout::globalControls, s = parameter_layout::slotControls;
inline constexpr auto current = std::to_array(parameter_layout::segments);
inline constexpr auto grown = [] { auto table = current; table.back().slotControls += 3; return table; }();
inline constexpr auto extended = [] {
  std::array<Segment, grown.size() + 2> table{};
  std::copy(grown.begin(), grown.end(), table.begin());
  table[grown.size()] = {2, 0};
  table[grown.size() + 1] = {0, 4};
  return table;
}();
constexpr bool Preserves(std::span<const Segment> before, std::span<const Segment> after, int globals, int controls)
{
  for (int i = 0; i < globals; ++i)
    if (parameter_layout::GlobalID(after, i) != parameter_layout::GlobalID(before, i))
      return false;
  for (int control = 0; control < controls; ++control)
    for (int slot = 0; slot < parameter_layout::slots; ++slot)
    {
      const int id = parameter_layout::SlotID(before, slot, control);
      if (id < 0 || parameter_layout::SlotID(after, slot, control) != id
          || parameter_layout::SlotOf(after, id) != slot || parameter_layout::ControlOf(after, id) != control)
        return false;
    }
  return true;
}
// The exhaustive ID comparison runs in main(): it exceeds Clang's constexpr step limit.
// New IDs are unique, contiguous and start where the previous table ended.
static_assert(parameter_layout::SlotID(grown, 0, s) == parameter_layout::Total(current));
static_assert(parameter_layout::GlobalID(extended, g) == parameter_layout::Total(grown));
static_assert(parameter_layout::SlotID(extended, 0, s + 3) == parameter_layout::Total(grown) + 2);
static_assert(parameter_layout::SlotID(extended, 15, s + 6) == parameter_layout::Total(extended) - 1);
static_assert(parameter_layout::SlotOf(extended, parameter_layout::GlobalID(extended, g + 1)) == -1);
static_assert(parameter_layout::Total(current) == kNumParams);
} // namespace future_layout

// Serial state extensions: Juno's appended mode, Trails global, then Time Change slots.
static_assert(PerformanceParam(grid_performance::Trails) == 4476);
static_assert(SlotUtilityParam(0, uDelayTimeChange) == 4477);
static_assert(SlotUtilityParam(15, uDelayTimeChange) == 4492);
static_assert(grid_performance::parameters[grid_performance::Trails].introducedIn == 11);
static_assert(kEffectParameters[uDelayTimeChange].introducedIn == 12);
// Pedal Comp's six controls (4493-4588), then Chorus Voices.
static_assert(SlotUtilityParam(0, uChorusVoices) == 4589);
static_assert(SlotUtilityParam(15, uChorusVoices) == 4604);
static_assert(kEffectParameters[uChorusVoices].introducedIn == 14);
static_assert(SlotUtilityParam(0, uSpringTank) == 4605);
static_assert(SlotUtilityParam(15, uSpringTank) == 4620);
static_assert(kEffectParameters[uSpringTank].introducedIn == 15);
static_assert(SlotUtilityParam(0, uDynamicEQFrequency) == 4621);
static_assert(SlotUtilityParam(15, uDynamicEQMix) == 4748);
static_assert(kEffectParameters[uDynamicEQFrequency].introducedIn == 16 && kEffectParameters[uDynamicEQMix].introducedIn == 16);
static_assert(SlotUtilityParam(0, uTransientShaperAttack) == 4749);
static_assert(SlotUtilityParam(15, uTransientShaperMix) == 4844);
static_assert(kEffectParameters[uTransientShaperAttack].introducedIn == 17 && kEffectParameters[uTransientShaperMix].introducedIn == 17);
static_assert(SlotUtilityParam(0, uHarmonicCrossover) == 4845);
static_assert(SlotUtilityParam(15, uHarmonicCrossover) == 4860);
static_assert(kEffectParameters[uHarmonicCrossover].introducedIn == 18);
static_assert(SlotUtilityParam(0, uMultibandDepth) == 4861);
static_assert(SlotUtilityParam(15, uMultibandThreshold) == 5036);
static_assert(kEffectParameters[uMultibandDepth].introducedIn == 19 && kEffectParameters[uMultibandThreshold].introducedIn == 19);
static_assert(SlotUtilityParam(0, uGraphicBand1) == 5037);
static_assert(SlotUtilityParam(15, uGraphicVoicing) == 5180);
static_assert(kEffectParameters[uGraphicBand1].introducedIn == 20 && kEffectParameters[uGraphicVoicing].introducedIn == 20);

static_assert(static_cast<int>(SlotEffect::Reserved63) == 63);
static_assert(static_cast<int>(SlotEffect::PitchShift) == 64);
static_assert(SlotUtilityParam(0, uPitchInterval) == 5181);
static_assert(SlotUtilityParam(15, uPitchMix) == 5260);
static_assert(kEffectParameters[uPitchInterval].introducedIn == 22 && kEffectParameters[uPitchMix].introducedIn == 22);
// Split Slope (schema 24) appends one state-only global after every previous ID.
static_assert(PerformanceParam(grid_performance::CrossoverSlope) == 5261);
static_assert(grid_performance::parameters[grid_performance::CrossoverSlope].introducedIn == 24);
static_assert(static_cast<int>(grid_performance::SplitSlopeLinkwitzRiley) == 1);
static_assert(PerformanceParam(grid_performance::LaneMode) == 5262);
static_assert(PerformanceParam(grid_performance::LaneABalance) == 5263);
static_assert(PerformanceParam(grid_performance::LaneBBalance) == 5264);
static_assert(grid_performance::parameters[grid_performance::LaneMode].introducedIn == 25);
static_assert(grid_performance::StateOnly(grid_performance::LaneMode));
static_assert(!grid_performance::StateOnly(grid_performance::LaneABalance));
static_assert(SlotUtilityParam(0, uNoiseTrackingMode) == 5297);
static_assert(SlotUtilityParam(15, uNoiseTrackingMode) == 5312);
static_assert(kEffectParameters[uNoiseTrackingMode].introducedIn == 28);
static_assert(IsAlgorithmMode(uNoiseTrackingMode));
static_assert(SlotUtilityParam(0, uNoiseProtectAttack) == 5313);
static_assert(SlotUtilityParam(15, uNoiseProtectAttack) == 5328);
static_assert(kEffectParameters[uNoiseProtectAttack].introducedIn == 29);
// Noise Gate (AI) (schema 30) appends one module and four slot controls after every previous ID.
static_assert(static_cast<int>(SlotEffect::AIGate) == 65);
static_assert(SlotUtilityParam(0, uAIGateReduction) == 5329);
static_assert(SlotUtilityParam(15, uAIGateAttackProtection) == 5392);
static_assert(kEffectParameters[uAIGateReduction].introducedIn == 30
              && kEffectParameters[uAIGateAttackProtection].introducedIn == 30);
// Pedal Distortion (schema 31) appends one module and nine slot controls after every previous ID.
static_assert(static_cast<int>(SlotEffect::PedalDistortion) == 66);
static_assert(SlotUtilityParam(0, uPDistStyle) == 5393);
static_assert(SlotUtilityParam(15, uPDistMix) == 5536);
static_assert(kEffectParameters[uPDistStyle].introducedIn == 31 && kEffectParameters[uPDistMix].introducedIn == 31);
static_assert(IsAlgorithmMode(uPDistStyle));
// Granulator (schema 33) appends one module and ten slot controls after every previous ID.
static_assert(static_cast<int>(SlotEffect::Granulator) == 73);
static_assert(SlotUtilityParam(0, uGranulatorMode) == 6049);
static_assert(SlotUtilityParam(15, uGranulatorFreeze) == 6208);
static_assert(kEffectParameters[uGranulatorMode].introducedIn == 33
              && kEffectParameters[uGranulatorFreeze].introducedIn == 33);
static_assert(IsAlgorithmMode(uGranulatorMode) && !IsAlgorithmMode(uGranulatorFreeze));
// Shimmer Bloom (schema 34) appends one slot control after every previous ID.
static_assert(SlotUtilityParam(0, uShimmerBloom) == 6209);
static_assert(SlotUtilityParam(15, uShimmerBloom) == 6224);
static_assert(kEffectParameters[uShimmerBloom].introducedIn == 34);
// Filter envelope controls, Ring LFO and Volume Pedal (schema 35) append one module and
// fifteen slot controls after every previous ID.
static_assert(SlotUtilityParam(0, uFilterSensitivity) == 6225);
static_assert(SlotUtilityParam(15, uRingSweep) == 6336);
static_assert(kEffectParameters[uFilterSensitivity].introducedIn == 35 && kEffectParameters[uRingSweep].introducedIn == 35);
static_assert(static_cast<int>(SlotEffect::VolumePedal) == 74);
static_assert(SlotUtilityParam(0, uVolumePosition) == 6337);
static_assert(SlotUtilityParam(15, uVolumeCC) == 6432);
static_assert(kEffectParameters[uVolumePosition].introducedIn == 35 && kEffectParameters[uVolumeCC].introducedIn == 35);
// Ring Output joins the schema 35 segment after Volume Pedal.
static_assert(SlotUtilityParam(0, uRingOutput) == 6433 && SlotUtilityParam(15, uRingOutput) == 6448);
static_assert(kEffectParameters[uRingOutput].introducedIn == 35);
// Shimmer Density follows Ring Output in the same segment.
static_assert(SlotUtilityParam(0, uShimmerDensity) == 6449 && SlotUtilityParam(15, uShimmerDensity) == 6464);
static_assert(kEffectParameters[uShimmerDensity].introducedIn == 35);
// Cabinet IR dual-IR blending (schema 36) appends three slot controls in a new segment.
static_assert(SlotUtilityParam(0, uIRBalance) == 6465 && SlotUtilityParam(15, uIRAlign) == 6512);
static_assert(kEffectParameters[uIRBalance].introducedIn == 36 && kEffectParameters[uIRPhaseInvert].introducedIn == 36
              && kEffectParameters[uIRAlign].introducedIn == 36);

static_assert(SlotUtilityParam(0, uButterStyle) == 6513 && SlotUtilityParam(15, uButterSpeed) == 6544);
static_assert(IsAlgorithmMode(uButterStyle) && !IsAlgorithmMode(uButterSpeed));

static_assert(SlotUtilityParam(0, uLimiterMode) == 6545 && SlotUtilityParam(15, uCrushMode) == 6592);
static_assert(kEffectParameters[uCrushDrive].introducedIn == 38);
static_assert(IsAlgorithmMode(uLimiterMode) && IsAlgorithmMode(uCrushMode));
static_assert(SlotUtilityParam(0, uDynamicEQShape) == 6593 && SlotUtilityParam(15, uConsoleBassLowFreq) == 6640);
static_assert(kEffectParameters[uDynamicEQShape].introducedIn == 39 && kEffectParameters[uConsoleBassRange].introducedIn == 39
              && kEffectParameters[uConsoleBassLowFreq].introducedIn == 39);
static_assert(IsAlgorithmMode(uDynamicEQShape) && IsAlgorithmMode(uConsoleBassRange) && !IsAlgorithmMode(uConsoleBassLowFreq));
static_assert(SlotUtilityParam(0, uToneVoicing) == 6641 && SlotUtilityParam(15, uBoostVoicing) == 6688);
static_assert(kEffectParameters[uToneVoicing].introducedIn == 40 && kEffectParameters[uCutSlope].introducedIn == 40
              && kEffectParameters[uBoostVoicing].introducedIn == 40);
static_assert(IsAlgorithmMode(uToneVoicing) && IsAlgorithmMode(uCutSlope) && IsAlgorithmMode(uBoostVoicing));
static_assert(SlotUtilityParam(0, uVolumeInvert) == 6689 && SlotUtilityParam(15, uSwellRetrigger) == 6752);
static_assert(kEffectParameters[uVolumeInvert].introducedIn == 41 && kEffectParameters[uWahCC].introducedIn == 41
              && kEffectParameters[uWahVoicing].introducedIn == 41 && kEffectParameters[uSwellRetrigger].introducedIn == 41);
static_assert(!IsAlgorithmMode(uVolumeInvert) && !IsAlgorithmMode(uWahCC) && IsAlgorithmMode(uWahVoicing) && IsAlgorithmMode(uSwellRetrigger));
static_assert(SlotUtilityParam(0, uTapeHeadroom) == 6753 && SlotUtilityParam(15, uColourHeadroom) == 6784);
static_assert(kEffectParameters[uTapeHeadroom].introducedIn == 42 && kEffectParameters[uColourHeadroom].introducedIn == 42);
static_assert(IsAlgorithmMode(uTapeHeadroom) && IsAlgorithmMode(uColourHeadroom));
static_assert(SlotUtilityParam(0, uFlangerMode) == 6785 && SlotUtilityParam(15, uPitchMode) == 6896);
static_assert(kEffectParameters[uFlangerMode].introducedIn == 43 && kEffectParameters[uVibeVoicing].introducedIn == 43
              && kEffectParameters[uTremoloMode].introducedIn == 43 && kEffectParameters[uHarmonicTremMode].introducedIn == 43
              && kEffectParameters[uShiftMode].introducedIn == 43 && kEffectParameters[uVibratoRetrigger].introducedIn == 43
              && kEffectParameters[uPitchMode].introducedIn == 43);
static_assert(IsAlgorithmMode(uFlangerMode) && IsAlgorithmMode(uVibeVoicing) && IsAlgorithmMode(uTremoloMode)
              && IsAlgorithmMode(uHarmonicTremMode) && IsAlgorithmMode(uShiftMode)
              && IsAlgorithmMode(uVibratoRetrigger) && IsAlgorithmMode(uPitchMode));

// Tape Wow and Flutter (schema 44) append two slot controls after the schema-43 segment.
static_assert(SlotUtilityParam(0, uTapeWow) == 6897 && SlotUtilityParam(15, uTapeFlutter) == 6928);
static_assert(kEffectParameters[uTapeWow].introducedIn == 44 && kEffectParameters[uTapeFlutter].introducedIn == 44);
static_assert(!IsAlgorithmMode(uTapeWow) && !IsAlgorithmMode(uTapeFlutter));

static_assert(static_cast<int>(SlotEffect::StereoModule) == 75);
static_assert(SlotUtilityParam(0, uStereoFrequency) == 6961 && SlotUtilityParam(15, uTapeSpringPan) == 7120);
static_assert(kEffectParameters[uStereoFrequency].introducedIn == 46 && kEffectParameters[uTapeSpringPan].introducedIn == 46);
// Space Tape Echo reverb type (schema 48) appends one slot control after Opto Compressor.
static_assert(SlotUtilityParam(0, uOptoRatio) == 7121 && SlotUtilityParam(15, uOptoRatio) == 7136);
static_assert(SlotUtilityParam(0, uEchoReverb) == 7137 && SlotUtilityParam(15, uEchoReverb) == 7152);
static_assert(kEffectParameters[uEchoReverb].introducedIn == 48 && IsAlgorithmMode(uEchoReverb));

static_assert(SlotUtilityParam(0, uPedalLevelMatch) == 6929 && SlotUtilityParam(15, uRotaryWetOutput) == 6960);
static_assert(kEffectParameters[uPedalLevelMatch].introducedIn == 45 && kEffectParameters[uRotaryWetOutput].introducedIn == 45);
static_assert(kEffectParameters[uPedalLevelMatch].initial == 0. && kEffectParameters[uRotaryWetOutput].initial == 0.);

int main(int argc, char** argv)
{
  IsolatedUserHome userHome("nam-grid-parameter-contract"); // Never the user's settings or library.
  assert(argc == 3 || argc == 4);
  for (int p = 0; p < grid_performance::Count; ++p)
  {
    const int id = PerformanceParam(p);
    assert(id == parameter_layout::GlobalID(parameter_layout::fixedGlobals + p));
    assert(PerformanceIndex(id) == p);
  }
  for (int id = -1; id <= kNumParams + 1; ++id)
  {
    int expected = -1;
    for (int p = 0; p < grid_performance::Count; ++p)
      if (parameter_layout::GlobalID(parameter_layout::fixedGlobals + p) == id)
      {
        expected = p;
        break;
      }
    assert(PerformanceIndex(id) == expected);
  }
  assert(future_layout::Preserves(future_layout::current, future_layout::grown, future_layout::g, future_layout::s));
  assert(future_layout::Preserves(future_layout::grown, future_layout::extended, future_layout::g, future_layout::s + 3));
#ifdef _WIN32
  auto library = LoadLibraryW(std::filesystem::path(argv[1]).c_str());
  assert(library);
  auto* entry = reinterpret_cast<const clap_plugin_entry*>(GetProcAddress(library, "clap_entry"));
#else
  auto library = dlopen(argv[1], RTLD_NOW);
  assert(library);
  auto* entry = reinterpret_cast<const clap_plugin_entry*>(dlsym(library, "clap_entry"));
#endif
  assert(entry && entry->init(argv[1]));
  auto* factory = static_cast<const clap_plugin_factory*>(entry->get_factory(CLAP_PLUGIN_FACTORY_ID));
  Host host;
  auto* plugin = factory->create_plugin(factory, &host.host, factory->get_plugin_descriptor(factory, 0)->id);
  assert(plugin && plugin->init(plugin));
  const auto* params = static_cast<const clap_plugin_params*>(plugin->get_extension(plugin, CLAP_EXT_PARAMS));
  const auto* state = static_cast<const clap_plugin_state*>(plugin->get_extension(plugin, CLAP_EXT_STATE));
  assert(params && state);
  auto save = [&] {
    Stream data;
    clap_ostream stream{&data, Stream::write};
    assert(state->save(plugin, &stream));
    return data.config();
  };
  auto load = [&](const json& config) {
    Stream data;
    data.string("###nam-grid###");
    data.string(config.dump());
    clap_istream stream{&data, Stream::read};
    return state->load(plugin, &stream);
  };
  auto metadata = [&](int id) {
    clap_param_info info{};
    assert(params->get_info(plugin, id, &info));
    assert(info.id == id);
    // Text conversions capture the normalized value -> physical-unit mapping,
    // including power/log curves. CLAP doubles themselves have a 0..1 range.
    json text = json::array();
    for (double position : {0., .125, .25, .5, .75, .875, 1.})
    {
      char label[128]{};
      double value = info.min_value + position * (info.max_value - info.min_value);
      if (info.flags & CLAP_PARAM_IS_STEPPED)
        value = std::round(value);
      assert(params->value_to_text(plugin, id, value, label, sizeof(label)));
      text.push_back(label);
    }
    return json{{"id", id},
                {"name", info.name},
                {"minimum", info.min_value},
                {"maximum", info.max_value},
                {"default", info.default_value},
                {"flags", info.flags},
                {"stepped", bool(info.flags & CLAP_PARAM_IS_STEPPED)},
                {"mapping", text}};
  };
  if (argc == 3 && std::string(argv[2]) == "--module-controls")
  {
    std::cout << ModuleControlMetadata(plugin, params).dump() << '\n';
    plugin->destroy(plugin); entry->deinit();
#ifdef _WIN32
    FreeLibrary(library);
#else
    dlclose(library);
#endif
    return 0;
  }
  TestClapHostContract(plugin, host);
  const auto* descriptor = factory->get_plugin_descriptor(factory, 0);
  const std::filesystem::path fixture = argv[2];
  if (argc == 4)
  {
    assert(std::string(argv[3]) == "--record");
    json snapshot{{"baseline", "nam-grid 0.1.0 host layout; algorithm selectors are state only"},
                  {"plugin", {{"clap_id", descriptor->id}, {"vendor", descriptor->vendor}, {"name", descriptor->name}}},
                  {"state_schema", kEffectStateSchema},
                  {"slot", json::array()},
                  {"global", json::array()},
                  {"algorithms", json::object()},
                  {"modules", json::object()}};
    for (int control = 0; control < parameter_layout::slotControls; ++control)
    {
      snapshot["slot"].push_back(metadata(SlotParam(0, control)));
      const int p = control - parameter_layout::standardControls;
      if (p >= 0 && IsAlgorithmMode(p))
        for (const auto& mode : AlgorithmIdentities(p))
          snapshot["algorithms"][kEffectParameters[p].name][mode.key] = mode.value;
    }
    for (int index = 0; index < parameter_layout::globalControls; ++index)
      snapshot["global"].push_back(metadata(parameter_layout::GlobalID(index)));
    for (int effect = 0; effect <= static_cast<int>(SlotEffect::Last); ++effect)
      if (IsValidSlotEffect(static_cast<SlotEffect>(effect)))
        snapshot["modules"][SlotEffectName(static_cast<SlotEffect>(effect))] = effect;
    std::ofstream(fixture) << snapshot.dump(2) << '\n';
  }
  json snapshot;
  std::ifstream(fixture) >> snapshot;
  assert(snapshot["plugin"]["clap_id"] == descriptor->id && snapshot["plugin"]["vendor"] == descriptor->vendor
         && snapshot["plugin"]["name"] == descriptor->name);
  assert(params->count(plugin) == kNumParams);
  assert(snapshot["slot"].size() <= parameter_layout::slotControls);
  for (int slot = 0; slot < 16; ++slot)
    for (int control = 0; control < snapshot["slot"].size(); ++control)
    {
      const int id = SlotParam(slot, control);
      auto expected = snapshot["slot"][control];
      // Slot 0's name begins "Pre 1 "; every slot shares the remaining control name.
      expected["id"] = expected["id"].get<int>() + slot;
      expected["name"] = GridSlotName(slot) + " " + expected["name"].get<std::string>().substr(6);
      auto actual = metadata(id);
      const int p = control - parameter_layout::standardControls;
      if (p >= 0 && IsAlgorithmMode(p))
      {
        // Algorithm menus may grow. Their integer identities remain frozen, and
        // unlike musical controls they must never acquire automation flags.
        assert(!(actual["flags"].get<int>() & CLAP_PARAM_IS_AUTOMATABLE));
        assert(actual["maximum"].get<double>() >= expected["maximum"].get<double>());
        actual.erase("maximum");
        expected.erase("maximum");
        actual.erase("mapping");
        expected.erase("mapping");
      }
      if (actual != expected)
        std::cerr << "Parameter contract changed: " << expected << "\nActual: " << actual << '\n';
      assert(actual == expected);
    }
  for (auto expected : snapshot["global"])
  {
    const int id = expected["id"].get<int>();
    auto actual = metadata(id);
    if (IsStateOnlyParam(id))
    {
      // Matrix routing lists may grow like algorithm menus, and never become automatable.
      assert(!(actual["flags"].get<int>() & CLAP_PARAM_IS_AUTOMATABLE));
      assert(actual["maximum"].get<double>() >= expected["maximum"].get<double>());
      for (auto* entry : {&actual, &expected}) { entry->erase("maximum"); entry->erase("mapping"); }
    }
    if (actual != expected)
      std::cerr << "Parameter contract changed: " << expected << "\nActual: " << actual << '\n';
    assert(actual == expected);
  }
  // New globals live after all pre-existing slot IDs; ownership and metadata must
  // follow the segment map rather than assuming globals are one contiguous bank.
  for (int p = grid_performance::LFO2Shape; p < grid_performance::Count; ++p)
  {
    const int id = PerformanceParam(p);
    assert(id >= parameter_layout::SlotID(15, parameter_layout::SlotControlIndex(uParamLowMode)) + 1);
    assert(PerformanceIndex(id) == p && SlotControlOwner(id) == -1);
    const auto actual = metadata(id);
    assert(actual["name"] == grid_performance::parameters[p].name);
    assert(bool(actual["flags"].get<int>() & CLAP_PARAM_IS_AUTOMATABLE) == !grid_performance::StateOnly(p));
  }
  for (int p = 0; p < kUtilityControls; ++p)
    if (IsAlgorithmMode(p))
    {
      const auto& key = kEffectParameters[p].name;
      const auto saved = snapshot["algorithms"].find(key);
      if (saved == snapshot["algorithms"].end())
        continue; // Newly appended family.
      for (const auto& [identity, value] : saved->items())
      {
        const auto modes = AlgorithmIdentities(p);
        assert(std::any_of(
          modes.begin(), modes.end(), [&](const auto& mode) { return identity == mode.key && value == mode.value; }));
      }
    }
  // Module IDs are permanent; display names may change only by re-recording a reviewed baseline.
  for (const auto& [name, id] : snapshot["modules"].items())
    assert(IsValidSlotEffect(static_cast<SlotEffect>(id.get<int>()))
           && name == SlotEffectName(static_cast<SlotEffect>(id.get<int>())));
  std::set<int> moduleIDs;
  for (const auto& group : nam_library::kModuleGroups)
    for (auto effect : group.effects)
      assert(moduleIDs.insert(static_cast<int>(effect)).second && IsValidSlotEffect(effect));

  // All selectors, all current choices and all slots must survive state recall.
  // Scenes retain raw algorithm identities too; no normalized values are saved.
  const auto base = save();
  // Loading the predecessor after Follow restores Fixed in the live rig and
  // delta scenes. Legacy partial scenes must retain their omitted controls.
  auto expectedTracking = base;
  expectedTracking["SlotEffects"][0] = static_cast<int>(SlotEffect::NoisePrint);
  expectedTracking["SlotPaths"][0] = expectedTracking["SlotHashes"][0] = "";
  expectedTracking["Pre 1 Noise Sensitivity"] = 4.5;
  expectedTracking["NoisePrintProfiles"][0] = {{"version", 1}, {"power", std::vector<double>(noise_print::bands, 1.e-6)}};
  expectedTracking["PerformanceScenes"][0]["Pre 1 Noise Sensitivity"] = 2.5;
  expectedTracking["PerformanceSceneDeltas"][1] = {{"Pre 1 Noise Sensitivity", 2.5}};
  for (int slot = 0; slot < 16; ++slot)
    expectedTracking["PerformanceScenes"][0][GridSlotName(slot) + " Noise Tracking"] = 0.;
  auto trackingState = expectedTracking;
  for (int slot = 0; slot < 16; ++slot)
  {
    const auto key = GridSlotName(slot) + " Noise Tracking";
    trackingState[key] = 1.;
    trackingState["PerformanceScenes"][0][key] = 1.;
  }
  assert(load(trackingState));
  assert(save() == trackingState);
  auto legacyTracking = expectedTracking;
  legacyTracking["schema"] = 27;
  for (int slot = 0; slot < 16; ++slot)
  {
    const auto key = GridSlotName(slot) + " Noise Tracking";
    legacyTracking.erase(key);
    for (auto& scene : legacyTracking["PerformanceScenes"]) scene.erase(key);
  }
  assert(load(legacyTracking));
  for (int slot = 0; slot < 16; ++slot)
    expectedTracking["PerformanceScenes"][0].erase(GridSlotName(slot) + " Noise Tracking");
  const auto migratedTracking = save();
  if (migratedTracking != expectedTracking)
    std::cerr << "Tracking migration changed: " << json::diff(expectedTracking, migratedTracking) << '\n';
  assert(migratedTracking == expectedTracking);
  auto expandedTracking = migratedTracking;
  assert(performance_scenes::Expand(expandedTracking,
    performance_scenes::Baseline(migratedTracking, [&](int i) { return metadata(i)["name"].get<std::string>(); })));
  assert(expandedTracking["PerformanceScenes"][1]["Pre 1 Noise Tracking"] == 0.);
  assert(!expandedTracking["PerformanceScenes"][0].contains("Pre 1 Noise Tracking"));
  // Older states gain the declared Protect attack default (100%), also after a
  // project that had turned it off.
  auto protectedRig = base;
  for (int slot = 0; slot < 16; ++slot)
  {
    assert(protectedRig[GridSlotName(slot) + " Noise Protect Attack"] == 100.);
    protectedRig[GridSlotName(slot) + " Noise Protect Attack"] = 0.;
  }
  assert(load(protectedRig));
  auto oldAttackRig = base;
  oldAttackRig["schema"] = 28;
  for (int slot = 0; slot < 16; ++slot)
    oldAttackRig.erase(GridSlotName(slot) + " Noise Protect Attack");
  assert(load(oldAttackRig));
  assert(save() == base);
  // Released schemas and both actual predecessor layouts lack Time Change. Loading
  // one after Crossfade must restore Glide while retaining Juno-10 and Trails-11 data.
  for (int schema = kInitialEffectStateSchema; schema <= 11; ++schema)
  {
    auto expected = base;
    expected["Lane Mode"] = grid_performance::Parallel;
    if (schema >= 10)
      for (const int slot : {0, 15})
      {
        expected["SlotEffects"][slot] = static_cast<int>(SlotEffect::JunoChorus);
        expected["SlotPaths"][slot] = expected["SlotHashes"][slot] = "";
        const auto key = GridSlotName(slot) + " Juno Mode";
        expected[key] = expected["PerformanceScenes"][0][key] = 3.;
      }
    if (schema >= 11) expected["Trails"] = expected["PerformanceScenes"][0]["Trails"] = 1.;
    auto legacy = expected;
    legacy["schema"] = schema;
    const auto omit = [&](const std::string& key) {
      legacy.erase(key);
      for (auto& scene : legacy["PerformanceScenes"]) scene.erase(key);
    };
    for (int p = 0; p < grid_performance::Count; ++p)
      if (grid_performance::parameters[p].introducedIn > schema) omit(grid_performance::parameters[p].name);
    for (int p = 0; p < kUtilityControls; ++p)
      if (kEffectParameters[p].introducedIn > schema)
        for (int slot = 0; slot < 16; ++slot) omit(GridSlotName(slot) + " " + kEffectParameters[p].name);
    auto crossfade = base;
    for (int slot = 0; slot < 16; ++slot)
      crossfade[GridSlotName(slot) + " " + kEffectParameters[uDelayTimeChange].name] = 1.;
    assert(load(crossfade));
    assert(load(legacy));
    assert(save() == expected);
  }
  assert(load(base));
  // Schema 29 predates the AI gate. Its declared defaults must restore after
  // automation, in both projects and scene snapshots.
  {
    auto legacy = base;
    legacy["schema"] = 29;
    auto changed = base;
    for (int slot = 0; slot < 16; ++slot)
    {
      const auto key = GridSlotName(slot) + " " + kEffectParameters[uAIGateAttackProtection].name;
      legacy.erase(key);
      for (auto& scene : legacy["PerformanceScenes"]) scene.erase(key);
      changed[key] = 100.;
    }
    assert(load(changed));
    assert(load(legacy));
    assert(save() == base);
  }
  // Schema 30 predates Pedal Distortion: its controls restore their declared defaults.
  {
    auto legacy = base;
    legacy["schema"] = 30;
    auto changed = base;
    for (int slot = 0; slot < 16; ++slot)
      for (int p = uPDistStyle; p <= uPDistMix; ++p)
      {
        const auto key = GridSlotName(slot) + " " + kEffectParameters[p].name;
        legacy.erase(key);
        for (auto& scene : legacy["PerformanceScenes"]) scene.erase(key);
        if (p == uPDistGain) changed[key] = 90.;
      }
    assert(load(changed));
    assert(load(legacy));
    assert(save() == base);
  }
  // Schema 32 predates the Granulator: its controls restore their declared defaults.
  {
    auto legacy = base;
    legacy["schema"] = 32;
    auto changed = base;
    for (int slot = 0; slot < 16; ++slot)
      for (int p = uGranulatorMode; p <= uGranulatorFreeze; ++p)
      {
        const auto key = GridSlotName(slot) + " " + kEffectParameters[p].name;
        legacy.erase(key);
        for (auto& scene : legacy["PerformanceScenes"]) scene.erase(key);
        if (p == uGranulatorActivity) changed[key] = 80.;
        if (p == uGranulatorMode) changed[key] = static_cast<int>(effect_modes::GranulatorMode::PickBurst);
      }
    assert(load(changed));
    assert(load(legacy));
    assert(save() == base);
  }
  // Older schemas lack the newest controls, which restore the defaults that keep the
  // released Shimmer, Filter and Ring Modulator sound: schema 33 predates Shimmer Bloom,
  // schema 34 the filter envelope controls, Ring LFO and Volume Pedal.
  for (const auto [schema, first] : {std::pair{33, static_cast<int>(uShimmerBloom)}, std::pair{34, static_cast<int>(uFilterSensitivity)}})
  {
    auto legacy = base;
    legacy["schema"] = schema;
    auto changed = base;
    for (int slot = 0; slot < 16; ++slot)
      for (int p = first; p <= uShimmerDensity; ++p)
      {
        const auto key = GridSlotName(slot) + " " + kEffectParameters[p].name;
        legacy.erase(key);
        for (auto& scene : legacy["PerformanceScenes"]) scene.erase(key);
        changed[key] = kEffectParameters[p].maximum;
      }
    assert(load(changed));
    assert(load(legacy));
    assert(save() == base);
  }
  // Future controls must explicitly declare their introduction version so this
  // original baseline preset gains defaults without losing any existing values.
  auto historical = base;
  historical["schema"] = snapshot["state_schema"];
  for (int p = 0; p < grid_performance::Count; ++p)
    if (grid_performance::parameters[p].introducedIn > snapshot["state_schema"].get<int>())
      historical.erase(grid_performance::parameters[p].name);
  for (int p = static_cast<int>(snapshot["slot"].size()) - parameter_layout::standardControls;
       p < kUtilityControls; ++p)
    for (int slot = 0; slot < 16; ++slot)
      historical.erase(GridSlotName(slot) + " " + kEffectParameters[p].name);
  assert(load(historical));
  auto historicalExpected = base;
  historicalExpected["Lane Mode"] = grid_performance::Parallel;
  assert(save() == historicalExpected);
  for (int p = 0; p < kUtilityControls; ++p)
    if (IsAlgorithmMode(p))
      for (const auto& mode : AlgorithmIdentities(p))
      {
        auto config = base;
        for (int slot = 0; slot < 16; ++slot)
        {
          const auto name = GridSlotName(slot) + " " + kEffectParameters[p].name;
          config[name] = mode.value;
          config["PerformanceScenes"][0][name] = mode.value;
        }
        assert(load(config));
        assert(save() == config);
      }
  // Schema 7 rigs receive only schema 8 defaults; existing IR and older
  // controls remain exactly as saved. New controls also survive scene recall.
  auto schema7 = base;
  schema7["schema"] = 7;
  auto extendedControls = base;
  for (int p = uToneMidFrequency; p < kUtilityControls; ++p)
    for (int slot = 0; slot < 16; ++slot)
    {
      const auto key = GridSlotName(slot) + " " + kEffectParameters[p].name;
      schema7.erase(key);
      for (auto& scene : schema7["PerformanceScenes"]) scene.erase(key);
      extendedControls[key] = kEffectParameters[p].maximum;
      // Held audio (Granulator Freeze) is transient and never scene state.
      if (p != uGranulatorFreeze) extendedControls["PerformanceScenes"][0][key] = kEffectParameters[p].maximum;
    }
  assert(load(schema7)); assert(save() == base);
  assert(load(extendedControls)); assert(save() == extendedControls);
  auto incomplete = extendedControls;
  incomplete.erase("Post 4 LoFi Drive");
  assert(!load(incomplete)); assert(save() == extendedControls);
  assert(load(base));
  for (int p = 0; p < kUtilityControls; ++p)
    if (IsAlgorithmMode(p))
      for (double invalid : {-1., .5, kEffectParameters[p].maximum + 1.})
      {
        const auto name = GridSlotName(15) + " " + kEffectParameters[p].name;
        auto bad = base;
        bad[name] = invalid;
        assert(!load(bad));
        assert(save() == base);
        bad = base;
        bad["PerformanceScenes"][0][name] = invalid;
        assert(!load(bad));
        assert(save() == base);
      }
  // The unreleased monitor module was removed; reject it before mutating a rig.
  for (int slot : {0, 15})
  {
    auto bad = base;
    bad["SlotEffects"][slot] = 63;
    assert(!load(bad));
    assert(save() == base);
  }
  // A real predecessor state with full snapshots must re-save as deltas without
  // changing its scene values. This fails on the old, full-copy serializer.
  auto sceneBaseline = performance_scenes::Baseline(base, [&](int i) { return metadata(i)["name"].get<std::string>(); });
  auto fullScenes = base;
  fullScenes["schema"] = 22; fullScenes.erase("PerformanceSceneDeltas");
  fullScenes["PerformanceScenes"] = json::array({sceneBaseline, sceneBaseline, sceneBaseline});
  assert(load(fullScenes));
  auto compactScenes = save();
  assert(compactScenes.dump().size() < fullScenes.dump().size() / 2);
  assert(compactScenes["PerformanceSceneDeltas"][0].is_object() && compactScenes["PerformanceSceneDeltas"][0].empty());
  auto expandedScenes = compactScenes;
  assert(performance_scenes::Expand(expandedScenes, sceneBaseline));
  assert(expandedScenes["PerformanceScenes"] == fullScenes["PerformanceScenes"]);
  auto invalidDelta = compactScenes;
  invalidDelta["PerformanceSceneDeltas"][0]["Output"] = "invalid";
  assert(!load(invalidDelta)); assert(save() == compactScenes);
  assert(load(base));
  plugin->destroy(plugin);
  entry->deinit();
#ifdef _WIN32
  FreeLibrary(library);
#else
  dlclose(library);
#endif
  std::cout << "Parameter compatibility: frozen 0.1.0 IDs/mappings, append-only growth, all algorithms/modules, "
               "preset/scene recall and atomic rejection passed\n";
}
