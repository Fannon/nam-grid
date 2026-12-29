#include "CaptureLibrary.h"
#include "RigPreset.h"
#include "LibraryBrowser.h"
#include "FilenameHintVocabulary.h"
#include <regex>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <functional>
#include <sstream>
#include <stdexcept>
#include <string_view>
#include <map>
#include <memory>
#include <set>
#include <utility>
#include <unordered_set>
#include <unordered_map>
#include "json.hpp"
#include "../iPlug2/WDL/sha.h"
#include <array>

namespace nam_library
{
namespace
{
bool ReadSharedText(const std::filesystem::path& file, size_t maxBytes, std::string& text)
{
  text.clear();
#ifdef _WIN32
  // Grant FILE_SHARE_DELETE so atomic MoveFileExW replacements from another thread or
  // plugin instance are never blocked by concurrent reads of cache/settings/favorites.
  const HANDLE opened = CreateFileW(file.c_str(), GENERIC_READ,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (opened == INVALID_HANDLE_VALUE)
    return false;
  const std::unique_ptr<void, decltype(&CloseHandle)> handle(opened, &CloseHandle);
  LARGE_INTEGER size{};
  if (!GetFileSizeEx(handle.get(), &size) || size.QuadPart < 0
      || static_cast<unsigned long long>(size.QuadPart) > maxBytes)
    return false;
  text.resize(static_cast<size_t>(size.QuadPart));
  size_t offset = 0;
  while (offset < text.size())
  {
    const DWORD chunk = static_cast<DWORD>(std::min<size_t>(text.size() - offset, 1u << 24));
    DWORD read = 0;
    if (!ReadFile(handle.get(), text.data() + offset, chunk, &read, nullptr) || read == 0)
    {
      text.clear();
      return false;
    }
    offset += read;
  }
  return true;
#else
  std::error_code error;
  if (!std::filesystem::is_regular_file(file, error))
    return false;
  // An atomic replacement can change the path after open. Get the size from the stream.
  std::ifstream stream(file, std::ios::binary | std::ios::ate);
  if (!stream)
    return false;
  const std::streamoff size = stream.tellg();
  if (size < 0 || static_cast<std::uintmax_t>(size) > maxBytes || !stream.seekg(0))
    return false;
  text.resize(static_cast<size_t>(size));
  return text.empty() || static_cast<bool>(stream.read(text.data(), static_cast<std::streamsize>(text.size())));
#endif
}

std::string Lower(std::string value)
{
  for (auto& ch : value)
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  return value;
}

std::string Token(std::string value)
{
  value = Lower(std::move(value));
  std::erase_if(value, [](unsigned char ch) { return !std::isalnum(ch); });
  return value;
}

Gear Category(const std::string& text)
{
  const auto value = Token(text);
  if (value == "ampcab" || value == "ampandcab" || value == "fullrig" || value == "amppedalcab")
    return Gear::AmpCab;
  if (value == "amphead" || value == "ampheads" || value == "head" || value == "directamp")
    return Gear::AmpHead;
  if (value == "cab" || value == "cabinet" || value == "cabinets")
    return Gear::Cabinet;
  if (value == "pedal" || value == "pedals" || value == "stompbox")
    return Gear::Pedal;
  if (value == "outboard" || value == "studio")
    return Gear::Outboard;
  if (value == "space" || value == "spaces" || value == "room")
    return Gear::Spaces;
  // "amp" alone does not establish whether the capture includes a cabinet.
  return Gear::Unknown;
}

Gear FolderCategory(const std::filesystem::path& folder)
{
  const auto text = PathText(folder);
  const auto explicitCategory = Category(text);
  if (explicitCategory != Gear::Unknown)
    return explicitCategory;
  const auto value = Token(text);
  if (value == "fullrigs" || value == "ampcabs" || value == "ampandcabs" || value == "ampcabinet")
    return Gear::AmpCab;
  if (value == "directamps" || value == "heads")
    return Gear::AmpHead;
  if (value == "cabs" || value == "irs" || value == "impulseresponses")
    return Gear::Cabinet;
  if (value == "stompboxes" || value == "stomps")
    return Gear::Pedal;
  if (value == "acousticline" || value == "acousticandline" || value == "studiopreamps" || value == "rackgear"
      || value == "outboardgear")
    return Gear::Outboard;
  if (value == "rooms" || value == "reverbs")
    return Gear::Spaces;
  return Gear::Unknown;
}

std::string FilenameWords(std::string text)
{
  text = Lower(std::move(text));
  for (auto& ch : text)
    if (!std::isalnum(static_cast<unsigned char>(ch)))
      ch = ' ';
  std::istringstream input(text);
  std::string words = " ";
  for (std::string word; input >> word;)
    words += word + " ";
  return words;
}

// Parse only through the root metadata object. Stop before the usually much larger weights array.
// Metadata can appear after config/weights, in which case SAX skips those values without retaining them.
struct MetadataReader : nlohmann::json_sax<nlohmann::json>
{
  int depth = 0;
  bool inMetadata = false, complete = false;
  std::string rootKey, field;
  std::map<std::string, std::string> values;
  bool null() override { return true; }
  bool boolean(bool) override { return true; }
  bool number_integer(number_integer_t) override { return true; }
  bool number_unsigned(number_unsigned_t) override { return true; }
  bool number_float(number_float_t, const string_t&) override { return true; }
  bool string(string_t& value) override
  {
    if (inMetadata && depth == 2 && value.size() <= 4096)
      values[field] = value;
    return true;
  }
  bool binary(binary_t&) override { return true; }
  bool start_object(std::size_t) override
  {
    if (depth == 1 && rootKey == "metadata")
      inMetadata = true;
    ++depth;
    return depth < 128;
  }
  bool key(string_t& key) override
  {
    if (depth == 1)
      rootKey = key;
    if (depth == 2 && inMetadata)
      field = key;
    return true;
  }
  bool end_object() override
  {
    if (depth == 2 && inMetadata)
    {
      complete = true;
      return false; // Intentional early stop, not a validation of the inference model.
    }
    --depth;
    return true;
  }
  bool start_array(std::size_t) override { return ++depth < 128; }
  bool end_array() override
  {
    --depth;
    return true;
  }
  bool parse_error(std::size_t, const std::string&, const nlohmann::detail::exception&) override { return false; }
};
} // namespace

namespace
{
using json = nlohmann::json;

const json& ProfileMember(const json& object, const char* key)
{
  static const json missing;
  const auto item = object.find(key);
  return item != object.end() ? *item : missing;
}

json ReadProfileDocument(const Capture& capture, const std::filesystem::path& path)
{
  std::error_code error;
  if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(path, error))) return {};
  std::string text;
  if (!ReadSharedText(path, 256 * 1024, text)) return {};
  auto data = json::parse(text, [](int depth, json::parse_event_t, json&) {
    if (depth > 16) throw std::runtime_error("Profile is nested too deeply");
    return true;
  });
  const auto& schema = ProfileMember(data, "schema");
  if (!schema.is_number_integer() || schema != 1) return {};
  if (const auto hash = data.find("capture_sha1"); hash != data.end())
    if (capture.hash.size() != 40 || !hash->is_string() || *hash != capture.hash) return {};
  return data;
}
} // namespace

std::optional<CaptureProfile> ReadCaptureProfile(const Capture& capture)
{
  if (capture.kind != FileKind::NAM || capture.path.empty()) return std::nullopt;
  auto path = capture.path;
  path.replace_extension(".profile.json");
  const auto member = ProfileMember;
  const auto gain = [](const json& value) -> std::optional<double> {
    if (!value.is_number()) return std::nullopt;
    const double db = value.get<double>();
    return std::abs(db) <= 400. ? std::optional<double>(db) : std::nullopt;
  };
  const auto validHz = [](double hz) { return hz >= 1. && hz <= 20000.; };
  try
  {
    const auto data = ReadProfileDocument(capture, path);
    const auto& kind = member(data, "kind");
    if (!kind.is_null() && kind != "nam") return std::nullopt;
    const auto& channels = member(data, "output_channels");
    const auto& measurements = member(data, "frequency_response");
    const auto& summary = member(data, "summary");
    if (!channels.is_number_integer() || channels.get<double>() < 1. || channels.get<double>() > 8.
        || !measurements.is_array() || measurements.size() > 128
        || !summary.is_array() || summary.size() != channels.get<size_t>()) return std::nullopt;

    CaptureProfile profile;
    profile.multipleOutputs = channels != 1;
    bool hasResponse = false;
    for (const auto& measurement : measurements)
    {
      const auto& level = member(measurement, "input_peak_dbfs");
      const auto& frequency = member(measurement, "frequency_hz");
      const auto& outputs = member(measurement, "channels");
      if (!level.is_number() || !frequency.is_number() || !outputs.is_array() || outputs.empty()) return std::nullopt;
      const auto levelPosition = std::find(CaptureProfile::kInputLevels.begin(), CaptureProfile::kInputLevels.end(), level.get<double>());
      if (levelPosition == CaptureProfile::kInputLevels.end()) continue;
      auto& curve = profile.response[levelPosition - CaptureProfile::kInputLevels.begin()];
      const auto hz = frequency.get<double>();
      const auto& response = member(outputs.front(), "fundamental_gain_db");
      const auto db = gain(response);
      if (!validHz(hz) || (!curve.empty() && curve.back().input >= hz) || (!response.is_null() && !db)) return std::nullopt;
      hasResponse |= db.has_value();
      curve.push_back({hz, db});
    }

    const auto& channel = summary.front();
    const auto& band = member(channel, "low_level_band_hz");
    if (band.is_array() && band.size() == 2 && band[0].is_number() && band[1].is_number())
    {
      const double low = band[0].get<double>(), high = band[1].get<double>();
      if (validHz(low) && validHz(high) && low <= high) profile.lowLevelBandHz = {{low, high}};
    }
    bool hasGain = false;
    const auto& sweep = member(data, "gain_sweep");
    if (!sweep.is_null())
    {
      if (!sweep.is_array() || sweep.size() > 64) return std::nullopt;
      for (const auto& measurement : sweep)
      {
        const auto& level = member(measurement, "input_peak_dbfs");
        const auto& outputs = member(measurement, "channels");
        if (!level.is_number() || !outputs.is_array() || outputs.empty()) return std::nullopt;
        const auto input = level.get<double>();
        const auto& measured = member(outputs.front(), "gain_db");
        const auto db = gain(measured);
        if (input < -42. || input > 0. || (!profile.gainSweep.empty() && profile.gainSweep.back().input >= input)
            || (!measured.is_null() && !db)) return std::nullopt;
        const auto fundamental = gain(member(outputs.front(), "fundamental_gain_db"));
        const auto& distortion = member(outputs.front(), "thd_percent");
        std::optional<double> thd;
        if (!distortion.is_null())
        {
          if (!distortion.is_number()) return std::nullopt;
          const auto percent = distortion.get<double>();
          if (!std::isfinite(percent) || percent < 0.) return std::nullopt;
          thd = percent;
        }
        hasGain |= db.has_value();
        profile.gainSweep.push_back({input, db});
        if (fundamental || thd) profile.characterSweep.push_back({input, fundamental, thd});
      }
    }
    if (!hasGain)
    {
      // Older sidecars put RMS gain in the summary, even if they store a sweep of fundamental gain and THD.
      profile.gainSweep.clear();
      for (const auto& [level, key] : std::array<std::pair<double, const char*>, 2>{{
             {-30., "gain_at_minus_30_db"}, {-6., "gain_at_minus_6_db"}}})
        if (const auto db = gain(member(channel, key))) profile.gainSweep.push_back({level, db});
      hasGain = !profile.gainSweep.empty();
    }
    if (hasResponse || hasGain || !profile.characterSweep.empty()) return profile;
  }
  catch (const std::exception&) {}
  return std::nullopt;
}

std::optional<CaptureProfile> ReadCaptureProfile(const Snapshot& library, const Capture& capture)
{
  if (capture.kind != FileKind::NAM) return std::nullopt;
  if (auto profile = ReadCaptureProfile(capture)) return profile;
  for (const auto* copy : ContentCopies(library, capture))
    if (auto profile = ReadCaptureProfile(*copy)) return profile;
  return std::nullopt;
}

std::optional<IRProfile> ReadIRProfile(const Capture& capture)
{
  if (capture.kind != FileKind::IR || capture.path.empty()) return std::nullopt;
  auto path = capture.path;
  path += ".profile.json";
  try
  {
    const auto data = ReadProfileDocument(capture, path);
    if (ProfileMember(data, "kind") != "ir") return std::nullopt;
    const auto channels = data.at("channels");
    if (!channels.is_number_integer() || (channels != 1 && channels != 2)) return std::nullopt;
    IRProfile profile;
    profile.stereo = channels == 2;
    const auto number = [&](const char* key) { return data.at(key).get<double>(); };
    profile.rate = number("sample_rate_hz");
    profile.duration = number("duration_seconds");
    profile.sourceDuration = number("source_duration_seconds");
    profile.peakTime = number("peak_seconds");
    profile.energy95Time = number("energy_95_seconds");
    if (!(profile.rate >= 8000. && profile.rate <= 384000. && profile.duration > 0. && profile.duration <= 30.
          && profile.sourceDuration >= profile.duration && std::isfinite(profile.sourceDuration)
          && profile.peakTime >= 0. && profile.peakTime <= profile.duration
          && profile.energy95Time >= 0. && profile.energy95Time <= profile.duration)) return std::nullopt;

    const auto& response = data.at("frequency_response");
    const auto& decay = data.at("energy_decay");
    if (!response.is_array() || response.size() > 128 || !decay.is_array() || decay.size() < 2 || decay.size() > 65)
      return std::nullopt;
    const auto upperHz = std::min(20000., profile.rate / 2.);
    const auto count = channels.get<size_t>();
    for (const auto& point : response)
    {
      const auto hz = point.at("frequency_hz").get<double>();
      const auto& outputs = point.at("relative_db");
      if (!(hz >= 30. && hz <= upperHz) || !outputs.is_array() || outputs.size() != count
          || (!profile.response[0].empty() && hz <= profile.response[0].back().input)) return std::nullopt;
      for (size_t i = 0; i < count; ++i)
      {
        const auto db = outputs[i].get<double>();
        if (!(db >= -120. && db <= 0.)) return std::nullopt;
        profile.response[i].push_back({hz, db});
      }
    }
    for (const auto& point : decay)
    {
      const auto time = point.at("time_seconds").get<double>();
      const auto db = point.at("remaining_db").get<double>();
      if (!(time >= 0. && time <= profile.duration && db >= -120. && db <= 0.)
          || (!profile.decay.empty() && (time <= profile.decay.back().input || db > *profile.decay.back().gainDb))) return std::nullopt;
      profile.decay.push_back({time, db});
    }
    if (profile.decay.front().input != 0. || profile.decay.front().gainDb != 0.
        || profile.decay.back().input != profile.duration) return std::nullopt;
    return profile;
  }
  catch (const std::exception&) { return std::nullopt; }
}

std::optional<IRProfile> ReadIRProfile(const Snapshot& library, const Capture& capture)
{
  if (capture.kind != FileKind::IR) return std::nullopt;
  if (auto profile = ReadIRProfile(capture)) return profile;
  for (const auto* copy : ContentCopies(library, capture))
    if (auto profile = ReadIRProfile(*copy)) return profile;
  return std::nullopt;
}

namespace
{
// Measure only the named probes, so one available step cannot represent two pick strengths.
std::optional<double> DistortionAt(const CaptureProfile& profile, double level)
{
  const auto point = std::find_if(profile.characterSweep.begin(), profile.characterSweep.end(),
                                  [level](const auto& step) { return step.inputDbfs == level; });
  return point == profile.characterSweep.end() ? std::nullopt : point->thdPercent;
}

std::optional<double> BandGain(const std::vector<CaptureProfilePoint>& curve, double low, double high)
{
  double sum = 0.;
  size_t count = 0;
  for (const auto& point : curve)
    if (point.gainDb && point.input >= low && point.input < high)
    {
      sum += *point.gainDb;
      ++count;
    }
  return count < 2 ? std::nullopt : std::optional<double>(sum / static_cast<double>(count));
}
} // namespace

std::optional<CaptureCharacter> DeriveCharacter(const CaptureProfile& profile)
{
  if (profile.characterSweep.empty()) return std::nullopt;
  CaptureCharacter character;
  for (size_t i = 0; i < character.thdPercent.size(); ++i)
    character.thdPercent[i] = DistortionAt(profile, CaptureCharacter::kPickLevels[i]);

  constexpr double cleanThreshold = 5., crunchThreshold = 18.;
  const auto& [soft, medium, hard] = character.thdPercent;
  if (medium)
  {
    // Distortion at a typical picking level, on the same scale as the browser's gain tags.
    const double thd = *medium;
    character.gain = thd < cleanThreshold ? "Clean" : thd < crunchThreshold ? "Edge of breakup" : thd < 50. ? "Crunch" : "High Gain";
  }
  if (soft && hard)
  {
    const auto audibleRatio = std::pow(10., .4);
    if (*soft < cleanThreshold && *hard < cleanThreshold) character.pickResponse = "Stays clean";
    else if (*hard >= 10. * *soft) character.pickResponse = "Cleans up a lot";
    else if (*hard >= audibleRatio * *soft) character.pickResponse = "Cleans up some";
    else if (*soft >= audibleRatio * *hard) character.pickResponse = "Less distortion on hard picks";
    else if (std::min(*soft, *hard) >= crunchThreshold) character.pickResponse = "Stays saturated";
    else character.pickResponse = "Little change";
  }

  // The reader keeps the sweep in increasing input order. Compression uses fundamental gain.
  const auto hasGain = [](const auto& point) { return point.fundamentalGainDb.has_value(); };
  const auto quietest = std::find_if(profile.characterSweep.begin(), profile.characterSweep.end(), hasGain);
  if (quietest != profile.characterSweep.end())
  {
    const auto loudest = std::find_if(profile.characterSweep.rbegin(), profile.characterSweep.rend(), hasGain);
    if (&*quietest != &*loudest)
    {
      const auto drop = *quietest->fundamentalGainDb - *loudest->fundamentalGainDb;
      character.compression = drop < 22. ? "Open" : drop < 35. ? "Compressed" : "Squashed";
    }
  }

  const auto& curve = profile.response[0];
  const auto bass = BandGain(curve, 60., 250.), mid = BandGain(curve, 400., 1500.), treble = BandGain(curve, 2500., 8000.);
  if (bass && mid && treble)
  {
    const auto tilt = *treble - *mid, scoop = *mid - .5 * (*bass + *treble);
    character.tone = tilt > 3. ? "Bright" : tilt < -3. ? "Dark" : "Balanced";
    character.midrange = scoop < -4. ? "Scooped" : scoop > 4. ? "Mid-forward" : "Balanced";
  }
  if (soft || medium || hard || !character.compression.empty() || !character.tone.empty()) return character;
  return std::nullopt;
}

std::string PathText(const std::filesystem::path& path)
{
  const auto text = path.u8string();
  return {text.begin(), text.end()};
}


namespace
{
// One path segment against one .ignore pattern segment: `*`, `?`, `[...]` classes and
// `\` escapes, ignoring ASCII case.
bool MatchSegment(std::string_view pattern, std::string_view text)
{
  const auto fold = [](char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); };
  // Length of the pattern element at `at` when it matches `c`, otherwise 0.
  const auto element = [&](size_t at, char c) -> size_t {
    if (pattern[at] == '?')
      return 1;
    if (pattern[at] == '\\' && at + 1 < pattern.size())
      return fold(pattern[at + 1]) == fold(c) ? 2 : 0;
    if (pattern[at] == '[')
    {
      size_t i = at + 1;
      const bool negate = i < pattern.size() && (pattern[i] == '!' || pattern[i] == '^');
      if (negate)
        ++i;
      bool found = false;
      for (bool first = true; i < pattern.size() && (first || pattern[i] != ']'); first = false)
      {
        const char low = fold(pattern[i++]);
        char high = low;
        if (i + 1 < pattern.size() && pattern[i] == '-' && pattern[i + 1] != ']')
        {
          high = fold(pattern[i + 1]);
          i += 2;
        }
        found |= fold(c) >= low && fold(c) <= high;
      }
      if (i < pattern.size())
        return found != negate ? i + 1 - at : 0;
      // An unclosed '[' is an ordinary character.
    }
    return fold(pattern[at]) == fold(c) ? 1 : 0;
  };
  size_t p = 0, t = 0, star = std::string_view::npos, starText = 0;
  while (t < text.size())
  {
    if (p < pattern.size() && pattern[p] == '*')
    {
      star = ++p;
      starText = t;
      continue;
    }
    if (p < pattern.size())
      if (const size_t length = element(p, text[t]))
      {
        p += length;
        ++t;
        continue;
      }
    if (star == std::string_view::npos)
      return false;
    p = star;
    t = ++starText;
  }
  while (p < pattern.size() && pattern[p] == '*')
    ++p;
  return p == pattern.size();
}

// `**` matches any number of folders; a trailing `**` matches everything inside a folder
// but not the folder itself.
bool MatchSegments(const std::vector<std::string>& pattern, const std::vector<std::string>& path)
{
  size_t p = 0, t = 0, starP = std::string::npos, starT = 0;
  while (t < path.size())
  {
    if (p < pattern.size() && pattern[p] == "**")
    {
      while (p < pattern.size() && pattern[p] == "**")
        ++p;
      if (p == pattern.size())
        return true; // Trailing `**` matches >= 1 remaining segment (t < path.size()).
      starP = p;
      starT = t;
      continue;
    }
    if (p < pattern.size() && MatchSegment(pattern[p], path[t]))
    {
      ++p;
      ++t;
      continue;
    }
    if (starP == std::string::npos)
      return false;
    p = starP;
    t = ++starT;
  }
  return p == pattern.size();
}

// Path components of `path` below `root`; empty when it is not inside. Case-insensitive
// on Windows, where library folders and saved paths may differ in case.
std::vector<std::string> SegmentsBelow(const std::filesystem::path& path, const std::filesystem::path& root)
{
  std::vector<std::string> segments, rootParts, pathParts;
  for (const auto& part : root.lexically_normal())
    if (!part.empty()) rootParts.push_back(PathText(part));
  for (const auto& part : path.lexically_normal())
    if (!part.empty()) pathParts.push_back(PathText(part));
  if (pathParts.size() <= rootParts.size())
    return segments;
  for (size_t i = 0; i < rootParts.size(); ++i)
  {
#ifdef _WIN32
    if (Lower(rootParts[i]) != Lower(pathParts[i]))
#else
    if (rootParts[i] != pathParts[i])
#endif
      return segments;
  }
  segments.assign(pathParts.begin() + static_cast<std::ptrdiff_t>(rootParts.size()), pathParts.end());
  return segments;
}
} // namespace

const std::vector<IgnoreRules::Pattern>& IgnoreRules::Patterns(const std::filesystem::path& folder)
{
  const auto [found, inserted] = mFolders.try_emplace(folder);
  auto& patterns = found->second;
  if (!inserted)
    return patterns;
  for (const char* name : {".ignore", ".ignore.txt"})
  {
    std::error_code error;
    const auto file = folder / name;
    if (!std::filesystem::is_regular_file(file, error) || std::filesystem::file_size(file, error) > 65536 || error)
      continue;
    std::ifstream input(file, std::ios::binary);
    std::string line;
    for (bool first = true; std::getline(input, line); first = false)
    {
      if (first && line.starts_with("\xEF\xBB\xBF"))
        line.erase(0, 3); // Notepad's UTF-8 byte order mark.
      if (!line.empty() && line.back() == '\r')
        line.pop_back();
      // Trailing spaces end a pattern unless escaped with a backslash.
      while (!line.empty() && line.back() == ' ' && !(line.size() > 1 && line[line.size() - 2] == '\\'))
        line.pop_back();
      if (line.empty() || line[0] == '#')
        continue;
      Pattern pattern;
      if (line[0] == '!')
      {
        pattern.negate = true;
        line.erase(0, 1);
      }
      else if (line.size() > 1 && line[0] == '\\' && (line[1] == '#' || line[1] == '!'))
        line.erase(0, 1);
      if (!line.empty() && line.back() == '/')
      {
        pattern.directoryOnly = true;
        line.pop_back();
      }
      if (line.find_first_not_of('/') == std::string::npos)
        continue;
      // A slash anywhere else anchors the pattern to this folder; otherwise it matches a
      // name at any depth. Collapse consecutive `**` segments so pathological rules cannot
      // multiply backtracking.
      const auto pushSegment = [&](std::string segment) {
        if (segment == "**" && !pattern.segments.empty() && pattern.segments.back() == "**")
          return;
        pattern.segments.push_back(std::move(segment));
      };
      if (line.find('/') == std::string::npos)
        pushSegment("**");
      for (size_t start = 0; start < line.size();)
      {
        const auto end = std::min(line.find('/', start), line.size());
        if (end > start)
          pushSegment(line.substr(start, end - start));
        start = end + 1;
      }
      patterns.push_back(std::move(pattern));
    }
  }
  return patterns;
}

bool IgnoreRules::Matches(const std::filesystem::path& path, bool directory)
{
  const auto segments = SegmentsBelow(path, mRoot);
  if (segments.empty())
    return false;
  bool ignored = false;
  auto folder = mRoot;
  for (size_t depth = 0; depth < segments.size(); ++depth)
  {
    // Each folder's patterns see the entry relative to that folder; deeper ones win.
    const std::vector<std::string> below(segments.begin() + static_cast<std::ptrdiff_t>(depth), segments.end());
    for (const auto& pattern : Patterns(folder))
      if ((directory || !pattern.directoryOnly) && MatchSegments(pattern.segments, below))
        ignored = !pattern.negate;
    folder /= std::filesystem::u8path(segments[depth]);
  }
  return ignored;
}

bool IgnoreRules::Ignored(const std::filesystem::path& path, bool directory)
{
  const auto segments = SegmentsBelow(path, mRoot);
  auto folder = mRoot;
  for (size_t i = 0; i + 1 < segments.size(); ++i)
  {
    folder /= std::filesystem::u8path(segments[i]);
    if (Matches(folder, true))
      return true; // A file inside an excluded folder cannot be re-included.
  }
  return !segments.empty() && Matches(path, directory);
}

const char* GearName(Gear gear)
{
  switch (gear)
  {
    case Gear::AmpCab: return "Amp + Cab";
    case Gear::AmpHead: return "Amp Head";
    case Gear::Cabinet: return "Cabinet";
    case Gear::Pedal: return "Pedal";
    case Gear::Outboard: return "Outboard";
    case Gear::Spaces: return "Spaces";
    default: return "Unknown";
  }
}

std::vector<std::string> NormalizeFolders(const std::vector<std::string>& folders)
{
  std::vector<std::string> result, keys;
  for (const auto& folder : folders)
  {
    if (folder.empty() || folder.size() > 32768 || folder.find('\0') != std::string::npos)
      continue;
    std::error_code error;
    auto path = std::filesystem::weakly_canonical(std::filesystem::u8path(folder), error);
    if (error)
      path = std::filesystem::u8path(folder).lexically_normal();
    while (path.has_relative_path() && path.filename().empty()) path = path.parent_path();
    auto key = PathText(path);
#ifdef _WIN32
    key = Lower(key);
#endif
    if (std::find(keys.begin(), keys.end(), key) == keys.end())
    {
      keys.push_back(key);
      result.push_back(PathText(path));
    }
    if (result.size() == 32)
      break;
  }
  return result;
}

Settings ReadSettings(const std::filesystem::path& settingsFile)
{
  Settings result;
  try
  {
    std::string text;
    if (settingsFile.empty() || !ReadSharedText(settingsFile, 1024 * 1024, text))
      return result;
    const auto config = nlohmann::json::parse(text);
    result.namFolders = NormalizeFolders(config.value("NamFolders", std::vector<std::string>{}));
    result.irFolders = NormalizeFolders(config.value("IrFolders", std::vector<std::string>{}));
    result.rescanOnStartup = config.value("RescanOnStartup", true);
    result.showVisualizations = config.value("ShowVisualizations", true);
    result.showMainMacros = config.value("ShowMainMacros", true);
    result.presetCrossfade = config.value("PresetCrossfade", false);
    result.uiScalePercent = SnapUiScalePercent(config.value("UiScalePercent", 100));
    result.browserTextSize = std::clamp(config.value("BrowserTextSize", 0), -1, 2);
    result.presetFolders = NormalizeFolders(config.value("PresetFolders", std::vector<std::string>{}));
    result.namChosen = config.contains("NamFolders");
    result.irChosen = config.contains("IrFolders");
    result.presetChosen = config.contains("PresetFolders");
    return result;
  }
  catch (const std::exception&)
  {
    return {};
  }
}
bool WriteSettings(const std::filesystem::path& settingsFile, const Settings& settings)
{
  try
  {
    if (settingsFile.empty()) return false;
    if (const auto parent = settingsFile.parent_path(); !parent.empty())
      std::filesystem::create_directories(parent);
    rig_preset::WriteAtomically(settingsFile,
      nlohmann::json{{"NamFolders", settings.namFolders}, {"IrFolders", settings.irFolders},
                     {"RescanOnStartup", settings.rescanOnStartup},
                     {"ShowVisualizations", settings.showVisualizations},
                     {"ShowMainMacros", settings.showMainMacros},
                     {"PresetCrossfade", settings.presetCrossfade},
                     {"UiScalePercent", SnapUiScalePercent(settings.uiScalePercent)},
                     {"BrowserTextSize", std::clamp(settings.browserTextSize, -1, 2)},
                     {"PresetFolders", settings.presetFolders}}.dump(2));
    return true;
  }
  catch (const std::exception&)
  {
    return false;
  }
}
UserSettings PrepareUserSettings(const std::filesystem::path& settingsFile, const std::filesystem::path& legacyFile,
                                 const std::filesystem::path& contentFolder)
{
  UserSettings result;
  auto& settings = result.settings;
  std::error_code error;
  const bool current = !settingsFile.empty() && std::filesystem::exists(settingsFile, error);
  bool changed = !current;
  if (current)
    settings = ReadSettings(settingsFile);
  else if (!legacyFile.empty() && std::filesystem::exists(legacyFile, error))
  {
    settings = ReadSettings(legacyFile);
    // Older builds had no default folders, so an empty list there was never a choice.
    settings.namChosen = !settings.namFolders.empty();
    settings.irChosen = !settings.irFolders.empty();
    settings.presetChosen = !settings.presetFolders.empty();
  }
  const auto adopt = [&](std::vector<std::string>& folders, bool& chosen, const char* name) {
    if (chosen || contentFolder.empty()) return;
    const auto folder = contentFolder / name;
    std::filesystem::create_directories(folder, error);
    if (error) return;
    // A commented .ignore shows that hiding files is possible; comments match nothing.
    if (const auto ignore = folder / ".ignore"; !std::filesystem::exists(ignore, error))
      std::ofstream(ignore, std::ios::binary)
        << "# Hide files and folders from NAM Grid's library: one pattern per line, as in .gitignore.\n"
           "# Lines starting with # are comments. Rescan after editing. Examples:\n"
           "# Old captures/\n"
           "# *DI.nam\n";
    folders = {PathText(folder)};
    chosen = changed = true;
  };
  adopt(settings.namFolders, settings.namChosen, "NAM Captures");
  adopt(settings.irFolders, settings.irChosen, "IRs");
  adopt(settings.presetFolders, settings.presetChosen, "Presets");
  if (changed && !settingsFile.empty())
    result.saved = WriteSettings(settingsFile, settings);
  return result;
}
std::vector<std::string> ReadFolderSettings(const std::filesystem::path& settingsFile)
{ return ReadSettings(settingsFile).namFolders; }
bool WriteFolderSettings(const std::filesystem::path& settingsFile, const std::vector<std::string>& folders)
{
  auto settings = ReadSettings(settingsFile);
  settings.namFolders = folders;
  return WriteSettings(settingsFile, settings);
}

std::string ReadFolderSetting(const std::filesystem::path& settingsFile)
{
  const auto folders = ReadFolderSettings(settingsFile);
  return folders.empty() ? std::string{} : folders.front();
}
bool WriteFolderSetting(const std::filesystem::path& settingsFile, const std::string& folder)
{
  return WriteFolderSettings(
    settingsFile, folder.empty() ? std::vector<std::string>{} : std::vector<std::string>{folder});
}

namespace
{
// Whether a vendor alias is an all-capitals code, which must match exactly in free-form IR names.
bool VendorCode(const std::string& token)
{
  return std::none_of(token.begin(), token.end(), [](unsigned char c) { return std::islower(c); });
}

// Cabinet sizes, back types, numeric mic codes and the IR's broad type. Evidence decides what
// ambiguous words mean: "412", "Gold" or "Edge" count only in a name that is clearly a cabinet,
// and a room mic in a cabinet name does not make it a Room IR.
struct NormalizedAlias
{
  const char* key;
  const char* token;
  const char* label;
  std::string words;
  std::string lowerToken;
  size_t tokenSize = 0;
  bool vendorCode = false;
  bool isCab = false;
  bool hasParenOrSource = false;
  std::string cabKey;
};
struct NormalizedModel
{
  const char* token;
  const char* label;
  const char* vendor;
  std::string words;
  std::string labelWords;
};

template <size_t N>
std::vector<NormalizedAlias> MakeNormalizedAliases(const filename_hints::Alias (&table)[N])
{
  std::vector<NormalizedAlias> out;
  out.reserve(N);
  for (const auto& alias : table)
  {
    NormalizedAlias entry;
    entry.key = alias.key;
    entry.token = alias.token;
    entry.label = alias.label;
    entry.words = FilenameWords(alias.token);
    entry.lowerToken = Lower(alias.token);
    entry.tokenSize = std::string_view(alias.token).size();
    entry.vendorCode = VendorCode(alias.token);
    const std::string_view keyView(alias.key);
    entry.isCab = keyView.size() >= 4 && keyView.substr(0, 4) == "cab:";
    if (entry.isCab) entry.cabKey = std::string(keyView.substr(4));
    const std::string_view labelView(alias.label);
    entry.hasParenOrSource = labelView.find('(') != std::string_view::npos
      || labelView.find("source") != std::string_view::npos
      || labelView.find("reator") != std::string_view::npos;
    out.push_back(std::move(entry));
  }
  return out;
}

template <size_t N>
std::vector<NormalizedModel> MakeNormalizedModels(const filename_hints::ModelAlias (&table)[N])
{
  std::vector<NormalizedModel> out;
  out.reserve(N);
  for (const auto& alias : table)
    out.push_back({alias.token, alias.label, alias.vendor, FilenameWords(alias.token), FilenameWords(alias.label)});
  return out;
}

const std::vector<NormalizedAlias>& VendorsTable()
{ static const auto t = MakeNormalizedAliases(filename_hints::vendors); return t; }
const std::vector<NormalizedAlias>& IrVendorsTable()
{ static const auto t = MakeNormalizedAliases(filename_hints::irVendors); return t; }
const std::vector<NormalizedAlias>& CreatorsTable()
{ static const auto t = MakeNormalizedAliases(filename_hints::creators); return t; }
const std::vector<NormalizedAlias>& IrCreatorsTable()
{ static const auto t = MakeNormalizedAliases(filename_hints::irCreators); return t; }
const std::vector<NormalizedAlias>& IrCategoriesTable()
{ static const auto t = MakeNormalizedAliases(filename_hints::irCategories); return t; }
const std::vector<NormalizedAlias>& SettingsTable()
{ static const auto t = MakeNormalizedAliases(filename_hints::settings); return t; }
const std::vector<NormalizedAlias>& GainsTable()
{ static const auto t = MakeNormalizedAliases(filename_hints::gains); return t; }
const std::vector<NormalizedAlias>& CompactModelsTable()
{ static const auto t = MakeNormalizedAliases(filename_hints::compactModels); return t; }
const std::vector<NormalizedModel>& ModelsTable()
{ static const auto t = MakeNormalizedModels(filename_hints::models); return t; }
const std::vector<NormalizedModel>& ModelFamiliesTable()
{ static const auto t = MakeNormalizedModels(filename_hints::modelFamilies); return t; }
const std::vector<NormalizedModel>& OriginalModelsTable()
{ static const auto t = MakeNormalizedModels(filename_hints::originalModels); return t; }
const std::vector<NormalizedModel>& IrModelsTable()
{ static const auto t = MakeNormalizedModels(filename_hints::irModels); return t; }

struct ExportName
{
  Gear gear;
  std::string gain, vendor, model, setting;
};

// Keep the description's original punctuation for knob values and mic blends.
std::string StripModelPrefix(const std::string& description, const std::string& model)
{
  static const std::regex word("[A-Za-z0-9]+");
  auto part = std::sregex_iterator(description.begin(), description.end(), word);
  size_t end = 0;
  for (auto expected = std::sregex_iterator(model.begin(), model.end(), word);
       expected != std::sregex_iterator() && part != std::sregex_iterator()
         && Lower(part->str()) == Lower(expected->str());
       ++part, ++expected)
    end = part->position() + part->length();
  return description.substr(end);
}

std::optional<ExportName> ParseGainFirstExport(const std::string& stem)
{
  // Slot, gain (or DI), model, optional captured pedals, make, optional description.
  if (stem.size() < 4 || (stem[1] != ' ' && stem[2] != ' ')) return {};
  static const std::regex prefixPattern(
    R"(^(?:[A-Z0-9]|[0-9]{2}) +(CL|Clean|ED|Edge|CR|Crunch|DR|Drive|HG|Hi(?:gh)? ?Gain|DI) +(\S+(?: +\S+)*?) +([A-Z0-9]+)$)",
    std::regex::icase);
  const auto separator = stem.find(" - ");
  const auto prefix = stem.substr(0, separator);
  std::smatch match;
  if (!std::regex_match(prefix, match, prefixPattern)) return {};

  static const auto makes = MakeNormalizedAliases(filename_hints::exportMakes);
  const auto makeCode = FilenameWords(match[3].str());
  const auto make = std::find_if(makes.begin(), makes.end(), [&](const auto& alias) { return alias.words == makeCode; });
  if (make == makes.end()) return {};

  static const std::map<std::string, std::string> gains{
    {"cl", "Clean"}, {"clean", "Clean"}, {"ed", "Edge of breakup"}, {"edge", "Edge of breakup"},
    {"cr", "Crunch"}, {"crunch", "Crunch"}, {"dr", "Drive"}, {"drive", "Drive"},
    {"hg", "High Gain"}, {"higain", "High Gain"}, {"highgain", "High Gain"}, {"di", ""}};
  static const std::map<std::string, std::string> chain{
    {"kln", "KLN"}, {"klon", "KLN"}, {"tmy", "TMY"}, {"timmy", "TMY"},
    {"t+k", "TMY KLN"}, {"timmy+klon", "TMY KLN"}, {"kot", "KOT"}, {"ts9", "TS9"},
    {"ts9+klon", "TS9 and KLN"}, {"808", "OD808"}, {"od808", "OD808"}, {"beano", "Beano"}};
  auto model = match[2].str();
  std::string chainSettings;
  for (auto space = model.rfind(' '); space != std::string::npos; space = model.rfind(' '))
  {
    const auto tag = chain.find(Lower(model.substr(space + 1)));
    if (tag == chain.end()) break;
    chainSettings = " " + tag->second + chainSettings;
    model.erase(model.find_last_not_of(' ', space) + 1);
  }

  const auto vendorWords = FilenameWords(make->label);
  const auto modelWords = FilenameWords(model);
  const auto fullModelWords = FilenameWords(std::string(make->label) + " " + model);
  const bool dual = std::string_view(make->label) == "Dual rig";
  static const auto exportModels = MakeNormalizedAliases(filename_hints::exportModels);
  const auto known = std::find_if(exportModels.begin(), exportModels.end(), [&](const auto& alias) {
    if (alias.words != modelWords && alias.words != fullModelWords) return false;
    return dual ? std::string_view(alias.label).find(" + ") != std::string_view::npos
                : FilenameWords(alias.label).starts_with(vendorWords);
  });
  if (dual && known == exportModels.end()) return {};
  const auto gain = gains.at(Token(match[1].str()));
  const bool preamp = known != exportModels.end() && std::string_view(known->key) == "outboard";
  ExportName result{gain.empty() ? (preamp ? Gear::Outboard : Gear::AmpHead) : Gear::AmpCab,
                    gain, dual ? "" : make->label, "", ""};
  if (known != exportModels.end())
    result.model = known->label;
  else
  {
    const auto canonical = std::find_if(ModelsTable().begin(), ModelsTable().end(), [&](const auto& alias) {
      return alias.words == fullModelWords && alias.labelWords.starts_with(vendorWords);
    });
    result.model = canonical != ModelsTable().end() ? canonical->label : std::string(make->label) + " " + model;
  }
  if (separator != std::string::npos)
  {
    const auto description = stem.substr(separator + 3);
    const auto split = dual ? description.find(" + ") : std::string::npos;
    if (split != std::string::npos)
    {
      const auto modelSplit = result.model.find(" + ");
      result.setting = StripModelPrefix(description.substr(0, split), result.model.substr(0, modelSplit))
        + " " + StripModelPrefix(description.substr(split + 3), result.model.substr(modelSplit + 3));
    }
    else
      result.setting = StripModelPrefix(description, result.model);
  }
  result.setting += chainSettings;
  return result;
}

const std::unordered_map<std::string, std::string>& ExactAliasExpansionMap()
{
  static const auto map = [] {
    std::unordered_map<std::string, std::string> result;
    const auto addTable = [&](const auto& table) {
      for (const auto& alias : table)
      {
        std::string composite(alias.key);
        composite.push_back('\0');
        composite += alias.label;
        result[composite] += " " + std::string(alias.token);
      }
    };
    addTable(filename_hints::vendors);
    addTable(filename_hints::creators);
    addTable(filename_hints::settings);
    addTable(filename_hints::gains);
    addTable(filename_hints::compactModels);
    addTable(filename_hints::irVendors);
    addTable(filename_hints::irCreators);
    addTable(filename_hints::irHints);
    addTable(filename_hints::irMicCodes);
    addTable(filename_hints::irCategories);
    addTable(filename_hints::gearHints);
    return result;
  }();
  return map;
}

const std::unordered_map<std::string, std::string>& IrModelAliasExpansionMap()
{
  static const auto map = [] {
    std::unordered_map<std::string, std::string> result;
    for (const auto& alias : filename_hints::irModels)
      result[alias.label] += " " + std::string(alias.token);
    return result;
  }();
  return map;
}

template <typename Add>
void AddIrStructureHints(std::string text, const std::string& words, const Add& add, std::vector<LibraryHint>& hints)
{
  std::replace(text.begin(), text.end(), '_', ' ');
  const auto has = [&](const std::string& key) {
    return std::any_of(hints.begin(), hints.end(), [&](const auto& h) { return h.key == key; });
  };
  static const std::regex size(R"((?:^|[^0-9])([1-8])x(8|10|12|15)(?![0-9]))", std::regex::icase);
  static const std::regex compactSize(R"(\b([1248])(10|12|15)( [CO])?\b)");
  static const std::regex backType(R"(\b(closed|open)(?:[ -]*back)?\b)", std::regex::icase);
  static const std::regex backCode(R"(\b(CB|OB)\b)");
  static const std::regex sampleRate(R"(\b(44\.?1|48|88\.?2|96|192) ?k(?:hz)?\b)", std::regex::icase);
  std::smatch match;
  bool cabinet = false;
  if (std::regex_search(text, match, size))
  {
    add("mic/cab", match[1].str() + "x" + match[2].str() + " cabinet");
    cabinet = true;
  }
  else if (std::regex_search(text, match, compactSize) && (has("vendor") || has("speaker") || match[3].matched))
  {
    add("mic/cab", match[1].str() + "x" + match[2].str() + " cabinet");
    cabinet = true;
    if (match[3].matched) add("mic/cab", match[3].str() == " C" ? "Closed back" : "Open back");
  }
  if (std::regex_search(text, match, sampleRate))
  {
    auto rate = match[1].str();
    if (rate.size() == 3 && rate.find('.') == std::string::npos && rate != "192") rate.insert(2, ".");
    add("format", rate + " kHz");
  }
  // A broad type from the name's own words; the earliest word decides.
  size_t first = std::string::npos;
  std::string category;
  for (const auto& alias : IrCategoriesTable())
  {
    if (std::string_view(alias.key) != "category") continue;
    const auto pos = words.find(alias.words);
    if (pos < first) { first = pos; category = alias.label; }
  }
  const bool cabinetName = cabinet || has("speaker") || (has("vendor") && has("mic/cab") && category != "Acoustic");
  if (cabinetName)
  {
    if (std::regex_search(text, match, backType))
      add("mic/cab", Lower(match[1].str()) == "closed" ? "Closed back" : "Open back");
    else if (std::regex_search(text, match, backCode))
      add("mic/cab", match[1].str() == "CB" ? "Closed back" : "Open back");
    // Longest first, so that "Cap Edge" is one position and not "Cap" and "Edge".
    auto remaining = words;
    static const auto cabinetWords = [] {
      std::vector<NormalizedAlias> result;
      for (const auto& alias : MakeNormalizedAliases(filename_hints::irHints))
        if (alias.isCab) result.push_back(alias);
      std::stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
        return a.tokenSize > b.tokenSize;
      });
      return result;
    }();
    const bool speakerKnown = has("speaker");
    for (const auto& alias : cabinetWords)
    {
      const auto pos = remaining.find(alias.words);
      if (pos == std::string::npos || (alias.cabKey == "speaker" && speakerKnown)) continue;
      remaining.replace(pos + 1, alias.words.size() - 2, alias.words.size() - 2, ' ');
      add(alias.cabKey, alias.label);
    }
  }
  // "421+121" and OwnHammer's "57-05" are mic codes. A lone number is one only in a cabinet name
  // and away from the brand, where "Fender 57" is a year.
  static const std::regex micCode(R"(^([0-9]{2,3}(?:\+[0-9]{2,3})*)(?:-(?:[0-9]{2}|M\+))?$)");
  std::istringstream tokens(text);
  size_t index = 0;
  for (std::string token; tokens >> token; ++index)
    if ((token.find_first_of("+-") != std::string::npos || (cabinetName && (token.size() == 3 || index >= 2)))
        && std::regex_match(token, match, micCode))
    {
      std::istringstream codes(match[1].str());
      for (std::string code; std::getline(codes, code, '+');)
        for (const auto& alias : filename_hints::irMicCodes)
          if (code == alias.token) add(alias.key, alias.label);
    }
  // A cabinet makes the vendor's position irrelevant: "York Audio Marshall 1960A V30.wav".
  const auto addAnywhere = [&](const std::vector<NormalizedAlias>& table) {
    for (const auto& alias : table)
      if (alias.tokenSize > 2 && words.find(alias.words) != std::string::npos
          && (!alias.vendorCode || text.find(alias.token) != std::string::npos))
        add(alias.key, alias.label);
  };
  // Guitars are named after people too: "Gibson Wayne Benson" is not a Benson amp.
  if (cabinetName || (has("mic/cab") && category.empty())) { addAnywhere(VendorsTable()); addAnywhere(IrVendorsTable()); }
  if (cabinetName || (has("vendor") && has("mic/cab") && category != "Acoustic"))
  {
    static const std::regex bass(R"(\b(bass|bassman|svt|8x10|[1-8]x15)\b)", std::regex::icase);
    add("category", std::regex_search(text, bass) ? "Bass cabinet" : "Cabinet");
    return;
  }
  if (category.empty()) return;
  add("category", category);
  // "Orange County Arena" is a place. Reverb and effect brands keep their name on a reverb.
  if (category != "Acoustic" && category != "Speaker" && !has("model"))
    hints.erase(std::remove_if(hints.begin(), hints.end(), [](const auto& h) {
      return h.key == "vendor" && std::none_of(std::begin(filename_hints::irVendors), std::end(filename_hints::irVendors),
                                               [&](const auto& alias) { return h.value == alias.label; });
    }), hints.end());
}
} // namespace

std::vector<LibraryHint> InferFilenameHints(const Capture& capture)
{
  if (capture.kind != FileKind::NAM && capture.kind != FileKind::IR) return {};
  const auto normalize = [](const std::string& text) {
    std::string result = " ";
    result.reserve(text.size() + 2);
    for (const unsigned char c : text)
      if (std::isalnum(c)) result += static_cast<char>(std::tolower(c));
      else if (result.back() != ' ') result += ' ';
    if (result.back() != ' ') result += ' ';
    return result;
  };
  auto stem = PathText(capture.path.stem());
  // Separate a cabinet size glued to its brand or back: "Mesa2x12", "Closed1x12".
  static const std::regex gluedSize(R"(([A-Za-z])([1-8]x(?:8|10|12|15)(?![0-9])))", std::regex::icase);
  if (capture.kind == FileKind::IR) stem = std::regex_replace(stem, gluedSize, "$1 $2");
  const auto words = normalize(stem);
  const auto exportName = capture.kind == FileKind::NAM ? ParseGainFirstExport(stem) : std::nullopt;
  std::vector<std::string> fields;
  for (size_t start = 0;;)
  {
    const auto end = stem.find(" - ", start);
    fields.push_back(stem.substr(start, end == std::string::npos ? end : end - start));
    if (end == std::string::npos) break;
    start = end + 3;
  }
  const bool structured = fields.size() >= 3;
  const auto setting = exportName ? exportName->setting : structured ? fields[2] : stem;
  const auto settingsWords = normalize(setting);
  std::vector<LibraryHint> hints;
  const auto add = [&](const std::string& key, const std::string& value) {
    if (std::none_of(hints.begin(), hints.end(), [&](const auto& h) { return h.key == key && h.value == value; }))
      hints.push_back({key, value});
  };
  if (!capture.modeledBy.empty()) add("creator", capture.modeledBy);
  // Device brands precede the first spaced separator; cabinet and creator
  // brands in subsequent segments do not identify the captured device.
  const auto deviceName = stem.substr(0, stem.find(" - "));
  const auto device = normalize(exportName ? exportName->model : deviceName);
  const auto& vendors = VendorsTable();
  const auto& irVendors = IrVendorsTable();
  if (exportName)
  {
    add("model", exportName->model);
    if (!exportName->vendor.empty())
      add("vendor", exportName->vendor);
    else
    {
      const auto split = exportName->model.find(" + ");
      const auto first = normalize(exportName->model.substr(0, split));
      const auto second = normalize(exportName->model.substr(split + 3));
      for (const auto& alias : vendors)
      {
        const auto vendor = normalize(alias.label);
        if (first.starts_with(vendor) || second.starts_with(vendor)) add("vendor", alias.label);
      }
    }
  }
  else for (size_t start = 0;;)
  {
    const auto end = deviceName.find(" + ", start);
    auto part = normalize(deviceName.substr(start, end == std::string::npos ? end : end - start));
    const auto slotEnd = part.find(' ', 1);
    const auto slot = part.substr(1, slotEnd - 1);
    if (slot.size() == 1 || (slot.size() == 2 && std::isdigit(static_cast<unsigned char>(slot[0])) && std::isdigit(static_cast<unsigned char>(slot[1]))))
      part.erase(0, slotEnd);
    // Free-form IR names need an upper-case code to match exactly: "Art Museum" is not ART.
    const auto addVendor = [&](const NormalizedAlias& alias) {
      // Outside the structured grammar a brand can sit anywhere: "Vintage Marshall Plexi.nam".
      const auto pos = part.find(alias.words);
      const bool placed = pos == 0 || (pos != std::string::npos && capture.kind == FileKind::NAM && !structured && !alias.vendorCode && alias.tokenSize > 3);
      if (placed && (capture.kind != FileKind::IR || !alias.vendorCode || stem.find(alias.token) != std::string::npos))
        add(alias.key, alias.label);
    };
    for (const auto& alias : vendors) addVendor(alias);
    if (capture.kind == FileKind::IR)
      for (const auto& alias : irVendors) addVendor(alias);
    if (end == std::string::npos) break;
    start = end + 3;
  }
  if (capture.kind == FileKind::NAM && !exportName)
  {
    std::vector<std::pair<size_t, size_t>> modelSpans;
    for (const auto& alias : ModelsTable())
    {
      const auto pos = device.find(alias.words);
      if (pos == std::string::npos || std::any_of(modelSpans.begin(), modelSpans.end(), [&](const auto& s) {
        return pos + 1 < s.second && pos + alias.words.size() - 1 > s.first;
      })) continue;
      modelSpans.push_back({pos + 1, pos + alias.words.size() - 1});
      add("model", alias.label);
      if (alias.vendor[0]) add("vendor", alias.vendor);
      else for (const auto& vendor : vendors)
        if (alias.labelWords.find(vendor.words) != std::string::npos) add("vendor", vendor.label);
    }
  }
  // Model families name no exact unit, so they only fill in for a name the registry does not know.
  if (capture.kind == FileKind::NAM && std::none_of(hints.begin(), hints.end(), [](const auto& h) { return h.key == "model"; }))
    for (const auto& alias : ModelFamiliesTable())
      if (device.find(alias.words) != std::string::npos)
      { add("model", alias.label); add("vendor", alias.vendor); break; }
  // Whole original names are fallback evidence, not substring matches against
  // generic settings such as "All 5" or "Lead" in an unrelated capture.
  if (capture.kind == FileKind::NAM && std::none_of(hints.begin(), hints.end(), [](const auto& h) { return h.key == "model"; }))
    for (const auto& alias : OriginalModelsTable())
      if (words == alias.words)
      { add("model", alias.label); if (alias.vendor[0]) add("vendor", alias.vendor); break; }
  if (capture.kind == FileKind::IR)
  {
    for (const auto& alias : IrModelsTable())
      if (words.find(alias.words) != std::string::npos && stem.find(alias.token) != std::string::npos)
      { add("model", alias.label); add("vendor", alias.vendor); }
    // Exact case keeps ordinary short words such as "Oh" or "fair" out of a creator hint.
    for (const auto& alias : IrCreatorsTable())
      if (words.find(alias.words) != std::string::npos && (alias.tokenSize > 5 || stem.find(alias.token) != std::string::npos))
        add(alias.key, alias.label);
  }
  else if (!exportName) for (const auto& alias : CreatorsTable())
  {
    // Short creator codes are suffixes, never arbitrary model/knob tokens.
    if ((alias.tokenSize > 3 && words.find(alias.words) != std::string::npos)
        || (words.size() >= alias.words.size()
            && words.compare(words.size() - alias.words.size(), alias.words.size(), alias.words) == 0))
      add(alias.key, alias.label);
  }
  const auto byLength = [](const auto& table, const auto& gear) {
    auto result = MakeNormalizedAliases(table);
    auto extra = MakeNormalizedAliases(gear);
    result.insert(result.end(), std::make_move_iterator(extra.begin()), std::make_move_iterator(extra.end()));
    std::stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
      return a.words.size() > b.words.size();
    });
    return result;
  };
  static const auto namSettings = byLength(filename_hints::settings, filename_hints::gearHints);
  static const auto irSettings = byLength(filename_hints::irHints, filename_hints::gearHints);
  static constexpr filename_hints::Alias exportDescriptions[] = {
    {"eq", "Balanced", "Balanced EQ"}, {"eq", "Warm", "Warm EQ"}, {"eq", "Scooped", "Scooped EQ"},
    {"settings", "Bright Off", "Bright switch off"}, {"settings", "Filter Off", "Filter off"},
    {"channel", "Joined Inputs", "Joined inputs"}, {"mic/cab", "Mesa 4x12", "Mesa 4x12"}
  };
  static const auto exportSettings = byLength(exportDescriptions, filename_hints::settings);
  const bool rectifier = (device.find(" mes ") != std::string::npos || device.find(" mesa ") != std::string::npos)
    && (device.find(" rectifier ") != std::string::npos || device.find(" recto ") != std::string::npos);
  const bool kingOfTone = capture.kind == FileKind::NAM && device.find(" king of tone ") != std::string::npos;
  // Longest aliases win where phrases overlap within one category.
  std::map<std::string, std::vector<std::pair<size_t, size_t>>> used;
  for (const auto& alias : capture.kind == FileKind::IR ? irSettings : exportName ? exportSettings : namSettings)
  {
    if (alias.isCab) continue; // AddIrStructureHints decides these once it knows the name is a cabinet.
    const bool rectifierChannel = std::string_view(alias.label).ends_with("(Mesa Rectifier)");
    if (capture.kind == FileKind::NAM && rectifierChannel && !rectifier) continue;
    // Labels like "Vintage mode (Mesa Rectifier)" describe one source's channel; outside the
    // structured Setting field the same word is ordinary: "Vintage Fender Twin.nam".
    if (capture.kind == FileKind::NAM && !structured && !exportName && !rectifierChannel && alias.hasParenOrSource
        && std::string_view(alias.key) != "speaker" && std::string_view(alias.key) != "mic/cab")
      continue;
    const auto& text = capture.kind == FileKind::IR ? words : settingsWords;
    const auto pos = text.find(alias.words);
    if (pos == std::string::npos) continue;
    auto& spans = used[alias.key];
    if (std::any_of(spans.begin(), spans.end(), [&](const auto& s) { return pos + 1 < s.second && pos + alias.words.size() - 1 > s.first; })) continue;
    spans.push_back({pos + 1, pos + alias.words.size() - 1});
    add(alias.key, alias.label);
  }
  if (kingOfTone && structured)
  {
    if (settingsWords.find(" red ") != std::string::npos) add("channel", "Red side");
    if (settingsWords.find(" yellow ") != std::string::npos) add("channel", "Yellow side");
  }
  if (capture.kind == FileKind::IR) AddIrStructureHints(stem, words, add, hints);
  // In the canonical grammar Gain/Function is its own field. A model's
  // "Top Boost" or a channel/boost setting must never introduce another gain.
  if (exportName)
  {
    if (!exportName->gain.empty()) add("gain", exportName->gain);
  }
  else if (capture.kind == FileKind::NAM)
  {
    const auto gainField = structured ? normalize(fields[1]) : std::string{};
    const bool hasTopBoost = !structured
      && (words.find(" top boost ") != std::string::npos || words.find(" topboost ") != std::string::npos);
    for (const auto& alias : GainsTable())
      if (structured ? gainField == alias.words
                     : words.find(alias.words) != std::string::npos && !(alias.words == " boost " && hasTopBoost))
      { add("gain", alias.label); break; }
  }
  static const std::regex channel(R"(\bCh(?:annel)?\s*([1-9][0-9]*|[A-D])\b)", std::regex::icase);
  // Knob grammar stops at NAM: in an IR name, V60, M251 or C800 is gear, not a setting.
  const std::string knobText = capture.kind == FileKind::NAM ? setting : std::string{};
  for (auto it = std::sregex_iterator(knobText.begin(), knobText.end(), channel); it != std::sregex_iterator(); ++it)
  {
    auto number = (*it)[1].str();
    for (auto& c : number) c = static_cast<char>(std::toupper(c));
    add("channel", "Channel " + number);
  }
  // Expand compact model codes only in the slot/make/model/gain export grammar.
  static const std::regex compact(R"(^([A-Za-z]|[0-9]{2}) +([A-Za-z0-9]+) +([A-Za-z0-9]+) +(CL|ED|CR|DR|HG|BS|CO)( +DI)?$)", std::regex::icase);
  std::smatch match;
  if (capture.kind == FileKind::NAM && !exportName && std::regex_match(stem, match, compact))
  {
    const auto compactToken = normalize(match[3].str());
    for (const auto& alias : CompactModelsTable())
      if (compactToken == alias.words) add(alias.key, alias.label);
    static const std::map<std::string, std::string> gains{{" cl ", "Clean"}, {" ed ", "Edge of breakup"}, {" cr ", "Crunch"},
      {" dr ", "Drive"}, {" hg ", "High gain"}, {" bs ", "Boost"}, {" co ", "Color"}};
    add("gain", gains.at(normalize(match[4].str())));
    add("format", match[5].matched ? "Direct input (no cabinet)" : "Amp + Cab");
  }
  const auto claimed = [&](const std::string& token, bool includeSettings) {
    const auto tokenWords = normalize(token);
    for (const auto& alias : SettingsTable())
      if ((includeSettings || std::string_view(alias.key) != "settings")
          && settingsWords.find(alias.words) != std::string::npos
          && alias.words.find(tokenWords) != std::string::npos) return true;
    return false;
  };
  static const std::regex knob(R"(\b(Gain|Drive|Tone|Bass|Mid|Middle|Treble|Presence|Master|Volume|Level|Blend|Resonance|Input|Output|GR|Ratio|Attack|Release|Bias|Mode)\s*=?\s*(-?[0-9]+(?:[.,][0-9]+)?)(pct|%|dB|ms|Hz)?(?![A-Za-z0-9]))", std::regex::icase);
  for (auto it = std::sregex_iterator(knobText.begin(), knobText.end(), knob); it != std::sregex_iterator(); ++it)
  {
    if (claimed(it->str(), false)
        || (Lower((*it)[1].str()) == "mode" && claimed(it->str(), true))) continue;
    auto label = Lower((*it)[1].str()); label[0] = static_cast<char>(std::toupper(label[0]));
    if (label == "Gr") label = "Gain reduction";
    auto unit = Lower((*it)[3].str());
    unit = unit == "pct" || unit == "%" ? "%" : unit == "db" ? " dB" : unit.empty() ? "" : " " + unit;
    add("settings", label + " " + (*it)[2].str() + unit);
  }
  static const std::regex compactKnob(R"(\b([GVMBCPTD])(-?[0-9]+(?:[.,][0-9]+)?)\b)", std::regex::icase);
  static const std::map<char, std::string> knobNames{{'G', "Gain"}, {'V', "Volume"}, {'M', "Master"}, {'B', "Bass"},
    {'C', "Tone cut"}, {'P', "Presence"}, {'T', "Tone / treble"}, {'D', "Drive"}};
  for (auto it = std::sregex_iterator(knobText.begin(), knobText.end(), compactKnob); it != std::sregex_iterator(); ++it)
    if (!claimed(it->str(), true))
      add("settings", knobNames.at(static_cast<char>(std::toupper((*it)[1].str()[0]))) + " " + (*it)[2].str());
  if (exportName)
    add("format", exportName->gear == Gear::AmpCab ? "Amp + Cab" : "Direct input (no cabinet)");
  else if (capture.kind == FileKind::NAM)
  {
    const auto format = structured ? normalize(fields[fields.size() - 2]) : words;
    const auto hasFormat = [&](const char* tokenWords) {
      return structured ? format == tokenWords : words.find(tokenWords) != std::string::npos;
    };
    if (hasFormat(" no cab ") || hasFormat(" di ") || hasFormat(" direct ") || hasFormat(" head "))
      add("format", "Direct input (no cabinet)");
    else if (hasFormat(" cab ") || hasFormat(" full rig "))
      add("format", "Amp + Cab");
  }
  // Expand all spellings for search, while displaying one readable value.
  const auto& exactAliases = ExactAliasExpansionMap();
  const auto& irModelAliases = IrModelAliasExpansionMap();
  for (auto& hint : hints)
  {
    std::string composite(hint.key);
    composite.push_back('\0');
    composite += hint.value;
    if (const auto found = exactAliases.find(composite); found != exactAliases.end())
      hint.aliases += found->second;
    if (hint.key == "model")
    {
      for (const auto& alias : filename_hints::models)
        if (hint.value.find(alias.label) != std::string::npos) hint.aliases += " " + std::string(alias.token);
      if (const auto found = irModelAliases.find(hint.value); found != irModelAliases.end())
        hint.aliases += found->second;
    }
  }
  return hints;
}

using FolderHintCache = std::unordered_map<std::string, std::vector<LibraryHint>>;

static std::vector<LibraryHint> InferLibraryHintsWithCache(const Capture& capture, FolderHintCache* folderCache)
{
  auto hints = InferFilenameHints(capture);
  if ((capture.kind != FileKind::NAM && capture.kind != FileKind::IR)
      || capture.source.empty() || !Within(capture.path, capture.source)) return hints;
  const auto filenameHints = hints;
  static const std::map<std::string, std::string> roles{{"creators", "creator"}, {"capturevendors", "creator"},
    {"vendors", "vendor"}, {"brands", "vendor"}, {"models", "model"}, {"packs", "collection"},
    {"collections", "collection"}};
  // Only the configured source and its descendants supply context. Never use
  // arbitrary ancestors, and let filename evidence win over broader folders.
  for (auto folder = capture.path.parent_path(); Within(folder, capture.source); folder = folder.parent_path())
  {
    const auto folderName = PathText(folder.filename());
    const auto lowerFolder = Lower(folderName);
    std::vector<LibraryHint> candidates;
    if (folderCache)
    {
      const std::string cacheKey = std::to_string(static_cast<int>(capture.kind)) + '\0' + folderName;
      auto it = folderCache->find(cacheKey);
      if (it == folderCache->end())
      {
        Capture label; label.path = folder.filename(); label.kind = capture.kind;
        label.path += capture.kind == FileKind::IR ? ".wav" : ".nam";
        it = folderCache->emplace(cacheKey, InferFilenameHints(label)).first;
      }
      candidates = it->second;
    }
    else
    {
      Capture label; label.path = folder.filename(); label.kind = capture.kind;
      // Dots in a folder name are not filename extensions.
      label.path += capture.kind == FileKind::IR ? ".wav" : ".nam";
      candidates = InferFilenameHints(label);
    }
    for (const auto& alias : CreatorsTable())
      if (alias.tokenSize > 3 && lowerFolder == alias.lowerToken)
        candidates.push_back({alias.key, alias.label});
    if (capture.kind == FileKind::IR)
      for (const auto& alias : IrCreatorsTable())
        if (alias.tokenSize > 3 && lowerFolder == alias.lowerToken)
          candidates.push_back({alias.key, alias.label});
    auto category = FolderCategory(folder.filename());
    if (capture.gear == Gear::Unknown || capture.inferred || category == capture.gear)
    {
      if (category != Gear::Unknown) candidates.push_back({"category", GearName(category)});
    }
    if (capture.kind == FileKind::NAM && lowerFolder == "acoustic & line")
      candidates.push_back({"category", "Acoustic & Line"});
    const auto folderToken = Token(folderName);
    // Explicit folder roles also support names absent from the shipped alias
    // dictionary, e.g. Creators/My Studio or Packs/My Collection.
    const auto parentToken = Token(PathText(folder.parent_path().filename()));
    const bool atSource = SamePath(folder, capture.source);
    if (!atSource)
    {
      const auto role = roles.find(parentToken);
      if (role != roles.end())
      {
        if (role->second != "collection")
          candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [&](const auto& h) {
            return h.key != role->second && !(role->second == "model" && h.key == "vendor");
          }), candidates.end());
        // A pack called "Room" names its source; its contents can be anything.
        else if (capture.kind == FileKind::IR)
          candidates.erase(std::remove_if(candidates.begin(), candidates.end(), [](const auto& h) {
            return h.key == "category";
          }), candidates.end());
        if (std::none_of(candidates.begin(), candidates.end(), [&](const auto& h) { return h.key == role->second; }))
          candidates.push_back({role->second, folderName});
      }
    }
    // The configured root's own name ("AUDIO IR Space") says nothing about each file in it.
    if (capture.kind == FileKind::IR && !atSource
        && std::none_of(candidates.begin(), candidates.end(), [](const auto& h) { return h.key == "category"; }))
    {
      const auto folderWords = FilenameWords(folderName);
      for (const auto& alias : IrCategoriesTable())
        if (std::string_view(alias.key) == "folder" && folderWords.find(alias.words) != std::string::npos)
        { candidates.push_back({"category", alias.label}); break; }
    }
    // A name can show a cabinet without showing that the folder holds bass cabinets.
    if (capture.kind == FileKind::IR && !atSource
        && FilenameWords(folderName).find(" bass ") != std::string::npos)
      for (auto& hint : hints)
        if (hint.key == "category" && hint.value == "Cabinet") hint.value = "Bass cabinet";
    if ((folderToken == "amp" || folderToken == "amps" || folderToken == "amplifiers")
        && (capture.gear == Gear::Unknown || capture.gear == Gear::AmpHead || capture.gear == Gear::AmpCab))
      candidates.push_back({"category", "Amp"});
    const auto nearerHints = hints;
    for (const auto& hint : candidates)
    {
      if (hint.key == "settings" || hint.key == "format") continue;
      if (std::any_of(filenameHints.begin(), filenameHints.end(), [&](const auto& f) { return f.key == hint.key; })) continue;
      // A nearer folder already established this category: do not broaden it.
      if (std::any_of(nearerHints.begin(), nearerHints.end(), [&](const auto& h) { return h.key == hint.key; })) continue;
      if (std::none_of(hints.begin(), hints.end(), [&](const auto& h) { return h.key == hint.key && h.value == hint.value; }))
        hints.push_back({hint.key, hint.value, true, hint.aliases});
    }
    if (atSource) break;
  }
  return hints;
}

std::vector<LibraryHint> InferLibraryHints(const Capture& capture)
{
  return InferLibraryHintsWithCache(capture, nullptr);
}

std::string HintText(const Capture& capture, const std::string& key, int origin)
{
  std::string result;
  for (const auto& hint : capture.hints)
    if ((key.empty() || hint.key == key) && (origin < 0 || static_cast<int>(hint.fromFolder) == origin))
      result += (result.empty() ? "" : "\n") + hint.key + ": " + hint.value;
  return result;
}

std::string HintSearchText(const Capture& capture)
{
  std::string result;
  for (const auto& hint : capture.hints) result += " " + hint.key + ": " + hint.value + " " + hint.aliases;
  return result;
}

static Capture InspectWithCache(const std::filesystem::path& file, const std::filesystem::path& root,
                                FolderHintCache* folderCache)
{
  Capture result;
  result.path = file;
  result.source = root;
  result.relative = file.lexically_relative(root);
  if (Lower(PathText(file.extension())) == ".wav")
  {
    result.isIR = true;
    result.kind = FileKind::IR;
    result.gear = Gear::Cabinet;
    result.hints = InferLibraryHintsWithCache(result, folderCache);
    return result; // Validate WAV contents only when loading; library scanning never decodes audio.
  }
  std::ifstream stream(file, std::ios::binary);
  if (!stream)
    throw std::runtime_error("Cannot open capture");
  MetadataReader reader;
  nlohmann::json::sax_parse(stream, &reader);
  if (reader.complete)
  {
    result.name = reader.values["name"];
    result.maker = reader.values["gear_make"];
    result.model = reader.values["gear_model"];
    const auto& modeledBy = reader.values["modeled_by"];
    const auto first = modeledBy.find_first_not_of(" \t\r\n");
    if (first != std::string::npos && modeledBy.find('\0') == std::string::npos)
    {
      result.modeledBy = modeledBy.substr(first, modeledBy.find_last_not_of(" \t\r\n") - first + 1);
      const auto token = Token(result.modeledBy);
      if (token == "unknown" || token == "misc" || token == "t3knull" || token == "t3kunset")
        result.modeledBy.clear();
    }
    result.gear = Category(reader.values["gear_type"]);
  }
  const auto stem = PathText(file.stem());
  if (result.gear == Gear::Unknown)
  {
    if (const auto exportName = ParseGainFirstExport(stem))
    {
      result.gear = exportName->gear;
      result.inferred = true;
    }
  }
  if (result.gear == Gear::Unknown)
  {
    // Whole-word markers work before the extension and across spaces, hyphens or underscores.
    const auto words = FilenameWords(stem);
    const bool noCab = words.find(" no cab ") != std::string::npos;
    const bool direct = noCab || words.find(" di ") != std::string::npos || words.find(" direct ") != std::string::npos || (Lower(stem).find(" - head - ") != std::string::npos || words.ends_with(" head "));
    const bool cabinet =
      (!noCab && words.find(" cab ") != std::string::npos) || words.find(" full rig ") != std::string::npos;
    bool ampContext = reader.complete && Token(reader.values["gear_type"]) == "amp";
    auto inheritFolder = [&](const std::filesystem::path& folder) {
      const auto category = FolderCategory(folder);
      if (category != Gear::Unknown)
        result.gear = category;
      const auto token = Token(PathText(folder));
      ampContext |= token == "amp" || token == "amps" || token == "amplifiers";
    };
    auto rootFolder = root.lexically_normal();
    if (rootFolder.filename().empty())
      rootFolder = rootFolder.parent_path();
    inheritFolder(rootFolder.filename());
    for (const auto& directory : result.relative.parent_path())
      inheritFolder(directory);
    ampContext |= result.gear == Gear::AmpCab || result.gear == Gear::AmpHead;
    const bool unresolvedOrAmp =
      result.gear == Gear::Unknown || result.gear == Gear::AmpCab || result.gear == Gear::AmpHead;

    if (cabinet && direct)
      result.gear = Gear::Unknown;
    else if (cabinet && unresolvedOrAmp)
      result.gear = Gear::AmpCab;
    else if (direct && ampContext && unresolvedOrAmp)
      result.gear = Gear::AmpHead;
    result.inferred = result.gear != Gear::Unknown;
  }
  result.hints = InferLibraryHintsWithCache(result, folderCache);
  return result;
}

Capture Inspect(const std::filesystem::path& file, const std::filesystem::path& root)
{
  return InspectWithCache(file, root, nullptr);
}

bool Filter::Matches(const Capture& capture) const
{
  if (gear >= 0 && static_cast<int>(capture.gear) != gear)
    return false;
  const auto haystack = Lower(PathText(capture.relative) + " " + capture.name + " " + capture.maker + " "
                              + capture.model + " " + GearName(capture.gear) + " " + HintSearchText(capture) + (capture.isIR ? " IR WAV" : " NAM"));
  std::istringstream words(Lower(search));
  for (std::string word; words >> word;)
    if (haystack.find(word) == std::string::npos)
      return false;
  return true;
}

std::string ContentHash(const std::filesystem::path& file, const std::function<bool()>& cancelled)
{
  std::ifstream input(file, std::ios::binary);
  if (!input) throw std::runtime_error("Cannot read capture/IR for content hash");
  WDL_SHA1 hash;
  std::array<char, 65536> buffer;
  while (input)
  {
    if (cancelled && cancelled()) return {};
    input.read(buffer.data(), buffer.size());
    hash.add(buffer.data(), static_cast<int>(input.gcount()));
  }
  if (!input.eof()) throw std::runtime_error("Cannot complete capture/IR content hash");
  std::array<unsigned char, WDL_SHA1SIZE> bytes{}; hash.result(bytes.data());
  static constexpr char hex[] = "0123456789abcdef";
  std::string result; result.reserve(2 * bytes.size());
  for (auto byte : bytes) { result += hex[byte >> 4]; result += hex[byte & 15]; }
  return result;
}
const Capture* FindHash(const Snapshot& library, const std::string& hash, bool isIR)
{
  if (hash.empty()) return nullptr;
  const Capture* fallback = nullptr;
  for (const auto& capture : library.captures)
    if (capture.hash == hash && capture.kind == (isIR ? FileKind::IR : FileKind::NAM))
    {
      std::error_code error;
      // Identical copies can be indexed side by side; relink to one that still exists.
      if (std::filesystem::is_regular_file(capture.path, error)) return &capture;
      if (!fallback) fallback = &capture;
    }
  return fallback;
}

std::vector<const Capture*> ContentCopies(const Snapshot& library, const Capture& capture)
{
  std::vector<const Capture*> copies;
  if (capture.hash.empty()) return copies;
  for (const auto& file : library.captures)
    if (file.kind == capture.kind && file.hash == capture.hash && !SamePath(file.path, capture.path))
      copies.push_back(&file);
  std::sort(copies.begin(), copies.end(), [](const Capture* a, const Capture* b) { return a->path < b->path; });
  return copies;
}
std::vector<std::filesystem::path> SiblingFiles(const std::filesystem::path& selected, bool isIR,
                                                const std::vector<std::string>& roots)
{
  std::vector<std::filesystem::path> result;
  std::vector<IgnoreRules> rules;
  for (const auto& root : roots)
    rules.emplace_back(std::filesystem::u8path(root));
  std::error_code error;
  for (std::filesystem::directory_iterator it(selected.parent_path(), error), end; !error && it != end; it.increment(error))
    if (it->is_regular_file(error) && Lower(PathText(it->path().extension())) == (isIR ? ".wav" : ".nam")
        && std::none_of(rules.begin(), rules.end(), [&](auto& rule) { return rule.Ignored(it->path(), false); }))
      result.push_back(it->path());
  std::sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
    const auto first = Lower(PathText(a.filename())), second = Lower(PathText(b.filename()));
    return first == second ? PathText(a) < PathText(b) : first < second;
  });
  return result;
}
std::string StarKey(const Capture& file, const std::filesystem::path& favoritesFolder)
{
  switch (file.kind)
  {
    case FileKind::Module: return "Module:" + std::to_string(file.module);
    // Same bytes, same star: the content hash rigs already use to relink a moved capture.
    case FileKind::NAM: return file.hash.empty() ? std::string{} : "NAM:" + file.hash;
    case FileKind::IR: return file.hash.empty() ? std::string{} : "IR:" + file.hash;
    case FileKind::RigPreset:
    {
      // The scan records each preset relative to its source folder, in the file system's spelling.
      // Forward slashes keep a relative key the same on every platform.
      const bool local = !favoritesFolder.empty() && !file.relative.empty() && SamePath(file.source, favoritesFolder);
      const auto& path = local ? file.relative : file.path;
      return "RigPreset:" + PathText(std::filesystem::path(path.lexically_normal().generic_u8string()));
    }
    default: return {};
  }
}

int NextStar(int level)
{
  return level < 0 || level >= kStarLevels ? 0 : level + 1;
}

std::filesystem::path FavoritesFolder(const std::vector<std::string>& presetFolders)
{
  return presetFolders.empty() ? std::filesystem::path{} : std::filesystem::u8path(presetFolders.front());
}

std::filesystem::path FavoritesFile(const std::vector<std::string>& presetFolders,
                                    const std::filesystem::path& configFolder)
{
  const auto folder = presetFolders.empty() ? configFolder : FavoritesFolder(presetFolders);
  return folder.empty() ? folder : folder / "favorites.json";
}

std::string NormalizeTag(std::string_view raw)
{
  while (!raw.empty() && (raw.front() == '#' || std::isspace(static_cast<unsigned char>(raw.front()))))
    raw.remove_prefix(1);
  while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back())))
    raw.remove_suffix(1);
  // Fold common UTF-8 Latin accents before ASCII filtering so e.g. "Café" normalizes to "cafe".
  std::string folded;
  folded.reserve(raw.size());
  for (size_t i = 0; i < raw.size(); ++i)
  {
    const auto c = static_cast<unsigned char>(raw[i]);
    if (c == 0xc3 && i + 1 < raw.size())
    {
      const auto next = static_cast<unsigned char>(raw[i + 1]);
      const char* repl = nullptr;
      if ((next >= 0x80 && next <= 0x85) || (next >= 0xa0 && next <= 0xa5)) repl = "a";
      else if (next == 0x87 || next == 0xa7) repl = "c";
      else if ((next >= 0x88 && next <= 0x8b) || (next >= 0xa8 && next <= 0xab)) repl = "e";
      else if ((next >= 0x8c && next <= 0x8f) || (next >= 0xac && next <= 0xaf)) repl = "i";
      else if (next == 0x91 || next == 0xb1) repl = "n";
      else if ((next >= 0x92 && next <= 0x96) || (next >= 0xb2 && next <= 0xb6) || next == 0x98 || next == 0xb8) repl = "o";
      else if ((next >= 0x99 && next <= 0x9c) || (next >= 0xb9 && next <= 0xbc)) repl = "u";
      else if (next == 0x9d || next == 0xbd || next == 0xbf) repl = "y";
      else if (next == 0x9f) repl = "ss";
      if (repl) { folded += repl; ++i; continue; }
    }
    folded.push_back(static_cast<char>(c));
  }
  std::string out;
  out.reserve(std::min(folded.size(), kMaxTagBytes));
  bool lastDash = false;
  for (unsigned char ch : folded)
  {
    if (out.size() >= kMaxTagBytes) break;
    if (ch < 128 && std::isalnum(ch))
    {
      out.push_back(static_cast<char>(std::tolower(ch)));
      lastDash = false;
    }
    else if (ch == '_' || ch == '-' || (ch < 128 && std::isspace(ch)))
    {
      const char sep = ch == '_' ? '_' : '-';
      if (!out.empty() && !lastDash)
      {
        out.push_back(sep);
        lastDash = true;
      }
    }
  }
  while (!out.empty() && (out.back() == '-' || out.back() == '_')) out.pop_back();
  return out;
}

std::optional<FavoritesData> ReadFavoritesData(const std::filesystem::path& file)
{
  FavoritesData result;
  try
  {
    std::error_code error;
    if (file.empty() || !std::filesystem::exists(file, error)) return error ? std::nullopt : std::optional(result);
    if (!std::filesystem::is_regular_file(file, error) || error) return std::nullopt;
    std::string text;
    if (!ReadSharedText(file, kMaxFavoritesBytes, text)) return std::nullopt;
    const auto config = nlohmann::json::parse(text, [](int depth, nlohmann::json::parse_event_t, nlohmann::json&) {
      if (depth > 128) throw std::runtime_error("Favorites nesting exceeds the supported limit.");
      return true;
    });
    if (!config.is_object()) return std::nullopt;
    if (const auto stars = config.find("Stars"); stars != config.end())
    {
      if (!stars->is_object()) return std::nullopt;
      for (auto entry = stars->begin(); entry != stars->end() && result.stars.size() < kMaxFavorites; ++entry)
      {
        // A damaged or hand-edited entry costs only that star, never the rest of the file.
        const auto& value = entry.value();
        if (entry.key().empty() || entry.key().size() > kMaxFavoriteKeyBytes || !value.is_object()) continue;
        const auto level = value.find("Level");
        if (level == value.end() || !level->is_number_integer()) continue;
        Star star{level->get<int>()};
        if (star.level < 1 || star.level > kStarLevels) continue;
        if (const auto name = value.find("Name"); name != value.end() && name->is_string())
        {
          const auto& nameText = name->get_ref<const std::string&>();
          if (nameText.size() <= kMaxFavoriteNameBytes) star.name = nameText;
        }
        result.stars[entry.key()] = std::move(star);
      }
    }
    if (const auto tags = config.find("Tags"); tags != config.end())
    {
      if (!tags->is_object()) return std::nullopt;
      for (auto entry = tags->begin(); entry != tags->end() && result.tags.size() < kMaxFavorites; ++entry)
      {
        if (entry.key().empty() || entry.key().size() > kMaxFavoriteKeyBytes || !entry.value().is_array()) continue;
        std::vector<std::string> clean;
        for (const auto& item : entry.value())
        {
          if (!item.is_string() || clean.size() >= kMaxTagsPerItem) continue;
          const auto tag = NormalizeTag(item.get_ref<const std::string&>());
          if (!tag.empty() && std::find(clean.begin(), clean.end(), tag) == clean.end())
            clean.push_back(tag);
        }
        if (!clean.empty()) result.tags[entry.key()] = std::move(clean);
      }
    }
  }
  catch (const std::exception&)
  {
    return std::nullopt;
  }
  return result;
}

bool WriteFavoritesData(const std::filesystem::path& file, const FavoritesData& data)
{
  try
  {
    if (file.empty() || data.stars.size() > kMaxFavorites || data.tags.size() > kMaxFavorites) return false;
    auto entries = nlohmann::json::object();
    for (const auto& [key, star] : data.stars)
    {
      if (key.empty() || key.size() > kMaxFavoriteKeyBytes || star.level < 1 || star.level > kStarLevels)
        return false;
      auto entry = nlohmann::json{{"Level", star.level}};
      // The name is optional display text. Keep the star when a filename is longer.
      if (!star.name.empty() && star.name.size() <= kMaxFavoriteNameBytes) entry["Name"] = star.name;
      entries[key] = std::move(entry);
    }
    auto doc = nlohmann::json{{"Format", "nam-grid-favorites"}, {"Version", 1}, {"Stars", std::move(entries)}};
    if (!data.tags.empty())
    {
      auto tagEntries = nlohmann::json::object();
      for (const auto& [key, list] : data.tags)
      {
        if (key.empty() || key.size() > kMaxFavoriteKeyBytes) return false;
        nlohmann::json arr = nlohmann::json::array();
        for (const auto& raw : list)
        {
          const auto tag = NormalizeTag(raw);
          if (!tag.empty() && arr.size() < kMaxTagsPerItem) arr.push_back(tag);
        }
        if (!arr.empty()) tagEntries[key] = std::move(arr);
      }
      if (!tagEntries.empty()) doc["Tags"] = std::move(tagEntries);
    }
    const auto serialized = doc.dump(2);
    if (serialized.size() > kMaxFavoritesBytes) return false;
    if (const auto parent = file.parent_path(); !parent.empty())
      std::filesystem::create_directories(parent);
    rig_preset::WriteAtomically(file, serialized);
    return true;
  }
  catch (const std::exception&)
  {
    return false;
  }
}

std::optional<Stars> ReadFavorites(const std::filesystem::path& file)
{
  auto data = ReadFavoritesData(file);
  if (!data) return std::nullopt;
  return std::move(data->stars);
}

bool WriteFavorites(const std::filesystem::path& file, const Stars& stars)
{
  auto existing = ReadFavoritesData(file);
  if (!existing) return false; // Never clobber an unreadable/damaged file.
  existing->stars = stars;
  return WriteFavoritesData(file, *existing);
}

// Precomputes Lower(PathText(relative)) once per capture so sorting stays O(N) in allocations.
static void SortCaptures(std::vector<Capture>& captures, bool tieBreakRaw)
{
  const size_t n = captures.size();
  if (n < 2) return;
  struct Key { std::string lower, raw; size_t index; };
  std::vector<Key> keys;
  keys.reserve(n);
  for (size_t i = 0; i < n; ++i)
  {
    auto raw = PathText(captures[i].relative);
    auto lower = Lower(raw);
    keys.push_back({std::move(lower), tieBreakRaw ? std::move(raw) : std::string{}, i});
  }
  std::sort(keys.begin(), keys.end(), [tieBreakRaw](const Key& a, const Key& b) {
    if (a.lower != b.lower) return a.lower < b.lower;
    if (tieBreakRaw && a.raw != b.raw) return a.raw < b.raw;
    return a.index < b.index;
  });
  std::vector<Capture> sorted;
  sorted.reserve(n);
  for (const auto& key : keys) sorted.push_back(std::move(captures[key.index]));
  captures = std::move(sorted);
}

// Content identity exists so a renamed or moved capture can be found again after a rescan.
// It must never shrink the menu: keep every indexed path and only count repeats, so a pack
// folder stays complete even when a curated copy of the same bytes lives elsewhere.
static void CountContentDuplicates(Snapshot& snapshot, bool sort = true)
{
  std::set<std::pair<FileKind, std::string>> identities;
  size_t duplicates = 0;
  for (const auto& capture : snapshot.captures)
    if (!capture.hash.empty() && !identities.emplace(capture.kind, capture.hash).second) ++duplicates;
  snapshot.duplicates = duplicates;
  if (sort) SortCaptures(snapshot.captures, false);
}
// Bit mask of the file kinds a source list indexes.
static constexpr unsigned Bit(FileKind kind) { return 1u << static_cast<unsigned>(kind); }
static constexpr unsigned kCaptureKinds = Bit(FileKind::NAM) | Bit(FileKind::IR);
static FileKind FileKindOf(const std::string& extension)
{ return extension == ".wav" ? FileKind::IR : extension == ".ngrid" ? FileKind::RigPreset : FileKind::NAM; }
static bool Indexes(unsigned kinds, const std::string& extension)
{
  return (kinds & Bit(FileKind::NAM) && extension == ".nam") || (kinds & Bit(FileKind::IR) && extension == ".wav")
         || (kinds & Bit(FileKind::RigPreset) && extension == ".ngrid");
}
static std::string IndexKey(const std::filesystem::path& path)
{
  auto key = PathText(path.lexically_normal());
#ifdef _WIN32
  key = Lower(key);
#endif
  return key;
}
IndexEntries ReadIndex(const std::filesystem::path& file)
{
  IndexEntries entries;
  try
  {
    std::string text;
    if (file.empty() || !ReadSharedText(file, 256u * 1024 * 1024, text))
      return entries;
    const auto index = nlohmann::json::parse(text);
    if (index.value("Version", 0) != kIndexVersion)
      return entries;
    for (const auto& item : index.at("Files"))
    {
      IndexEntry entry;
      entry.size = item.at("Size").get<std::uintmax_t>();
      entry.modified = item.at("Modified").get<long long>();
      auto& capture = entry.capture;
      capture.path = std::filesystem::u8path(item.at("Path").get<std::string>());
      const int kind = item.at("Kind").get<int>(), gear = item.at("Gear").get<int>();
      if (kind < static_cast<int>(FileKind::NAM) || kind > static_cast<int>(FileKind::RigPreset)
          || gear < static_cast<int>(Gear::Unknown) || gear > static_cast<int>(Gear::Spaces))
        continue;
      capture.kind = static_cast<FileKind>(kind);
      capture.isIR = capture.kind == FileKind::IR;
      capture.gear = static_cast<Gear>(gear);
      capture.inferred = item.value("Inferred", false);
      capture.name = item.value("Name", std::string{});
      capture.maker = item.value("Maker", std::string{});
      capture.model = item.value("Model", std::string{});
      capture.modeledBy = item.value("ModeledBy", std::string{});
      capture.hash = item.value("Hash", std::string{});
      entries[IndexKey(capture.path)] = std::move(entry);
    }
  }
  catch (const std::exception&)
  {
    entries.clear(); // A damaged index is ignored; the next scan rewrites it.
  }
  return entries;
}
bool WriteIndex(const std::filesystem::path& file, const IndexEntries& entries)
{
  try
  {
    if (file.empty()) return false;
    auto files = nlohmann::json::array();
    for (const auto& [key, entry] : entries)
    {
      const auto& capture = entry.capture;
      files.push_back({{"Path", PathText(capture.path)}, {"Size", entry.size}, {"Modified", entry.modified},
                       {"Kind", static_cast<int>(capture.kind)}, {"Gear", static_cast<int>(capture.gear)},
                       {"Inferred", capture.inferred}, {"Name", capture.name}, {"Maker", capture.maker},
                       {"Model", capture.model}, {"ModeledBy", capture.modeledBy}, {"Hash", capture.hash}});
    }
    if (const auto parent = file.parent_path(); !parent.empty())
      std::filesystem::create_directories(parent);
    rig_preset::WriteAtomically(file, nlohmann::json{{"Version", kIndexVersion}, {"Files", std::move(files)}}.dump());
    return true;
  }
  catch (const std::exception&)
  {
    return false;
  }
}
static Snapshot ScanSource(const std::filesystem::path& root, unsigned kinds, const std::function<bool()>& cancelled,
                           IndexCache* index = nullptr)
{
  Snapshot result;
  result.root = root;
  std::error_code error;
  if (root.empty())
    return result;
  if (!std::filesystem::is_directory(root, error))
  {
    result.error = "Library folder is missing or inaccessible";
    return result;
  }
  IgnoreRules ignore(root);
  FolderHintCache folderCache;
  using Iterator = std::filesystem::recursive_directory_iterator;
  // Surface denied directories as an incomplete scan rather than silently saving a
  // reduced index. The worker preserves the last good cache whenever error is set.
  Iterator it(root, std::filesystem::directory_options::none, error), end;
  for (; it != end && !error; it.increment(error))
  {
    if (cancelled && cancelled())
      return result;
    // Never follow directory links/junctions out of the selected tree.
    std::error_code statusError;
    if (it->is_symlink(statusError))
    {
      it.disable_recursion_pending();
      continue;
    }
    const bool directory = it->is_directory(statusError);
    if (ignore.Matches(it->path(), directory))
    {
      if (directory)
        it.disable_recursion_pending();
      continue;
    }
    const auto extension = Lower(PathText(it->path().extension()));
    if (!it->is_regular_file(statusError) || !Indexes(kinds, extension))
      continue;
    try
    {
      Capture capture;
      bool needsHints = true;
      // An unchanged file (same size and modification time) reuses what the index knows.
      std::error_code statError;
      const auto size = it->file_size(statError);
      const long long modified = statError ? 0 : it->last_write_time(statError).time_since_epoch().count();
      const bool indexed = index && !statError;
      const auto key = indexed ? IndexKey(it->path()) : std::string{};
      const auto known = indexed ? index->previous.find(key) : IndexEntries::const_iterator{};
      if (indexed && known != index->previous.end() && known->second.size == size && known->second.modified == modified
          && known->second.capture.kind == FileKindOf(extension))
        capture = known->second.capture;
      else if (extension == ".ngrid")
      {
        // Validate the bounded file envelope on the worker; never instantiate DSP here.
        const auto rig = rig_preset::Read(it->path());
        capture.name = rig.value("PresetName", std::string{});
        if (capture.name.size() > 512 || capture.name.find('\0') != std::string::npos) capture.name.clear();
        capture.kind = FileKind::RigPreset;
        needsHints = false;
      }
      else
      {
        capture = InspectWithCache(it->path(), root, &folderCache);
        capture.hash = ContentHash(capture.path, cancelled);
        if (capture.hash.empty()) return result;
        needsHints = false;
      }
      capture.path = it->path(); capture.source = root;
      capture.relative = it->path().lexically_relative(root);
      if (needsHints) capture.hints = InferLibraryHintsWithCache(capture, &folderCache);
      if (indexed) index->next[key] = {size, modified, capture};
      const auto parent = capture.relative.parent_path();
      capture.folderDepth = static_cast<size_t>(std::distance(parent.begin(), parent.end()));
      result.captures.push_back(std::move(capture));
    }
    catch (const std::exception&)
    {
      ++result.unreadable;
    }
  }
  if (error)
    result.error = "Some capture folders could not be read";
  SortCaptures(result.captures, true);
  CountContentDuplicates(result, false);
  return result;
}

Snapshot Scan(const std::filesystem::path& root, const std::function<bool()>& cancelled)
{ return ScanSource(root, kCaptureKinds, cancelled); }

// Restoring an index does no directory walks, file reads or hashing. Root-relative fields
// are rebuilt because the same cache can be used by instances with different folder lists.
static Snapshot CachedSource(const std::filesystem::path& root, unsigned kinds, const IndexEntries& entries)
{
  Snapshot result;
  result.root = root;
  FolderHintCache folderCache;
  for (const auto& [key, entry] : entries)
  {
    const auto& file = entry.capture;
    if (!(kinds & Bit(file.kind)) || !Within(file.path, root)) continue;
    auto capture = file;
    capture.source = root;
    capture.relative = file.path.lexically_relative(root);
    capture.hints = InferLibraryHintsWithCache(capture, &folderCache);
    const auto parent = capture.relative.parent_path();
    capture.folderDepth = static_cast<size_t>(std::distance(parent.begin(), parent.end()));
    result.captures.push_back(std::move(capture));
  }
  SortCaptures(result.captures, true);
  CountContentDuplicates(result, false);
  return result;
}

static Snapshot ScanRoots(const std::vector<std::string>& roots, unsigned kinds, const std::function<bool()>& cancelled,
                          IndexCache* index = nullptr, bool cachedOnly = false)
{
  Snapshot result;
  std::unordered_map<std::string, size_t> seen;
  const auto folders = NormalizeFolders(roots);
  std::unordered_set<std::string> labels;
  for (const auto& folder : folders)
  {
    if (cancelled && cancelled())
      return result;
    auto part = cachedOnly ? CachedSource(std::filesystem::u8path(folder), kinds, index->previous)
                           : ScanSource(std::filesystem::u8path(folder), kinds, cancelled, index);
    if (folders.size() == 1)
      result.root = part.root;
    result.unreadable += part.unreadable;
    if (!part.error.empty())
    {
      if (!result.error.empty())
        result.error += "; ";
      result.error += folder + ": " + part.error;
    }
    auto label = PathText(std::filesystem::u8path(folder).filename());
    if (label.empty())
      label = folder;
    const auto baseLabel = label;
    int occurrence = 1;
    while (!labels.insert(Lower(label)).second)
      label = baseLabel + " (" + std::to_string(++occurrence) + ")";
    for (auto& capture : part.captures)
    {
      auto key = PathText(capture.path.lexically_normal());
#ifdef _WIN32
      key = Lower(key);
#endif
      if (folders.size() > 1)
        capture.relative = std::filesystem::u8path(label) / capture.relative;
      const auto [found, inserted] = seen.emplace(key, result.captures.size());
      if (!inserted)
      {
        if (capture.folderDepth < result.captures[found->second].folderDepth)
          result.captures[found->second] = std::move(capture);
        continue;
      }
      result.captures.push_back(std::move(capture));
    }
  }
  CountContentDuplicates(result);
  return result;
}

Snapshot ScanFolders(const std::vector<std::string>& roots, const std::function<bool()>& cancelled)
{ return ScanRoots(roots, kCaptureKinds, cancelled); }

static void Append(Snapshot& result, Snapshot part)
{
  result.captures.insert(result.captures.end(), std::make_move_iterator(part.captures.begin()),
                         std::make_move_iterator(part.captures.end()));
  result.unreadable += part.unreadable;
  result.duplicates += part.duplicates;
  if (!part.error.empty())
    result.error += (result.error.empty() ? "" : "; ") + part.error;
}

Snapshot ScanLibrary(const std::vector<std::string>& namRoots, const std::vector<std::string>& irRoots,
                     const std::vector<std::string>& presetRoots, const std::function<bool()>& cancelled,
                     IndexCache* index)
{
  // Identical NAM and IR lists share one directory walk.
  auto result = ScanRoots(namRoots, namRoots == irRoots ? kCaptureKinds : Bit(FileKind::NAM), cancelled, index);
  if (namRoots != irRoots)
    Append(result, ScanRoots(irRoots, Bit(FileKind::IR), cancelled, index));
  Append(result, ScanRoots(presetRoots, Bit(FileKind::RigPreset), cancelled, index));
  return result;
}

const char* KindName(FileKind kind)
{
  switch (kind)
  {
    case FileKind::NAM: return "NAM";
    case FileKind::IR: return "IR";
    case FileKind::RigPreset: return "Preset";
    case FileKind::SlotPreset: return "FX preset";
    case FileKind::Module: return "Module";
  }
  return "";
}

Worker::Worker(std::filesystem::path indexFile, Scanner scanner, IndexWriter indexWriter)
: mIndexFile(std::move(indexFile))
, mScanner(std::move(scanner))
, mIndexWriter(std::move(indexWriter))
, mThread([this] { Run(); })
{
}
Worker::~Worker()
{
  {
    std::lock_guard<std::mutex> lock(mMutex);
    mStop.store(true);
  }
  mChanged.notify_one();
  mThread.join();
}
void Worker::Request(const std::string& root)
{ Request(root.empty() ? std::vector<std::string>{} : std::vector<std::string>{root}); }
void Worker::Request(const std::vector<std::string>& roots)
{ Request(roots, roots, {}); }
void Worker::Request(const std::vector<std::string>& namRoots, const std::vector<std::string>& irRoots,
                     const std::vector<std::string>& presetRoots, bool rescan,
                     const std::vector<std::string>& factoryFiles)
{
  {
    std::lock_guard<std::mutex> lock(mMutex);
    mCancelRequested = false;
    mNamRoots = namRoots;
    mIrRoots = irRoots;
    mPresetRoots = presetRoots;
    mRescan = rescan;
    mFactoryFiles = factoryFiles;
    mResult.reset();
    ++mRevision;
  }
  mChanged.notify_one();
}
void Worker::Cancel()
{
  {
    std::lock_guard<std::mutex> lock(mMutex);
    mCancelRequested = true;
    mResult.reset();
    ++mRevision;
  }
  mChanged.notify_one();
}
std::shared_ptr<const Snapshot> Worker::TakeResult()
{
  std::lock_guard<std::mutex> lock(mMutex);
  return std::exchange(mResult, {});
}
void Worker::Run()
{
  unsigned done = 0;
  while (!mStop.load())
  {
    std::unique_lock<std::mutex> lock(mMutex);
    mChanged.wait(lock, [&] { return mStop.load() || mRevision.load() != done; });
    if (mStop.load())
      return;
    if (mCancelRequested)
    {
      mCancelRequested = false;
      done = mRevision.load();
      continue;
    }
    const auto revision = mRevision.load();
    const auto namRoots = mNamRoots, irRoots = mIrRoots, presetRoots = mPresetRoots;
    const bool rescan = mRescan;
    const auto factoryFiles = mFactoryFiles;
    lock.unlock();
    auto cancelled = [&] { return mStop.load() || mRevision.load() != revision; };
    auto result = std::make_shared<Snapshot>();
    const bool indexed = !mIndexFile.empty();
    if (indexed && !mIndexLoaded)
    {
      mIndex.previous = ReadIndex(mIndexFile);
      mIndexLoaded = true;
    }
    mIndex.next.clear();
    bool scanned = true;
    try
    {
      if (indexed && !rescan)
      {
        *result = ScanRoots(namRoots, namRoots == irRoots ? kCaptureKinds : Bit(FileKind::NAM), cancelled, &mIndex, true);
        if (namRoots != irRoots)
          Append(*result, ScanRoots(irRoots, Bit(FileKind::IR), cancelled, &mIndex, true));
        Append(*result, ScanRoots(presetRoots, Bit(FileKind::RigPreset), cancelled, &mIndex, true));
        std::unordered_set<std::string> factory;
        for (const auto& file : factoryFiles) factory.insert(IndexKey(std::filesystem::u8path(file)));
        scanned = !std::any_of(result->captures.begin(), result->captures.end(), [&](const auto& file) {
          return !factory.contains(IndexKey(file.path));
        });
      }
      if (scanned)
        *result = mScanner(namRoots, irRoots, presetRoots, cancelled, indexed ? &mIndex : nullptr);
    }
    catch (const std::exception&)
    {
      result->error = "Capture folder scan failed";
    }
    // Serialize publication with Request/Cancel: an obsolete scan must neither
    // overwrite the index nor consume a cancellation intended for the next revision.
    lock.lock();
    // Only a complete, successful scan replaces the index. An offline drive or a read
    // failure must not erase the last good cache; still publish the scan's error to the UI.
    const bool writeIndex = indexed && scanned && !cancelled() && result->error.empty() && result->unreadable == 0;
    if (writeIndex)
      mIndex.previous = std::move(mIndex.next);
    mIndex.next.clear();
    if (!cancelled())
      mResult = std::move(result);
    done = revision;
    lock.unlock();
    if (writeIndex)
      mIndexWriter(mIndexFile, mIndex.previous);
  }
}
} // namespace nam_library
