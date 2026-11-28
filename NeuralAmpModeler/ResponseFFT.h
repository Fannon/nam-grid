#pragma once
#include "AdaptiveIR.h"
#include "IRAlignment.h"
#include "SlotEQ.h"
#include "third_party/fftconvolver/AudioFFT.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <cstddef>
#include <vector>

// Fast UI-thread frequency-response and IR-preview calculation via AudioFFT.
// Replaces O(N*M) brute-force DFTs in Draw() and lets Cabinet IR previews be
// computed once during slot preparation instead of reading WAV files on Draw().
namespace grid_response_fft
{
inline constexpr size_t kIRBins = 384;
inline constexpr size_t kMeasuredBins = 96;
inline constexpr double kPi = 3.14159265358979323846;

struct IRPreview
{
  std::array<float, kIRBins> response{};
  double upper = 20000.;
  double seconds = 0.;
  double hostRate = 0.;
  bool longIR = false;
  bool valid = false;
  // Dual-IR preview data (populated when both IR A and IR B are loaded).
  bool dual = false;
  bool hasRightA = false, hasRightB = false;
  std::array<float, kIRBins> responseA{}, responseB{};
  // Complex causal spectra H(f) at the host rate for live Balance,
  // Phase Invert and Time Alignment evaluation on the UI thread without re-running FFTs.
  std::array<float, kIRBins> reAL{}, imAL{}, reAR{}, imAR{};
  std::array<float, kIRBins> reBL{}, imBL{}, reBR{}, imBR{};
  float peakA = 0.f, peakB = 0.f;
  // Long IR linear peak envelopes on the shared [0, seconds] time axis.
  std::array<float, kIRBins> envA{}, envB{};
};

inline size_t NextPowerOfTwo(size_t value)
{
  size_t size = 1;
  while (size < value) size <<= 1;
  return size;
}

inline double WindowedSinc(double x, int a)
{
  const double ax = std::abs(x);
  if (ax < 1.e-12) return 1.;
  if (ax >= static_cast<double>(a)) return 0.;
  const double pix = kPi * x;
  const double sinc = std::sin(pix) / pix;
  const double u = kPi * x / static_cast<double>(a);
  // 4-term Blackman-Harris window (-92 dB sidelobes, flat across |t|/fftSize <= 1/8).
  const double window = 0.35875 + 0.48829 * std::cos(u) + 0.14128 * std::cos(2. * u) + 0.01168 * std::cos(3. * u);
  return sinc * window;
}

// Evaluates X(bin) from a centered real-to-complex AudioFFT spectrum using
// an 8-lobe Blackman-Harris windowed sinc with conjugate-symmetric reflection.
// Centering the length-N impulse around index 0 keeps phase slope <= pi/4 per
// bin when fftSize >= 4*N, matching exact DFT magnitudes well within 0.01 dB.
inline void InterpolateComplex(const std::vector<float>& re, const std::vector<float>& im,
                               size_t fftSize, double bin, double& sumRe, double& sumIm)
{
  constexpr int kLobes = 8;
  const int half = static_cast<int>(fftSize / 2);
  const int center = static_cast<int>(std::floor(bin));
  sumRe = 0.;
  sumIm = 0.;
  for (int k = center - kLobes + 1; k <= center + kLobes; ++k)
  {
    const double weight = WindowedSinc(bin - static_cast<double>(k), kLobes);
    int idx = k % static_cast<int>(fftSize);
    if (idx < 0) idx += static_cast<int>(fftSize);
    float r = 0.f, i = 0.f;
    if (idx <= half)
    {
      r = re[static_cast<size_t>(idx)];
      i = im[static_cast<size_t>(idx)];
    }
    else
    {
      const size_t mirror = fftSize - static_cast<size_t>(idx);
      r = re[mirror];
      i = -im[mirror];
    }
    sumRe += static_cast<double>(r) * weight;
    sumIm += static_cast<double>(i) * weight;
  }
}

inline double InterpolateMagnitude(const std::vector<float>& re, const std::vector<float>& im,
                                   size_t fftSize, double bin)
{
  double sumRe = 0., sumIm = 0.;
  InterpolateComplex(re, im, fftSize, bin, sumRe, sumIm);
  return std::hypot(sumRe, sumIm);
}

template <typename Sample>
inline void CenteredRealFFT(const Sample* samples, size_t count, size_t fftSize,
                            audiofft::AudioFFT& fft, std::vector<float>& buffer,
                            std::vector<float>& re, std::vector<float>& im)
{
  buffer.assign(fftSize, 0.f);
  const size_t half = count / 2;
  for (size_t n = 0; n < count; ++n)
  {
    const size_t index = n >= half ? n - half : fftSize - (half - n);
    buffer[index] = static_cast<float>(samples[n]);
  }
  fft.fft(buffer.data(), re.data(), im.data());
}

// Measures a linear impulse response at `kMeasuredBins` log-spaced frequencies
// from 20 Hz to min(20000, 0.49 * rate), normalized by `level` in dB.
inline void MeasureLinearResponse(const double* impulse, size_t length, double rate,
                                  std::array<float, kMeasuredBins>& out, double level)
{
  out.fill(-240.f);
  if (!impulse || length == 0 || !(rate > 0.) || !(level > 0.)) return;
  const size_t fftSize = NextPowerOfTwo(std::max<size_t>(32768, length * 4));
  audiofft::AudioFFT fft;
  fft.init(fftSize);
  std::vector<float> buffer, re(audiofft::AudioFFT::ComplexSize(fftSize)),
    im(audiofft::AudioFFT::ComplexSize(fftSize));
  CenteredRealFFT(impulse, length, fftSize, fft, buffer, re, im);
  const double upper = std::min(20000., .49 * rate);
  const double ratio = upper / 20.;
  for (size_t i = 0; i < out.size(); ++i)
  {
    const double hz = 20. * std::pow(ratio, static_cast<double>(i) / static_cast<double>(out.size() - 1));
    const double bin = hz * static_cast<double>(fftSize) / rate;
    const double magnitude = InterpolateMagnitude(re, im, fftSize, bin);
    out[i] = static_cast<float>(20. * std::log10(std::max(1.e-12, magnitude / level)));
  }
}

// Computes the Cabinet IR editor preview (peak envelope for Long IR, or
// peak-normalized log-frequency magnitude curve for standard Cabinet IRs).
inline IRPreview ComputeIRPreview(const std::vector<float>& left, const std::vector<float>& right,
                                  double irRate, double hostRate, bool longIR, double maxLongSeconds)
{
  IRPreview preview;
  preview.longIR = longIR;
  preview.hostRate = hostRate;
  if (left.empty() || !(irRate > 0.) || !(hostRate > 0.)) return preview;
  const size_t limit = std::max<size_t>(
    1, static_cast<size_t>(irRate * (longIR ? maxLongSeconds : 8192. / hostRate)));
  const size_t count = std::min(left.size(), limit);
  const bool hasRight = right.size() >= count;
  preview.seconds = static_cast<double>(count) / irRate;
  if (longIR)
  {
    float peak = 0.f;
    preview.response.fill(0.f);
    for (size_t n = 0; n < count; ++n)
    {
      const size_t bin = std::min(preview.response.size() - 1, n * preview.response.size() / count);
      const float level = std::max(std::abs(left[n]), hasRight ? std::abs(right[n]) : 0.f);
      preview.response[bin] = std::max(preview.response[bin], level);
      peak = std::max(peak, preview.response[bin]);
    }
    const float denom = std::max(1.e-12f, peak);
    for (auto& value : preview.response)
      value = static_cast<float>(20. * std::log10(std::max(1.e-6f, value / denom)));
    preview.valid = true;
    return preview;
  }
  preview.upper = std::min(20000., .49 * irRate);
  const size_t fftSize = NextPowerOfTwo(std::max<size_t>(32768, count * 4));
  audiofft::AudioFFT fft;
  fft.init(fftSize);
  const size_t complexSize = audiofft::AudioFFT::ComplexSize(fftSize);
  std::vector<float> buffer, reL(complexSize), imL(complexSize), reR, imR;
  CenteredRealFFT(left.data(), count, fftSize, fft, buffer, reL, imL);
  if (hasRight)
  {
    reR.resize(complexSize);
    imR.resize(complexSize);
    CenteredRealFFT(right.data(), count, fftSize, fft, buffer, reR, imR);
  }
  float peak = -1.e9f;
  const double ratio = preview.upper / 20.;
  for (size_t i = 0; i < preview.response.size(); ++i)
  {
    const double hz = 20. * std::pow(ratio, static_cast<double>(i) / static_cast<double>(preview.response.size() - 1));
    const double bin = hz * static_cast<double>(fftSize) / irRate;
    double magnitude = InterpolateMagnitude(reL, imL, fftSize, bin);
    if (hasRight)
      magnitude = std::max(magnitude, InterpolateMagnitude(reR, imR, fftSize, bin));
    preview.response[i] = static_cast<float>(20. * std::log10(std::max(1.e-12, magnitude)));
    peak = std::max(peak, preview.response[i]);
  }
  for (auto& value : preview.response) value -= peak;
  preview.valid = std::isfinite(peak);
  return preview;
}

// Exact 12 dB/oct Butterworth Low/High cut transfer magnitude matching SlotIR.
struct IRCuts
{
  template <class Filter>
  struct Probe : public Filter
  {
    std::complex<double> At(double hz, double fs) const
    {
      const auto z = std::polar(1., -2. * kPi * hz / fs);
      return (this->mInputCoefficients[0] + z * this->mInputCoefficients[1] + z * z * this->mInputCoefficients[2])
             / (1. - z * this->mOutputCoefficients[1] - z * z * this->mOutputCoefficients[2]);
    }
  };
  double rate = 48000.;
  bool hpOn = false, lpOn = false;
  Probe<CutCoefficients<true>> hp;
  Probe<CutCoefficients<false>> lp;

  IRCuts(double hostRate, double lowCutHz, double highCutHz)
  : rate(std::isfinite(hostRate) && hostRate > 0. ? hostRate : 48000.)
  {
    const double low = std::isfinite(lowCutHz) ? std::clamp(lowCutHz, 0., 2000.) : 0.;
    const double high = std::isfinite(highCutHz) ? std::clamp(highCutHz, 200., 20000.) : 20000.;
    hpOn = low > 0.;
    lpOn = high < 20000.;
    using Params = recursive_linear_filter::BiquadParams;
    if (hpOn) hp.SetParams(Params(rate, std::min(.49 * rate, std::max(1., low)), .7071067811865476, 0.));
    if (lpOn) lp.SetParams(Params(rate, std::min(.49 * rate, high), .7071067811865476, 0.));
  }
  double Magnitude(double hz) const
  {
    double gain = 1.;
    if (hpOn) gain *= std::abs(hp.At(hz, rate));
    if (lpOn) gain *= std::abs(lp.At(hz, rate));
    return gain;
  }
};

struct IRDisplayCurves
{
  std::array<float, kIRBins> finalDB{};      // Bright output curve (includes Low/High cut in Cabinet mode).
  std::array<float, kIRBins> curveADB{};     // Raw IR A weighted by Balance share (dual mode).
  std::array<float, kIRBins> curveBDB{};     // Raw IR B weighted by Balance share (dual mode).
  std::array<float, kIRBins> incoherentDB{}; // In-phase sum with cuts (dual Cabinet mode, for cancellation shading).
  bool dual = false;
  bool hasCancellation = false;
};

// Evaluates all Cabinet IR display curves on a shared peak reference:
// - finalDB: blended (or single) response with 12 dB/oct Low/High cut applied in Cabinet mode.
// - curveADB / curveBDB: raw IR A and IR B scaled by their Balance shares (no cuts).
// - incoherentDB: in-phase magnitude sum (gA*|H_A| + |gB|*|H_B|) with cuts, showing phase cancellation above finalDB.
inline IRDisplayCurves EvaluateIRDisplay(const IRPreview& preview, double balancePercent, bool phaseInvertB,
                                         double alignMs, double lowCutHz, double highCutHz)
{
  IRDisplayCurves result;
  result.dual = preview.dual;
  if (!preview.dual)
  {
    result.finalDB = preview.response;
    if (!preview.longIR && preview.upper > 20.)
    {
      const IRCuts cuts(preview.hostRate, lowCutHz, highCutHz);
      if (cuts.hpOn || cuts.lpOn)
      {
        const double ratio = preview.upper / 20.;
        for (size_t i = 0; i < kIRBins; ++i)
        {
          const double hz = 20. * std::pow(ratio, static_cast<double>(i) / static_cast<double>(kIRBins - 1));
          result.finalDB[i] += static_cast<float>(20. * std::log10(std::max(1.e-12, cuts.Magnitude(hz))));
        }
      }
    }
    result.incoherentDB = result.finalDB;
    return result;
  }
  const double b = std::clamp(balancePercent * .01, 0., 1.);
  const double gA = 1. - b;
  const double gB = (phaseInvertB ? -1. : 1.) * b;
  const double absGB = std::abs(gB);
  const double alignSec = std::isfinite(alignMs)
    ? std::clamp(alignMs, -ir_alignment::kMaxDelayMs, ir_alignment::kMaxDelayMs) * .001 : 0.;
  if (preview.longIR)
  {
    const double binShift = preview.seconds > 0. ? (alignSec / preview.seconds) * static_cast<double>(kIRBins - 1) : 0.;
    const auto sampleEnv = [](const std::array<float, kIRBins>& env, double pos) {
      if (pos < 0. || pos >= static_cast<double>(kIRBins)) return 0.;
      const size_t i0 = std::min(kIRBins - 1, static_cast<size_t>(pos));
      const size_t i1 = std::min(kIRBins - 1, i0 + 1);
      const double f = pos - static_cast<double>(i0);
      return static_cast<double>(env[i0]) + f * (static_cast<double>(env[i1]) - static_cast<double>(env[i0]));
    };
    std::array<double, kIRBins> partA{}, partB{}, combined{};
    double peak = 0.;
    for (size_t i = 0; i < kIRBins; ++i)
    {
      const double posA = alignSec < 0. ? static_cast<double>(i) + binShift : static_cast<double>(i);
      const double posB = alignSec > 0. ? static_cast<double>(i) - binShift : static_cast<double>(i);
      partA[i] = gA * sampleEnv(preview.envA, posA);
      partB[i] = absGB * sampleEnv(preview.envB, posB);
      combined[i] = partA[i] + partB[i];
      peak = std::max(peak, combined[i]);
    }
    const double ref = std::max({peak, gA * preview.peakA, absGB * preview.peakB, 1.e-12});
    for (size_t i = 0; i < kIRBins; ++i)
    {
      result.curveADB[i] = static_cast<float>(20. * std::log10(std::max(1.e-6, partA[i] / ref)));
      result.curveBDB[i] = static_cast<float>(20. * std::log10(std::max(1.e-6, partB[i] / ref)));
      result.finalDB[i] = static_cast<float>(20. * std::log10(std::max(1.e-6, combined[i] / ref)));
    }
    result.incoherentDB = result.finalDB;
    return result;
  }
  const double delaySamples = std::abs(alignSec) * preview.hostRate;
  const size_t whole = static_cast<size_t>(delaySamples);
  const double frac = delaySamples - static_cast<double>(whole);
  const auto [firstLag, weights] = ir_alignment::FractionalTaps(whole, frac);
  const double ratio = preview.upper / 20.;
  const bool stereo = preview.hasRightA || preview.hasRightB;
  std::array<double, kIRBins> mag{}, incoh{}, partA{}, partB{};
  double peakIncoh = 0.;
  for (size_t i = 0; i < kIRBins; ++i)
  {
    const double hz = 20. * std::pow(ratio, static_cast<double>(i) / static_cast<double>(kIRBins - 1));
    std::complex<double> delay(1., 0.);
    if (delaySamples > 0.)
    {
      const double angle = -2. * kPi * hz / preview.hostRate;
      if (frac == 0.)
        delay = std::polar(1., angle * static_cast<double>(whole));
      else
      {
        const auto step = std::polar(1., angle);
        const auto kernel = weights[0] + step * (weights[1] + step * (weights[2] + step * weights[3]));
        delay = std::polar(1., angle * static_cast<double>(firstLag)) * kernel;
      }
    }
    const auto gainA = gA * (alignSec < 0. ? delay : std::complex<double>(1.));
    const auto gainB = gB * (alignSec > 0. ? delay : std::complex<double>(1.));
    const double aL = std::hypot(preview.reAL[i], preview.imAL[i]);
    const double bL = std::hypot(preview.reBL[i], preview.imBL[i]);
    const auto sumL = gainA * std::complex<double>(preview.reAL[i], preview.imAL[i]) +
                      gainB * std::complex<double>(preview.reBL[i], preview.imBL[i]);
    double m = std::abs(sumL);
    double inc = gA * aL + absGB * bL;
    double mA = aL, mB = bL;
    if (stereo)
    {
      const double aRRe = preview.hasRightA ? preview.reAR[i] : preview.reAL[i];
      const double aRIm = preview.hasRightA ? preview.imAR[i] : preview.imAL[i];
      const double bRRe = preview.hasRightB ? preview.reBR[i] : preview.reBL[i];
      const double bRIm = preview.hasRightB ? preview.imBR[i] : preview.imBL[i];
      const double aR = std::hypot(aRRe, aRIm);
      const double bR = std::hypot(bRRe, bRIm);
      const auto sumR = gainA * std::complex<double>(aRRe, aRIm) + gainB * std::complex<double>(bRRe, bRIm);
      m = std::max(m, std::abs(sumR));
      inc = std::max(inc, gA * aR + absGB * bR);
      mA = std::max(mA, aR);
      mB = std::max(mB, bR);
    }
    partA[i] = gA * mA;
    partB[i] = absGB * mB;
    mag[i] = m;
    incoh[i] = inc;
    peakIncoh = std::max(peakIncoh, inc);
  }
  const double ref = std::max({peakIncoh, gA * preview.peakA, absGB * preview.peakB, 1.e-12});
  const IRCuts cuts(preview.hostRate, lowCutHz, highCutHz);
  for (size_t i = 0; i < kIRBins; ++i)
  {
    const double hz = 20. * std::pow(ratio, static_cast<double>(i) / static_cast<double>(kIRBins - 1));
    const double cut = cuts.Magnitude(hz);
    result.curveADB[i] = static_cast<float>(20. * std::log10(std::max(1.e-12, partA[i] / ref)));
    result.curveBDB[i] = static_cast<float>(20. * std::log10(std::max(1.e-12, partB[i] / ref)));
    result.finalDB[i] = static_cast<float>(20. * std::log10(std::max(1.e-12, mag[i] * cut / ref)));
    result.incoherentDB[i] = static_cast<float>(20. * std::log10(std::max(1.e-12, incoh[i] * cut / ref)));
    if (result.incoherentDB[i] > result.finalDB[i] + 0.25f)
      result.hasCancellation = true;
  }
  return result;
}

// Evaluates the blended dual-IR response (dB, peak-normalized against the in-phase reference)
// for the given Balance (0..100%), IR B Phase Invert, and Time Alignment (-5..+5 ms).
inline void EvaluateDualIRPreview(const IRPreview& preview, double balancePercent, bool phaseInvertB,
                                  double alignMs, std::array<float, kIRBins>& outDB)
{
  outDB = EvaluateIRDisplay(preview, balancePercent, phaseInvertB, alignMs, 0., 20000.).finalDB;
}

// Computes the Cabinet IR preview for two loaded IRs (IR A + IR B), storing causal
// complex spectra (Cabinet) or shared-axis peak envelopes (Long IR) for live blending.
inline IRPreview ComputeDualIRPreview(const std::vector<float>& leftA, const std::vector<float>& rightA, double rateA,
                                      const std::vector<float>& leftB, const std::vector<float>& rightB, double rateB,
                                      double hostRate, bool longIR, double maxLongSeconds)
{
  if (leftB.empty() || !(rateB > 0.))
    return ComputeIRPreview(leftA, rightA, rateA, hostRate, longIR, maxLongSeconds);
  if (leftA.empty() || !(rateA > 0.))
    return ComputeIRPreview(leftB, rightB, rateB, hostRate, longIR, maxLongSeconds);
  IRPreview preview;
  preview.longIR = longIR;
  preview.hostRate = hostRate;
  if (!(hostRate > 0.)) return preview;
  preview.dual = true;
  if (longIR)
  {
    const auto limitFor = [&](double irRate) { return std::max<size_t>(1, static_cast<size_t>(irRate * maxLongSeconds)); };
    const size_t countA = std::min(leftA.size(), limitFor(rateA));
    const size_t countB = std::min(leftB.size(), limitFor(rateB));
    preview.hasRightA = rightA.size() >= countA;
    preview.hasRightB = rightB.size() >= countB;
    preview.seconds = std::max(static_cast<double>(countA) / rateA, static_cast<double>(countB) / rateB);
    const auto fillEnv = [&](const std::vector<float>& left, const std::vector<float>& right, bool hasRight,
                             size_t count, double irRate, std::array<float, kIRBins>& env,
                             std::array<float, kIRBins>& dB, float& peakOut) {
      env.fill(0.f);
      float peak = 0.f;
      for (size_t n = 0; n < count; ++n)
      {
        const double t = static_cast<double>(n) / irRate;
        const size_t bin = std::min(kIRBins - 1, static_cast<size_t>(t / preview.seconds * static_cast<double>(kIRBins)));
        const float level = std::max(std::abs(left[n]), hasRight ? std::abs(right[n]) : 0.f);
        env[bin] = std::max(env[bin], level);
        peak = std::max(peak, env[bin]);
      }
      peakOut = peak;
      const float denom = std::max(1.e-12f, peak);
      for (size_t i = 0; i < kIRBins; ++i)
        dB[i] = static_cast<float>(20. * std::log10(std::max(1.e-6f, env[i] / denom)));
    };
    fillEnv(leftA, rightA, preview.hasRightA, countA, rateA, preview.envA, preview.responseA, preview.peakA);
    fillEnv(leftB, rightB, preview.hasRightB, countB, rateB, preview.envB, preview.responseB, preview.peakB);
    EvaluateDualIRPreview(preview, 50., false, 0., preview.response);
    preview.valid = true;
    return preview;
  }
  preview.upper = std::min(20000., .49 * hostRate);
  const double ratio = preview.upper / 20.;
  const auto analyze = [&](const std::vector<float>& left, const std::vector<float>& right, double irRate,
                           bool& hasRight,
                           std::array<float, kIRBins>& outReL, std::array<float, kIRBins>& outImL,
                           std::array<float, kIRBins>& outReR, std::array<float, kIRBins>& outImR,
                           std::array<float, kIRBins>& outDB, float& peakOut) {
    const auto weights = [&](const std::vector<float>& raw) {
      if (irRate == hostRate)
        return std::vector<float>(raw.begin(), raw.begin() + std::min(raw.size(), AdaptiveIR::cabinetSamples));
      // Keep the source taps needed for the cabinet limit plus cubic lookahead.
      const double needed = std::ceil(AdaptiveIR::cabinetSamples * irRate / hostRate) + 2.;
      const size_t count = needed < static_cast<double>(raw.size()) ? static_cast<size_t>(needed) : raw.size();
      auto resampled = AdaptiveIR::ResampleTaps(std::span(raw).first(count), irRate, hostRate);
      resampled.resize(std::min(resampled.size(), AdaptiveIR::cabinetSamples));
      return resampled;
    };
    const auto leftTaps = weights(left);
    const size_t count = leftTaps.size();
    if (!count) return;
    const auto rightTaps = right.empty() ? std::vector<float>{} : weights(right);
    hasRight = rightTaps.size() >= count;
    preview.seconds = std::max(preview.seconds, static_cast<double>(count) / hostRate);
    const size_t fftSize = NextPowerOfTwo(std::max<size_t>(32768, count * 4));
    audiofft::AudioFFT fft;
    fft.init(fftSize);
    const size_t complexSize = audiofft::AudioFFT::ComplexSize(fftSize);
    std::vector<float> buffer, reL(complexSize), imL(complexSize), reR, imR;
    CenteredRealFFT(leftTaps.data(), count, fftSize, fft, buffer, reL, imL);
    if (hasRight)
    {
      reR.resize(complexSize);
      imR.resize(complexSize);
      CenteredRealFFT(rightTaps.data(), count, fftSize, fft, buffer, reR, imR);
    }
    // Undo the centering shift so both resampled spectra share the same time origin.
    const double halfTime = static_cast<double>(count / 2) / hostRate;
    double peak = 0.;
    for (size_t i = 0; i < kIRBins; ++i)
    {
      const double hz = 20. * std::pow(ratio, static_cast<double>(i) / static_cast<double>(kIRBins - 1));
      const double bin = hz * static_cast<double>(fftSize) / hostRate;
      const double phaseAngle = -2. * kPi * hz * halfTime;
      const double c = std::cos(phaseAngle), s = std::sin(phaseAngle);
      double rL = 0., iL = 0.;
      InterpolateComplex(reL, imL, fftSize, bin, rL, iL);
      const double cReL = rL * c - iL * s;
      const double cImL = rL * s + iL * c;
      outReL[i] = static_cast<float>(cReL);
      outImL[i] = static_cast<float>(cImL);
      double m = std::hypot(cReL, cImL);
      if (hasRight)
      {
        double rR = 0., iR = 0.;
        InterpolateComplex(reR, imR, fftSize, bin, rR, iR);
        const double cReR = rR * c - iR * s;
        const double cImR = rR * s + iR * c;
        outReR[i] = static_cast<float>(cReR);
        outImR[i] = static_cast<float>(cImR);
        m = std::max(m, std::hypot(cReR, cImR));
      }
      peak = std::max(peak, m);
      outDB[i] = static_cast<float>(20. * std::log10(std::max(1.e-12, m)));
    }
    peakOut = static_cast<float>(peak);
    const float peakDB = static_cast<float>(20. * std::log10(std::max(1.e-12, peak)));
    for (auto& value : outDB) value -= peakDB;
  };
  analyze(leftA, rightA, rateA, preview.hasRightA,
          preview.reAL, preview.imAL, preview.reAR, preview.imAR, preview.responseA, preview.peakA);
  analyze(leftB, rightB, rateB, preview.hasRightB,
          preview.reBL, preview.imBL, preview.reBR, preview.imBR, preview.responseB, preview.peakB);
  EvaluateDualIRPreview(preview, 50., false, 0., preview.response);
  preview.valid = std::isfinite(preview.peakA) && std::isfinite(preview.peakB)
                  && (preview.peakA > 0.f || preview.peakB > 0.f);
  return preview;
}
} // namespace grid_response_fft
