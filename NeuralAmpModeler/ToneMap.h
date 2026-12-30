#pragma once
#include "CaptureLibrary.h"
#include "RigPreset.h"
#include "json.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <limits>
#include <memory>
#include <mutex>
#include <numeric>
#include <optional>
#include <string>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace nam_library
{

inline constexpr size_t kToneMapNoPoint = static_cast<size_t>(-1);
inline constexpr size_t kToneMapBands = 8;
inline constexpr int kToneMapCacheVersion = 3;
inline constexpr size_t kMaxToneMapCacheEntries = 65536;
inline constexpr double kNoToneValue = -1000.;
inline bool HasToneValue(double v) { return std::isfinite(v) && v > -900.; }

struct NamToneFeatures
{
  double gainThd30 = 0.;     // Effective THD % near -30 dBFS (or fallback)
  double gain01 = 0.;        // Normalized [0, 1] gain / saturation
  double compressionDb = 0.; // Fundamental gain drop from quiet to loud
  double compression01 = 0.; // Normalized [0, 1] compression
  double pickDynamics = 0.;  // Log ratio of -12 dBFS vs -42 dBFS THD
  double pick01 = 0.;        // Normalized [0, 1] pick cleanup
  double bassDb = 0.;        // 60..250 Hz relative mean
  double midDb = 0.;         // 400..1500 Hz relative mean
  double trebleDb = 0.;      // 2500..8000 Hz relative mean
  double tiltDb = 0.;        // trebleDb - midDb (Dark <-> Bright)
  double midScoopDb = 0.;    // midDb - 0.5 * (bassDb + trebleDb) (Scooped <-> Mid-forward)
  std::array<double, 3> thdLevels{-1., -1., -1.}; // THD % at -42, -30, -12 dBFS (<0 = unknown)
  std::array<double, 3> fundGainDb{kNoToneValue, kNoToneValue, kNoToneValue}; // 1 kHz gain at -42, -30, -12 dBFS
  std::array<double, kToneMapBands> bands{};      // Mean-centered log-spaced bands (60 Hz..8 kHz)
  std::vector<std::pair<double, double>> responseCurve; // Up to 24 (hz, gainDb) points for sidebar & slot plots
  bool hasTone = false;
  bool hasGain = false;
  bool hasMeasuredThd = false;
  bool hasCompression = false;
  bool hasPick = false;
};

struct IrToneFeatures
{
  double bassWeightDb = 0.; // 60..250 Hz minus 400..1500 Hz
  double midScoopDb = 0.;   // mid - 0.5 * (bass + treble)
  double tiltDb = 0.;       // 2500..8000 Hz minus 400..1500 Hz
  double decayMs = 0.;      // energy95Time in ms
  double logDecay = 0.;     // log10(clamp(decayMs, 1, 30000))
  double peakMs = 0.;       // peakTime in ms
  double sampleRate = 48000.;
  double duration = 0.;
  bool stereo = false;
  std::array<double, kToneMapBands> bands{}; // Mean-centered log-spaced bands (60 Hz..10 kHz)
  std::vector<std::pair<double, double>> responseL; // Up to 24 (hz, dB) points
  std::vector<std::pair<double, double>> responseR; // Up to 24 (hz, dB) points if stereo
  std::vector<std::pair<double, double>> decayCurve; // Up to 24 (seconds, dB) Schroeder decay points
  bool hasTone = false;
  bool hasDecay = false;
};

struct ToneMapCache
{
  std::unordered_map<std::string, NamToneFeatures> nam; // keyed by 40-char SHA-1
  std::unordered_map<std::string, IrToneFeatures> ir;   // keyed by 40-char SHA-1
};

using NamAnalyzerFn = std::function<std::optional<NamToneFeatures>(const std::filesystem::path&)>;
using IrAnalyzerFn = std::function<std::optional<IrToneFeatures>(const std::filesystem::path&)>;

namespace detail
{
inline uint32_t Fnv1a32(const std::string& s)
{
  uint32_t h = 2166136261u;
  for (unsigned char c : s) { h ^= c; h *= 16777619u; }
  return h;
}

inline std::optional<double> BandMeanDb(const std::vector<CaptureProfilePoint>& curve, double loHz, double hiHz)
{
  double sum = 0.;
  int count = 0;
  for (const auto& pt : curve)
    if (pt.gainDb && std::isfinite(*pt.gainDb) && pt.input >= loHz && pt.input <= hiHz)
    {
      sum += *pt.gainDb;
      ++count;
    }
  if (count < 1) return std::nullopt;
  return sum / static_cast<double>(count);
}

inline bool ResampleBands(const std::vector<CaptureProfilePoint>& curve, double loHz, double hiHz,
                          std::array<double, kToneMapBands>& out)
{
  std::vector<std::pair<double, double>> pts;
  pts.reserve(curve.size());
  for (const auto& p : curve)
    if (p.gainDb && std::isfinite(*p.gainDb) && p.input > 1.)
      pts.emplace_back(std::log(p.input), *p.gainDb);
  if (pts.size() < 4) return false;
  std::sort(pts.begin(), pts.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
  const double logLo = std::log(loHz), logHi = std::log(hiHz);
  double mean = 0.;
  for (size_t b = 0; b < kToneMapBands; ++b)
  {
    const double t = (static_cast<double>(b) + 0.5) / static_cast<double>(kToneMapBands);
    const double target = logLo + t * (logHi - logLo);
    auto it = std::lower_bound(pts.begin(), pts.end(), target,
                               [](const auto& p, double v) { return p.first < v; });
    double val = 0.;
    if (it == pts.begin()) val = it->second;
    else if (it == pts.end()) val = pts.back().second;
    else
    {
      const auto prev = std::prev(it);
      const double span = std::max(1e-9, it->first - prev->first);
      const double f = std::clamp((target - prev->first) / span, 0., 1.);
      val = prev->second + f * (it->second - prev->second);
    }
    out[b] = val;
    mean += val;
  }
  mean /= static_cast<double>(kToneMapBands);
  for (double& v : out) v = std::clamp(v - mean, -30., 30.);
  return true;
}

inline std::optional<double> NearestSweepThd(const std::vector<CaptureProfileSweepPoint>& sweep,
                                             double targetDbfs, double maxDist = 4.5)
{
  std::optional<double> best;
  double bestDist = maxDist;
  for (const auto& pt : sweep)
  {
    if (!pt.thdPercent || !std::isfinite(*pt.thdPercent)) continue;
    const double d = std::abs(pt.inputDbfs - targetDbfs);
    if (d <= bestDist) { bestDist = d; best = std::max(0., *pt.thdPercent); }
  }
  return best;
}

inline std::string LowerIrCategory(const Capture& c)
{
  std::string cat = HintText(c, "category");
  if (cat.empty()) return "other";
  std::transform(cat.begin(), cat.end(), cat.begin(), [](unsigned char ch) {
    return static_cast<char>(std::tolower(ch));
  });
  return cat;
}

inline bool IsSpaceIrCategory(const std::string& cat)
{
  return cat.find("hall") != std::string::npos || cat.find("room") != std::string::npos
      || cat.find("plate") != std::string::npos || cat.find("spring") != std::string::npos
      || cat.find("chamber") != std::string::npos || cat.find("ambien") != std::string::npos
      || cat.find("reverb") != std::string::npos || cat.find("space") != std::string::npos
      || cat.find("cathedral") != std::string::npos || cat.find("church") != std::string::npos;
}

inline std::vector<std::pair<double, double>> DownsampleCurve(
  const std::vector<CaptureProfilePoint>& curve, size_t maxPoints)
{
  std::vector<std::pair<double, double>> valid;
  valid.reserve(curve.size());
  for (const auto& p : curve)
    if (p.gainDb && std::isfinite(*p.gainDb) && std::isfinite(p.input))
      valid.emplace_back(p.input, std::clamp(*p.gainDb, -400., 400.));
  if (valid.size() <= maxPoints || maxPoints < 2) return valid;
  std::vector<std::pair<double, double>> out;
  out.reserve(maxPoints);
  const double step = static_cast<double>(valid.size() - 1) / static_cast<double>(maxPoints - 1);
  for (size_t i = 0; i < maxPoints; ++i)
  {
    const size_t idx = std::min(valid.size() - 1, static_cast<size_t>(std::lround(static_cast<double>(i) * step)));
    if (out.empty() || valid[idx].first > out.back().first) out.push_back(valid[idx]);
  }
  return out;
}

inline bool IsCabIrCategory(const std::string& cat)
{
  return cat.find("cabinet") != std::string::npos || cat.find("cab") != std::string::npos
      || cat.find("speaker") != std::string::npos || cat.find("acoustic") != std::string::npos;
}
} // namespace detail

inline std::optional<NamToneFeatures> ExtractNamToneFeatures(const CaptureProfile& profile)
{
  NamToneFeatures f;
  const auto& curve = !profile.response[0].empty() ? profile.response[0] : profile.response[1];
  if (!curve.empty())
  {
    f.responseCurve = detail::DownsampleCurve(curve, 24);
    const auto bass = detail::BandMeanDb(curve, 60., 250.);
    const auto mid = detail::BandMeanDb(curve, 400., 1500.);
    const auto treble = detail::BandMeanDb(curve, 2500., 8000.);
    if (bass && mid && treble)
    {
      const double avg = (*bass + *mid + *treble) / 3.;
      f.bassDb = *bass - avg;
      f.midDb = *mid - avg;
      f.trebleDb = *treble - avg;
      f.tiltDb = std::clamp(*treble - *mid, -24., 24.);
      f.midScoopDb = std::clamp(*mid - 0.5 * (*bass + *treble), -24., 24.);
      f.hasTone = detail::ResampleBands(curve, 60., 8000., f.bands);
      if (!f.hasTone)
      {
        f.hasTone = true;
        f.bands.fill(0.);
        f.bands[0] = f.bands[1] = f.bassDb;
        f.bands[2] = f.bands[3] = f.bands[4] = f.midDb;
        f.bands[5] = f.bands[6] = f.bands[7] = f.trebleDb;
      }
    }
  }

  if (!profile.characterSweep.empty())
  {
    const auto thd42 = detail::NearestSweepThd(profile.characterSweep, -42.);
    const auto thd30 = detail::NearestSweepThd(profile.characterSweep, -30.);
    const auto thd12 = detail::NearestSweepThd(profile.characterSweep, -12.);
    if (thd42) f.thdLevels[0] = *thd42;
    if (thd30) f.thdLevels[1] = *thd30;
    if (thd12) f.thdLevels[2] = *thd12;
    if (thd30)
    {
      f.gainThd30 = *thd30;
      f.gain01 = std::clamp(std::log1p(f.gainThd30) / std::log1p(120.), 0., 1.);
      f.hasGain = true;
      f.hasMeasuredThd = true;
    }
    else if (thd12)
    {
      f.gainThd30 = *thd12 * 0.5;
      f.gain01 = std::clamp(std::log1p(f.gainThd30) / std::log1p(120.), 0., 1.);
      f.hasGain = true;
      f.hasMeasuredThd = false;
    }
    if (thd42 && thd12)
    {
      f.pickDynamics = std::clamp(std::log1p(*thd12) - std::log1p(*thd42), -1., 5.);
      f.pick01 = std::clamp(f.pickDynamics / 3.5, 0., 1.);
      f.hasPick = true;
    }
    // Prefer the common (-42 dBFS, -12 dBFS) endpoints shared by both fast and offline profiling
    // so mixed-library compression values stay directly comparable.
    auto nearestGain = [&](double targetDbfs) -> std::optional<double> {
      std::optional<double> best;
      double bestDist = 4.5;
      for (const auto& pt : profile.characterSweep)
      {
        if (!pt.fundamentalGainDb || !std::isfinite(*pt.fundamentalGainDb)) continue;
        const double d = std::abs(pt.inputDbfs - targetDbfs);
        if (d <= bestDist) { bestDist = d; best = *pt.fundamentalGainDb; }
      }
      return best;
    };
    const auto g42 = nearestGain(-42.), g30 = nearestGain(-30.), g12 = nearestGain(-12.);
    if (g42) f.fundGainDb[0] = *g42;
    if (g30) f.fundGainDb[1] = *g30;
    if (g12) f.fundGainDb[2] = *g12;
    if (g42 && g12)
    {
      f.compressionDb = std::clamp(*g42 - *g12, -6., 60.);
      f.compression01 = std::clamp(f.compressionDb / 35., 0., 1.);
      f.hasCompression = true;
    }
    else
    {
      std::optional<std::pair<double, double>> quietest, loudest;
      for (const auto& pt : profile.characterSweep)
      {
        if (!pt.fundamentalGainDb || !std::isfinite(*pt.fundamentalGainDb)) continue;
        if (!quietest || pt.inputDbfs < quietest->first) quietest = {pt.inputDbfs, *pt.fundamentalGainDb};
        if (!loudest || pt.inputDbfs > loudest->first) loudest = {pt.inputDbfs, *pt.fundamentalGainDb};
      }
      if (quietest && loudest && loudest->first - quietest->first >= 12.)
      {
        f.compressionDb = std::clamp(quietest->second - loudest->second, -6., 60.);
        f.compression01 = std::clamp(f.compressionDb / 45., 0., 1.);
        f.hasCompression = true;
      }
    }
  }

  if (!f.hasCompression && profile.gainSweep.size() >= 2)
  {
    std::optional<std::pair<double, double>> quietest, loudest;
    for (const auto& pt : profile.gainSweep)
    {
      if (!pt.gainDb || !std::isfinite(*pt.gainDb)) continue;
      if (!quietest || pt.input < quietest->first) quietest = {pt.input, *pt.gainDb};
      if (!loudest || pt.input > loudest->first) loudest = {pt.input, *pt.gainDb};
    }
    if (quietest && loudest && loudest->first - quietest->first >= 12.)
    {
      f.compressionDb = std::clamp(quietest->second - loudest->second, -6., 60.);
      f.compression01 = std::clamp(f.compressionDb / 45., 0., 1.);
      f.hasCompression = true;
      if (!f.hasGain)
      {
        f.gain01 = std::clamp(f.compressionDb / 38., 0., 1.);
        f.gainThd30 = std::expm1(f.gain01 * std::log1p(100.));
        f.hasGain = true;
      }
    }
  }

  if (!f.hasTone && !f.hasGain && !f.hasCompression) return std::nullopt;
  return f;
}

inline std::optional<CaptureProfile> BuildCaptureProfile(const NamToneFeatures& f)
{
  CaptureProfile profile;
  if (f.responseCurve.size() >= 2)
  {
    profile.response[0].reserve(f.responseCurve.size());
    for (const auto& [hz, db] : f.responseCurve)
      profile.response[0].push_back({hz, db});
  }
  else if (f.hasTone)
  {
    const double logLo = std::log(60.), logHi = std::log(8000.);
    profile.response[0].reserve(kToneMapBands);
    for (size_t b = 0; b < kToneMapBands; ++b)
    {
      const double t = (static_cast<double>(b) + 0.5) / static_cast<double>(kToneMapBands);
      profile.response[0].push_back({std::exp(logLo + t * (logHi - logLo)), f.bands[b]});
    }
  }
  static constexpr std::array<double, 3> kLevels{-42., -30., -12.};
  for (size_t i = 0; i < 3; ++i)
  {
    const bool hasThd = f.thdLevels[i] >= 0. && std::isfinite(f.thdLevels[i]);
    const bool hasGain = HasToneValue(f.fundGainDb[i]);
    if (hasGain) profile.gainSweep.push_back({kLevels[i], f.fundGainDb[i]});
    if (hasThd || hasGain)
    {
      CaptureProfileSweepPoint sp;
      sp.inputDbfs = kLevels[i];
      if (hasGain) sp.fundamentalGainDb = f.fundGainDb[i];
      if (hasThd) sp.thdPercent = f.thdLevels[i];
      profile.characterSweep.push_back(sp);
    }
  }
  if (profile.response[0].empty() && profile.gainSweep.empty() && profile.characterSweep.empty())
    return std::nullopt;
  return profile;
}

inline std::optional<IrToneFeatures> ExtractIrToneFeatures(const IRProfile& profile)
{
  IrToneFeatures f;
  auto extractChannel = [](const std::vector<CaptureProfilePoint>& curve,
                           double& bassW, double& midS, double& tilt,
                           std::array<double, kToneMapBands>& bands) -> bool {
    const auto bass = detail::BandMeanDb(curve, 60., 250.);
    const auto mid = detail::BandMeanDb(curve, 400., 1500.);
    const auto treble = detail::BandMeanDb(curve, 2500., 8000.);
    if (!bass || !mid || !treble) return false;
    bassW = std::clamp(*bass - *mid, -36., 36.);
    tilt = std::clamp(*treble - *mid, -36., 36.);
    midS = std::clamp(*mid - 0.5 * (*bass + *treble), -36., 36.);
    if (!detail::ResampleBands(curve, 60., 10000., bands))
    {
      const double avg = (*bass + *mid + *treble) / 3.;
      bands[0] = bands[1] = *bass - avg;
      bands[2] = bands[3] = bands[4] = *mid - avg;
      bands[5] = bands[6] = bands[7] = *treble - avg;
    }
    return true;
  };

  double b0 = 0., m0 = 0., t0 = 0.;
  std::array<double, kToneMapBands> bands0{};
  const bool ok0 = !profile.response[0].empty() && extractChannel(profile.response[0], b0, m0, t0, bands0);
  double b1 = 0., m1 = 0., t1 = 0.;
  std::array<double, kToneMapBands> bands1{};
  const bool ok1 = profile.stereo && !profile.response[1].empty() && extractChannel(profile.response[1], b1, m1, t1, bands1);
  if (ok0 && ok1)
  {
    f.bassWeightDb = 0.5 * (b0 + b1);
    f.midScoopDb = 0.5 * (m0 + m1);
    f.tiltDb = 0.5 * (t0 + t1);
    for (size_t i = 0; i < kToneMapBands; ++i) f.bands[i] = 0.5 * (bands0[i] + bands1[i]);
    f.hasTone = true;
  }
  else if (ok0)
  {
    f.bassWeightDb = b0; f.midScoopDb = m0; f.tiltDb = t0; f.bands = bands0;
    f.hasTone = true;
  }

  f.sampleRate = (std::isfinite(profile.rate) && profile.rate >= 8000. && profile.rate <= 384000.) ? profile.rate : 48000.;
  f.duration = (std::isfinite(profile.duration) && profile.duration > 0.) ? profile.duration : 0.;
  f.stereo = profile.stereo;
  if (!profile.response[0].empty()) f.responseL = detail::DownsampleCurve(profile.response[0], 24);
  if (profile.stereo && !profile.response[1].empty()) f.responseR = detail::DownsampleCurve(profile.response[1], 24);
  if (!profile.decay.empty()) f.decayCurve = detail::DownsampleCurve(profile.decay, 24);

  const double e95 = profile.energy95Time > 0. ? profile.energy95Time : profile.duration;
  if (std::isfinite(e95) && e95 > 0.)
  {
    f.decayMs = std::clamp(e95 * 1000., 0.5, 30000.);
    f.logDecay = std::log10(std::max(1., f.decayMs));
    f.peakMs = std::max(0., profile.peakTime * 1000.);
    f.hasDecay = true;
  }

  if (!f.hasTone && !f.hasDecay) return std::nullopt;
  return f;
}

inline std::optional<IRProfile> BuildIrProfile(const IrToneFeatures& f)
{
  IRProfile profile;
  profile.rate = (std::isfinite(f.sampleRate) && f.sampleRate >= 8000.) ? f.sampleRate : 48000.;
  profile.duration = f.duration > 0. ? f.duration : std::max(0.001, f.decayMs * 0.001);
  profile.sourceDuration = profile.duration;
  profile.peakTime = std::max(0., f.peakMs * 0.001);
  profile.energy95Time = std::max(0., f.decayMs * 0.001);
  profile.stereo = f.stereo && !f.responseR.empty();
  if (f.responseL.size() >= 2)
  {
    profile.response[0].reserve(f.responseL.size());
    for (const auto& [hz, db] : f.responseL) profile.response[0].push_back({hz, db});
  }
  else if (f.hasTone)
  {
    const double logLo = std::log(60.), logHi = std::log(10000.);
    profile.response[0].reserve(kToneMapBands);
    for (size_t b = 0; b < kToneMapBands; ++b)
    {
      const double t = (static_cast<double>(b) + 0.5) / static_cast<double>(kToneMapBands);
      profile.response[0].push_back({std::exp(logLo + t * (logHi - logLo)), f.bands[b]});
    }
  }
  if (profile.stereo)
  {
    profile.response[1].reserve(f.responseR.size());
    for (const auto& [hz, db] : f.responseR) profile.response[1].push_back({hz, db});
  }
  if (f.decayCurve.size() >= 2)
  {
    profile.decay.reserve(f.decayCurve.size());
    for (const auto& [t, db] : f.decayCurve) profile.decay.push_back({t, db});
  }
  if (profile.response[0].empty() && profile.decay.empty()) return std::nullopt;
  return profile;
}

// Persistent SHA-1 keyed tone feature cache stored in NAM Grid's cache directory.
inline ToneMapCache ReadToneMapCache(const std::filesystem::path& file)
{
  ToneMapCache cache;
  try
  {
    std::error_code ec;
    if (!std::filesystem::is_regular_file(file, ec)) return cache;
    const auto bytes = std::filesystem::file_size(file, ec);
    if (ec || bytes == 0 || bytes > 32u * 1024u * 1024u) return cache;
    std::ifstream in(file, std::ios::binary);
    if (!in) return cache;
    std::string raw(static_cast<size_t>(bytes), '\0');
    if (!in.read(raw.data(), static_cast<std::streamsize>(bytes))) return cache;
    const auto doc = nlohmann::json::parse(raw, [](int depth, nlohmann::json::parse_event_t, nlohmann::json&) {
      return depth <= 32;
    });
    if (!doc.is_object()) return cache;
    const auto ver = doc.find("Version");
    if (ver == doc.end() || !ver->is_number_integer() || ver->get<int>() != kToneMapCacheVersion) return cache;

    auto finite = [](const nlohmann::json& j, const char* k, double def = 0.) {
      auto it = j.find(k);
      if (it == j.end() || !it->is_number()) return def;
      const double v = it->get<double>();
      return std::isfinite(v) ? v : def;
    };
    auto flag = [](const nlohmann::json& j, const char* k, bool def = false) {
      auto it = j.find(k);
      return (it != j.end() && it->is_boolean()) ? it->get<bool>() : def;
    };
    auto readBands = [](const nlohmann::json& j, std::array<double, kToneMapBands>& out) {
      auto it = j.find("b");
      if (it == j.end() || !it->is_array() || it->size() != kToneMapBands) return false;
      for (size_t i = 0; i < kToneMapBands; ++i)
      {
        if (!(*it)[i].is_number()) return false;
        const double v = (*it)[i].get<double>();
        if (!std::isfinite(v)) return false;
        out[i] = std::clamp(v, -30., 30.);
      }
      return true;
    };
    auto readCurve = [](const nlohmann::json& j, const char* k, double minX, double maxX,
                        std::vector<std::pair<double, double>>& out) {
      auto it = j.find(k);
      if (it == j.end() || !it->is_array() || it->size() > 64) return;
      out.reserve(it->size());
      for (const auto& pt : *it)
      {
        if (!pt.is_array() || pt.size() != 2 || !pt[0].is_number() || !pt[1].is_number()) continue;
        const double x = pt[0].get<double>(), y = pt[1].get<double>();
        if (std::isfinite(x) && std::isfinite(y) && x >= minX && x <= maxX && std::abs(y) <= 400.)
          out.emplace_back(x, y);
      }
    };

    if (auto nam = doc.find("NAM"); nam != doc.end() && nam->is_object())
    {
      for (auto it = nam->begin(); it != nam->end() && cache.nam.size() < kMaxToneMapCacheEntries; ++it)
      {
        if (it.key().size() != 40 || !it.value().is_object()) continue;
        const auto& o = it.value();
        NamToneFeatures f;
        f.gainThd30 = std::max(0., finite(o, "g30"));
        f.gain01 = std::clamp(finite(o, "g01"), 0., 1.);
        f.compressionDb = std::clamp(finite(o, "cd"), -6., 60.);
        f.compression01 = std::clamp(finite(o, "c01"), 0., 1.);
        f.pickDynamics = std::clamp(finite(o, "pd"), -1., 5.);
        f.pick01 = std::clamp(finite(o, "p01"), 0., 1.);
        f.bassDb = std::clamp(finite(o, "ba"), -24., 24.);
        f.midDb = std::clamp(finite(o, "mi"), -24., 24.);
        f.trebleDb = std::clamp(finite(o, "tr"), -24., 24.);
        f.tiltDb = std::clamp(finite(o, "ti"), -24., 24.);
        f.midScoopDb = std::clamp(finite(o, "ms"), -24., 24.);
        if (auto tl = o.find("tl"); tl != o.end() && tl->is_array() && tl->size() == 3)
          for (size_t i = 0; i < 3; ++i)
            if ((*tl)[i].is_number() && std::isfinite((*tl)[i].get<double>())) f.thdLevels[i] = (*tl)[i].get<double>();
        if (auto fg = o.find("fg"); fg != o.end() && fg->is_array() && fg->size() == 3)
          for (size_t i = 0; i < 3; ++i)
            if ((*fg)[i].is_number() && HasToneValue((*fg)[i].get<double>())) f.fundGainDb[i] = std::clamp((*fg)[i].get<double>(), -200., 200.);
        readCurve(o, "rc", 1., 20000., f.responseCurve);
        f.hasTone = readBands(o, f.bands) && flag(o, "ht", false);
        f.hasGain = flag(o, "hg", false);
        f.hasMeasuredThd = flag(o, "hm", f.hasGain);
        f.hasCompression = flag(o, "hc", false);
        f.hasPick = flag(o, "hp", false);
        if (f.hasTone || f.hasGain || f.hasCompression) cache.nam.emplace(it.key(), f);
      }
    }
    if (auto ir = doc.find("IR"); ir != doc.end() && ir->is_object())
    {
      for (auto it = ir->begin(); it != ir->end() && cache.ir.size() < kMaxToneMapCacheEntries; ++it)
      {
        if (it.key().size() != 40 || !it.value().is_object()) continue;
        const auto& o = it.value();
        IrToneFeatures f;
        f.bassWeightDb = std::clamp(finite(o, "bw"), -36., 36.);
        f.midScoopDb = std::clamp(finite(o, "ms"), -36., 36.);
        f.tiltDb = std::clamp(finite(o, "ti"), -36., 36.);
        f.decayMs = std::clamp(finite(o, "dm"), 0.5, 30000.);
        f.logDecay = std::log10(std::max(1., f.decayMs));
        f.peakMs = std::max(0., finite(o, "pm"));
        f.sampleRate = std::clamp(finite(o, "sr", 48000.), 8000., 384000.);
        f.duration = std::clamp(finite(o, "du", f.decayMs * 0.001), 0., 60.);
        f.stereo = flag(o, "st", false);
        readCurve(o, "rl", 1., 20000., f.responseL);
        readCurve(o, "rr", 1., 20000., f.responseR);
        readCurve(o, "dc", 0., 60., f.decayCurve);
        f.hasTone = readBands(o, f.bands) && flag(o, "ht", false);
        f.hasDecay = flag(o, "hd", false);
        if (f.hasTone || f.hasDecay) cache.ir.emplace(it.key(), f);
      }
    }
  }
  catch (...)
  {
    return {};
  }
  return cache;
}

inline bool WriteToneMapCache(const std::filesystem::path& file, const ToneMapCache& cache)
{
  // Merge with any entries written by another plugin instance before replacing atomically.
  static std::mutex sCacheWriteMutex;
  std::lock_guard<std::mutex> lock(sCacheWriteMutex);
  ToneMapCache merged = ReadToneMapCache(file);
  for (const auto& [h, f] : cache.nam)
    if (merged.nam.size() < kMaxToneMapCacheEntries || merged.nam.count(h)) merged.nam[h] = f;
  for (const auto& [h, f] : cache.ir)
    if (merged.ir.size() < kMaxToneMapCacheEntries || merged.ir.count(h)) merged.ir[h] = f;

  auto round2 = [](double v) { return std::round(v * 100.) * 0.01; };
  auto roundCurve = [&](const std::vector<std::pair<double, double>>& pts, double xScale) {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& [x, y] : pts)
      arr.push_back({std::round(x * xScale) / xScale, round2(y)});
    return arr;
  };
  nlohmann::json namObj = nlohmann::json::object();
  size_t count = 0;
  for (const auto& [hash, f] : merged.nam)
  {
    if (hash.size() != 40 || count++ >= kMaxToneMapCacheEntries) continue;
    nlohmann::json bands = nlohmann::json::array();
    for (double b : f.bands) bands.push_back(round2(b));
    nlohmann::json fg = nlohmann::json::array();
    for (double g : f.fundGainDb)
      fg.push_back(HasToneValue(g) ? nlohmann::json(round2(g)) : nlohmann::json(nullptr));
    nlohmann::json entry = {
      {"g30", round2(f.gainThd30)}, {"g01", round2(f.gain01)},
      {"cd", round2(f.compressionDb)}, {"c01", round2(f.compression01)},
      {"pd", round2(f.pickDynamics)}, {"p01", round2(f.pick01)},
      {"ba", round2(f.bassDb)}, {"mi", round2(f.midDb)}, {"tr", round2(f.trebleDb)},
      {"ti", round2(f.tiltDb)}, {"ms", round2(f.midScoopDb)},
      {"tl", {round2(f.thdLevels[0]), round2(f.thdLevels[1]), round2(f.thdLevels[2])}},
      {"fg", std::move(fg)},
      {"b", std::move(bands)},
      {"ht", f.hasTone}, {"hg", f.hasGain}, {"hm", f.hasMeasuredThd},
      {"hc", f.hasCompression}, {"hp", f.hasPick}
    };
    if (!f.responseCurve.empty()) entry["rc"] = roundCurve(f.responseCurve, 10.);
    namObj[hash] = std::move(entry);
  }
  nlohmann::json irObj = nlohmann::json::object();
  count = 0;
  for (const auto& [hash, f] : merged.ir)
  {
    if (hash.size() != 40 || count++ >= kMaxToneMapCacheEntries) continue;
    nlohmann::json bands = nlohmann::json::array();
    for (double b : f.bands) bands.push_back(round2(b));
    nlohmann::json entry = {
      {"bw", round2(f.bassWeightDb)}, {"ms", round2(f.midScoopDb)}, {"ti", round2(f.tiltDb)},
      {"dm", round2(f.decayMs)}, {"pm", round2(f.peakMs)},
      {"sr", std::round(f.sampleRate)}, {"du", std::round(f.duration * 10000.) * 0.0001},
      {"st", f.stereo}, {"b", std::move(bands)},
      {"ht", f.hasTone}, {"hd", f.hasDecay}
    };
    if (!f.responseL.empty()) entry["rl"] = roundCurve(f.responseL, 10.);
    if (!f.responseR.empty()) entry["rr"] = roundCurve(f.responseR, 10.);
    if (!f.decayCurve.empty()) entry["dc"] = roundCurve(f.decayCurve, 10000.);
    irObj[hash] = std::move(entry);
  }
  nlohmann::json doc = {
    {"Format", "nam-grid-tone-map-cache"},
    {"Version", kToneMapCacheVersion},
    {"NAM", std::move(namObj)},
    {"IR", std::move(irObj)}
  };
  try
  {
    std::error_code ec;
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path(), ec);
    rig_preset::WriteAtomically(file, doc.dump());
    return true;
  }
  catch (...)
  {
    return false;
  }
}

struct ToneMapPoint
{
  size_t captureIndex = 0;
  FileKind kind = FileKind::NAM;
  Gear gear = Gear::Unknown;
  std::string hash;
  std::string pathKey;
  std::string name;
  std::string irCategory;
  uint32_t priority = 0;
  NamToneFeatures nam;
  IrToneFeatures ir;
  double pcaX = 0.5;
  double pcaY = 0.5;
};

struct ToneMapSnapshot
{
  FileKind kind = FileKind::NAM;
  uint64_t generation = 0;
  std::shared_ptr<const Snapshot> sourceLibrary;
  size_t totalCount = 0;
  // BuildToneMap emits points in source-library order, skipping unanalyzed captures.
  std::vector<ToneMapPoint> points;

  size_t PointIndex(size_t captureIndex) const
  {
    const auto it = std::lower_bound(points.begin(), points.end(), captureIndex,
      [](const ToneMapPoint& point, size_t index) { return point.captureIndex < index; });
    if (it == points.end() || it->captureIndex != captureIndex) return kToneMapNoPoint;
    return static_cast<size_t>(it - points.begin());
  }

  const ToneMapPoint* FindCapture(size_t captureIndex) const
  {
    const auto index = PointIndex(captureIndex);
    return index == kToneMapNoPoint ? nullptr : &points[index];
  }
};

struct ToneMapAxisInfo
{
  const char* name;
  const char* left;
  const char* right;
  const char* bottom;
  const char* top;
};

inline constexpr int kToneMapViews = 4;

inline ToneMapAxisInfo ToneMapAxes(FileKind kind, int view)
{
  const int v = std::clamp(view, 0, kToneMapViews - 1);
  if (kind == FileKind::IR)
  {
    static constexpr ToneMapAxisInfo kIr[kToneMapViews] = {
      {"Dark-Bright / Short-Long", "DARK", "BRIGHT", "SHORT",   "LONG"},
      {"Dark-Bright / Midrange",   "DARK", "BRIGHT", "SCOOPED", "MID-FWD"},
      {"Dark-Bright / Low End",    "DARK", "BRIGHT", "LEAN",    "FULL"},
      {"Tone Space (PCA)",         "PC1-", "PC1+",   "PC2-",    "PC2+"},
    };
    return kIr[v];
  }
  static constexpr ToneMapAxisInfo kNam[kToneMapViews] = {
    {"Dark-Bright / Gain",        "DARK", "BRIGHT", "CLEAN",   "HIGH GAIN"},
    {"Dark-Bright / Midrange",    "DARK", "BRIGHT", "SCOOPED", "MID-FWD"},
    {"Compression / Gain",        "OPEN", "SQUASH", "CLEAN",   "HIGH GAIN"},
    {"Tone Space (PCA)",          "PC1-", "PC1+",   "PC2-",    "PC2+"},
  };
  return kNam[v];
}

namespace detail
{
inline constexpr size_t kPcaDim = 11;

inline std::array<double, kPcaDim> PointPcaVector(const ToneMapPoint& pt)
{
  std::array<double, kPcaDim> v{};
  if (pt.kind == FileKind::IR)
  {
    for (size_t i = 0; i < kToneMapBands; ++i)
      v[i] = pt.ir.hasTone ? (pt.ir.bands[i] / 12.) * 1.1 : 0.;
    v[8] = pt.ir.hasTone ? (pt.ir.tiltDb / 14.) * 1.2 : 0.;
    v[9] = pt.ir.hasTone ? (pt.ir.midScoopDb / 14.) * 1.0 : 0.;
    v[10] = pt.ir.hasDecay ? ((pt.ir.logDecay - 1.5) / 1.4) * 1.4 : 0.;
    return v;
  }
  for (size_t i = 0; i < kToneMapBands; ++i)
    v[i] = pt.nam.hasTone ? (pt.nam.bands[i] / 10.) * 1.0 : 0.;
  v[8] = pt.nam.hasGain ? (pt.nam.gain01 * 2. - 1.) * 1.6 : 0.;
  v[9] = pt.nam.hasCompression ? (pt.nam.compression01 * 2. - 1.) * 1.1 : 0.;
  v[10] = pt.nam.hasTone ? (pt.nam.tiltDb / 12.) * 1.1 : 0.;
  return v;
}

inline void ComputePca2D(std::vector<ToneMapPoint>& points)
{
  const size_t n = points.size();
  if (n == 0) return;
  if (n == 1) { points[0].pcaX = 0.5; points[0].pcaY = 0.5; return; }

  std::vector<std::array<double, kPcaDim>> X(n);
  std::array<double, kPcaDim> mean{};
  for (size_t i = 0; i < n; ++i)
  {
    X[i] = PointPcaVector(points[i]);
    for (size_t d = 0; d < kPcaDim; ++d) mean[d] += X[i][d];
  }
  const double invN = 1. / static_cast<double>(n);
  for (size_t d = 0; d < kPcaDim; ++d) mean[d] *= invN;
  for (auto& row : X)
    for (size_t d = 0; d < kPcaDim; ++d) row[d] -= mean[d];

  double cov[kPcaDim][kPcaDim]{};
  for (const auto& row : X)
    for (size_t r = 0; r < kPcaDim; ++r)
      for (size_t c = r; c < kPcaDim; ++c) cov[r][c] += row[r] * row[c];
  for (size_t r = 0; r < kPcaDim; ++r)
    for (size_t c = r; c < kPcaDim; ++c)
      cov[r][c] = cov[c][r] = cov[r][c] * invN;

  double V[kPcaDim][kPcaDim]{};
  for (size_t i = 0; i < kPcaDim; ++i) V[i][i] = 1.;
  for (int iter = 0; iter < 64; ++iter)
  {
    size_t p = 0, q = 1;
    double best = 0.;
    for (size_t r = 0; r < kPcaDim; ++r)
      for (size_t c = r + 1; c < kPcaDim; ++c)
        if (std::abs(cov[r][c]) > best) { best = std::abs(cov[r][c]); p = r; q = c; }
    if (best < 1e-11) break;
    const double apq = cov[p][q];
    const double diff = cov[q][q] - cov[p][p];
    double t = 0.;
    if (std::abs(apq) < 1e-30 * std::abs(diff))
      t = apq / diff;
    else
    {
      const double tau = diff / (2. * apq);
      t = (tau >= 0. ? 1. : -1.) / (std::abs(tau) + std::sqrt(1. + tau * tau));
    }
    const double c = 1. / std::sqrt(1. + t * t);
    const double s = t * c;
    const double app = cov[p][p], aqq = cov[q][q];
    cov[p][p] = app - t * apq;
    cov[q][q] = aqq + t * apq;
    cov[p][q] = cov[q][p] = 0.;
    for (size_t k = 0; k < kPcaDim; ++k)
    {
      if (k == p || k == q) continue;
      const double akp = cov[k][p], akq = cov[k][q];
      cov[k][p] = cov[p][k] = c * akp - s * akq;
      cov[k][q] = cov[q][k] = s * akp + c * akq;
    }
    for (size_t k = 0; k < kPcaDim; ++k)
    {
      const double vkp = V[k][p], vkq = V[k][q];
      V[k][p] = c * vkp - s * vkq;
      V[k][q] = s * vkp + c * vkq;
    }
  }

  std::array<size_t, kPcaDim> order{};
  std::iota(order.begin(), order.end(), 0);
  std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return cov[a][a] > cov[b][b]; });
  const size_t e0 = order[0], e1 = order[1];

  auto signFor = [&](size_t e) {
    double maxAbs = 0., chosen = 1.;
    for (size_t d = 0; d < kPcaDim; ++d)
      if (std::abs(V[d][e]) > maxAbs + 1e-9) { maxAbs = std::abs(V[d][e]); chosen = V[d][e] >= 0. ? 1. : -1.; }
    return chosen;
  };
  const double s0 = signFor(e0), s1 = signFor(e1);
  for (size_t i = 0; i < n; ++i)
  {
    double px = 0., py = 0.;
    for (size_t d = 0; d < kPcaDim; ++d)
    {
      px += X[i][d] * V[d][e0] * s0;
      py += X[i][d] * V[d][e1] * s1;
    }
    points[i].pcaX = px;
    points[i].pcaY = py;
  }
}
} // namespace detail

// Builds a ToneMapSnapshot from (1) persistent SHA-1 cache entries and
// (2) optional fast in-plugin audio analysis for unanalyzed files.
inline std::shared_ptr<const ToneMapSnapshot> BuildToneMap(
  const Snapshot& library, FileKind kind, uint64_t generation,
  ToneMapCache* cache = nullptr,
  const NamAnalyzerFn& namAnalyzer = {},
  const IrAnalyzerFn& irAnalyzer = {},
  bool* cacheModified = nullptr,
  const std::atomic<bool>* cancel = nullptr,
  std::atomic<size_t>* progressDone = nullptr,
  std::atomic<size_t>* progressTotal = nullptr)
{
  auto snap = std::make_shared<ToneMapSnapshot>();
  snap->kind = kind;
  snap->generation = generation;
  if (kind != FileKind::NAM && kind != FileKind::IR) return snap;

  std::vector<size_t> indices;
  for (size_t i = 0; i < library.captures.size(); ++i)
    if (library.captures[i].kind == kind) indices.push_back(i);
  snap->totalCount = indices.size();
  if (progressTotal) progressTotal->store(indices.size(), std::memory_order_relaxed);
  if (progressDone) progressDone->store(0, std::memory_order_relaxed);

  // Deduplicate by content hash: first pass resolves sidecars & cache hits cheaply.
  std::unordered_map<std::string, std::optional<NamToneFeatures>> namByHash;
  std::unordered_map<std::string, std::optional<IrToneFeatures>> irByHash;
  std::unordered_map<size_t, NamToneFeatures> namByIdx;
  std::unordered_map<size_t, IrToneFeatures> irByIdx;

  struct PendingJob { size_t idx; std::string hash; std::filesystem::path path; };
  std::vector<PendingJob> pending;
  std::unordered_set<std::string> pendingHashes;

  for (size_t pos = 0; pos < indices.size(); ++pos)
  {
    if (cancel && cancel->load(std::memory_order_relaxed)) return nullptr;
    const size_t idx = indices[pos];
    const auto& c = library.captures[idx];

    if (kind == FileKind::NAM)
    {
      if (!c.hash.empty() && namByHash.count(c.hash)) continue;
      std::optional<NamToneFeatures> feat;
      if (cache && !c.hash.empty())
      {
        if (auto it = cache->nam.find(c.hash); it != cache->nam.end()) feat = it->second;
      }
      if (feat)
      {
        if (!c.hash.empty()) namByHash.emplace(c.hash, feat);
        else namByIdx.emplace(idx, *feat);
      }
      else if (namAnalyzer)
      {
        if (c.hash.empty() || pendingHashes.insert(c.hash).second)
          pending.push_back({idx, c.hash, c.path});
      }
    }
    else
    {
      if (!c.hash.empty() && irByHash.count(c.hash)) continue;
      std::optional<IrToneFeatures> feat;
      if (cache && !c.hash.empty())
      {
        if (auto it = cache->ir.find(c.hash); it != cache->ir.end()) feat = it->second;
      }
      if (feat)
      {
        if (!c.hash.empty()) irByHash.emplace(c.hash, feat);
        else irByIdx.emplace(idx, *feat);
      }
      else if (irAnalyzer)
      {
        if (c.hash.empty() || pendingHashes.insert(c.hash).second)
          pending.push_back({idx, c.hash, c.path});
      }
    }
  }

  // Second pass: analyze uncached files in parallel using modest worker threads.
  const size_t alreadyResolved = indices.size() > pending.size() ? (indices.size() - pending.size()) : 0;
  if (progressDone) progressDone->store(alreadyResolved, std::memory_order_relaxed);
  if (!pending.empty())
  {
    const unsigned hw = std::thread::hardware_concurrency();
    const size_t workers = std::min<size_t>(pending.size(), std::clamp<size_t>(hw > 2 ? hw / 2 : 1, 1, 4));
    std::atomic<size_t> nextJob{0};
    std::atomic<size_t> finishedJobs{0};
    std::mutex resultMutex;
    auto runWorker = [&] {
      try
      {
        for (;;)
        {
          if (cancel && cancel->load(std::memory_order_relaxed)) return;
          const size_t j = nextJob.fetch_add(1, std::memory_order_relaxed);
          if (j >= pending.size()) return;
          const auto& job = pending[j];
          if (kind == FileKind::NAM)
          {
            const auto feat = namAnalyzer(job.path);
            std::lock_guard<std::mutex> lock(resultMutex);
            if (feat)
            {
              if (!job.hash.empty())
              {
                namByHash[job.hash] = feat;
                if (cache) { cache->nam[job.hash] = *feat; if (cacheModified) *cacheModified = true; }
              }
              else namByIdx[job.idx] = *feat;
            }
          }
          else
          {
            const auto feat = irAnalyzer(job.path);
            std::lock_guard<std::mutex> lock(resultMutex);
            if (feat)
            {
              if (!job.hash.empty())
              {
                irByHash[job.hash] = feat;
                if (cache) { cache->ir[job.hash] = *feat; if (cacheModified) *cacheModified = true; }
              }
              else irByIdx[job.idx] = *feat;
            }
          }
          const size_t fin = finishedJobs.fetch_add(1, std::memory_order_relaxed) + 1;
          if (progressDone) progressDone->store(std::min(indices.size(), alreadyResolved + fin), std::memory_order_relaxed);
        }
      }
      catch (...) {}
    };
    if (workers <= 1) runWorker();
    else
    {
      struct ThreadPoolGuard
      {
        std::vector<std::thread> threads;
        ~ThreadPoolGuard() { for (auto& t : threads) if (t.joinable()) t.join(); }
      } pool;
      pool.threads.reserve(workers);
      for (size_t w = 0; w < workers; ++w) pool.threads.emplace_back(runWorker);
    }
    if (cancel && cancel->load(std::memory_order_relaxed)) return nullptr;
  }

  snap->points.reserve(indices.size());
  for (size_t idx : indices)
  {
    const auto& c = library.captures[idx];
    const std::string pathKey = PathText(c.path);
    if (kind == FileKind::NAM)
    {
      std::optional<NamToneFeatures> feat;
      if (!c.hash.empty()) { if (auto it = namByHash.find(c.hash); it != namByHash.end()) feat = it->second; }
      else if (auto it = namByIdx.find(idx); it != namByIdx.end()) feat = it->second;
      if (!feat) continue;
      ToneMapPoint pt;
      pt.captureIndex = idx;
      pt.kind = kind;
      pt.gear = c.gear;
      pt.hash = c.hash;
      pt.pathKey = pathKey;
      pt.name = PathText(c.path.stem());
      pt.priority = detail::Fnv1a32(pathKey);
      pt.nam = *feat;
      snap->points.push_back(std::move(pt));
    }
    else
    {
      std::optional<IrToneFeatures> feat;
      if (!c.hash.empty()) { if (auto it = irByHash.find(c.hash); it != irByHash.end()) feat = it->second; }
      else if (auto it = irByIdx.find(idx); it != irByIdx.end()) feat = it->second;
      if (!feat) continue;
      ToneMapPoint pt;
      pt.captureIndex = idx;
      pt.kind = kind;
      pt.gear = c.gear;
      pt.hash = c.hash;
      pt.pathKey = pathKey;
      pt.name = PathText(c.path.stem());
      pt.irCategory = detail::LowerIrCategory(c);
      pt.priority = detail::Fnv1a32(pathKey);
      pt.ir = *feat;
      snap->points.push_back(std::move(pt));
    }
  }
  if (progressDone) progressDone->store(indices.size(), std::memory_order_relaxed);
  detail::ComputePca2D(snap->points);
  return snap;
}

// Monotonic rank-calibrated projection onto [0.025, 0.975] x [0.025, 0.975]
// (screen Y is top=0..bottom=1, so high Y values map near the top edge).
inline void ProjectToneMap(const ToneMapSnapshot& snap, int view, std::vector<std::array<float, 2>>& out)
{
  const size_t n = snap.points.size();
  out.resize(n);
  if (n == 0) return;
  if (n == 1) { out[0] = {0.5f, 0.5f}; return; }

  const int v = std::clamp(view, 0, kToneMapViews - 1);
  std::vector<double> rawX(n), rawY(n);
  for (size_t i = 0; i < n; ++i)
  {
    const auto& pt = snap.points[i];
    if (snap.kind == FileKind::IR)
    {
      switch (v)
      {
        case 0: rawX[i] = pt.ir.tiltDb; rawY[i] = pt.ir.logDecay; break;
        case 1: rawX[i] = pt.ir.tiltDb; rawY[i] = pt.ir.midScoopDb; break;
        case 2: rawX[i] = pt.ir.tiltDb; rawY[i] = pt.ir.bassWeightDb; break;
        default: rawX[i] = pt.pcaX; rawY[i] = pt.pcaY; break;
      }
    }
    else
    {
      switch (v)
      {
        case 0: rawX[i] = pt.nam.tiltDb; rawY[i] = pt.nam.gain01; break;
        case 1: rawX[i] = pt.nam.tiltDb; rawY[i] = pt.nam.midScoopDb; break;
        case 2: rawX[i] = pt.nam.compression01; rawY[i] = pt.nam.gain01; break;
        default: rawX[i] = pt.pcaX; rawY[i] = pt.pcaY; break;
      }
    }
  }

  auto calibrate = [&](const std::vector<double>& raw, bool invert, size_t axis) {
    double lo = raw[0], hi = raw[0];
    for (double val : raw) { lo = std::min(lo, val); hi = std::max(hi, val); }
    const double span = hi - lo;
    std::vector<size_t> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) {
      if (raw[a] != raw[b]) return raw[a] < raw[b];
      return snap.points[a].priority < snap.points[b].priority;
    });
    const double denom = static_cast<double>(std::max<size_t>(1, n - 1));
    // Assign average rank to tied values so identical measurements never drift apart.
    for (size_t r = 0; r < n;)
    {
      size_t end = r + 1;
      while (end < n && std::abs(raw[order[end]] - raw[order[r]]) <= 1e-12) ++end;
      const double avgRank01 = 0.5 * static_cast<double>(r + end - 1) / denom;
      for (size_t k = r; k < end; ++k)
      {
        const size_t idx = order[k];
        const double raw01 = span > 1e-9 ? std::clamp((raw[idx] - lo) / span, 0., 1.) : 0.5;
        const double blended = span > 1e-9 ? (0.70 * avgRank01 + 0.30 * raw01) : 0.5;
        const double coord = 0.025 + (invert ? (1. - blended) : blended) * 0.95;
        out[idx][axis] = static_cast<float>(std::clamp(coord, 0.025, 0.975));
      }
      r = end;
    }
  };

  calibrate(rawX, false, 0);
  calibrate(rawY, true, 1);
}

inline double ToneFeatureDistanceSq(const ToneMapPoint& a, const ToneMapPoint& b)
{
  double dist = 0., weight = 0.;
  if (a.kind == FileKind::IR)
  {
    if (a.ir.hasTone && b.ir.hasTone)
    {
      double bandSum = 0.;
      for (size_t i = 0; i < kToneMapBands; ++i)
      {
        const double d = (a.ir.bands[i] - b.ir.bands[i]) / 12.;
        bandSum += d * d;
      }
      dist += 0.55 * (bandSum / static_cast<double>(kToneMapBands));
      weight += 0.55;
      const double dt = (a.ir.tiltDb - b.ir.tiltDb) / 14.;
      const double dm = (a.ir.midScoopDb - b.ir.midScoopDb) / 14.;
      const double db = (a.ir.bassWeightDb - b.ir.bassWeightDb) / 14.;
      dist += 0.10 * dt * dt + 0.08 * dm * dm + 0.07 * db * db;
      weight += 0.25;
    }
    if (a.ir.hasDecay && b.ir.hasDecay)
    {
      const double dd = (a.ir.logDecay - b.ir.logDecay) / 1.2;
      dist += 0.20 * dd * dd;
      weight += 0.20;
    }
  }
  else
  {
    if (a.nam.hasTone && b.nam.hasTone)
    {
      double bandSum = 0.;
      for (size_t i = 0; i < kToneMapBands; ++i)
      {
        const double d = (a.nam.bands[i] - b.nam.bands[i]) / 10.;
        bandSum += d * d;
      }
      dist += 0.45 * (bandSum / static_cast<double>(kToneMapBands));
      weight += 0.45;
      const double dt = (a.nam.tiltDb - b.nam.tiltDb) / 12.;
      const double dm = (a.nam.midScoopDb - b.nam.midScoopDb) / 12.;
      dist += 0.09 * dt * dt + 0.06 * dm * dm;
      weight += 0.15;
    }
    if (a.nam.hasGain && b.nam.hasGain)
    {
      const double dg = (a.nam.gain01 - b.nam.gain01) / 0.45;
      dist += 0.25 * dg * dg;
      weight += 0.25;
    }
    if (a.nam.hasCompression && b.nam.hasCompression)
    {
      const double dc = (a.nam.compression01 - b.nam.compression01) / 0.50;
      dist += 0.09 * dc * dc;
      weight += 0.09;
    }
    if (a.nam.hasPick && b.nam.hasPick)
    {
      const double dp = (a.nam.pick01 - b.nam.pick01) / 0.55;
      dist += 0.06 * dp * dp;
      weight += 0.06;
    }
  }
  if (weight <= 1e-6) return 1e9;
  return dist / weight;
}

inline std::vector<size_t> FindSimilarTonePoints(
  const ToneMapSnapshot& snap, size_t anchorIdx,
  const std::vector<uint8_t>& eligibleMask, size_t maxResults = 24)
{
  std::vector<size_t> out;
  if (anchorIdx >= snap.points.size() || maxResults == 0) return out;
  const auto& anchor = snap.points[anchorIdx];
  std::unordered_set<std::string> seenHashes;
  if (!anchor.hash.empty()) seenHashes.insert(anchor.hash);

  struct Cand { double d2; uint32_t prio; size_t idx; };
  std::vector<Cand> cands;
  cands.reserve(snap.points.size());
  for (size_t i = 0; i < snap.points.size(); ++i)
  {
    if (i == anchorIdx) continue;
    if (!eligibleMask.empty() && (i >= eligibleMask.size() || !eligibleMask[i])) continue;
    const auto& p = snap.points[i];
    if (!p.hash.empty() && seenHashes.count(p.hash)) continue;
    const double d2 = ToneFeatureDistanceSq(anchor, p);
    if (!std::isfinite(d2) || d2 >= 1e8) continue; // Exclude incomparable candidates.
    cands.push_back({d2, p.priority, i});
  }
  if (cands.empty()) return out;

  std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) {
    if (a.d2 != b.d2) return a.d2 < b.d2;
    return a.prio < b.prio;
  });

  constexpr size_t kMinFloor = 3;
  const double d1 = cands.front().d2;
  const double cutoff = std::clamp(std::max(d1 * 5.0, d1 + 0.12), 0.18, 1.35);

  out.reserve(std::min(maxResults, cands.size()));
  for (const auto& c : cands)
  {
    const auto& p = snap.points[c.idx];
    if (!p.hash.empty() && !seenHashes.insert(p.hash).second) continue;
    if (out.size() >= kMinFloor && c.d2 > cutoff) break;
    out.push_back(c.idx);
    if (out.size() >= maxResults) break;
  }
  return out;
}

class ToneMapSpatialGrid
{
public:
  static constexpr int kGridN = 64;

  void Build(const std::vector<std::array<float, 2>>& coords, const std::vector<ToneMapPoint>& points)
  {
    for (auto& cell : mCells) cell.clear();
    const size_t n = std::min(coords.size(), points.size());
    for (size_t i = 0; i < n; ++i)
    {
      const int cx = CellIndex(coords[i][0]);
      const int cy = CellIndex(coords[i][1]);
      mCells[static_cast<size_t>(cy * kGridN + cx)].push_back(i);
    }
    for (auto& cell : mCells)
    {
      std::sort(cell.begin(), cell.end(), [&](size_t a, size_t b) {
        return points[a].priority < points[b].priority;
      });
    }
  }

  template<class MapToScreenX, class MapToScreenY>
  size_t FindNearest(const std::vector<std::array<float, 2>>& coords,
                     float screenX, float screenY, float maxRadiusPx,
                     float canvasL, float canvasT, float canvasR, float canvasB,
                     MapToScreenX toX, MapToScreenY toY,
                     const std::vector<uint8_t>& activeMask) const
  {
    if (coords.empty() || maxRadiusPx <= 0.f) return kToneMapNoPoint;
    size_t best = kToneMapNoPoint;
    float bestD2 = maxRadiusPx * maxRadiusPx;
    for (int cy = 0; cy < kGridN; ++cy)
    {
      const float cellTop = toY(static_cast<float>(cy) / static_cast<float>(kGridN));
      const float cellBot = toY(static_cast<float>(cy + 1) / static_cast<float>(kGridN));
      if (cellBot < screenY - maxRadiusPx || cellTop > screenY + maxRadiusPx) continue;
      for (int cx = 0; cx < kGridN; ++cx)
      {
        const auto& bucket = mCells[static_cast<size_t>(cy * kGridN + cx)];
        if (bucket.empty()) continue;
        const float cellL = toX(static_cast<float>(cx) / static_cast<float>(kGridN));
        const float cellR = toX(static_cast<float>(cx + 1) / static_cast<float>(kGridN));
        if (cellR < screenX - maxRadiusPx || cellL > screenX + maxRadiusPx) continue;
        for (size_t idx : bucket)
        {
          if (!activeMask.empty() && (idx >= activeMask.size() || !activeMask[idx])) continue;
          const float sx = toX(coords[idx][0]);
          const float sy = toY(coords[idx][1]);
          if (sx < canvasL || sx > canvasR || sy < canvasT || sy > canvasB) continue;
          const float dx = sx - screenX, dy = sy - screenY;
          const float d2 = dx * dx + dy * dy;
          if (d2 < bestD2) { bestD2 = d2; best = idx; }
        }
      }
    }
    return best;
  }

private:
  static int CellIndex(float v)
  {
    return std::clamp(static_cast<int>(v * static_cast<float>(kGridN)), 0, kGridN - 1);
  }
  std::array<std::vector<size_t>, kGridN * kGridN> mCells;
};

// Process-wide in-memory mirror of tone-map-cache.json so browser sidebar graphs,
// sort-by-gain/length, row previews, and main editor slot plots share cached features
// without re-parsing JSON on the UI thread.
class SharedToneCache
{
public:
  static SharedToneCache& Instance()
  {
    static SharedToneCache sInstance;
    return sInstance;
  }

  void EnsureLoaded(const std::filesystem::path& file)
  {
    if (file.empty()) return;
    {
      std::lock_guard<std::mutex> lock(mMutex);
      if (mLoaded && mLoadedFile == file) return;
    }
    auto disk = ReadToneMapCache(file);
    std::lock_guard<std::mutex> lock(mMutex);
    if (!mLoaded || mLoadedFile != file)
    {
      for (auto& [h, f] : disk.nam) mCache.nam.emplace(h, std::move(f));
      for (auto& [h, f] : disk.ir) mCache.ir.emplace(h, std::move(f));
      mLoaded = true;
      mLoadedFile = file;
      mGeneration.fetch_add(1, std::memory_order_release);
    }
  }

  void MergeFrom(const ToneMapCache& other)
  {
    std::lock_guard<std::mutex> lock(mMutex);
    bool changed = false;
    for (const auto& [h, f] : other.nam)
      if (mCache.nam.size() < kMaxToneMapCacheEntries || mCache.nam.count(h)) { mCache.nam[h] = f; changed = true; }
    for (const auto& [h, f] : other.ir)
      if (mCache.ir.size() < kMaxToneMapCacheEntries || mCache.ir.count(h)) { mCache.ir[h] = f; changed = true; }
    if (changed) mGeneration.fetch_add(1, std::memory_order_release);
  }

  void StoreNam(const std::string& hash, const std::string& pathKey, const NamToneFeatures& f)
  {
    std::lock_guard<std::mutex> lock(mMutex);
    if (hash.size() == 40) mCache.nam[hash] = f;
    if (!pathKey.empty())
    {
      if (mNamByPath.size() >= 256 && !mNamByPath.count(pathKey)) mNamByPath.clear();
      mNamByPath[pathKey] = f;
    }
    mGeneration.fetch_add(1, std::memory_order_release);
  }

  void StoreIr(const std::string& hash, const std::string& pathKey, const IrToneFeatures& f)
  {
    std::lock_guard<std::mutex> lock(mMutex);
    if (hash.size() == 40) mCache.ir[hash] = f;
    if (!pathKey.empty())
    {
      if (mIrByPath.size() >= 256 && !mIrByPath.count(pathKey)) mIrByPath.clear();
      mIrByPath[pathKey] = f;
    }
    mGeneration.fetch_add(1, std::memory_order_release);
  }

  std::optional<NamToneFeatures> LookupNam(const std::string& hash, const std::string& pathKey = {}) const
  {
    std::lock_guard<std::mutex> lock(mMutex);
    if (hash.size() == 40)
      if (auto it = mCache.nam.find(hash); it != mCache.nam.end()) return it->second;
    if (!pathKey.empty())
      if (auto it = mNamByPath.find(pathKey); it != mNamByPath.end()) return it->second;
    return std::nullopt;
  }

  std::optional<IrToneFeatures> LookupIr(const std::string& hash, const std::string& pathKey = {}) const
  {
    std::lock_guard<std::mutex> lock(mMutex);
    if (hash.size() == 40)
      if (auto it = mCache.ir.find(hash); it != mCache.ir.end()) return it->second;
    if (!pathKey.empty())
      if (auto it = mIrByPath.find(pathKey); it != mIrByPath.end()) return it->second;
    return std::nullopt;
  }

  uint64_t Generation() const { return mGeneration.load(std::memory_order_acquire); }

private:
  mutable std::mutex mMutex;
  ToneMapCache mCache;
  std::unordered_map<std::string, NamToneFeatures> mNamByPath;
  std::unordered_map<std::string, IrToneFeatures> mIrByPath;
  std::filesystem::path mLoadedFile;
  bool mLoaded = false;
  std::atomic<uint64_t> mGeneration{1};
};

// Sort NAM results by gain or IR results by decay. Keep the browser's order for
// ties and put unmeasured entries last in both directions. Return whether any
// results still need background analysis.
inline bool SortByToneMetric(std::vector<size_t>& results, const Snapshot& library, bool ascending,
                             const SharedToneCache& cache, const ToneMapSnapshot* map)
{
  if (map && map->sourceLibrary.get() != &library) map = nullptr;
  const auto measure = [&](size_t index) -> std::optional<double> {
    const auto& file = library.captures[index];
    if (file.kind == FileKind::NAM)
    {
      auto feat = cache.LookupNam(file.hash, PathText(file.path));
      if (!feat && map)
        if (const auto* point = map->FindCapture(index)) feat = point->nam;
      if (feat && feat->hasGain) return feat->hasMeasuredThd ? feat->gainThd30 : feat->gain01 * 100.;
    }
    else if (file.kind == FileKind::IR)
    {
      auto feat = cache.LookupIr(file.hash, PathText(file.path));
      if (!feat && map)
        if (const auto* point = map->FindCapture(index)) feat = point->ir;
      if (feat && feat->hasDecay) return feat->decayMs;
    }
    return std::nullopt;
  };

  struct Row { size_t index; std::optional<double> value; };
  std::vector<Row> rows;
  rows.reserve(results.size());
  for (auto index : results) rows.push_back({index, measure(index)});
  std::stable_sort(rows.begin(), rows.end(), [ascending](const Row& a, const Row& b) {
    if (!a.value || !b.value) return a.value && !b.value;
    return ascending ? *a.value < *b.value : *a.value > *b.value;
  });
  for (size_t i = 0; i < rows.size(); ++i) results[i] = rows[i].index;
  return !rows.empty() && !rows.back().value;
}

// Lightweight background analyzer for a single selected NAM or IR file so sidebar & slot
// graphs populate automatically even before a full Tone Map library scan has run.
class SingleToneAnalyzer
{
public:
  SingleToneAnalyzer() = default;
  ~SingleToneAnalyzer()
  {
    {
      std::lock_guard<std::mutex> lock(mMutex);
      mStop = true;
    }
    mCv.notify_one();
    if (mThread.joinable()) mThread.join();
  }
  SingleToneAnalyzer(const SingleToneAnalyzer&) = delete;
  SingleToneAnalyzer& operator=(const SingleToneAnalyzer&) = delete;

  void Configure(std::filesystem::path cacheFile, NamAnalyzerFn namFn, IrAnalyzerFn irFn)
  {
    std::lock_guard<std::mutex> lock(mMutex);
    mCacheFile = std::move(cacheFile);
    mNamFn = std::move(namFn);
    mIrFn = std::move(irFn);
  }

  void Request(const std::filesystem::path& path, const std::string& hash, FileKind kind)
  {
    if (path.empty() || (kind != FileKind::NAM && kind != FileKind::IR)) return;
    const std::string key = PathText(path);
    {
      std::lock_guard<std::mutex> lock(mMutex);
      if (mFailedKeys.count(key)) return;
      if (mPendingKey == key && mPendingKind == kind) return;
      mPendingPath = path;
      mPendingKey = key;
      mPendingHash = hash;
      mPendingKind = kind;
      ++mRequestId;
      if (!mThread.joinable()) mThread = std::thread([this] { Run(); });
    }
    mCv.notify_one();
  }

private:
  void Run()
  {
    uint64_t handled = 0;
    for (;;)
    {
      std::filesystem::path path, cacheFile;
      std::string key, hash;
      FileKind kind = FileKind::NAM;
      NamAnalyzerFn namFn;
      IrAnalyzerFn irFn;
      {
        std::unique_lock<std::mutex> lock(mMutex);
        mCv.wait(lock, [&] { return mStop || mRequestId != handled; });
        if (mStop) return;
        handled = mRequestId;
        path = mPendingPath;
        key = mPendingKey;
        hash = mPendingHash;
        kind = mPendingKind;
        cacheFile = mCacheFile;
        namFn = mNamFn;
        irFn = mIrFn;
      }
      try
      {
        if (kind == FileKind::NAM && namFn)
        {
          if (const auto feat = namFn(path))
          {
            SharedToneCache::Instance().StoreNam(hash, key, *feat);
            if (hash.size() == 40 && !cacheFile.empty())
            {
              ToneMapCache delta;
              delta.nam[hash] = *feat;
              WriteToneMapCache(cacheFile, delta);
            }
          }
          else
          {
            std::lock_guard<std::mutex> lock(mMutex);
            if (mFailedKeys.size() > 512) mFailedKeys.clear();
            mFailedKeys.insert(key);
          }
        }
        else if (kind == FileKind::IR && irFn)
        {
          if (const auto feat = irFn(path))
          {
            SharedToneCache::Instance().StoreIr(hash, key, *feat);
            if (hash.size() == 40 && !cacheFile.empty())
            {
              ToneMapCache delta;
              delta.ir[hash] = *feat;
              WriteToneMapCache(cacheFile, delta);
            }
          }
          else
          {
            std::lock_guard<std::mutex> lock(mMutex);
            if (mFailedKeys.size() > 512) mFailedKeys.clear();
            mFailedKeys.insert(key);
          }
        }
      }
      catch (...) {}
    }
  }

  std::mutex mMutex;
  std::condition_variable mCv;
  std::thread mThread;
  std::filesystem::path mCacheFile;
  NamAnalyzerFn mNamFn;
  IrAnalyzerFn mIrFn;
  std::filesystem::path mPendingPath;
  std::string mPendingKey, mPendingHash;
  FileKind mPendingKind = FileKind::NAM;
  uint64_t mRequestId = 0;
  bool mStop = false;
  std::unordered_set<std::string> mFailedKeys;
};

// Cancelable background sidecar + in-plugin audio analyzer worker with persistent cache.
class ToneMapWorker
{
public:
  ToneMapWorker() = default;
  ~ToneMapWorker()
  {
    Stop();
    if (mThread.joinable()) mThread.join();
  }
  ToneMapWorker(const ToneMapWorker&) = delete;
  ToneMapWorker& operator=(const ToneMapWorker&) = delete;

  void Configure(std::filesystem::path cacheFile, NamAnalyzerFn namAnalyzer, IrAnalyzerFn irAnalyzer)
  {
    std::lock_guard<std::mutex> lock(mMutex);
    mCacheFile = std::move(cacheFile);
    mNamAnalyzer = std::move(namAnalyzer);
    mIrAnalyzer = std::move(irAnalyzer);
  }

  uint64_t Request(std::shared_ptr<const Snapshot> library, FileKind kind, bool analyzeMissing)
  {
    uint64_t id = 0;
    {
      std::lock_guard<std::mutex> lock(mMutex);
      mPendingLibrary = std::move(library);
      mPendingKind = kind;
      mPendingAnalyze = analyzeMissing;
      id = ++mPendingId;
      mCancelCurrent.store(true, std::memory_order_relaxed);
      mRunning.store(true, std::memory_order_relaxed);
      if (!mThread.joinable())
        mThread = std::thread([this] { Run(); });
    }
    mCv.notify_one();
    return id;
  }

  void CancelActive()
  {
    std::lock_guard<std::mutex> lock(mMutex);
    mCancelledUpTo = mPendingId;
    mCancelCurrent.store(true, std::memory_order_relaxed);
    mRunning.store(false, std::memory_order_relaxed);
  }

  void Stop()
  {
    {
      std::lock_guard<std::mutex> lock(mMutex);
      mStop = true;
      mCancelledUpTo = mPendingId;
      mCancelCurrent.store(true, std::memory_order_relaxed);
    }
    mCv.notify_one();
  }

  std::shared_ptr<const ToneMapSnapshot> TakeResult()
  {
    std::lock_guard<std::mutex> lock(mMutex);
    return std::move(mResult);
  }

  bool Running() const { return mRunning.load(std::memory_order_relaxed); }
  size_t ProgressDone() const { return mProgressDone.load(std::memory_order_relaxed); }
  size_t ProgressTotal() const { return mProgressTotal.load(std::memory_order_relaxed); }

private:
  void Run()
  {
    uint64_t handled = 0;
    for (;;)
    {
      std::shared_ptr<const Snapshot> lib;
      FileKind kind = FileKind::NAM;
      bool analyze = false;
      uint64_t id = 0;
      std::filesystem::path cacheFile;
      NamAnalyzerFn namFn;
      IrAnalyzerFn irFn;
      {
        std::unique_lock<std::mutex> lock(mMutex);
        mCv.wait(lock, [&] { return mStop || mPendingId != handled; });
        if (mStop) return;
        lib = mPendingLibrary;
        kind = mPendingKind;
        analyze = mPendingAnalyze;
        id = mPendingId;
        cacheFile = mCacheFile;
        namFn = mNamAnalyzer;
        irFn = mIrAnalyzer;
        handled = id;
        if (id <= mCancelledUpTo)
        {
          if (id == mPendingId) mRunning.store(false, std::memory_order_relaxed);
          continue;
        }
        mCancelCurrent.store(false, std::memory_order_relaxed);
      }

      try
      {
        if (!mCacheLoaded && !cacheFile.empty())
        {
          mCache = ReadToneMapCache(cacheFile);
          mCacheLoaded = true;
          SharedToneCache::Instance().MergeFrom(mCache);
        }

        bool dirty = false;
        std::shared_ptr<const ToneMapSnapshot> built;
        if (lib)
        {
          // Fast pass first (sidecars + cache hits) so already-analyzed captures appear right away.
          if (analyze)
          {
            auto fast = BuildToneMap(*lib, kind, id, &mCache, {}, {}, nullptr, &mCancelCurrent);
            if (fast && !mCancelCurrent.load(std::memory_order_relaxed))
            {
              auto mutableFast = std::const_pointer_cast<ToneMapSnapshot>(fast);
              mutableFast->sourceLibrary = lib;
              std::lock_guard<std::mutex> lock(mMutex);
              if (id == mPendingId && id > mCancelledUpTo) mResult = std::move(fast);
            }
          }
          built = BuildToneMap(*lib, kind, id, &mCache,
                               analyze ? namFn : NamAnalyzerFn{},
                               analyze ? irFn : IrAnalyzerFn{},
                               &dirty, &mCancelCurrent, &mProgressDone, &mProgressTotal);
          if (built) std::const_pointer_cast<ToneMapSnapshot>(built)->sourceLibrary = lib;
        }
        if (dirty)
        {
          SharedToneCache::Instance().MergeFrom(mCache);
          if (!cacheFile.empty()) WriteToneMapCache(cacheFile, mCache);
        }

        std::lock_guard<std::mutex> lock(mMutex);
        if (id == mPendingId)
        {
          if (built && id > mCancelledUpTo) mResult = std::move(built);
          mRunning.store(false, std::memory_order_relaxed);
        }
      }
      catch (...)
      {
        std::lock_guard<std::mutex> lock(mMutex);
        if (id == mPendingId) mRunning.store(false, std::memory_order_relaxed);
      }
    }
  }

  std::mutex mMutex;
  std::condition_variable mCv;
  std::thread mThread;
  std::filesystem::path mCacheFile;
  NamAnalyzerFn mNamAnalyzer;
  IrAnalyzerFn mIrAnalyzer;
  ToneMapCache mCache;
  bool mCacheLoaded = false;
  std::shared_ptr<const Snapshot> mPendingLibrary;
  FileKind mPendingKind = FileKind::NAM;
  bool mPendingAnalyze = false;
  uint64_t mPendingId = 0;
  uint64_t mCancelledUpTo = 0;
  bool mStop = false;
  std::atomic<bool> mCancelCurrent{false};
  std::atomic<bool> mRunning{false};
  std::atomic<size_t> mProgressDone{0}, mProgressTotal{0};
  std::shared_ptr<const ToneMapSnapshot> mResult;
};

} // namespace nam_library
