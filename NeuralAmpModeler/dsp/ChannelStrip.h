#pragma once
#include "ConsoleColour.h"

namespace grid_colour
{
// Stereo-linked feed-forward gain with a quadratic soft knee, following
// Giannoulis, Massberg and Reiss (JAES, 2012). The cut endpoints are exact bypass.
class ChannelStrip
{
public:
  void Reset(double rate)
  {
    *this = ChannelStrip{};
    mRate = rate;
    mDetectorStep = Pole(90., rate);
    mGainStep = -std::expm1(-1. / (.002 * rate));
  }
  void Set(double low, double high, double amount, double speed)
  {
    const std::array<double, 4> cuts{std::min(1., 8. * low), std::min(1., 8. * (1. - high)),
                                     Pole(22. * std::pow(32., low), mRate),
                                     Pole(850. * std::pow(21., high), mRate)};
    if (!mCutsReady)
    {
      mCuts = cuts;
      mCutsReady = true;
    }
    mCutTarget = cuts;
    for (int i = 0; i < 4; ++i) mCutDelta[i] = (mCutTarget[i] - mCuts[i]) / cutInterval;
    mCutRemaining = cutInterval;
    if (amount != mAmount)
    {
      mAmount = amount;
      mThreshold = -10. - 38. * std::sqrt(amount);
      mSlope = 1. - 1. / (1.5 + 4.5 * amount);
      // Fixed makeup at each Compress setting preserves the compressor's ratio.
      constexpr double referenceLevelDB = -16.;
      const double referenceReduction = std::min(1., 5. * amount) * ReductionDB(referenceLevelDB);
      const double makeupDB = std::min(5., .65 * referenceReduction);
      mMakeupTarget = std::pow(10., .05 * makeupDB);
    }
    const double time = std::exp2(2. - 4. * speed);
    mAttack = -std::expm1(-1. / (.003 * time * mRate));
    mRelease = -std::expm1(-1. / (.10 * time * mRate));
  }
  void Tick(double& left, double* right)
  {
    if (mCutRemaining > 0)
    {
      if (--mCutRemaining == 0) mCuts = mCutTarget;
      else for (int i = 0; i < 4; ++i) mCuts[i] += mCutDelta[i];
    }
    left = Cut(left, 0);
    if (right) *right = Cut(*right, 1);
    if (mAmount == 0. && mGain == 1. && mMakeupGain == 1.)
    {
      mEnvelope = 0.;
      mDetector = {};
      return;
    }
    const double peakL = std::abs(left - LowPass(left, mDetector[0], mDetectorStep));
    const double peakR = right ? std::abs(*right - LowPass(*right, mDetector[1], mDetectorStep)) : peakL;
    const double peak = std::max(peakL, peakR);
    mEnvelope += (peak > mEnvelope ? mAttack : mRelease) * (peak - mEnvelope);
    if (++mPhase == 8)
    {
      mPhase = 0;
      const double db = 20. * std::log10(std::max(1.e-12, mEnvelope));
      const double reduction = std::min(1., 5. * mAmount) * ReductionDB(db);
      mTarget = std::pow(10., -.05 * reduction);
    }
    mGain += mGainStep * (mTarget - mGain);
    mMakeupGain += mGainStep * (mMakeupTarget - mMakeupGain);
    if (std::abs(mGain - mTarget) < 1.e-12) mGain = mTarget;
    if (std::abs(mMakeupGain - mMakeupTarget) < 1.e-12) mMakeupGain = mMakeupTarget;
    left *= mGain;
    if (right) *right *= mGain;
  }
  double Gain() const { return mGain; }
  double MakeupGain() const { return mMakeupGain; }

private:
  double Cut(double x, int ch)
  {
    const auto [lowMix, highMix, lowStep, highStep] = mCuts;
    const double low = LowPass(x, mLowState[ch], lowStep);
    x -= lowMix * low;
    const double high = LowPass(x, mHighState[ch], highStep);
    return x + highMix * (high - x);
  }
  double ReductionDB(double db) const
  {
    const double over = db - mThreshold;
    if (over <= -6.) return 0.;
    return mSlope * (over >= 6. ? over : (over + 6.) * (over + 6.) / 24.);
  }

  std::array<double, 2> mLowState{}, mHighState{}, mDetector{};
  static constexpr int cutInterval = 32;
  std::array<double, 4> mCuts{}, mCutTarget{}, mCutDelta{};
  int mPhase = 7, mCutRemaining = 0;
  bool mCutsReady = false;
  double mRate = 48000., mAmount = 0., mThreshold = 0., mSlope = 0.;
  double mDetectorStep = 0., mGainStep = 0.;
  double mAttack = 0., mRelease = 0., mEnvelope = 0.;
  double mGain = 1., mMakeupGain = 1., mTarget = 1., mMakeupTarget = 1.;
};
} // namespace grid_colour
