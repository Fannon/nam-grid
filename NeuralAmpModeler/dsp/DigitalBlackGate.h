#pragma once
#include <algorithm>
#include <cmath>

// Original MIT NAM Grid implementation of Digital Black Gate.
// Replaces unlinked Airwindows DigitalBlack/CStripGate cores with a stereo-linked
// detector, rate-independent timing, true downward (-3 dB) hysteresis, and a
// 2 ms de-click open ramp while preserving zero-crossing pitch-tracking and
// darkening closure texture.
class DigitalBlackGate
{
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mDt = 1. / mRate;
    mEnvDecay = std::exp(-1. / (.008 * mRate));
    mOpenStep = 1. / std::max(1., .002 * mRate);
    mHoldSettingSec = 0.;
    mThreshold = .00177827941; // -55 dB default
    ResetState();
  }

  void ResetState()
  {
    mWasNeg = false;
    mHystOpen = false;
    mCrossTimer = mHalfCycleSec = 0.;
    mRoller = mHystRoller = mHoldSec = mEnv = mGate = 0.;
  }

  void SetThreshold(double linearThreshold) { mThreshold = std::max(1.e-6, linearThreshold); }
  void SetHold(double seconds) { mHoldSettingSec = std::max(0., seconds); }

  void Tick(double& left, double& right, int mode) { Step(left, &right, mode); }
  void TickMono(double& left, int mode) { Step(left, nullptr, mode); }

  double Opening() const { return mGate; }

private:
  void Step(double& left, double* right, int mode)
  {
    const double dryL = left, dryR = right ? *right : 0.;
    const double absL = std::abs(dryL), absR = right ? std::abs(dryR) : 0.;
    const double peak = right ? std::max(absL, absR) : absL;

    if (mode == 0)
    {
      const double lead = right && absR > absL ? dryR : dryL;
      const bool neg = lead <= 0.;
      if (mWasNeg && !neg)
      {
        mHalfCycleSec = mCrossTimer;
        mCrossTimer = 0.;
      }
      else
      {
        mCrossTimer = std::min(.12, mCrossTimer + mDt);
      }
      mWasNeg = neg;

      if (peak > mThreshold)
      {
        mHoldSec = mHoldSettingSec;
        const double span = std::clamp(std::max(mHalfCycleSec, mCrossTimer) * 12., .0015, .30);
        mRoller = std::max(mRoller, span);
      }
      else if (mHoldSec > 0.)
      {
        mHoldSec = std::max(0., mHoldSec - mDt);
      }
      else
      {
        mRoller = std::max(0., mRoller - mDt);
      }
    }
    else
    {
      // Instant peak catch with 8 ms decay prevents half-cycle dropouts inside notes.
      mEnv = peak >= mEnv ? peak : peak + mEnvDecay * (mEnv - peak);
      if (mEnv < 1.e-30) mEnv = 0.;
      const double onThreshold = mThreshold;
      const double offThreshold = mThreshold * .7079457843841379; // -3 dB true hysteresis
      if (!mHystOpen)
      {
        if (mEnv > onThreshold)
        {
          mHystOpen = true;
          mHoldSec = mHoldSettingSec;
        }
      }
      else
      {
        if (mEnv > offThreshold)
          mHoldSec = mHoldSettingSec;
        else if (mHoldSec > 0.)
          mHoldSec = std::max(0., mHoldSec - mDt);
        else
          mHystOpen = false;
      }
      mHystRoller = mHystOpen ? 1. : std::max(0., mHystRoller - mDt * 25.); // 40 ms smooth close
    }

    const double targetGate = mode == 0 ? std::clamp(mRoller / .022, 0., 1.) : mHystRoller;
    mGate = targetGate > mGate ? std::min(targetGate, mGate + mOpenStep) : targetGate;

    const auto apply = [&](double x) {
      if (mGate >= 1.) return x;
      if (mGate <= 0.) return 0.;
      const double dark = (x >= 0. ? 1. : -1.) * (1. - std::cos(std::min(std::abs(x), 1.5707963267948966)));
      return x * mGate + dark * mGate * (1. - mGate);
    };
    left = apply(dryL);
    if (right) *right = apply(dryR);
  }

  double mRate = 48000., mDt = 1. / 48000., mEnvDecay = 0., mOpenStep = 1.;
  double mThreshold = .00177827941, mHoldSettingSec = 0.;
  double mCrossTimer = 0., mHalfCycleSec = 0., mRoller = 0., mHystRoller = 0.;
  double mHoldSec = 0., mEnv = 0., mGate = 0.;
  bool mWasNeg = false, mHystOpen = false;
};
