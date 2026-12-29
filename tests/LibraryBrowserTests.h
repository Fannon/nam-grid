#pragma once
#include "CaptureArtwork.h"
#include "LibraryBrowser.h"

inline void TestLibraryBrowser(const std::filesystem::path& fixtureRoot)
{
  using namespace nam_library;
  // Catalog abbreviations expand to searchable hints without replacing metadata.
  Capture tagged;
  tagged.path = "TWO CRS + BAD Era 30 - Edge - BAL3 KOT SM57 Gain 5 - Cab - AMG.nam";
  tagged.maker = "Explicit maker"; tagged.model = "Explicit model";
  tagged.hints = InferFilenameHints(tagged);
  const auto hints = HintText(tagged);
  assert(hints.find("vendor: Two-Rock") != std::string::npos && hints.find("vendor: Bad Cat") != std::string::npos);
  assert(hints.find("creator: AmalgamAudio") != std::string::npos);
  assert(hints.find("eq: Balanced variant 3") != std::string::npos);
  assert(hints.find("chain: King of Tone") != std::string::npos && hints.find("mic/cab: Shure SM57") != std::string::npos);
  assert(hints.find("settings: Gain 5") != std::string::npos && tagged.maker == "Explicit maker" && tagged.model == "Explicit model");
  Snapshot hintLibrary; hintLibrary.captures = {tagged};
  assert(Browse(hintLibrary, FileKind::NAM, "maker:\"two-rock\" creator:amalgam eq:balanced gain:breakup").size() == 1);
  assert(Browse(hintLibrary, FileKind::NAM, "\"king of tone\" shure -creator:junkie").size() == 1);
  assert(Browse(hintLibrary, FileKind::NAM, "-eq:balanced").empty());
  assert((Filter{"AmalgamAudio balanced", -1}.Matches(tagged)));
  Capture color; color.path = "Y BAE 1073 CO DI.nam"; color.hints = InferFilenameHints(color);
  assert(HintText(color, "gain") == "gain: Color" && HintText(color, "model") == "model: BAE 1073MP");
  Capture culture; culture.source = "Library"; culture.path = std::filesystem::path("Library") / "Distortion" / "Culture Vulture HIGH OD.nam";
  culture.hints = InferLibraryHints(culture);
  assert(HintText(culture, "model") == "model: Thermionic Culture Culture Vulture");
  assert(HintText(culture, "vendor") == "vendor: Thermionic Culture"); // The folder does not name MXR's Distortion+.
  Capture freeform; freeform.path = "Vintage Marshall Plexi e906.nam"; freeform.hints = InferFilenameHints(freeform);
  assert(HintText(freeform, "vendor") == "vendor: Marshall" && HintText(freeform, "mic/cab") == "mic/cab: Sennheiser e906");
  assert(HintText(freeform, "model") == "model: Marshall Plexi"); // Unknown units still name their family.
  assert(HintText(freeform, "channel").empty());
  Capture borrowed; borrowed.path = "Vintage Fender Twin Reverb SM57.nam"; borrowed.hints = InferFilenameHints(borrowed);
  assert(HintText(borrowed, "channel").empty() && HintText(borrowed, "model") == "model: Fender Twin Reverb");
  Capture compact; compact.path = "A FEN DLX CL.nam"; compact.hints = InferFilenameHints(compact);
  assert(HintText(compact).find("model: Fender Deluxe Reverb Reissue") != std::string::npos);
  assert(Search("fender \"deluxe reverb\" gain:clean").Score(compact) >= 0);
  Capture dual; dual.path = "DUAL CRS-ER30 Drive BAL KLN CAB.nam"; dual.hints = InferFilenameHints(dual);
  const auto dualModels = DetailValues(dual, "model");
  assert((dualModels == std::vector<std::string>{"Two-Rock CRS", "Bad Cat Era 30"}));
  for (const auto& value : dualModels) assert(Search(DetailQuery("model", value)).Score(dual) >= 0);
  const auto dualVendors = DetailValues(dual, "vendor");
  assert(dualVendors.size() == 2);
  for (const auto& value : dualVendors) assert(Search(DetailQuery("vendor", value)).Score(dual) >= 0);
  Capture quoted; quoted.model = "My \"Custom\" Amp";
  assert(Search(DetailQuery("model", quoted.model)).Score(quoted) >= 0);
  Capture metadataVendor; metadataVendor.maker = "My Studio";
  assert(Search(DetailQuery("vendor", metadataVendor.maker)).Score(metadataVendor) >= 0);
  Capture unknown; unknown.path = "FENderish unbalanced AMGain MARvel.nam";
  assert(InferFilenameHints(unknown).empty());
  unknown.path = "MAR JTM45 - Clean - Mesa OS - Cab - TNJ.nam"; unknown.hints = InferFilenameHints(unknown);
  assert(HintText(unknown, "vendor") == "vendor: Marshall");
  assert(HintText(unknown, "creator") == "creator: Tone Junkie");
  Capture ir; ir.path = "Mesa2x12 V30_SM57_BAL.wav"; ir.kind = FileKind::IR; ir.hints = InferFilenameHints(ir);
  assert(Search("shure balanced \"vintage 30\"").Score(ir) >= 0 && HintText(ir, "format").empty());
  // IR names carry gear, not NAM knobs: V60, M251, C800 and M7 stay out of settings.
  const auto irHints = [](const std::filesystem::path& path) {
    Capture file; file.path = path; file.kind = FileKind::IR; file.isIR = true; file.hints = InferFilenameHints(file);
    return file;
  };
  const auto ownHammer = irHints("OH 412 MES-ST V60 421+57-M+.wav");
  assert(HintText(ownHammer, "settings").empty() && HintText(ownHammer, "creator") == "creator: OwnHammer");
  assert(HintText(ownHammer, "model") == "model: Mesa 4x12 Standard" && HintText(ownHammer, "vendor") == "vendor: Mesa Boogie");
  assert(HintText(ownHammer, "speaker") == "speaker: Celestion Vintage 30 (V60)" && HintText(ownHammer, "category") == "category: Cabinet");
  const auto ownHammerMics = HintText(ownHammer, "mic/cab");
  assert(ownHammerMics.find("4x12 cabinet") != std::string::npos && ownHammerMics.find("Sennheiser MD421") != std::string::npos
         && ownHammerMics.find("Shure SM57") != std::string::npos);
  const auto celestion = irHints("G12M Creambk 112 C All+Room Stereo Celestion.wav");
  assert(HintText(celestion, "speaker") == "speaker: Celestion G12M-65 Creamback" && HintText(celestion, "format") == "format: Stereo");
  assert(HintText(celestion, "category") == "category: Cabinet"); // A room mic does not make it a Room IR.
  assert(HintText(celestion, "mic/cab").find("Closed back") != std::string::npos);
  const auto acoustic = irHints("Y Tay816 M251 SB1.wav");
  assert(HintText(acoustic, "vendor") == "vendor: Taylor" && HintText(acoustic, "category") == "category: Acoustic");
  assert(HintText(acoustic, "settings").empty() && HintText(acoustic, "mic/cab").find("Soundboard pickup") != std::string::npos);
  assert(HintText(irHints("BM7 Boston Hall A.wav"), "category") == "category: Hall");
  assert(HintText(irHints("BM7 Boston Hall A.wav"), "model") == "model: Bricasti M7");
  // Ordinary words stay ordinary: none of these name a vendor, a creator or a cabinet.
  for (const auto* name : {"Art Museum.wav", "Amp Spring Bright.wav", "Bad Flanging.wav", "Sun Plate.wav", "Ping-Pong Malfunction.wav", "M7 Nonlin A.wav", "PCM Room B1.wav", "Fair Hall.wav"})
  {
    const auto word = irHints(name);
    assert(HintText(word, "vendor").empty() && HintText(word, "creator").empty() && HintText(word, "settings").empty());
    assert(HintText(word, "mic/cab").empty() && HintText(word, "speaker").empty());
  }
  assert(HintText(irHints("Spring 412.wav"), "mic/cab").empty()); // A bare number needs other cabinet evidence.
  // The rules hold for names from other libraries, not only for the vocabulary's own examples.
  const auto foreign = irHints("York Audio Marshall 1960BV 4x12 G12T75 SM57 Cap Edge Closed 48k.wav");
  assert(HintText(foreign, "creator") == "creator: York Audio" && HintText(foreign, "vendor") == "vendor: Marshall");
  assert(HintText(foreign, "model") == "model: Marshall 1960BV" && HintText(foreign, "speaker") == "speaker: Celestion G12T-75");
  const auto foreignMics = HintText(foreign, "mic/cab");
  assert(foreignMics.find("Cap edge") != std::string::npos && foreignMics.find("Dust cap") == std::string::npos);
  assert(foreignMics.find("Closed back") != std::string::npos && HintText(foreign, "format") == "format: 48 kHz");
  assert(HintText(irHints("Marshall4x12_e906_OffAxis.wav"), "vendor") == "vendor: Marshall");
  assert(HintText(irHints("Ampeg SVT 8x10 RE20.wav"), "category") == "category: Bass cabinet");
  assert(HintText(irHints("Fender Twin SM57.wav"), "category") == "category: Cabinet"); // Vendor plus mic, no size.
  assert(HintText(irHints("Gibson J-45 U87.wav"), "category") == "category: Acoustic"); // Gibson also makes amps.
  assert(HintText(irHints("Gold Hall Edge Blue.wav"), "speaker").empty()); // Speaker words need a cabinet.
  assert(HintText(irHints("Gold Hall Edge Blue.wav"), "mic/cab").empty());
  assert(HintText(irHints("Trash Pz7.wav"), "mic/cab") == "mic/cab: Piezo pickup"); // Numbered variants are a pattern.
  assert(HintText(irHints("Mesa Recto OS V30 57 Edge.wav"), "mic/cab").find("Shure SM57") != std::string::npos);
  assert(HintText(irHints("Fender 57 Deluxe.wav"), "mic/cab").empty()); // A year, not a mic.
  assert(HintText(irHints("Ampeg SVT-810 RE20.wav"), "category") == "category: Bass cabinet");
  assert(HintText(irHints("Vox_AC30_Blue_Alnico_Ribbon.wav"), "speaker") == "speaker: Celestion Alnico Blue");
  assert(HintText(irHints("Martin D-28 Neumann U87.wav"), "category") == "category: Acoustic");
  assert(HintText(irHints("Mandolin - Gibson Wayne Benson - DPA 4011.wav"), "vendor").empty());
  assert(HintText(irHints("York Audio Marshall SM57.wav"), "category") == "category: Cabinet");
  assert(HintText(irHints("Delay 200ms.wav"), "format").empty()); // A delay time, not the file's length.
  // A place or a joke name is not gear; reverb brands still name their reverbs.
  assert(HintText(irHints("Orange County Arena.wav"), "vendor").empty());
  assert(HintText(irHints("Marshall Stacks Cafe Hall.wav"), "vendor").empty());
  assert(HintText(irHints("Lexicon Large Hall.wav"), "vendor") == "vendor: Lexicon");
  Capture packed; packed.kind = FileKind::IR; packed.isIR = true; packed.gear = Gear::Cabinet; packed.source = "Library";
  const auto folderCategory = [&](const std::filesystem::path& path) {
    packed.path = path; packed.hints = InferLibraryHints(packed);
    return HintText(packed, "category");
  };
  assert(folderCategory("Library/Packs/Room/09 Springs/Gentle.wav") == "category: Spring");
  assert(folderCategory("Library/Packs/Room/04 Made for Drums/Snap.wav").empty()); // A pack's name is not a type.
  assert(folderCategory("Library/Packs/faIR/Mono_Bushlyerine_Tube.wav") == "category: Cabinet");
  assert(folderCategory("Library/Bass IRs/Fender 2x10 D112.wav") == "category: Bass cabinet");
  assert(folderCategory("Library/Packs/Redwirez/Thing.wav") == "category: Cabinet"); // Makers of cabinet IRs.
  packed.source = "AUDIO IR Space";
  assert(folderCategory("AUDIO IR Space/Trash/Body/Thump.wav").empty()); // Neither is the library root's.
  Capture rig = tagged; rig.kind = FileKind::RigPreset;
  assert(InferFilenameHints(rig).empty());
  Capture revised;
  revised.path = "VOX AC30 TB Super Twin 1964 + FEN Super Reverb 1965 - Edge - Boost WRM KLN Mesa412OS V30 SM57 - Cab - AA.nam";
  revised.hints = InferFilenameHints(revised);
  assert((DetailValues(revised, "model") == std::vector<std::string>{"VOX AC30 Top Boost Super Twin 1964", "Fender Super Reverb 1965"}));
  assert(HintText(revised, "gain") == "gain: Edge of breakup"); // Boost is a setting, not another gain category.
  assert(Search("creator:AMG model:TB30 eq:WRM speaker:V30").Score(revised) >= 0);
  assert(Search("-creator:AMG").Score(revised) < 0);
  assert((Filter{"AMG TB30", -1}.Matches(revised)));
  assert(HintText(revised, "mic/cab").find("Mesa Rectifier Oversized") != std::string::npos);
  assert(HintText(revised, "settings").find("Volume 30") == std::string::npos); // V30 is a speaker.
  revised.path = "VOX AC30 Top Boost 1965 - Clean - Cab - TNJ.nam"; revised.hints = InferFilenameHints(revised);
  assert(HintText(revised, "gain") == "gain: Clean" && HintText(revised, "channel").empty());
  revised.path = "MES Badlander 100W - Crunch - Bold Clean CleanPushed2 Fredman1 - Cab - 2DR.nam";
  revised.hints = InferFilenameHints(revised);
  assert(HintText(revised, "gain") == "gain: Crunch");
  revised.path = "BOSS AD-2 Acoustic Preamp - Color - Resonance 75pct - LEM.nam"; revised.hints = InferFilenameHints(revised);
  assert(HintText(revised, "settings") == "settings: Resonance 75%");
  revised.path = "UAD 610-B - Clean - Gain -10 Line Input EQ Off - GLU.nam"; revised.hints = InferFilenameHints(revised);
  assert(HintText(revised, "settings").find("Gain -10") != std::string::npos);
  revised.path = "WIZ Modern Classic MCII - High Gain - Ch3 G7 V6 - Head - AA.nam"; revised.hints = InferFilenameHints(revised);
  assert(HintText(revised, "vendor") == "vendor: Wizard");
  assert(HintText(revised, "format") == "format: Direct input (no cabinet)");
  assert(HintText(revised, "settings").find("Gain 7") != std::string::npos);
  revised.path = "FEN Super Head - Clean - BAL - Cab - AA.nam"; revised.hints = InferFilenameHints(revised);
  assert(HintText(revised, "format") == "format: Amp + Cab"); // A model name does not override the format field.
  revised.path = "I MES DRF HG.nam"; revised.hints = InferFilenameHints(revised);
  assert(Search("model:\"dual rectifier\" gain:\"high gain\"").Score(revised) >= 0);
  const auto namHints = [](const char* path) {
    Capture capture; capture.path = path; capture.hints = InferFilenameHints(capture);
    return capture;
  };
  const auto modernExport = namHints("M CR Imperial TON - Tone King Imperial Mk II Lead BAL.nam");
  assert(HintText(modernExport, "gain") == "gain: Crunch");
  assert(Search("model:imperial vendor:\"tone king\" eq:balanced").Score(modernExport) >= 0);
  assert(HintText(modernExport, "format") == "format: Amp + Cab");
  const auto dualExport = namHints("6 DR CRS+Era T+K 2X - Two-Rock CRS + Bad Cat Era 30 Warm Lead.nam");
  assert((DetailValues(dualExport, "model") == std::vector<std::string>{"Two-Rock CRS", "Bad Cat Era 30"}));
  assert(Search("vendor:\"bad cat\" chain:timmy chain:klon eq:warm").Score(dualExport) >= 0);
  const auto voxDual = namHints("7 ED AC30+SR DUAL - Vox AC30 Top Boost + Fender Super Reverb.nam");
  assert(Search("vendor:vox vendor:fender").Score(voxDual) >= 0);
  const auto superBass = namHints("3 ED Super Bass MAR - Marshall Super Bass 1968 Ch1 Warm.nam");
  assert(HintText(superBass, "settings").empty() && Search("model:\"super bass 1968\" channel:1").Score(superBass) >= 0);
  const auto rectifier = namHints("R High Gain Recto 808 MES - Mesa Boogie Dual Rectifier Rev F Red Channel.nam");
  assert(Search("gain:\"high gain\" channel:red chain:od808").Score(rectifier) >= 0);
  const auto alternateExport = namHints("21 Clean Grace 100 CST - Carstens Grace 100 Gain 3.nam");
  assert(Search("gain:clean model:\"grace 100\" vendor:carstens settings:\"gain 3\"").Score(alternateExport) >= 0);
  assert(HintText(namHints("A CL Test XX - Sample Lead.nam"), "format").empty());
  const auto unrelated = namHints("BOSS TB-2w Tone Bender - Fuzz - Vintage Grind - IDE.nam");
  assert(HintText(unrelated, "model") == "model: BOSS TB-2w Tone Bender");
  assert(HintText(unrelated, "channel").empty());
  const auto king = namHints("ANA King of Tone - Overdrive - Red OD 2 - JRO.nam");
  assert(HintText(king, "channel") == "channel: Red side");
  const auto rack = namHints("Culture Vulture HIGH OD Bias 3 Drive 15 PK1.nam");
  assert(Search("vendor:thermionic model:vulture settings:\"bias 3\"").Score(rack) >= 0);
  const auto mercury = namHints("CRR Mercury V - Crunch - Parallel2 BAL - Cab - AA.nam");
  assert(Search("channel:parallel").Score(mercury) >= 0);
  Capture folderHints; folderHints.path = "Library/Pedals/Ibanez/TS9/Take 01.nam"; folderHints.source = "Library";
  folderHints.hints = InferLibraryHints(folderHints);
  assert(HintText(folderHints, "vendor") == "vendor: Ibanez");
  assert(HintText(folderHints, "category") == "category: Pedal");
  folderHints.path = "Library/Amalgam/Fender/Clean/Take 01.nam";
  folderHints.hints = InferLibraryHints(folderHints);
  assert(Search("creator:amalgam vendor:fender gain:clean").Score(folderHints) >= 0);
  assert(HintText(folderHints, {}, 0).empty() && !HintText(folderHints, {}, 1).empty());
  folderHints.path = "Marshall/Library/Amalgam/Clean/Take 01.nam"; folderHints.source = "Marshall/Library";
  folderHints.hints = InferLibraryHints(folderHints);
  assert(HintText(folderHints, "vendor").empty()); // An ancestor outside the source is not evidence.
  folderHints.path = "Library/Fender/Marshall/Take 01.nam"; folderHints.source = "Library";
  folderHints.hints = InferLibraryHints(folderHints);
  assert(HintText(folderHints, "vendor") == "vendor: Marshall"); // Nearest folder wins.
  folderHints.path = "Library/Fender/FRI BE-100 - Crunch - FAT - AMG.nam";
  folderHints.hints = InferLibraryHints(folderHints);
  assert(HintText(folderHints, "vendor") == "vendor: Friedman"); // Filename beats folder.
  ir.path = "Library/OwnHammer/V30 Mix.wav"; ir.source = "Library"; ir.hints = InferLibraryHints(ir);
  assert(HintText(ir, "creator") == "creator: OwnHammer"); // MIX is not a NAM creator suffix in an IR.
  folderHints.path = "Library/Packs/My Pack/Creators/My Studio/Vendors/My Brand/Models/My Amp/Take.nam";
  folderHints.hints = InferLibraryHints(folderHints);
  assert(Search("creator:\"my studio\" vendor:\"my brand\" model:\"my amp\" collection:\"my pack\"").Score(folderHints) >= 0);
  Snapshot folderOrder;
  for (const auto& name : {"Zoo/Z.nam", "_Top10/A.nam", "Amps/Z/Z.nam", "Amps/_Best/A.nam", "Amps/A.nam"})
  { Capture f; f.path = std::filesystem::path("library") / name; folderOrder.captures.push_back(f); }
  const auto ordered = BrowserFolders(folderOrder, FileKind::NAM, {"library"});
  assert(ordered.size() == 7 && ordered[2].label == "_Top10" && ordered[3].label == "Amps"
         && ordered[4].label == "_Best" && ordered[5].label == "Z" && ordered[6].label == "Zoo");
  const auto root = fixtureRoot / "browser-fixtures";
  const auto captures = root / "captures", presets = root / "presets";
  std::filesystem::create_directories(captures / "Clean");
  std::filesystem::create_directories(captures / "Cleanish");
  std::filesystem::create_directories(presets / "Acoustic");
  const auto inferredFile = root / "FEN Twin - Clean - BRI - Cab - TNJ.nam";
  std::ofstream(inferredFile) << R"({"metadata":{"gear_make":"Fender","gear_model":"Twin","modeled_by":" Zo\u00eb Studio "}})";
  const auto inspected = Inspect(inferredFile, root);
  assert(HintText(inspected, "eq") == "eq: Bright EQ");
  assert(inspected.maker == "Fender" && inspected.model == "Twin" && inspected.modeledBy == "Zo\xc3\xab Studio");
  assert(Search("creator:\"zoe studio\"").Score(inspected) >= 0);
  assert(Search("zoe studio").Score(inspected) >= 0);
  assert(ReadCaptureArtwork(inspected).empty());
  {
    // The limit check happens before the PNG reaches the editor's decoder.
    auto artwork = inferredFile;
    artwork.replace_extension(".png");
    std::array<unsigned char, 24> png{
      137, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R',
      0, 0, 0, 64, 0, 0, 0, 64
    };
    const auto writePng = [&] {
      std::ofstream(artwork, std::ios::binary).write(reinterpret_cast<const char*>(png.data()), png.size());
    };
    writePng();
    assert(ReadCaptureArtwork(inspected) == std::vector<unsigned char>(png.begin(), png.end()));
    auto irArtwork = inspected;
    irArtwork.kind = FileKind::IR;
    irArtwork.path.replace_extension(".WaV");
    assert(ReadCaptureArtwork(irArtwork).size() == png.size());
    auto original = inspected;
    original.hash = ContentHash(original.path);
    auto copy = original;
    copy.path = root / "ArtworkCopy" / "Renamed.nam";
    std::filesystem::create_directories(copy.path.parent_path());
    std::filesystem::copy_file(original.path, copy.path, std::filesystem::copy_options::overwrite_existing);
    copy.hash = ContentHash(copy.path);
    auto copyArtwork = copy.path;
    copyArtwork.replace_extension(".png");
    std::filesystem::remove(copyArtwork);
    Snapshot copies;
    copies.captures = {copy, original};
    assert(ReadCaptureArtwork(copies, copy) == std::vector<unsigned char>(png.begin(), png.end()));
    auto ownPng = png;
    ownPng[19] = 32;
    std::ofstream(copyArtwork, std::ios::binary).write(reinterpret_cast<const char*>(ownPng.data()), ownPng.size());
    assert(ReadCaptureArtwork(copies, copy) == std::vector<unsigned char>(ownPng.begin(), ownPng.end()));
    std::filesystem::remove(copyArtwork);
    for (auto& file : copies.captures) file.kind = FileKind::IR;
    copy.kind = FileKind::IR;
    assert(ReadCaptureArtwork(copies, copy).size() == png.size());
    copies.captures[1].kind = FileKind::NAM;
    assert(ReadCaptureArtwork(copies, copy).empty());
    copy.kind = FileKind::NAM;
    copies.captures[1].hash = std::string(40, '1');
    assert(ReadCaptureArtwork(copies, copy).empty());
    std::filesystem::remove(copy.path);
    png[18] = 9; // 2368 px wide.
    writePng();
    assert(ReadCaptureArtwork(inspected).empty());
    png[18] = 0;
    png[0] = 0;
    writePng();
    assert(ReadCaptureArtwork(inspected).empty());
  }
  {
    auto capture = inspected;
    capture.hash = ContentHash(capture.path);
    auto path = capture.path;
    path.replace_extension(".profile.json");
    std::filesystem::remove(path);
    assert(!ReadCaptureProfile(capture));
    using json = nlohmann::json;
    auto profile = json::parse(R"({"schema":1,"output_channels":1,"summary":[{
      "low_level_band_hz":[80,4000],"gain_at_minus_30_db":6.1,"gain_at_minus_6_db":null
    }],"frequency_response":[
      {"frequency_hz":80,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":-0.8}]},
      {"frequency_hz":1000,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":6.1}]},
      {"frequency_hz":4000,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":null}]},
      {"frequency_hz":80,"input_peak_dbfs":-12,"channels":[{"fundamental_gain_db":-2.0}]}
    ],"gain_sweep":[
      {"input_peak_dbfs":-42,"channels":[{"gain_db":6.1}]},
      {"input_peak_dbfs":-30,"channels":[{"gain_db":null}]},
      {"input_peak_dbfs":-6,"channels":[{"gain_db":-4.2}]}
    ]})");
    profile["capture_sha1"] = capture.hash;
    const auto write = [&] { std::ofstream(path) << profile; };
    write();
    const auto loaded = ReadCaptureProfile(capture);
    assert(loaded && loaded->response[0].size() == 3 && loaded->response[1].size() == 1);
    assert(loaded->response[0][1].input == 1000. && loaded->response[0][1].gainDb == 6.1);
    assert(!loaded->response[0][2].gainDb && loaded->response[1][0].gainDb == -2.);
    assert(loaded->lowLevelBandHz && (*loaded->lowLevelBandHz)[1] == 4000.);
    assert(loaded->gainSweep.size() == 3 && !loaded->gainSweep[1].gainDb);
    assert(loaded->gainSweep[2].input == -6. && loaded->gainSweep[2].gainDb == -4.2);
    auto ir = capture;
    ir.kind = FileKind::IR;
    assert(!ReadCaptureProfile(ir));
    auto changed = capture;
    changed.hash = std::string(40, '1');
    assert(!ReadCaptureProfile(changed));
    {
      // A copy elsewhere with the same content uses the profile beside the other copy.
      std::filesystem::create_directories(root / "ProfileCopy");
      Snapshot copies;
      auto copy = capture;
      copy.path = root / "ProfileCopy" / "Renamed.nam";
      std::filesystem::copy_file(capture.path, copy.path, std::filesystem::copy_options::overwrite_existing);
      copy.hash = ContentHash(copy.path);
      copies.captures = {copy, capture};
      assert(!ReadCaptureProfile(copy));
      assert(ReadCaptureProfile(copies, copy));
      copies.captures[1].hash = changed.hash;
      assert(!ReadCaptureProfile(copies, copy)); // Different content is unrelated.
      copies.captures[1].hash = capture.hash;
      copies.captures[1].kind = FileKind::IR;
      assert(!ReadCaptureProfile(copies, copy)); // So is another kind.
      std::filesystem::remove(copy.path);
    }
    profile.erase("gain_sweep");
    profile.erase("capture_sha1");
    write();
    const auto compact = ReadCaptureProfile(capture);
    assert(compact && compact->gainSweep.size() == 1 && compact->gainSweep[0].gainDb == 6.1);
    profile["gain_sweep"] = json::parse(R"([
      {"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":5.5,"thd_percent":2.0}]}
    ])");
    write();
    const auto fundamentalOnly = ReadCaptureProfile(capture);
    assert(fundamentalOnly && fundamentalOnly->gainSweep.size() == 1);
    assert(fundamentalOnly->gainSweep[0].input == -30. && fundamentalOnly->gainSweep[0].gainDb == 6.1);
    profile["schema"] = 2;
    write();
    assert(!ReadCaptureProfile(capture));
    profile["schema"] = 1;
    profile["frequency_response"][1]["frequency_hz"] = 70;
    write();
    assert(!ReadCaptureProfile(capture));
    std::ofstream(path) << std::string(257 * 1024, ' ');
    assert(!ReadCaptureProfile(capture));
    std::ofstream(path) << "{";
    assert(!ReadCaptureProfile(capture));
  }
  {
    Capture ir;
    ir.kind = FileKind::IR;
    ir.path = root / "Profiled Cab.wav";
    std::ofstream(ir.path) << "IR contents for the fingerprint";
    ir.hash = ContentHash(ir.path);
    auto sidecar = ir.path;
    sidecar += ".profile.json";
    std::filesystem::remove(sidecar);
    assert(!ReadIRProfile(ir));
    auto profile = nlohmann::json::parse(R"({"schema":1,"kind":"ir","channels":2,"sample_rate_hz":48000,
      "source_duration_seconds":0.25,"duration_seconds":0.25,"peak_seconds":0.005,"energy_95_seconds":0.04,
      "frequency_response":[{"frequency_hz":30,"relative_db":[-28,-32]},{"frequency_hz":1000,"relative_db":[0,-6]}],
      "energy_decay":[{"time_seconds":0,"remaining_db":0},{"time_seconds":0.04,"remaining_db":-13},
                      {"time_seconds":0.25,"remaining_db":-120}]
    })");
    profile["capture_sha1"] = ir.hash;
    const auto write = [&] { std::ofstream(sidecar) << profile; };
    write();
    const auto loaded = ReadIRProfile(ir);
    assert(loaded && loaded->stereo && loaded->rate == 48000.);
    assert(loaded->response[1][1].gainDb == -6. && loaded->decay.size() == 3 && loaded->energy95Time == .04);
    assert(!ReadCaptureProfile(ir));

    auto copy = ir;
    copy.path = root / "Renamed IR.wav";
    auto copySidecar = copy.path;
    copySidecar += ".profile.json";
    std::filesystem::remove(copySidecar);
    std::filesystem::copy_file(ir.path, copy.path, std::filesystem::copy_options::overwrite_existing);
    copy.hash = ContentHash(copy.path);
    Snapshot copies;
    copies.captures = {copy, ir};
    assert(!ReadIRProfile(copy) && ReadIRProfile(copies, copy));
    copies.captures[1].kind = FileKind::NAM;
    assert(!ReadIRProfile(copies, copy));
    copies.captures[1].kind = FileKind::IR;
    profile["peak_seconds"] = .015;
    std::ofstream(copySidecar) << profile;
    const auto own = ReadIRProfile(copies, copy);
    assert(own && own->peakTime == .015);

    profile["capture_sha1"] = std::string(40, '1');
    write();
    assert(!ReadIRProfile(ir));
    profile["capture_sha1"] = ir.hash;
    profile["frequency_response"][1]["relative_db"] = {0};
    write();
    assert(!ReadIRProfile(ir));
    profile["frequency_response"][1]["relative_db"] = {0, -6};
    profile["energy_decay"][2]["remaining_db"] = -1;
    write();
    assert(!ReadIRProfile(ir));
    std::filesystem::remove(copySidecar);
    std::filesystem::remove(copy.path);
    std::filesystem::remove(sidecar);
    std::filesystem::remove(ir.path);
  }
  {
    // A sidecar with the level sweep is also rated in words for the sidebar summary.
    auto capture = inspected;
    capture.hash = ContentHash(capture.path);
    auto path = capture.path;
    path.replace_extension(".profile.json");
    using json = nlohmann::json;
    auto rated = json::parse(R"({"schema":1,"output_channels":1,"summary":[{}],"frequency_response":[
      {"frequency_hz":80,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":-3.0}]},
      {"frequency_hz":125,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":-2.0}]},
      {"frequency_hz":200,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":-1.0}]},
      {"frequency_hz":500,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":2.0}]},
      {"frequency_hz":1000,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":6.1}]},
      {"frequency_hz":1500,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":5.0}]},
      {"frequency_hz":2500,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":4.0}]},
      {"frequency_hz":4000,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":3.0}]},
      {"frequency_hz":6000,"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":2.0}]}
    ],"gain_sweep":[
      {"input_peak_dbfs":-42,"channels":[{"fundamental_gain_db":-12.0,"thd_percent":5.0}]},
      {"input_peak_dbfs":-36,"channels":[{"fundamental_gain_db":-12.0,"thd_percent":10.0}]},
      {"input_peak_dbfs":-30,"channels":[{"fundamental_gain_db":-12.0,"thd_percent":25.0}]},
      {"input_peak_dbfs":-24,"channels":[{"fundamental_gain_db":-12.0,"thd_percent":40.0}]},
      {"input_peak_dbfs":-18,"channels":[{"fundamental_gain_db":-18.0,"thd_percent":50.0}]},
      {"input_peak_dbfs":-12,"channels":[{"fundamental_gain_db":-25.0,"thd_percent":60.0}]},
      {"input_peak_dbfs":-6,"channels":[{"fundamental_gain_db":-35.0,"thd_percent":70.0}]},
      {"input_peak_dbfs":0,"channels":[{"fundamental_gain_db":-50.0,"thd_percent":80.0}]}
    ]})");
    rated["capture_sha1"] = capture.hash;
    const auto write = [&] { std::ofstream(path) << rated; };
    const auto character = [&] {
      const auto loaded = ReadCaptureProfile(capture);
      return loaded ? DeriveCharacter(*loaded) : std::nullopt;
    };
    const auto ratedCharacter = [&] {
      const auto derived = character();
      assert(derived);
      return derived ? *derived : CaptureCharacter{};
    };
    const auto setThd = [&](int level, json value) {
      for (auto& step : rated["gain_sweep"])
        if (step["input_peak_dbfs"] == level) step["channels"][0]["thd_percent"] = std::move(value);
    };
    const auto setGain = [&](int level, json value) {
      for (auto& step : rated["gain_sweep"])
        if (step["input_peak_dbfs"] == level) step["channels"][0]["fundamental_gain_db"] = std::move(value);
    };
    write();
    const auto defaultRated = ratedCharacter();
    assert(defaultRated.gain == "Crunch" && defaultRated.pickResponse == "Cleans up a lot");
    assert(defaultRated.compression == "Squashed" && defaultRated.tone == "Balanced");
    assert(defaultRated.midrange == "Balanced");
    assert(defaultRated.thdPercent[0] == 5. && defaultRated.thdPercent[1] == 25. && defaultRated.thdPercent[2] == 60.);
    setThd(-42, .000002); setThd(-30, .000001); setThd(-12, .000001); write();
    assert(ratedCharacter().gain == "Clean" && ratedCharacter().pickResponse == "Stays clean");
    setThd(-42, 5.); setThd(-12, 60.);
    // Distortion at a typical picking level names the gain, on the gain-tag scale.
    setThd(-30, 2.); write(); assert(ratedCharacter().gain == "Clean");
    setThd(-30, 10.); write(); assert(ratedCharacter().gain == "Edge of breakup");
    setThd(-30, 55.); write(); assert(ratedCharacter().gain == "High Gain");
    // Saturation from soft to hard picking, and the gain it gives up.
    setThd(-30, 25.); setThd(-42, 12.); write(); assert(ratedCharacter().pickResponse == "Cleans up some");
    setThd(-42, 55.); write(); assert(ratedCharacter().pickResponse == "Stays saturated");
    setThd(-12, 54.); write(); assert(ratedCharacter().pickResponse == "Stays saturated");
    setThd(-12, 60.);
    setGain(0, -20.); write(); assert(ratedCharacter().compression == "Open");
    setGain(0, -35.); write(); assert(ratedCharacter().compression == "Compressed");
    setGain(0, -50.); setThd(-42, 5.); write();
    // Tone follows the quiet response curve's balance.
    rated["frequency_response"][1]["channels"][0]["fundamental_gain_db"] = 18.;
    rated["frequency_response"][2]["channels"][0]["fundamental_gain_db"] = 18.;
    rated["frequency_response"][0]["channels"][0]["fundamental_gain_db"] = 20.;
    write(); assert(ratedCharacter().tone == "Balanced" && ratedCharacter().midrange == "Scooped");
    rated["frequency_response"][6]["channels"][0]["fundamental_gain_db"] = 10.;
    rated["frequency_response"][7]["channels"][0]["fundamental_gain_db"] = 9.;
    rated["frequency_response"][8]["channels"][0]["fundamental_gain_db"] = 8.;
    write();
    const auto bright = ratedCharacter();
    assert(bright.tone == "Bright" && bright.midrange == "Scooped" && bright.gain == "Crunch");
    for (const auto index : {0, 1, 2, 6, 7, 8})
      rated["frequency_response"][index]["channels"][0]["fundamental_gain_db"] = 0.;
    write(); assert(ratedCharacter().tone == "Dark" && ratedCharacter().midrange == "Mid-forward");
    // A measurement that is missing costs only its own rating.
    setThd(-12, nullptr); write();
    assert(ratedCharacter().pickResponse.empty() && ratedCharacter().gain == "Crunch");
    setThd(-12, 60.);
    setThd(-30, nullptr); write();
    const auto missingMedium = ratedCharacter();
    assert(missingMedium.gain.empty() && !missingMedium.thdPercent[1]);
    assert(missingMedium.pickResponse == "Cleans up a lot" && missingMedium.compression == "Squashed"
           && missingMedium.tone == "Dark");
    setThd(-30, 25.);
    setGain(0, nullptr); setGain(-6, nullptr); write();
    assert(ratedCharacter().compression == "Open" && ratedCharacter().gain == "Crunch");
    setGain(0, -50.);
    rated.erase("gain_sweep"); write();
    assert(ReadCaptureProfile(capture) && !character()); // Sidecars from before the sweep.
    rated["gain_sweep"] = json::array(); write();
    assert(!character());
    rated["gain_sweep"] = "none"; write();
    assert(!ReadCaptureProfile(capture));
    rated["gain_sweep"] = json::parse(R"([{"input_peak_dbfs":-30,"channels":[]}])"); write();
    assert(!ReadCaptureProfile(capture));
    rated["gain_sweep"] = json::parse(R"([{"input_peak_dbfs":-30,"channels":[{"thd_percent":-1}]}])"); write();
    assert(!ReadCaptureProfile(capture));
    rated["gain_sweep"] = json::parse(R"([{"input_peak_dbfs":"loud","channels":[{"thd_percent":1}]}])"); write();
    assert(!ReadCaptureProfile(capture));
  }
  const auto inspectExport = [&](const char* filename, const char* json) {
    const auto path = root / filename;
    std::ofstream(path) << json;
    return Inspect(path, root);
  };
  assert(inspectExport("0 DI AD2022 AVL - Avalon AD2022 Ch1 Filter Off.nam", "{}").gear == Gear::Outboard);
  assert(inspectExport("1 DI JTM45 MAR.nam", "{}").gear == Gear::AmpHead);
  assert(inspectExport("2 ED JTM45 MAR - Marshall JTM45 Ch1.nam", "{}").gear == Gear::AmpCab);
  assert(inspectExport("No credit.nam", R"({"metadata":{"modeled_by":7}})").modeledBy.empty());
  assert(inspectExport("Placeholder credit.nam", R"({"metadata":{"modeled_by":"T3K-Null"}})").modeledBy.empty());
  const auto override = inspectExport("3 ED JTM45 MAR.nam", R"({"metadata":{"gear_type":"amp_head"}})");
  assert(override.gear == Gear::AmpHead && !override.inferred);
  const auto acousticPedal = std::filesystem::path("Library") / "Acoustic & Line" / "AD2.nam";
  Capture listedPedal; listedPedal.path = acousticPedal; listedPedal.source = "Library"; listedPedal.gear = Gear::Pedal;
  listedPedal.hints = InferLibraryHints(listedPedal);
  assert(HintText(listedPedal, "category") == "category: Acoustic & Line");
  IndexEntries cache;
  cache["test"].capture = inspected;
  const auto cacheFile = root / "hints-index.json";
  assert(WriteIndex(cacheFile, cache));
  const auto stored = ReadIndex(cacheFile);
  assert(stored.size() == 1 && stored.begin()->second.capture.hints.empty());
  assert(stored.begin()->second.capture.modeledBy == inspected.modeledBy);
  const auto contextRoot = root / "Folder Library";
  const auto contextFile = contextRoot / "Pedals" / "Ibanez" / "Take.nam";
  std::filesystem::create_directories(contextFile.parent_path());
  std::ofstream(contextFile) << "{}";
  std::filesystem::copy_file(inferredFile, contextRoot / inferredFile.filename());
  IndexCache contextIndex;
  const auto contextScan = ScanLibrary({PathText(contextRoot)}, {}, {}, {}, &contextIndex);
  assert(contextScan.captures.size() == 2);
  assert(WriteIndex(cacheFile, contextIndex.next));
  std::atomic<int> contextScans{0};
  Worker contextWorker(cacheFile, [&](const auto& n, const auto& i, const auto& p, const auto& cancel, IndexCache* index) {
    ++contextScans; return ScanLibrary(n, i, p, cancel, index);
  });
  contextWorker.Request({PathText(contextRoot)}, {}, {}, false);
  std::shared_ptr<const Snapshot> contextRestored;
  const auto contextDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (!(contextRestored = contextWorker.TakeResult()) && std::chrono::steady_clock::now() < contextDeadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  assert(contextRestored && contextScans == 0 && contextRestored->captures.size() == 2);
  for (size_t i = 0; i < contextScan.captures.size(); ++i)
  {
    const auto& fresh = contextScan.captures[i];
    const auto& restored = contextRestored->captures[i];
    assert(restored.path == fresh.path && HintText(restored) == HintText(fresh));
    if (fresh.path == contextFile)
      assert(HintText(restored, "vendor") == "vendor: Ibanez");
    else
    {
      assert(HintText(restored, "eq") == "eq: Bright EQ");
      assert(restored.modeledBy == inspected.modeledBy && Search("creator:\"zoe studio\"").Score(restored) >= 0);
    }
  }
  const auto nam = captures / "Clean" / std::filesystem::u8path("Gr\xc3\xbcn Clean.nam");
  std::ofstream(nam) << R"({"metadata":{"name":"Silver clean","gear_make":"Vox","gear_model":"AC30","gear_type":"amp_head"}})";
  std::ofstream(captures / "Cleanish" / "Other.nam") << "{}";
  std::ofstream(captures / "Clean" / "Cab.WAV") << "load validates audio";
  const auto preset = presets / "Acoustic" / "Clean.NGRID";
  rig_preset::Write(preset, {{"PresetName", "Warm acoustic"}});
  rig_preset::Write(presets / "Clean.ngrid", {{"PresetName", "Other clean"}});
  rig_preset::Write(captures / "not-a-capture.ngrid", nlohmann::json::object());
  std::ofstream(presets / "not-a-preset.nam") << "{}";
  std::ofstream(presets / "invalid.ngrid") << "{}";
  std::ofstream(presets / "oversized.ngrid") << std::string(rig_preset::kMaximumBytes + 1, ' ');
  const auto library = ScanLibrary({PathText(captures)}, {PathText(captures)}, {PathText(presets), PathText(presets / "Acoustic")});
  assert(library.captures.size() == 5 && library.unreadable == 2);
  assert(Browse(library, FileKind::NAM, "").size() == 2);
  assert(Browse(library, FileKind::IR, "").size() == 1);
  assert(Browse(library, FileKind::RigPreset, "").size() == 2);
  assert(Browse(library, FileKind::SlotPreset, "").empty());
  // Each source list indexes only its own kind, even for the same folder.
  const auto namOnly = ScanLibrary({PathText(captures)}, {}, {});
  assert(Browse(namOnly, FileKind::NAM, "").size() == 2 && Browse(namOnly, FileKind::IR, "").empty());
  const auto irOnly = ScanLibrary({}, {PathText(captures)}, {});
  assert(irOnly.captures.size() == 1 && Browse(irOnly, FileKind::IR, "").size() == 1);
  const auto matches = Browse(library, FileKind::NAM, "GRUN maker:VOX model:ac30 \"silver clean\" -pedal");
  assert(matches.size() == 1 && library.captures[matches.front()].path == nam);
  assert(Browse(library, FileKind::NAM, "-\"silver clean\"").size() == 1);
  assert(Browse(library, FileKind::NAM, "name:clean -maker:vox").empty());
  assert(Browse(library, FileKind::NAM, "vox -model:ac30").empty());
  assert(Browse(library, FileKind::NAM, "gear:\"amp head\"").size() == 1);
  assert(Browse(library, FileKind::NAM, "", captures / "Clean").size() == 1);
  assert(Browse(library, FileKind::NAM, "", {}, static_cast<int>(Gear::Pedal)).empty());
  assert(Browse(library, FileKind::RigPreset, "warm acoustic").size() == 1);
  assert(!Within(captures / "Cleanish" / "Other.nam", captures / "Clean"));
  assert(!Within(captures / std::filesystem::u8path("Gr\xc3\xbcn") / "file.nam", captures / "Grun"));
  assert(!SamePath(captures / std::filesystem::u8path("Gr\xc3\xbcn.nam"), captures / "Grun.nam"));
#ifdef _WIN32
  assert(SamePath(captures / std::filesystem::u8path("Gr\xc3\xbcn.NAM"), captures / std::filesystem::u8path("GR\xc3\x9cN.nam")));
#endif
  // Browser stars cycle none -> yellow -> orange -> red -> none.
  assert(NextStar(0) == 1 && NextStar(1) == 2 && NextStar(2) == 3 && NextStar(3) == 0 && NextStar(-1) == 0);
  // Captures and IRs are starred by content: a moved, renamed or copied file keeps its star,
  // different bytes never share one, and the same bytes as NAM and as IR stay separate.
  const auto byPath = [&](const std::filesystem::path& path) -> const Capture& {
    return *std::find_if(library.captures.begin(), library.captures.end(), [&](const auto& c) { return c.path == path; });
  };
  const auto& grun = byPath(nam);
  assert(StarKey(grun, presets) == "NAM:" + grun.hash && grun.hash.size() == 40);
  assert(StarKey(grun, presets) != StarKey(byPath(captures / "Cleanish" / "Other.nam"), presets));
  auto copy = grun; copy.path = root / "Elsewhere" / "Renamed.nam"; copy.source = root;
  assert(StarKey(copy, presets) == StarKey(grun, presets) && StarKey(copy, {}) == StarKey(grun, presets));
  auto asIr = grun; asIr.kind = FileKind::IR;
  assert(StarKey(asIr, presets) == "IR:" + grun.hash);
  auto unhashed = grun; unhashed.hash.clear();
  assert(StarKey(unhashed, presets).empty()); // No identity yet, so no star rather than a wrong one.
  // A module's star follows its append-only ID, not its display name or category.
  Capture boost; boost.kind = FileKind::Module; boost.module = 3; boost.path = "Drive/Boost";
  auto renamed = boost; renamed.path = "Distortion/Overdrive";
  Capture fuzz; fuzz.kind = FileKind::Module; fuzz.module = 4; fuzz.path = "Drive/Fuzz";
  assert(StarKey(boost, {}) == "Module:3" && StarKey(renamed, presets) == "Module:3" && StarKey(fuzz, {}) == "Module:4");
  // Rig presets change content on every save, so they are starred by path: relative to the
  // favorites folder when they live in it (portable with the folder), absolute elsewhere.
  const auto& warm = byPath(preset);
  const auto warmKey = StarKey(warm, warm.source);
  assert(warmKey == "RigPreset:" + PathText(warm.relative.generic_u8string()) && warmKey.find('\\') == std::string::npos);
  assert(StarKey(warm, root / "Other presets") == "RigPreset:" + PathText(std::filesystem::path(warm.path.generic_u8string())));
  Capture nested; nested.kind = FileKind::RigPreset; nested.source = presets;
  nested.path = presets / "Live" / "Lead.ngrid"; nested.relative = std::filesystem::path("Live") / "Lead.ngrid";
  assert(StarKey(nested, presets) == "RigPreset:Live/Lead.ngrid");
  // The Starred filter keeps starred results in their search order and matches each by its own key.
  const auto allNams = Browse(library, FileKind::NAM, "", {}, -1, false);
  assert(allNams.size() == 2 && KeepStarred(library, allNams, {}, presets).empty());
  const auto starredNams = KeepStarred(library, allNams, {{StarKey(grun, presets), {3}}}, presets);
  assert(starredNams.size() == 1 && library.captures[starredNams.front()].path == nam);
  assert(KeepStarred(library, allNams, {{"IR:" + grun.hash, {1}}}, presets).empty());
  assert(KeepStarred(library, Browse(library, FileKind::NAM, "vox"), {{StarKey(grun, presets), {1}}}, presets).size() == 1);
  const auto allPresets = Browse(library, FileKind::RigPreset, "", {}, -1, false);
  const auto starredPresets = KeepStarred(library, allPresets, {{warmKey, {2}}}, warm.source);
  assert(starredPresets.size() == 1 && library.captures[starredPresets.front()].path == preset);
  Snapshot modules;
  modules.captures = {boost, fuzz};
  assert((KeepStarred(modules, {0, 1}, {{"Module:4", {2}}}, {}) == std::vector<size_t>{1}));
  // Identical copies are both kept: one star, every copy.
  Snapshot copies;
  copies.captures = {grun, copy, byPath(captures / "Cleanish" / "Other.nam")};
  const auto contentFolders = ContentFolders(copies, grun);
  assert(contentFolders.size() == 2 && contentFolders[0] == PathText(nam.parent_path())
         && contentFolders[1] == PathText(copy.path.parent_path()));
  assert(ContentCopyInFolder(copies, grun, copy.path.parent_path()) == copy.path);
  assert(ContentCopyInFolder(copies, copy, nam.parent_path()) == nam);
  assert(ContentCopyInFolder(copies, grun, root / "missing").empty());
  assert(ContentCopyInFolder(copies, unhashed, copy.path.parent_path()).empty());
  auto anotherCopy = copy; anotherCopy.path = copy.path.parent_path() / "Another name.nam";
  copies.captures.push_back(anotherCopy);
  assert(ContentFolders(copies, grun).size() == 2); // Several copies in one folder list it once.
  assert(ContentCopyInFolder(copies, copy, copy.path.parent_path()) == copy.path); // Keep the current copy selected.
  copies.captures.pop_back();
  auto otherKind = copy; otherKind.kind = FileKind::IR; otherKind.path = root / "IRs" / "Copy.wav";
  copies.captures.push_back(otherKind);
  assert(ContentFolders(copies, grun).size() == 2); // Matching bytes of another kind are unrelated.
  assert(ContentCopyInFolder(copies, grun, otherKind.path.parent_path()).empty());
  copies.captures.pop_back();
  assert(ContentFolders(copies, unhashed) == std::vector<std::string>{PathText(unhashed.path.parent_path())});
  assert((KeepStarred(copies, {0, 1, 2}, {{StarKey(grun, {}), {1}}}, {}) == std::vector<size_t>{0, 1}));
  const auto folders = BrowserFolders(library, FileKind::NAM, {PathText(captures), PathText(root / "missing")});
  assert(folders.size() == 5 && folders.front().path.empty() && folders.back().rootIndex == 1);
  assert(std::none_of(folders.begin(), folders.end(), [&](const auto& f) { return f.path == presets; }));
  // Roots holding only other kinds are hidden; their configured index is kept for the rest.
  assert(BrowserFolders(library, FileKind::NAM, {PathText(presets)}).size() == 1);
  const auto presetFolders = BrowserFolders(library, FileKind::RigPreset, {PathText(captures), PathText(presets)});
  assert(presetFolders.size() == 3 && presetFolders[1].path == presets && presetFolders[1].rootIndex == 1);
  Snapshot ranking;
  Capture exact; exact.path = root / "Clean.nam";
  Capture prefix; prefix.path = root / "Clean bright.nam";
  Capture metadata; metadata.path = root / "A.nam"; metadata.name = "clean";
  ranking.captures = {metadata, prefix, exact};
  assert((Browse(ranking, FileKind::NAM, "clean") == std::vector<size_t>{2, 1, 0}));
  assert((Browse(ranking, FileKind::NAM, "clean", {}, -1, false) == std::vector<size_t>{0, 2, 1}));
  for (const auto kind : {FileKind::NAM, FileKind::IR, FileKind::RigPreset, FileKind::SlotPreset, FileKind::Module})
  {
    assert(Allows(BrowserContext::Cell, kind) == (kind == FileKind::NAM || kind == FileKind::IR || kind == FileKind::Module));
    assert(Allows(BrowserContext::Rig, kind) == (kind == FileKind::RigPreset));
    assert(Allows(BrowserContext::Library, kind) == (kind != FileKind::SlotPreset));
  }
  // Presets must never appear in a capture menu or participate in model/IR relinking.
  Menu menu;
  FillMenu(menu, library, Filter{"warm acoustic", -1}, "");
  assert(menu.NItems() == 1 && !menu.GetItem(0)->GetEnabled());
  Snapshot spoof;
  Capture presetEntry; presetEntry.kind = FileKind::RigPreset; presetEntry.hash = "hash";
  spoof.captures.push_back(presetEntry);
  assert(!FindHash(spoof, "hash", false) && !FindHash(spoof, "hash", true));
  const auto settings = root / "settings.json";
  assert(WriteSettings(settings, {{PathText(captures)}, false, false, {PathText(presets)}, {PathText(captures)}}));
  assert(WriteFolderSettings(settings, {}));
  const auto roundTrip = ReadSettings(settings);
  assert(roundTrip.namFolders.empty() && roundTrip.presetFolders == std::vector<std::string>{PathText(presets)});
  assert(roundTrip.irFolders == std::vector<std::string>{PathText(captures)});
  assert(!roundTrip.rescanOnStartup && !roundTrip.showVisualizations);
  // Stars live in favorites.json in the first preset folder, falling back to the config folder.
  assert(FavoritesFile({PathText(presets), PathText(captures)}, root / "config") == presets / "favorites.json");
  assert(FavoritesFile({}, root / "config") == root / "config" / "favorites.json");
  assert(FavoritesFolder({PathText(presets)}) == presets && FavoritesFolder({}).empty() && FavoritesFile({}, {}).empty());
  const auto favorites = presets / "favorites.json";
  assert(ReadFavorites(favorites) && ReadFavorites(favorites)->empty()); // Missing reads as no stars.
  assert(WriteFavorites(favorites, {{StarKey(grun, presets), {2, "Gr\xc3\xbcn Clean.nam"}}, {"Module:5", {3}}, {warmKey, {1, "Clean.NGRID"}}}));
  const auto favored = *ReadFavorites(favorites);
  assert(favored.size() == 3 && favored.at(StarKey(grun, presets)).level == 2
         && favored.at(StarKey(grun, presets)).name == "Gr\xc3\xbcn Clean.nam" && favored.at("Module:5").level == 3
         && favored.at("Module:5").name.empty() && favored.at(warmKey).level == 1);
  // The file is not a library entry: rescanning the preset folder still finds only presets.
  assert(Browse(ScanLibrary({}, {}, {PathText(presets)}), FileKind::RigPreset, "").size() == 2);
  // A damaged star costs only itself. A damaged file reads as nothing, so it is never overwritten.
  std::ofstream(favorites) << R"({"Version":1,"Stars":{"Module:1":{"Level":9},"":{"Level":1},"Module:2":{"Level":"red"},)"
                              R"("Module:3":{"Level":2,"Name":7},"Module:4":3,"Module:6":{"Level":1,"Name":"Fuzz"}}})";
  const auto damaged = *ReadFavorites(favorites);
  assert(damaged.size() == 2 && damaged.at("Module:3").level == 2 && damaged.at("Module:3").name.empty()
         && damaged.at("Module:6").name == "Fuzz");
  for (const auto* text : {"{broken", "[]", R"({"Stars":[]})"})
  {
    std::ofstream(favorites) << text;
    assert(!ReadFavorites(favorites));
  }
  std::ofstream(favorites) << R"({"Version":2})"; // A newer file without stars is still readable.
  assert(ReadFavorites(favorites) && ReadFavorites(favorites)->empty());
  std::filesystem::remove(favorites);
  assert(NormalizeFolders({PathText(captures / ""), PathText(captures)}).size() == 1);
  assert(BoundedQuery(std::string(511, 'a') + "\xc3\xbc") == std::string(511, 'a'));
  assert(ScanLibrary({}, {}, {PathText(presets)}, [] { return true; }).captures.empty());
  Worker worker;
  worker.Request({PathText(captures)}, {PathText(captures)}, {PathText(presets)});
  std::shared_ptr<const Snapshot> result;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (!(result = worker.TakeResult()) && std::chrono::steady_clock::now() < deadline)
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  assert(result && Browse(*result, FileKind::RigPreset, "").size() == 2);
  // Large synthetic library sanity + timing coverage for empty-query Browse,
  // field-prefixed Search, and BrowserFolders.
  {
    Snapshot large;
    large.captures.reserve(2000);
    for (int i = 0; i < 2000; ++i)
    {
      Capture entry;
      const int pack = i % 20, sub = (i / 20) % 10;
      entry.source = "synth";
      entry.relative = std::filesystem::path("Pack_" + std::to_string(pack)) / ("Sub_" + std::to_string(sub))
                       / ("MAR JTM45 - Clean - BAL SM57 Take_" + std::to_string(i) + ".nam");
      entry.path = entry.source / entry.relative;
      entry.maker = (i % 5 == 0) ? "Marshall" : "Fender";
      entry.model = (i % 7 == 0) ? "Plexi 100" : "Twin Reverb";
      entry.gear = (i % 3 == 0) ? Gear::AmpHead : Gear::AmpCab;
      entry.hints = {{"vendor", entry.maker}, {"eq", "Balanced"}};
      large.captures.push_back(std::move(entry));
    }
    const auto t0 = std::chrono::steady_clock::now();
    const auto allMatches = Browse(large, FileKind::NAM, "");
    const auto t1 = std::chrono::steady_clock::now();
    const auto queryMatches = Browse(large, FileKind::NAM, "maker:marshall model:plexi gear:\"amp head\" -path:pack_19");
    const auto t2 = std::chrono::steady_clock::now();
    const auto tree = BrowserFolders(large, FileKind::NAM, {"synth"});
    const auto t3 = std::chrono::steady_clock::now();
    assert(allMatches.size() == 2000);
    assert(!queryMatches.empty() && queryMatches.size() < 200);
    assert(tree.size() == 2 + 20 + 200);
    // Per-folder recursive counts: "All folders" and root "synth" both hold 2000; each Pack holds 100; each Sub holds 10.
    assert(tree[0].count == 2000 && tree[1].count == 2000);
    for (size_t idx = 2; idx < tree.size(); ++idx)
      assert(tree[idx].depth == 1 ? tree[idx].count == 100 : tree[idx].count == 10);
    const auto ms = [](auto a, auto b) {
      return std::chrono::duration<double, std::milli>(b - a).count();
    };
    std::cout << "Synthetic 2000-entry browser timings: emptyBrowse=" << ms(t0, t1)
              << " ms, queryBrowse=" << ms(t1, t2)
              << " ms, folders=" << ms(t2, t3) << " ms\n";
  }
  {
    // Custom #tags: normalization (including Latin accent folding), additive persistence in favorites.json
    // without clobbering stars, malformed Tags rejection, legacy WriteFavorites preserving tags, and exact #tag search.
    assert(NormalizeTag(" #Lead Tone! ") == "lead-tone");
    assert(NormalizeTag("___") == "");
    assert(NormalizeTag("Vintage_80s") == "vintage_80s");
    assert(NormalizeTag("Caf\xc3\xa9") == "cafe");

    const auto favFile = root / "favorites-with-tags.json";
    FavoritesData fav;
    const std::string hA(40, 'a'), hB(40, 'b');
    fav.stars["NAM:" + hA] = {2, "Lead.nam"};
    fav.tags["NAM:" + hA] = {"lead", "favorite-live"};
    fav.tags["NAM:" + hB] = {"leadership", "clean"};
    assert(WriteFavoritesData(favFile, fav));

    // Legacy WriteFavorites must preserve existing custom Tags on disk.
    Stars updatedStars = fav.stars;
    updatedStars["NAM:" + hB] = {1, "Clean.nam"};
    assert(WriteFavorites(favFile, updatedStars));

    const auto reloaded = ReadFavoritesData(favFile);
    assert(reloaded && reloaded->stars.size() == 2 && reloaded->stars.at("NAM:" + hA).level == 2);
    assert(reloaded->tags.size() == 2 && reloaded->tags.at("NAM:" + hA).size() == 2);
    assert(reloaded->tags.at("NAM:" + hB) == (std::vector<std::string>{"leadership", "clean"}));
    // Legacy ReadFavorites still reads stars cleanly.
    const auto legacyStars = ReadFavorites(favFile);
    assert(legacyStars && legacyStars->size() == 2 && legacyStars->at("NAM:" + hA).level == 2);

    // Malformed non-object Tags must reject the file rather than silently dropping Tags.
    const auto badTagsFile = root / "bad-tags.json";
    std::ofstream(badTagsFile) << R"({"Format":"nam-grid-favorites","Version":1,"Stars":{},"Tags":123})";
    assert(!ReadFavoritesData(badTagsFile).has_value());
    assert(!WriteFavorites(badTagsFile, updatedStars));

    Snapshot tagLib;
    Capture cA; cA.path = root / "AmpA.nam"; cA.kind = FileKind::NAM; cA.hash = hA;
    Capture cB; cB.path = root / "AmpB.nam"; cB.kind = FileKind::NAM; cB.hash = hB;
    tagLib.captures = {cA, cB};
    // Exact tag matching: #lead matches AmpA ("lead") and NOT AmpB ("leadership").
    assert(Browse(tagLib, FileKind::NAM, "#lead", {}, -1, true, &reloaded->tags, root).size() == 1);
    assert(Browse(tagLib, FileKind::NAM, "tag:clean", {}, -1, true, &reloaded->tags, root).size() == 1);
    assert(Browse(tagLib, FileKind::NAM, "-#lead", {}, -1, true, &reloaded->tags, root).size() == 1);
    assert(Browse(tagLib, FileKind::NAM, "#lead #clean", {}, -1, true, &reloaded->tags, root).empty());
  }
  // Only this test's fixed child directory is removed.
  assert(root.parent_path() == fixtureRoot && root.filename() == "browser-fixtures");
  std::filesystem::remove_all(root);
}
