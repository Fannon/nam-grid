#pragma once
#include "ToneMap.h"
#include "../NeuralAmpModelerCore/NAM/get_dsp.h"
#include "../NeuralAmpModelerCore/NAM/slimmable.h"
#include "third_party/fftconvolver/AudioFFT.h"
#include "../AudioDSPTools/dsp/wav.h"
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <filesystem>
#include <optional>
#include <vector>

namespace nam_library
{

// Fast in-plugin NAM capture analyzer for the 2D Tone Map (~0.45 s of audio per capture,
// ~70x faster than the 66-probe offline report; runs only on background worker threads).
inline std::optional<NamToneFeatures> AnalyzeNamFast(const std::filesystem::path& path)
{
  try
  {
    nam::dspData capture;
    auto model = nam::get_dsp(path, capture, {.prewarm = false});
    if (!model || model->NumInputChannels() != 1 || model->NumOutputChannels() < 1) return std::nullopt;
    if (auto* slimmable = dynamic_cast<nam::SlimmableModel*>(model.get()))
      slimmable->SetSlimmableSize(1.);
    const double reported = model->GetExpectedSampleRate();
    const double rate = (std::isfinite(reported) && reported >= 8000. && reported <= 384000.) ? reported : 48000.;
    constexpr int kBlock = 128;
    model->ResetAndPrewarm(rate, kBlock);

    const int outputs = model->NumOutputChannels();
    std::array<NAM_SAMPLE, kBlock> inBuf{};
    std::vector<std::array<NAM_SAMPLE, kBlock>> outBufs(static_cast<size_t>(outputs));
    std::vector<NAM_SAMPLE*> outPtrs(static_cast<size_t>(outputs));
    for (int ch = 0; ch < outputs; ++ch) outPtrs[static_cast<size_t>(ch)] = outBufs[static_cast<size_t>(ch)].data();
    NAM_SAMPLE* inPtr[] = {inBuf.data()};

    // 1. Quiet Schroeder-phase 16-tone multisine at -30 dBFS peak for frequency response.
    constexpr size_t kFftSize = 8192;
    constexpr size_t kWarmup = 2048;
    constexpr double kPi = 3.14159265358979323846;
    static constexpr std::array<double, 16> kTargetHz = {
      63., 90., 125., 180., 250., 355., 500., 710.,
      1000., 1400., 2000., 2800., 4000., 5600., 8000., 11200.
    };
    const double upperHz = std::min(12000., 0.42 * rate);
    struct BinTone { int bin; double hz; double phase; };
    std::vector<BinTone> tones;
    tones.reserve(kTargetHz.size());
    for (size_t i = 0; i < kTargetHz.size(); ++i)
    {
      if (kTargetHz[i] > upperHz) break;
      int bin = std::max(2, static_cast<int>(std::lround(kTargetHz[i] * static_cast<double>(kFftSize) / rate)));
      // Keep bins distinct and odd-numbered where possible to minimize 2nd-order overlap.
      if ((bin & 1) == 0) ++bin;
      if (!tones.empty() && bin <= tones.back().bin) bin = tones.back().bin + 2;
      if (static_cast<size_t>(bin) >= kFftSize / 2 - 2) break;
      const double phase = -kPi * static_cast<double>(i * (i + 1)) / static_cast<double>(kTargetHz.size());
      tones.push_back({bin, static_cast<double>(bin) * rate / static_cast<double>(kFftSize), phase});
    }

    std::vector<float> multi(kFftSize, 0.f);
    double peak = 0.;
    for (size_t n = 0; n < kFftSize; ++n)
    {
      double s = 0.;
      for (const auto& t : tones)
        s += std::sin(2. * kPi * static_cast<double>(t.bin * n) / static_cast<double>(kFftSize) + t.phase);
      multi[n] = static_cast<float>(s);
      peak = std::max(peak, std::abs(s));
    }
    const double targetPeak = std::pow(10., -30. / 20.);
    const double scale = peak > 1e-12 ? (targetPeak / peak) : 0.;
    for (float& s : multi) s = static_cast<float>(s * scale);

    std::vector<float> captured(kFftSize, 0.f);
    const size_t totalMulti = kWarmup + kFftSize;
    for (size_t offset = 0; offset < totalMulti; offset += kBlock)
    {
      const int count = static_cast<int>(std::min<size_t>(kBlock, totalMulti - offset));
      for (int i = 0; i < count; ++i)
        inBuf[static_cast<size_t>(i)] = static_cast<NAM_SAMPLE>(multi[(offset + static_cast<size_t>(i)) % kFftSize]);
      model->process(inPtr, outPtrs.data(), count);
      for (int i = 0; i < count; ++i)
      {
        const size_t idx = offset + static_cast<size_t>(i);
        if (idx >= kWarmup)
        {
          const double y = outBufs[0][static_cast<size_t>(i)];
          if (!std::isfinite(y)) return std::nullopt;
          captured[idx - kWarmup] = static_cast<float>(y);
        }
      }
    }

    audiofft::AudioFFT fft;
    fft.init(kFftSize);
    const size_t complexSize = audiofft::AudioFFT::ComplexSize(kFftSize);
    std::vector<float> reIn(complexSize), imIn(complexSize), reOut(complexSize), imOut(complexSize);
    fft.fft(multi.data(), reIn.data(), imIn.data());
    fft.fft(captured.data(), reOut.data(), imOut.data());

    CaptureProfile prof;
    prof.response[0].reserve(tones.size());
    for (const auto& t : tones)
    {
      const size_t b = static_cast<size_t>(t.bin);
      const double inMag = std::hypot(static_cast<double>(reIn[b]), static_cast<double>(imIn[b]));
      const double outMag = std::hypot(static_cast<double>(reOut[b]), static_cast<double>(imOut[b]));
      if (inMag > 1e-12 && outMag > 1e-12)
        prof.response[0].push_back({t.hz, 20. * std::log10(outMag / inMag)});
    }

    // 2. Three short 1 kHz bursts at -42, -30, -12 dBFS for THD & compression.
    constexpr int kBurstPts = 2048;
    constexpr int kMaxHarmonic = 10;
    const int cycles = std::max(1, static_cast<int>(std::lround(1000. * kBurstPts / rate)));
    const int harmonics = std::min(kMaxHarmonic, (kBurstPts / 2 - 1) / cycles);
    const double phaseStep = 2. * kPi * cycles / kBurstPts;

    for (const double dbfs : {-42., -30., -12.})
    {
      // Reset stateful models between probes so prior burst history never skews the next level.
      model->ResetAndPrewarm(rate, kBlock);
      const double amp = std::pow(10., dbfs / 20.);
      const double inRms = amp / std::sqrt(2.);
      std::array<double, kMaxHarmonic> cosAcc{}, sinAcc{};
      for (int offset = 0; offset < 2 * kBurstPts; offset += kBlock)
      {
        const int count = std::min(kBlock, 2 * kBurstPts - offset);
        for (int i = 0; i < count; ++i)
          inBuf[static_cast<size_t>(i)] = static_cast<NAM_SAMPLE>(amp * std::sin(phaseStep * ((offset + i) % kBurstPts)));
        model->process(inPtr, outPtrs.data(), count);
        for (int i = std::max(0, kBurstPts - offset); i < count; ++i)
        {
          const double y = outBufs[0][static_cast<size_t>(i)];
          if (!std::isfinite(y)) return std::nullopt;
          const double ph = phaseStep * (offset + i - kBurstPts);
          for (int h = 0; h < harmonics; ++h)
          {
            cosAcc[static_cast<size_t>(h)] += y * std::cos((h + 1) * ph);
            sinAcc[static_cast<size_t>(h)] += y * std::sin((h + 1) * ph);
          }
        }
      }
      auto harmSq = [&](int h) {
        const double c = cosAcc[static_cast<size_t>(h)], s = sinAcc[static_cast<size_t>(h)];
        return 2. * (c * c + s * s) / (static_cast<double>(kBurstPts) * kBurstPts);
      };
      const double fundSq = harmSq(0);
      double distSq = 0.;
      for (int h = 1; h < harmonics; ++h) distSq += harmSq(h);
      CaptureProfileSweepPoint sp;
      sp.inputDbfs = dbfs;
      if (fundSq > 1e-24)
      {
        sp.fundamentalGainDb = 20. * std::log10(std::sqrt(fundSq) / inRms);
        if (harmonics > 1) sp.thdPercent = 100. * std::sqrt(distSq / fundSq);
      }
      prof.characterSweep.push_back(sp);
    }

    return ExtractNamToneFeatures(prof);
  }
  catch (...)
  {
    return std::nullopt;
  }
}

// Fast in-plugin WAV IR analyzer (< 0.5 ms per cabinet IR; runs on background worker threads).
inline std::optional<IrToneFeatures> AnalyzeIrFast(const std::filesystem::path& path)
{
  std::error_code ec;
  const auto bytes = std::filesystem::file_size(path, ec);
  if (ec || bytes == 0 || bytes > 64u * 1024u * 1024u) return std::nullopt;

  std::vector<float> left, right;
  double rate = 0.;
  const auto utf8 = PathText(path);
  if (dsp::wav::LoadIR(utf8.c_str(), left, right, rate) != dsp::wav::LoadReturnCode::SUCCESS)
    return std::nullopt;
  if (left.empty() || !(rate >= 8000. && rate <= 384000.)) return std::nullopt;

  constexpr double kMaxSeconds = 15.;
  const size_t count = std::min(left.size(), static_cast<size_t>(kMaxSeconds * rate));
  const bool stereo = !right.empty();
  auto energyAt = [&](size_t i) {
    const double l = left[i], r = (stereo && i < right.size()) ? right[i] : 0.;
    return l * l + r * r;
  };

  double peak = 0., totalEnergy = 0.;
  size_t peakFrame = 0;
  for (size_t i = 0; i < count; ++i)
  {
    const double e = energyAt(i);
    if (!std::isfinite(e)) return std::nullopt;
    totalEnergy += e;
    const double sp = std::max(std::abs(left[i]), (stereo && i < right.size()) ? std::abs(right[i]) : 0.f);
    if (sp > peak) { peak = sp; peakFrame = i; }
  }
  if (!(totalEnergy > 0.) || !(peak > 0.)) return std::nullopt;

  // Compute energy95Time and a compact 24-point Schroeder energy decay curve in one O(N) reverse pass.
  constexpr size_t kDecayPoints = 24;
  std::array<size_t, kDecayPoints> decayFrames{};
  for (size_t p = 0; p < kDecayPoints; ++p)
    decayFrames[p] = (count > 1)
      ? std::min(count - 1, static_cast<size_t>(std::lround(static_cast<double>(p) * static_cast<double>(count - 1) / static_cast<double>(kDecayPoints - 1))))
      : size_t{0};
  std::array<double, kDecayPoints> decayTail{};
  size_t energy95Frame = count;
  double remaining = 0.;
  int nextDecay = static_cast<int>(kDecayPoints) - 1;
  for (size_t i = count; i > 0; --i)
  {
    const size_t frame = i - 1;
    remaining += energyAt(frame);
    if (remaining <= 0.05 * totalEnergy) energy95Frame = frame;
    while (nextDecay >= 0 && frame == decayFrames[static_cast<size_t>(nextDecay)])
    {
      decayTail[static_cast<size_t>(nextDecay)] = remaining;
      --nextDecay;
    }
  }

  // Align the capped 65536-sample FFT window to the IR's onset (0.1% cumulative energy)
  // so delayed-onset IRs still yield accurate tonal spectra.
  size_t onsetFrame = 0;
  double cumEnergy = 0.;
  for (size_t i = 0; i < count; ++i)
  {
    cumEnergy += energyAt(i);
    if (cumEnergy >= 0.001 * totalEnergy) { onsetFrame = i; break; }
  }
  const size_t fftCount = std::min<size_t>(count, 65536);
  const size_t fftStart = std::min(onsetFrame, count > fftCount ? (count - fftCount) : size_t{0});
  const size_t fftSize = std::bit_ceil(std::max<size_t>(fftCount, 4096));
  audiofft::AudioFFT fft;
  fft.init(fftSize);
  const size_t bins = audiofft::AudioFFT::ComplexSize(fftSize);
  const double binWidth = rate / static_cast<double>(fftSize);
  std::vector<float> buf(fftSize, 0.f), re(bins), im(bins);

  struct Band { double center; size_t first, last; };
  std::vector<Band> bands;
  const double upper = std::min(20000., rate * 0.5);
  const double halfBand = std::exp2(1. / 24.);
  for (int i = 0;; ++i)
  {
    const double hz = 30. * std::exp2(i / 12.);
    if (hz > upper) break;
    const size_t first = static_cast<size_t>(std::ceil(hz / halfBand / binWidth));
    const size_t last = std::min(bins - 1, static_cast<size_t>(std::floor(hz * halfBand / binWidth)));
    if (first <= last) bands.push_back({hz, first, last});
  }

  IRProfile prof;
  prof.rate = rate;
  prof.duration = static_cast<double>(count) / rate;
  prof.sourceDuration = static_cast<double>(left.size()) / rate;
  prof.peakTime = static_cast<double>(peakFrame) / rate;
  prof.energy95Time = static_cast<double>(energy95Frame) / rate;
  prof.stereo = stereo;
  prof.decay.reserve(kDecayPoints);
  for (size_t p = 0; p < kDecayPoints; ++p)
  {
    const double t = static_cast<double>(decayFrames[p]) / rate;
    const double db = std::max(-60., 10. * std::log10(std::max(1e-12, decayTail[p] / totalEnergy)));
    if (prof.decay.empty() || t > prof.decay.back().input)
      prof.decay.push_back({t, db});
  }

  double refPower = 0.;
  std::array<std::vector<double>, 2> spectra;
  const int nCh = stereo ? 2 : 1;
  for (int ch = 0; ch < nCh; ++ch)
  {
    const auto& src = ch == 0 ? left : right;
    const size_t avail = src.size() > fftStart ? (src.size() - fftStart) : size_t{0};
    const size_t n = std::min(fftCount, avail);
    std::fill(buf.begin(), buf.end(), 0.f);
    for (size_t i = 0; i < n; ++i) buf[i] = static_cast<float>(src[fftStart + i] / peak);
    fft.fft(buf.data(), re.data(), im.data());
    auto& sp = spectra[static_cast<size_t>(ch)];
    sp.reserve(bands.size());
    for (const auto& b : bands)
    {
      double pwr = 0.;
      for (size_t i = b.first; i <= b.last; ++i)
        pwr += static_cast<double>(re[i]) * re[i] + static_cast<double>(im[i]) * im[i];
      const double mean = pwr / static_cast<double>(b.last - b.first + 1);
      sp.push_back(mean);
      refPower = std::max(refPower, mean);
    }
  }
  if (refPower > 0.)
  {
    for (int ch = 0; ch < nCh; ++ch)
    {
      auto& out = prof.response[static_cast<size_t>(ch)];
      out.reserve(bands.size());
      for (size_t i = 0; i < bands.size(); ++i)
        out.push_back({bands[i].center, 10. * std::log10(std::max(1e-12, spectra[static_cast<size_t>(ch)][i] / refPower))});
    }
  }
  return ExtractIrToneFeatures(prof);
}

inline SingleToneAnalyzer& SharedSingleToneAnalyzer(const std::filesystem::path& cacheFile)
{
  static SingleToneAnalyzer sAnalyzer;
  static std::mutex sInitMutex;
  static std::filesystem::path sConfiguredFile;
  static bool sConfigured = false;
  std::lock_guard<std::mutex> lock(sInitMutex);
  if (!sConfigured || sConfiguredFile != cacheFile)
  {
    sAnalyzer.Configure(cacheFile, AnalyzeNamFast, AnalyzeIrFast);
    sConfiguredFile = cacheFile;
    sConfigured = true;
  }
  return sAnalyzer;
}

} // namespace nam_library
