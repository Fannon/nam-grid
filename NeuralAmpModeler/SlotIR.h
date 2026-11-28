#pragma once
#include "EffectParameters.h"
#include "SlotEQ.h"
#include <algorithm>
#include <cmath>
#include <vector>

// Per-channel wet processing. Allocation and coefficient storage are prepared
// before publication; automation smooths on a continuous sample schedule.
class SlotIR
{
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mSmoothing = std::exp(-1. / (.005 * mRate));
    mDelay.assign(static_cast<size_t>(std::ceil(.5 * mRate)) + 2, 0.);
    mWrite = 0;
    mHP.Reset(); mLP.Reset();
    mLow = 0.; mHigh = 20000.; mTime = 0.;
    mHPMix = mLPMix = 0.;
    mCounter = 0; mFirst = true;
    Update();
  }
  void Process(double* samples, int frames, const UtilityControls& c)
  {
    const double low = std::clamp(c.irLowCut, 0., 2000.);
    const double high = std::clamp(c.irHighCut, 200., 20000.);
    const double time = std::clamp(c.irPredelay, 0., 500.) * .001 * mRate;
    if (mFirst)
    {
      mLow = low; mHigh = high; mTime = time;
      mHPMix = low > 0. ? 1. : 0.; mLPMix = high < 20000. ? 1. : 0.;
      Update(); mFirst = false;
    }
    for (int i = 0; i < frames; ++i)
    {
      const bool changed = mLow != low || mHigh != high;
      mLow = Smooth(mLow, low); mHigh = Smooth(mHigh, high);
      mTime = Smooth(mTime, time);
      if (mCounter == 0 && changed) Update();
      mCounter = (mCounter + 1) % 16;
      mHPMix = Smooth(mHPMix, low > 0. ? 1. : 0.);
      mLPMix = Smooth(mLPMix, high < 20000. ? 1. : 0.);
      mDelay[mWrite] = samples[i];
      const size_t whole = static_cast<size_t>(mTime);
      const double fraction = mTime - whole;
      const size_t recent = mWrite >= whole ? mWrite - whole : mDelay.size() - (whole - mWrite);
      const size_t older = recent == 0 ? mDelay.size() - 1 : recent - 1;
      double x = mDelay[recent] + fraction * (mDelay[older] - mDelay[recent]);
      if (++mWrite == mDelay.size()) mWrite = 0;
      const double hp = mHP.Tick(x);
      x += mHPMix * (hp - x);
      const double lp = mLP.Tick(x);
      samples[i] = x + mLPMix * (lp - x);
    }
  }
private:
  double Smooth(double value, double target) const
  { return std::abs(value - target) < 1.e-7 ? target : target + mSmoothing * (value - target); }
  void Update()
  {
    using Params = recursive_linear_filter::BiquadParams;
    mHP.SetParams(Params(mRate, std::min(.49 * mRate, std::max(1., mLow)), .7071067811865476, 0.));
    mLP.SetParams(Params(mRate, std::min(.49 * mRate, mHigh), .7071067811865476, 0.));
  }
  ScalarFilter<CutCoefficients<true>> mHP;
  ScalarFilter<CutCoefficients<false>> mLP;
  std::vector<double> mDelay;
  size_t mWrite = 0;
  double mRate = 48000., mSmoothing = 0., mLow = 0., mHigh = 20000., mTime = 0.;
  double mHPMix = 0., mLPMix = 0.;
  int mCounter = 0;
  bool mFirst = true;
};

// Per-channel dual-IR combiner: causal fractional time alignment, smooth polarity
// inversion on IR B, and linear A/B balance blend. Allocated only when IR B is loaded;
// adds zero latency and zero audio-thread allocations.
class DualIRCombiner
{
public:
  static constexpr double kMaxAlignMs = 5.;
  static int64_t MaxDelaySamples(double rate)
  {
    const double fs = std::isfinite(rate) && rate > 0. ? rate : 48000.;
    return static_cast<int64_t>(std::ceil(kMaxAlignMs * .001 * fs)) + 4;
  }
  void Reset(double rate)
  {
    mRate = std::isfinite(rate) && rate > 0. ? std::clamp(rate, 1., 1'000'000.) : 48000.;
    mStep = 1. / std::max(1., mRate * .005); // 5 ms linear ramps for balance and polarity
    mAlignAlpha = 1. - std::exp(-1. / (.005 * mRate));
    const size_t size = static_cast<size_t>(MaxDelaySamples(mRate));
    mDelayA.assign(size, 0.);
    mDelayB.assign(size, 0.);
    mWrite = 0;
    mGA = mTargetGA = .5;
    mGB = mTargetGB = .5;
    mIncGA = mIncGB = 0.;
    mAlign = 0.;
    mFirst = true;
  }
  void Process(double* wetA, const double* wetB, int frames, const UtilityControls& c)
  {
    if (mDelayA.size() < 4 || !wetA || !wetB || frames <= 0) return;
    const auto clampNaN = [](double v, double lo, double hi) { return !(v >= lo) ? lo : (v > hi ? hi : v); };
    const double balance = clampNaN(c.irBalance * .01, 0., 1.);
    const double polarityB = c.irPhaseInvert ? -1. : 1.;
    const double targetGA = 1. - balance;
    const double targetGB = balance * polarityB;
    const double maxDelay = static_cast<double>(mDelayA.size() - 4);
    const double targetAlign = clampNaN(clampNaN(c.irAlign, -kMaxAlignMs, kMaxAlignMs) * .001 * mRate, -maxDelay, maxDelay);
    if (mFirst)
    {
      mGA = mTargetGA = targetGA;
      mGB = mTargetGB = targetGB;
      mIncGA = mIncGB = 0.;
      mAlign = targetAlign;
      mFirst = false;
    }
    if (targetGA != mTargetGA)
    {
      mTargetGA = targetGA;
      mIncGA = std::abs(mTargetGA - mGA) * mStep;
    }
    if (targetGB != mTargetGB)
    {
      mTargetGB = targetGB;
      mIncGB = std::abs(mTargetGB - mGB) * mStep;
    }
    const size_t size = mDelayA.size();
    for (int i = 0; i < frames; ++i)
    {
      mGA += std::clamp(mTargetGA - mGA, -mIncGA, mIncGA);
      mGB += std::clamp(mTargetGB - mGB, -mIncGB, mIncGB);
      const double diff = targetAlign - mAlign;
      if (std::abs(diff) < 1.e-7) mAlign = targetAlign;
      else mAlign += std::clamp(diff * mAlignAlpha, -.15, .15);
      mDelayA[mWrite] = wetA[i];
      mDelayB[mWrite] = wetB[i];
      const double a = mAlign < 0. ? ReadDelayed(mDelayA, mWrite, -mAlign) : wetA[i];
      const double b = mAlign > 0. ? ReadDelayed(mDelayB, mWrite, mAlign) : wetB[i];
      if (++mWrite == size) mWrite = 0;
      wetA[i] = mGA * a + mGB * b;
    }
  }

private:
  // Causal 4-point Lagrange fractional delay (exact at integers, flat high end, zero latency).
  static double ReadDelayed(const std::vector<double>& buf, size_t write, double d)
  {
    const size_t size = buf.size();
    const auto at = [&](size_t lag) -> double {
      return buf[write >= lag ? write - lag : size - (lag - write)];
    };
    if (d <= 0.) return buf[write];
    const size_t whole = static_cast<size_t>(d);
    const double frac = d - static_cast<double>(whole);
    if (frac == 0.) return at(whole);
    if (whole == 0)
    {
      const double t = frac;
      const double w0 = -(t - 1.) * (t - 2.) * (t - 3.) / 6.;
      const double w1 = t * (t - 2.) * (t - 3.) * .5;
      const double w2 = -t * (t - 1.) * (t - 3.) * .5;
      const double w3 = t * (t - 1.) * (t - 2.) / 6.;
      return w0 * at(0) + w1 * at(1) + w2 * at(2) + w3 * at(3);
    }
    const double u = frac;
    const double wm1 = -u * (u - 1.) * (u - 2.) / 6.;
    const double w0 = (u + 1.) * (u - 1.) * (u - 2.) * .5;
    const double w1 = -(u + 1.) * u * (u - 2.) * .5;
    const double w2 = (u + 1.) * u * (u - 1.) / 6.;
    return wm1 * at(whole - 1) + w0 * at(whole) + w1 * at(whole + 1) + w2 * at(whole + 2);
  }
  std::vector<double> mDelayA, mDelayB;
  size_t mWrite = 0;
  double mRate = 48000., mStep = 1. / 240., mAlignAlpha = 1. / 240.;
  double mGA = .5, mTargetGA = .5, mIncGA = 0.;
  double mGB = .5, mTargetGB = .5, mIncGB = 0.;
  double mAlign = 0.;
  bool mFirst = true;
};
