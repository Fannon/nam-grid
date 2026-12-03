#pragma once
#include "StateVariableFilter.h"

// Original MIT NAM Grid DSP. A linked level detector progressively blends a
// causal two-pole low-pass into quiet decays, before a separate gate mutes them.
// SVF equations follow Andrew Simper (see StateVariableFilter.h). This deliberately
// colours quiet harmonics; it does not estimate or subtract a noise spectrum.
class DarkGate
{
public:
  void Reset(double rate)
  {
    mRate = std::isfinite(rate) ? std::clamp(rate, 1., 1'000'000.) : 48000.;
    mPowerPole = mPeakPole = std::exp(-1. / (.025 * mRate));
    mShadePole = std::exp(-1. / (.015 * mRate));
    mClearPole = std::exp(-1. / (.0003 * mRate));
    mHoldPole = std::exp(-1. / (.005 * mRate));
    mOpenStep = 1. / std::max(1., .001 * mRate);
    mPeakHoldSamples = .008 * mRate;
    mThreshold = std::pow(10., -55. * .05);
    mHoldTarget = mHoldExtra = 0.;
    mOpen = false;
    mPower = mPeak = mPeakHold = mHold = mAge = mGain = mPhase = mShade = 0.;
    mCloseStep = 1. / std::max(1., .04 * mRate);
    mLastShade = -1.; mG = 0.; mFilter = {};
  }
  void SetThreshold(double linear) { mThreshold = std::clamp(linear, 1.e-6, 1.); }
  // Extra hold is additive to the automatic 20 ms hold; it never freezes tone recovery.
  void SetHold(double seconds) { mHoldTarget = std::isfinite(seconds) ? std::clamp(seconds, 0., .2) : 0.; }
  void Tick(double& left, double& right) { Process(left, &right); }
  void TickMono(double& left) { Process(left, nullptr); }
  double Opening() const { return mGain; }
  double Shade() const { return mShade; }
private:
  void Process(double& left, double* right)
  {
    if (!std::isfinite(left)) left = 0.;
    if (right && !std::isfinite(*right)) *right = 0.;
    const double peak = std::max(std::abs(left), right ? std::abs(*right) : 0.);
    const double safePeak = std::min(1.e12, peak), power = safePeak * safePeak;
    mPower = Flush(power + mPowerPole * (mPower - power));
    if (peak >= mPeak) { mPeak = peak; mPeakHold = mPeakHoldSamples; }
    else if (mPeakHold > 0.) --mPeakHold;
    else mPeak = Flush(mPeak * mPeakPole);
    mHoldExtra = std::abs(mHoldTarget - mHoldExtra) < 1.e-9 ? mHoldTarget
      : mHoldTarget + mHoldPole * (mHoldExtra - mHoldTarget);
    if (mPeak >= mThreshold)
    {
      mOpen = true;
      mHold = (.020 + mHoldExtra) * mRate;
    }
    else if (mOpen && mPeak < mThreshold * .5011872336272722)
    {
      if (mHold > 0.) --mHold;
      else
      {
        mOpen = false;
        const double release = .040 + .140 * (1. - std::exp(-mAge / .25));
        mCloseStep = 1. / std::max(1., release * mRate);
      }
    }
    if (mOpen)
    {
      if (mPeak >= mThreshold * .5011872336272722) mAge = std::min(2., mAge + 1. / mRate);
      if (mGain < 1.)
      {
        mGain = std::min(1., mGain + mOpenStep);
        mPhase = mGain == 1. ? 1. : std::cbrt(mGain);
      }
    }
    else
    {
      mPhase = std::max(0., mPhase - mCloseStep);
      mGain = mPhase * mPhase * mPhase;
      if (mGain == 0.) mAge = 0.;
    }
    double shade = 0.;
    if (peak <= 8. * mThreshold)
    {
      const double threshSq = mThreshold * mThreshold;
      const double power2 = std::max(1.e-24, 2. * mPower);
      if (power2 <= threshSq * .2511886431509580)
        shade = 1.;
      else if (power2 < threshSq * 63.09573444801933)
        shade = std::clamp((18. - 10. * std::log10(power2 / threshSq)) / 24., 0., 1.);
    }
    mShade = shade + (shade < mShade ? mClearPole : mShadePole) * (mShade - shade);
    if (std::abs(mShade - shade) < 1.e-8) mShade = shade;
    if (mShade != mLastShade)
    {
      mLastShade = mShade;
      static constexpr double kLogCutoffRatio = -3.101092789211817; // ln(900 / 20000)
      const double cutoff = std::min(.40 * mRate, 20000. * std::exp(mShade * kLogCutoffRatio));
      mG = std::tan(3.14159265358979323846 * cutoff / mRate);
    }
    const double lowL = mFilter[0].Tick(left, mG, 1.4142135623730951).low;
    left = (left + mShade * (lowL - left)) * mGain;
    if (right)
    {
      const double lowR = mFilter[1].Tick(*right, mG, 1.4142135623730951).low;
      *right = (*right + mShade * (lowR - *right)) * mGain;
    }
  }
  static double Flush(double x) { return std::abs(x) < 1.e-30 ? 0. : x; }
  std::array<grid_filter::StateVariable, 2> mFilter{};
  double mRate = 48000., mThreshold = 0., mHoldTarget = 0., mHoldExtra = 0.;
  double mPowerPole = 0., mPeakPole = 0., mShadePole = 0., mClearPole = 0., mHoldPole = 0.;
  double mOpenStep = 1., mPeakHoldSamples = 0., mCloseStep = 1.;
  double mPower = 0., mPeak = 0., mPeakHold = 0., mHold = 0., mAge = 0.;
  double mGain = 0., mPhase = 0., mShade = 0., mLastShade = -1., mG = 0.;
  bool mOpen = false;
};
