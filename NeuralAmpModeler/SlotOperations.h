#pragma once
#include "NAMStage.h"
#include "ResponseFFT.h"
#include "SlotDefaults.h"
#include "UserPaths.h"
#include "../NeuralAmpModelerCore/NAM/get_dsp.h"
#include "../nam-a2-engine/adapters/nam-core/a2_engine_install.h"
#include <mutex>

inline void EnsureA2EngineInstalled()
{
  static std::once_flag once;
  std::call_once(once, [] { nam_a2_engine::install(); });
}

enum class SlotEditMode
{
  Copy,
  Move,
  Swap
};
struct SlotConfig
{
  SlotEffect effect = SlotEffect::NAM;
  noise_print::Profile noiseProfile;
  std::string path;
  std::string hash;
  std::string pathB;
  std::string hashB;
  // NAM in/trim/on, gate x3, compressor x3, Tone EQ x3, Cut EQ x3, IR level, Full quality.
  SlotValues values = SlotDefaultValues(effect);
};
struct PreparedSlot
{
  SlotConfig config;
  std::unique_ptr<NAMStage::Prepared> dsp;
  grid_response_fft::IRPreview irPreview{};
};

enum class IRLengthChoice { Keep, Detect };

// Control thread only. Prepare every affected resource before changing any slot.
// `preloaded` replaces loading config.path for a NAM slot (the MPC build reads files itself).
// `computePreview` skips the desktop UI's IR response FFT when the host has no response plot.
inline PreparedSlot PrepareSlot(SlotConfig config, double rate, int block, IRLengthChoice irLength = IRLengthChoice::Keep,
                                std::unique_ptr<nam::DSP> preloaded = {}, bool computePreview = true)
{
  if (!IsValidSlotEffect(config.effect))
    throw std::runtime_error("Invalid slot effect");
  auto p = std::make_unique<NAMStage::Prepared>();
  p->effect = config.effect;
  grid_response_fft::IRPreview irPreview;
  if (!config.pathB.empty() && config.effect != SlotEffect::CabinetIR)
    throw std::runtime_error("This effect does not use a second IR file");
  if (!config.path.empty() && config.effect == SlotEffect::NAM)
  {
    if (!preloaded)
      EnsureA2EngineInstalled();
    auto model = preloaded ? std::move(preloaded) : nam::get_dsp(user_paths::FromUtf8(config.path));
    if (model->NumInputChannels() != 1 || model->NumOutputChannels() != 1)
      throw std::runtime_error("NAM slots require a mono input and output model");
    p->model = std::make_unique<ResamplingNAM>(std::move(model), rate, /*deferLinearReset=*/true);
    if (auto* slimmable = p->model->GetSlimmableModel())
      slimmable->SetSlimmableSize(config.values[16]); // Core explicitly forbids this on audio.
  }
  else if (config.effect == SlotEffect::CabinetIR && (!config.path.empty() || !config.pathB.empty()))
  {
    const auto loadWav = [](const std::string& filePath, dsp::ImpulseResponse::IRData& left, std::vector<float>& right) {
      const auto status = dsp::wav::LoadIR(filePath.c_str(), left.mRawAudio, right, left.mRawAudioSampleRate);
      if (status != dsp::wav::LoadReturnCode::SUCCESS)
        throw std::runtime_error(dsp::wav::GetMsgForLoadReturnCode(status));
      if (left.mRawAudio.empty() || !std::isfinite(left.mRawAudioSampleRate) || left.mRawAudioSampleRate <= 0.
          || !std::all_of(left.mRawAudio.begin(), left.mRawAudio.end(), [](float x) { return std::isfinite(x); }))
        throw std::runtime_error("Invalid or empty impulse response");
      if (!std::all_of(right.begin(), right.end(), [](float x) { return std::isfinite(x); }))
        throw std::runtime_error("Invalid impulse response");
    };
    const double previewRate = rate > 0. ? rate : 48000.;
    dsp::ImpulseResponse::IRData dataA, dataB;
    std::vector<float> rightA, rightB;
    if (!config.path.empty())
      loadWav(config.path, dataA, rightA);
    if (!config.pathB.empty())
      loadWav(config.pathB, dataB, rightB);
    if (irLength == IRLengthChoice::Detect)
    {
      const auto hasLongTail = [previewRate](const auto& left, const auto& right) {
        if (left.mRawAudio.empty()) return false;
        const auto limit = std::ceil(AdaptiveIR::cabinetSamples * left.mRawAudioSampleRate / previewRate);
        if (limit >= left.mRawAudio.size()) return false;
        const auto cutoff = static_cast<size_t>(limit);
        // Ignore padding and residual noise below -60 dB relative to each channel's peak.
        const auto hasTail = [cutoff](const auto& taps) {
          if (taps.size() <= cutoff) return false;
          float peak = 0.f;
          for (float tap : taps) peak = std::max(peak, std::abs(tap));
          return std::any_of(taps.begin() + cutoff, taps.end(), [peak](float tap) {
            return std::abs(tap) > peak * .001f;
          });
        };
        return hasTail(left.mRawAudio) || hasTail(right);
      };
      config.values[17 + uIRLength] = static_cast<int>(hasLongTail(dataA, rightA) || hasLongTail(dataB, rightB)
        ? AdaptiveIR::Mode::Long : AdaptiveIR::Mode::Cabinet);
    }
    const auto mode = static_cast<AdaptiveIR::Mode>(config.values[17 + uIRLength]);
    if (computePreview)
    {
      if (!dataA.mRawAudio.empty() && !dataB.mRawAudio.empty())
        irPreview = grid_response_fft::ComputeDualIRPreview(
          dataA.mRawAudio, rightA, dataA.mRawAudioSampleRate,
          dataB.mRawAudio, rightB, dataB.mRawAudioSampleRate,
          previewRate, mode == AdaptiveIR::Mode::Long, AdaptiveIR::maximumSeconds);
      else if (!dataA.mRawAudio.empty())
        irPreview = grid_response_fft::ComputeIRPreview(
          dataA.mRawAudio, rightA, dataA.mRawAudioSampleRate,
          previewRate, mode == AdaptiveIR::Mode::Long, AdaptiveIR::maximumSeconds);
      else
        irPreview = grid_response_fft::ComputeIRPreview(
          dataB.mRawAudio, rightB, dataB.mRawAudioSampleRate,
          previewRate, mode == AdaptiveIR::Mode::Long, AdaptiveIR::maximumSeconds);
    }
    if (!dataA.mRawAudio.empty())
    {
      if (!rightA.empty())
        p->rightIRData = std::make_unique<AdaptiveIR::IRData>(AdaptiveIR::IRData{std::move(rightA), dataA.mRawAudioSampleRate});
      p->ir = std::make_unique<AdaptiveIR>(dataA, rate, block, mode);
    }
    if (!dataB.mRawAudio.empty())
    {
      if (!rightB.empty())
        p->rightIRBData = std::make_unique<AdaptiveIR::IRData>(AdaptiveIR::IRData{std::move(rightB), dataB.mRawAudioSampleRate});
      p->irB = std::make_unique<AdaptiveIR>(dataB, rate, block, mode);
    }
  }
  else if (!config.path.empty())
    throw std::runtime_error("This effect does not use a file");
  p->Reset(rate, block);
  if (config.effect == SlotEffect::NoisePrint)
    p->EnsureNoise().Restore(config.noiseProfile);
  else
    config.noiseProfile = {};
  if (p->latency > 16384)
    throw std::runtime_error("Model conversion delay exceeds the grid's supported range");
  return {std::move(config), std::move(p), irPreview};
}

struct PreparedSlotEdit
{
  PreparedSlot destination;
  std::unique_ptr<PreparedSlot> source;
};
inline PreparedSlotEdit PrepareSlotEdit(const SlotConfig& source, const SlotConfig& destination, SlotEditMode mode,
                                        double rate, int block)
{
  if (mode < SlotEditMode::Copy || mode > SlotEditMode::Swap)
    throw std::runtime_error("Invalid slot operation");
  PreparedSlotEdit result{PrepareSlot(source, rate, block), nullptr};
  if (mode != SlotEditMode::Copy)
    result.source =
      std::make_unique<PreparedSlot>(PrepareSlot(mode == SlotEditMode::Swap ? destination : SlotConfig{}, rate, block));
  return result;
}
