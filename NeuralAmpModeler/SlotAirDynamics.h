#pragma once
#include "SlotTimeEffects.h"
#include "dsp/DarkGate.h"

inline bool IsAirDynamics(SlotEffect effect)
{ return effect == SlotEffect::DigitalBlack; }

// Dark Gate: one stereo-linked dark-tail hush. The legacy mode field is
// retained for host/project compatibility; both saved values use the same DSP.
class SlotAirDynamics
{
public:
  void Reset(double rate, SlotEffect)
  {
    mRate = std::max(1., rate);
    mControls.Reset(mRate);
    mGate.Reset(mRate);
    mCounter = 0;
    mMeterIn = mMeterOut = 0.;
    mMeterPole = std::exp(-1. / (.020 * mRate));
    mMinimum = 1.;
    mLastThresholdDB = std::numeric_limits<double>::quiet_NaN();
    mLastHoldMs = -1.;
  }
  void Process(double* left, double* right, int frames, const UtilityControls& c)
  {
    mControls.Target(c.black, uBlackThreshold);
    double minSq = 1.;
    for (int i = 0; i < frames; ++i)
    {
      const auto& v = mControls.Tick();
      if (mCounter == 0)
      {
        if (v[0] != mLastThresholdDB)
        {
          mLastThresholdDB = v[0];
          mGate.SetThreshold(std::pow(10., v[0] / 20.));
        }
        if (c.blackHold != mLastHoldMs)
        {
          mLastHoldMs = c.blackHold;
          mGate.SetHold(c.blackHold * .001);
        }
      }
      mCounter = (mCounter + 1) % 32;
      const double dryL = std::isfinite(left[i]) ? left[i] : 0.;
      const double dryR = right && std::isfinite(right[i]) ? right[i] : 0.;
      double wetL = dryL, wetR = dryR;
      if (right)
        mGate.Tick(wetL, wetR);
      else
        mGate.TickMono(wetL);
      // Land exactly at full wet after automation, so closed really is digital
      // silence rather than a tiny residual from an asymptotic Mix smoother.
      if (c.black[1] == 100. && v[1] > 100. - 1.e-9) mControls.Snap(1, 100.);
      const double mix = mControls.Value(1) * .01;
      const double blendedL = mix == 0. ? dryL : dryL + mix * (wetL - dryL);
      const double blendedR = right ? (mix == 0. ? dryR : dryR + mix * (wetR - dryR)) : 0.;
      // Filtering changes phase: instantaneous sample ratios can falsely report
      // a closed gate at every zero crossing. Meter linked smoothed signal power.
      const double inPower = dryL * dryL + (right ? dryR * dryR : 0.);
      const double outPower = blendedL * blendedL + (right ? blendedR * blendedR : 0.);
      mMeterIn = grid_fx::Flush(inPower + mMeterPole * (mMeterIn - inPower));
      mMeterOut = grid_fx::Flush(outPower + mMeterPole * (mMeterOut - outPower));
      if (mix != 0.)
      {
        if (mGate.Opening() == 0.)
        {
          const double g = std::clamp(1. - mix, 0., 1.);
          minSq = std::min(minSq, g * g);
        }
        else if (mMeterIn <= 1.e-20)
        {
          const double g = std::clamp(1. + mix * (mGate.Opening() - 1.), 0., 1.);
          minSq = std::min(minSq, g * g);
        }
        else if (mMeterOut < mMeterIn * minSq)
          minSq = std::max(0., mMeterOut / mMeterIn);
      }
      const double output = mOutput(v[2] / 20., [](double x) { return std::pow(10., x); });
      left[i] = blendedL * output;
      if (right)
        right[i] = blendedR * output;
    }
    mMinimum = std::sqrt(minSq);
  }
  double Reduction() const { return -20. * std::log10(std::max(1.e-6, mMinimum)); }

private:
  DarkGate mGate;
  grid_fx::SmoothControls<3> mControls;
  grid_fx::Memo mOutput;
  double mRate = 48000., mMinimum = 1., mMeterIn = 0., mMeterOut = 0., mMeterPole = 0.;
  double mLastThresholdDB = std::numeric_limits<double>::quiet_NaN(), mLastHoldMs = -1.;
  int mCounter = 0;
};
