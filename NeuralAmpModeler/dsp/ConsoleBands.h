#pragma once
#include "ConsoleColour.h"
#include <algorithm>
#include <array>
#include <cmath>

// A complementary three-band split. Quiet-signal gains use the normal dB
// mapping. Boosts add a softly limiting contribution as the band gets louder.
namespace console_eq
{
inline double ExtraGain(double db) { return std::pow(10., db / 20.) - 1.; }

inline double Shape(double x, double extra)
{
  return x + extra * (extra > 0. ? grid_colour::SoftLimit(x, .48) : x);
}
class Bands
{
public:
  void Reset()
  {
    mLow = {}; mTop = {};
    mExtraGain = {}; mTarget = {}; mStep = {};
    mLowAmount = mLowTarget = mLowStep = 0.;
    mTopAmount = mTopTarget = mTopStep = 0.;
    mFirst = true; mSteps = 0;
  }
  // Gains in dB (-6 to +6), corners in Hz. The gains and corners ramp linearly
  // over `steps` samples (the caller's control interval); the first settings apply immediately.
  void Set(double rate, double trebleDB, double midDB, double bassDB, double trebleHz, double bassHz, int steps)
  {
    bassHz = std::min(bassHz, trebleHz);
    // Bilinear (TPT) one-poles: the analogue first-order response, so the high band
    // reaches its full change near Nyquist instead of stopping short of it.
    const auto coefficient = [rate](double hz) {
      const double g = std::tan(3.141592653589793 * std::clamp(hz, 10., .45 * rate) / rate);
      return g / (1. + g);
    };
    const std::array<double, 3> target{ExtraGain(trebleDB), ExtraGain(midDB), ExtraGain(bassDB)};
    const double lowTarget = coefficient(bassHz), topTarget = coefficient(trebleHz);
    if (mFirst || steps < 1)
    {
      mExtraGain = target; mStep = {};
      mLowAmount = mLowTarget = lowTarget; mLowStep = 0.;
      mTopAmount = mTopTarget = topTarget; mTopStep = 0.;
      mSteps = 0; mFirst = false;
    }
    else
    {
      for (int b = 0; b < 3; ++b) mStep[b] = (target[b] - mExtraGain[b]) / steps;
      mTarget = target;
      mLowStep = (lowTarget - mLowAmount) / steps; mLowTarget = lowTarget;
      mTopStep = (topTarget - mTopAmount) / steps; mTopTarget = topTarget;
      mSteps = steps;
    }
  }
  // Advance the gain and corner ramps once per sample, before both channels' Tick.
  void Advance()
  {
    if (mSteps == 0) return;
    if (--mSteps == 0)
    {
      mExtraGain = mTarget;
      mLowAmount = mLowTarget;
      mTopAmount = mTopTarget;
    }
    else
    {
      for (int b = 0; b < 3; ++b) mExtraGain[b] += mStep[b];
      mLowAmount += mLowStep;
      mTopAmount += mTopStep;
    }
  }
  double Tick(double x, int channel)
  {
    const double bass = Low(x, mLow[channel], mLowAmount), top = Low(x, mTop[channel], mTopAmount);
    const double treble = x - top, mid = top - bass;
    return Shape(bass, mExtraGain[2]) + Shape(mid, mExtraGain[1]) + Shape(treble, mExtraGain[0]);
  }

private:
  static double Low(double x, double& state, double amount)
  {
    const double v = (x - state) * amount, low = v + state;
    state = low + v;
    if (std::abs(state) < 1.e-30) state = 0.;
    return low;
  }
  std::array<double, 3> mExtraGain{}, mTarget{}, mStep{}; // Treble, Mid, Bass.
  int mSteps = 0;
  bool mFirst = true;
  double mLowAmount = 0., mLowTarget = 0., mLowStep = 0.;
  double mTopAmount = 0., mTopTarget = 0., mTopStep = 0.;
  std::array<double, 2> mLow{}, mTop{};
};
} // namespace console_eq
