// Offline analysis of the source WAV. The plugin only reads the resulting JSON.
#include "third_party/fftconvolver/AudioFFT.h"
#include "wav.h"
#include "json.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace
{
using Json = nlohmann::json;
constexpr double kMaxSeconds = 30.;
constexpr double kFloorDb = -120.;

Json AnalyzeIR(const std::string& path)
{
  std::error_code error;
  const auto bytes = std::filesystem::file_size(std::filesystem::u8path(path), error);
  if (error || bytes > 128u * 1024 * 1024) throw std::runtime_error("Use a readable IR WAV no larger than 128 MiB");
  std::vector<float> left, right;
  double rate = 0.;
  const auto result = dsp::wav::LoadIR(path.c_str(), left, right, rate);
  if (result != dsp::wav::LoadReturnCode::SUCCESS) throw std::runtime_error(dsp::wav::GetMsgForLoadReturnCode(result));
  if (left.empty() || !(rate >= 8000. && rate <= 384000.))
    throw std::runtime_error("Use a nonempty mono or stereo WAV at 8 to 384 kHz");
  const auto count = std::min(left.size(), static_cast<size_t>(kMaxSeconds * rate));
  const bool stereo = !right.empty();
  const auto energyAt = [&](size_t i) {
    const double l = left[i], r = stereo ? right[i] : 0.;
    return l * l + r * r;
  };
  double peak = 0., energy = 0.;
  size_t peakFrame = 0;
  for (size_t i = 0; i < count; ++i)
  {
    const double sampleEnergy = energyAt(i);
    if (!std::isfinite(sampleEnergy)) throw std::runtime_error("The WAV contains a nonfinite sample");
    energy += sampleEnergy;
    const double samplePeak = std::max(std::abs(left[i]), stereo ? std::abs(right[i]) : 0.f);
    if (samplePeak > peak) { peak = samplePeak; peakFrame = i; }
  }
  if (!(energy > 0.)) throw std::runtime_error("The IR contains no signal in the first 30 seconds");

  // Average FFT-bin power over one-twelfth octave bands. Keep a single reference for stereo.
  const auto size = std::bit_ceil(std::max(count, static_cast<size_t>(std::ceil(rate))));
  audiofft::AudioFFT fft;
  fft.init(size);
  const auto bins = audiofft::AudioFFT::ComplexSize(size);
  const auto binWidth = rate / static_cast<double>(size);
  std::vector<float> buffer(size), real(bins), imag(bins);
  struct Band { double center; size_t first, last; };
  std::vector<Band> bands;
  const auto upper = std::min(20000., rate / 2.);
  const auto halfBand = std::exp2(1. / 24.);
  for (int i = 0;; ++i)
  {
    const auto hz = 30. * std::exp2(i / 12.);
    if (hz > upper) break;
    const auto first = static_cast<size_t>(std::ceil(hz / halfBand / binWidth));
    const auto last = std::min(bins - 1, static_cast<size_t>(std::floor(hz * halfBand / binWidth)));
    if (first <= last) bands.push_back({hz, first, last});
  }
  std::vector<std::vector<double>> spectra;
  double reference = 0.;
  for (const auto* channel : {&left, &right})
  {
    if (channel->empty()) break;
    // Scale before the float FFT, including float WAVs with unusually high or low levels.
    std::transform(channel->begin(), channel->begin() + count, buffer.begin(),
                   [peak](float sample) { return static_cast<float>(sample / peak); });
    fft.fft(buffer.data(), real.data(), imag.data());
    auto& spectrum = spectra.emplace_back();
    for (const auto& band : bands)
    {
      double power = 0.;
      for (size_t i = band.first; i <= band.last; ++i)
        power += static_cast<double>(real[i]) * real[i] + static_cast<double>(imag[i]) * imag[i];
      spectrum.push_back(power / static_cast<double>(band.last - band.first + 1));
      reference = std::max(reference, spectrum.back());
    }
  }
  Json response = Json::array();
  if (reference > 0.)
    for (size_t i = 0; i < bands.size(); ++i)
    {
      Json db = Json::array();
      for (const auto& spectrum : spectra)
        db.push_back(10. * std::log10(std::max(1.e-12, spectrum[i] / reference)));
      response.push_back({{"frequency_hz", bands[i].center}, {"relative_db", std::move(db)}});
    }

  // Accumulate energy from the end so quiet tails retain precision. Include both endpoints.
  const auto steps = std::min<size_t>(64, count);
  std::vector<double> decay(steps + 1, kFloorDb);
  size_t step = steps, energy95Frame = count;
  double remaining = 0.;
  for (size_t i = count; i > 0; --i)
  {
    remaining += energyAt(i - 1);
    if (remaining <= .05 * energy) energy95Frame = i - 1;
    if (i - 1 == (step - 1) * count / steps)
    {
      --step;
      decay[step] = 10. * std::log10(std::clamp(remaining / energy, 1.e-12, 1.));
    }
  }
  decay.front() = 0.;
  Json energyDecay = Json::array();
  for (size_t i = 0; i < decay.size(); ++i)
    energyDecay.push_back({{"time_seconds", (i * count / steps) / rate}, {"remaining_db", decay[i]}});

  return {{"schema", 1}, {"kind", "ir"}, {"sample_rate_hz", rate}, {"channels", stereo ? 2 : 1},
          {"source_duration_seconds", left.size() / rate}, {"duration_seconds", count / rate},
          {"peak_seconds", peakFrame / rate}, {"energy_95_seconds", energy95Frame / rate},
          {"frequency_response", std::move(response)}, {"energy_decay", std::move(energyDecay)}};
}
} // namespace

int main()
{
  try
  {
    const auto request = Json::parse(std::cin);
    std::cout << AnalyzeIR(request.at("model_path").get<std::string>()).dump() << '\n';
  }
  catch (const std::exception& error)
  {
    std::cerr << error.what() << '\n';
    return 1;
  }
}
