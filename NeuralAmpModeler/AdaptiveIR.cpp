#include "AdaptiveIR.h"
#include "../AudioDSPTools/dsp/Resample.h"
#include "third_party/fftconvolver/FFTConvolver.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cmath>
#include <stdexcept>

namespace
{
std::atomic<uint64_t> gAdaptiveIRConstructions{0};
}

struct AdaptiveIR::Impl
{
  IRData data;
  double rate;
  int maxBlock, partition = 0;
  size_t length = 0;
  Backend backend = Backend::Direct;
  Mode mode;
  bool dirty = false;
  std::unique_ptr<dsp::ImpulseResponse> direct;
  fftconvolver::FFTConvolver fft;
  // The first tail coefficient belongs at frame 2048. Collecting one full
  // block before processing naturally supplies that delay, with no host latency.
  static constexpr size_t tailBlock = 2048;
  fftconvolver::FFTConvolver tail;
  std::vector<float> tailInput, tailOutput;
  size_t tailPosition = 0;
  std::vector<float> input, output;
  std::array<std::vector<double>, 2> results;
  std::array<double*, 2> pointers;

  Impl(const IRData& source, double sampleRate, int block, Mode selectedMode)
  : data(source)
  , rate(sampleRate)
  , maxBlock(block)
  , mode(selectedMode)
  {
    if ((mode != Mode::Cabinet && mode != Mode::Long) || maxBlock <= 0 || !std::isfinite(rate) || rate <= 0. || data.mRawAudio.empty()
        || !std::isfinite(data.mRawAudioSampleRate) || data.mRawAudioSampleRate <= 0.
        || !std::all_of(data.mRawAudio.begin(), data.mRawAudio.end(), [](float x) { return std::isfinite(x); }))
      throw std::invalid_argument("Invalid IR preparation data");
    for (size_t channel = 0; channel < results.size(); ++channel)
    {
      results[channel].assign(maxBlock, 0.);
      pointers[channel] = results[channel].data();
    }
    // Cabinet mode matches AudioDSPTools' interpolation, float rounding, cap and gain exactly.
    auto weights = ResampleTaps(data.mRawAudio, data.mRawAudioSampleRate, rate);
    length = std::min(weights.size(), mode == Mode::Long ? static_cast<size_t>(maximumSeconds * rate) : cabinetSamples);
    if (!length)
      throw std::invalid_argument("Empty resampled IR");
    weights.resize(length);
    if (length <= 64)
    {
      direct = std::make_unique<dsp::ImpulseResponse>(data, rate);
      double* silence = pointers[0];
      direct->Process(&silence, 1, maxBlock); // Allocate all history/outputs before audio.
      return;
    }
    backend = Backend::UniformFFT;
    partition = 32;
    while (partition * 2 <= std::min(maxBlock, 128))
      partition *= 2;
    const float gain = std::pow(10., -18 * .05) * 48000 / rate;
    for (auto& weight : weights)
      weight *= gain;
    input.assign(maxBlock, 0.f);
    output.assign(maxBlock, 0.f);
    const bool split = mode == Mode::Long && length > 8192;
    if (!fft.init(partition, weights.data(), split ? tailBlock : length))
      throw std::runtime_error("IR FFT preparation failed");
    if (split)
    {
      backend = Backend::TwoStageFFT;
      tailInput.assign(tailBlock, 0.f);
      tailOutput.assign(tailBlock, 0.f);
      if (!tail.init(tailBlock, weights.data() + tailBlock, length - tailBlock))
        throw std::runtime_error("IR tail FFT preparation failed");
    }
  }
};

std::vector<float> AdaptiveIR::ResampleTaps(std::span<const float> source, double sourceRate, double rate)
{
  if (sourceRate == rate)
    return {source.begin(), source.end()};
  std::vector<float> padded(source.size() + 2, 0.f), weights;
  std::copy(source.begin(), source.end(), padded.begin() + 1);
  dsp::ResampleCubic<float>(padded, sourceRate, rate, 0., weights);
  return weights;
}

AdaptiveIR::AdaptiveIR(const IRData& data, double sampleRate, int maxBlock, Mode mode)
: mImpl(std::make_unique<Impl>(data, sampleRate, maxBlock, mode))
{
  gAdaptiveIRConstructions.fetch_add(1, std::memory_order_relaxed);
}
AdaptiveIR::~AdaptiveIR() = default;
AdaptiveIR::IRData AdaptiveIR::GetData() const
{ return mImpl->data; }
double AdaptiveIR::GetSampleRate() const
{ return mImpl->rate; }
AdaptiveIR::Backend AdaptiveIR::GetBackend() const
{ return mImpl->backend; }
size_t AdaptiveIR::Length() const
{ return mImpl->length; }
int AdaptiveIR::MaxBlock() const
{ return mImpl->maxBlock; }
int AdaptiveIR::PartitionSize() const
{ return mImpl->partition; }
AdaptiveIR::Mode AdaptiveIR::GetMode() const
{ return mImpl->mode; }
bool AdaptiveIR::NeedsReset(double sampleRate, int maxBlock) const
{ return mImpl->dirty || mImpl->rate != sampleRate || mImpl->maxBlock != maxBlock; }
uint64_t AdaptiveIR::ConstructionCount()
{ return gAdaptiveIRConstructions.load(std::memory_order_relaxed); }
double** AdaptiveIR::Process(double** input, size_t channels, size_t frames)
{
  auto& state = *mImpl;
  // Public host boundaries reject oversized buffers before any processor runs.
  assert(frames <= static_cast<size_t>(state.maxBlock) && channels <= state.pointers.size());
  if (!frames || !channels || frames > static_cast<size_t>(state.maxBlock) || channels > state.pointers.size())
    return state.pointers.data();
  state.dirty = true;
  if (state.backend == Backend::Direct)
  {
    auto* mono = input[0];
    std::copy_n(state.direct->Process(&mono, 1, frames)[0], frames, state.pointers[0]);
  }
  else
  {
    for (size_t i = 0; i < frames; ++i)
      state.input[i] = static_cast<float>(input[0][i]);
    state.fft.process(state.input.data(), state.output.data(), frames);
    if (state.backend == Backend::TwoStageFFT)
      for (size_t offset = 0; offset < frames;)
      {
        const size_t count = std::min(frames - offset, Impl::tailBlock - state.tailPosition);
        // Older input spectra are already known. Spread their products over
        // collection of this block; only its new FFT/product/IFFT must finish
        // at the boundary. The tail still starts at its original frame 2048.
        state.tail.prepareForBlock(state.tailPosition + count);
        for (size_t i = 0; i < count; ++i)
        {
          state.output[offset + i] += state.tailOutput[state.tailPosition + i];
          state.tailInput[state.tailPosition + i] = state.input[offset + i];
        }
        state.tailPosition += count;
        offset += count;
        if (state.tailPosition == Impl::tailBlock)
        {
          state.tail.process(state.tailInput.data(), state.tailOutput.data(), Impl::tailBlock);
          state.tailPosition = 0;
        }
      }
    std::copy_n(state.output.data(), frames, state.pointers[0]);
  }
  // Preserve the old processor's mono-kernel API. Stereo uses separate objects.
  for (size_t channel = 1; channel < channels; ++channel)
    std::copy_n(state.pointers[0], frames, state.pointers[channel]);
  return state.pointers.data();
}
