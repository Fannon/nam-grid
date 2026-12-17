// Offline NAM measurements. This executable links NAM Core, never the plugin.
#include "get_dsp.h"
#include "slimmable.h"
#include "../nam-a2-engine/adapters/nam-core/a2_engine_install.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <numbers>
#include <stdexcept>
#include <vector>

namespace
{
using Json = nlohmann::json;
constexpr int blockSize = 128;
constexpr int maxHarmonic = 10;

struct Measurement
{
  double sum = 0., power = 0., peak = 0.;
  std::array<double, maxHarmonic> cosine{}, sine{};

  void Add(double sample, double phase, int harmonics)
  {
    if (!std::isfinite(sample)) throw std::runtime_error("The capture returned a non-finite sample");
    sum += sample;
    power += sample * sample;
    peak = std::max(peak, std::abs(sample));
    for (int h = 0; h < harmonics; ++h)
    {
      cosine[h] += sample * std::cos((h + 1) * phase);
      sine[h] += sample * std::sin((h + 1) * phase);
    }
  }
};

Json Decibels(double ratio)
{
  return ratio > 0. && std::isfinite(ratio) ? Json(20. * std::log10(ratio)) : Json(nullptr);
}

Json Probe(const nam::dspData& capture, double rate, int points, double hz, double inputDbfs)
{
  // Fresh state for each probe makes the result independent of sweep order.
  auto config = capture; // Core moves the weights out of the config.
  auto model = nam::get_dsp(config, {.prewarm = false});
  if (auto* slimmable = dynamic_cast<nam::SlimmableModel*>(model.get())) slimmable->SetSlimmableSize(1.);
  model->ResetAndPrewarm(rate, blockSize);

  // Use an integer number of cycles so the fundamental, harmonics and DC
  // are separated without leakage. Report the frequency actually measured.
  const int cycles = std::max(1, static_cast<int>(std::lround(hz * points / rate)));
  const double frequency = cycles * rate / points;
  const int harmonics = std::min(maxHarmonic, (points / 2 - 1) / cycles);
  const double amplitude = std::pow(10., inputDbfs / 20.);
  const double inputRms = amplitude / std::numbers::sqrt2;
  const double phaseStep = 2. * std::numbers::pi * cycles / points;
  const int outputCount = model->NumOutputChannels();
  std::array<NAM_SAMPLE, blockSize> input{};
  std::vector<std::array<NAM_SAMPLE, blockSize>> output(outputCount);
  std::vector<NAM_SAMPLE*> outputPointers;
  for (auto& channel : output) outputPointers.push_back(channel.data());
  NAM_SAMPLE* inputPointer[] = {input.data()};
  std::vector<Measurement> totals(outputCount);
  for (int offset = 0; offset < 2 * points; offset += blockSize)
  {
    const int count = std::min(blockSize, 2 * points - offset);
    for (int i = 0; i < count; ++i)
      input[i] = static_cast<NAM_SAMPLE>(amplitude * std::sin(phaseStep * ((offset + i) % points)));
    model->process(inputPointer, outputPointers.data(), count);
    for (int i = std::max(0, points - offset); i < count; ++i)
      for (int channel = 0; channel < outputCount; ++channel)
        totals[channel].Add(output[channel][i], phaseStep * (offset + i - points), harmonics);
  }

  auto channels = Json::array();
  for (const auto& m : totals)
  {
    const double mean = m.sum / points;
    const double outputRms = std::sqrt(std::max(0., m.power / points - mean * mean));
    const auto harmonicRmsSquared = [&](int h) {
      return 2. * (m.cosine[h] * m.cosine[h] + m.sine[h] * m.sine[h]) / (double(points) * points);
    };
    const double fundamental = harmonicRmsSquared(0);
    double distortion = 0.;
    for (int h = 1; h < harmonics; ++h) distortion += harmonicRmsSquared(h);
    channels.push_back({
      {"ac_rms_dbfs", Decibels(outputRms)}, {"peak_dbfs", Decibels(m.peak)},
      {"gain_db", Decibels(outputRms / inputRms)},
      {"fundamental_gain_db", Decibels(std::sqrt(fundamental) / inputRms)},
      {"thd_percent", fundamental > 1.e-24 && harmonics > 1 ? Json(100. * std::sqrt(distortion / fundamental)) : Json(nullptr)}
    });
  }
  return {{"frequency_hz", frequency}, {"input_peak_dbfs", inputDbfs}, {"channels", std::move(channels)}};
}

Json Profile(const std::filesystem::path& path)
{
  nam_a2_engine::install();
  nam::dspData capture;
  auto model = nam::get_dsp(path, capture, {.prewarm = false});
  const int outputs = model->NumOutputChannels();
  if (model->NumInputChannels() != 1 || outputs > 8)
    throw std::runtime_error("The profiler supports mono-input captures with up to eight outputs");
  const double reported = model->GetExpectedSampleRate();
  model.reset();
  const bool assumed = !std::isfinite(reported) || reported <= 0.;
  const double rate = assumed ? 48000. : reported;
  if (rate < 8000. || rate > 384000.)
    throw std::runtime_error("The profiler supports sample rates from 8 to 384 kHz");
  const int points = static_cast<int>(std::lround(rate * .25));
  Json metadata = Json::object();
  if (capture.metadata.is_object())
    for (const auto* key : {"name", "gear_make", "gear_model", "modeled_by", "loudness", "input_level_dbu", "output_level_dbu"})
      if (auto item = capture.metadata.find(key); item != capture.metadata.end() && (item->is_string() || item->is_number()))
        metadata[key] = *item;

  Json response = Json::array();
  for (const double level : {-30., -12.})
    for (const double hz : {31.5, 40., 50., 63., 80., 100., 125., 160., 200., 250., 315., 400., 500., 630.,
                            800., 1000., 1250., 1600., 2000., 2500., 3150., 4000., 5000., 6300., 8000.,
                            10000., 12500., 16000.})
      if (hz <= .45 * rate) response.push_back(Probe(capture, rate, points, hz, level));
  Json drive = Json::array();
  for (const double level : {-42., -36., -30., -24., -18., -12., -9., -6., -3., 0.})
    drive.push_back(Probe(capture, rate, points, 1000., level));
  return {{"schema", 1}, {"architecture", capture.architecture}, {"model_version", capture.version},
          {"sample_rate_hz", rate}, {"assumed_sample_rate", assumed}, {"metadata", std::move(metadata)},
          {"output_channels", outputs}, {"window_seconds", points / rate},
          {"frequency_response", std::move(response)}, {"gain_sweep", std::move(drive)}};
}
} // namespace

int main()
{
  // JSON over stdin preserves Unicode paths on Windows without depending on
  // the console code page. Keep Core diagnostics separate from the JSON report.
  std::ostream result(std::cout.rdbuf());
  std::cout.rdbuf(std::cerr.rdbuf());
  try
  {
    const auto request = Json::parse(std::cin);
    const auto pathText = request.at("model_path").get<std::string>();
    const std::filesystem::path path(std::u8string(pathText.begin(), pathText.end()));
    result << Profile(path).dump(2, ' ', true) << '\n';
    return 0;
  }
  catch (const std::exception& error)
  {
    std::cerr << "Capture profile: " << error.what() << '\n';
    return 1;
  }
}
