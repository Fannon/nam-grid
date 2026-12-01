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
    mPitchArmed = false;
    mHasCycle = false;
    mHystOpen = false;
    mCrossTimer = mCycleSec = mPitchHoldSec = mSilentSec = mIdleSec = 0.;
    mZeroCloseSec = .002;
    mCloseRamp = mHystRoller = mHoldSec = mEnv = mGate = 0.;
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
      const double absLead = std::abs(lead);
      if (absLead <= 1.e-12)
      {
        mSilentSec = std::min(.12, mSilentSec + mDt);
        if (mPitchArmed)
          mCrossTimer = std::min(.12, mCrossTimer + mDt);
      }
      else
      {
        mSilentSec = 0.;
        const bool neg = lead < 0.;
        if (mWasNeg && !neg)
        {
          if (mPitchArmed && mCrossTimer < .12)
          {
            mCycleSec = mCrossTimer;
            mHasCycle = true;
          }
          mPitchArmed = true;
          mCrossTimer = 0.;
        }
        else if (mPitchArmed)
        {
          mCrossTimer = std::min(.12, mCrossTimer + mDt);
        }
        mWasNeg = neg;
      }

      if (peak > mThreshold)
        mIdleSec = 0.;
      else
        mIdleSec = std::min(.12, mIdleSec + mDt);

      // Reset pitch tracking only on sustained digital silence (5 ms) or long
      // continuous below-threshold idle (120 ms), never on waveform zero crossings
      // or brief sub-threshold troughs inside a low note.
      if (mSilentSec >= .005 || mIdleSec >= .12)
      {
        mPitchArmed = false;
        mHasCycle = false;
        mCrossTimer = 0.;
        mCycleSec = 0.;
        mWasNeg = false;
      }

      if (peak > mThreshold)
      {
        mHoldSec = mHoldSettingSec;
        mPitchHoldSec = mHasCycle ? std::clamp(mCycleSec * 4., .001, .25) : .001;
        mZeroCloseSec = mHasCycle ? std::clamp(mCycleSec * 3., .002, .035) : .002;
        mCloseRamp = 1.;
      }
      else if (mHoldSec > 0.)
      {
        mHoldSec = std::max(0., mHoldSec - mDt);
      }
      else if (mPitchHoldSec > 0.)
      {
        mPitchHoldSec = std::max(0., mPitchHoldSec - mDt);
      }
      else
      {
        mCloseRamp = std::max(0., mCloseRamp - mDt / mZeroCloseSec);
      }
    }
    else
    {
      mWasNeg = mPitchArmed = mHasCycle = false;
      mCrossTimer = mCycleSec = mSilentSec = mIdleSec = 0.;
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

    const double targetGate = mode == 0 ? mCloseRamp : mHystRoller;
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
  double mCrossTimer = 0., mCycleSec = 0., mPitchHoldSec = 0., mZeroCloseSec = .002, mSilentSec = 0., mIdleSec = 0.;
  double mCloseRamp = 0., mHystRoller = 0., mHoldSec = 0., mEnv = 0., mGate = 0.;
  bool mWasNeg = false, mPitchArmed = false, mHasCycle = false, mHystOpen = false;
};
