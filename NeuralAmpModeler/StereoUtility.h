#pragma once
#include "EffectParameters.h"
#include <vector>

// Balance preserves unity at center and attenuates the opposite side at extremes.
// Stereo is a centered mid/side amount; polarity and gain changes ramp through zero without a jump.
// Every gain, balance, polarity or width change takes the same 5 ms linear ramp as a slot bypass.
class StereoUtility
{
public:
  // Discard inactive routing audio without changing capacity or allocating.
  void ClearHistory()
  {
    for (auto& history : mHistory) std::fill(history.begin(), history.end(), 0.);
    mIndex = 0; mFirst = true;
  }
  void Reset(double rate)
  {
    mRate = std::isfinite(rate) ? std::clamp(rate, 1., 1'000'000.) : 48000.;
    mStep = 1. / std::max(1., mRate * .005);
    mFirst = true;
    mDelay = mSkew = 0.; mIndex = 0; mMode = {1., 0., 0., 0.};
    for (auto& history : mHistory) history.assign(static_cast<size_t>(std::ceil(mRate * .041)) + 4, 0.);
  }
  void Process(double* left, double* right, int frames, const UtilityControls& c)
  {
    if (mHistory[0].empty() || mHistory[1].empty()) return;
    const auto clampNaN = [](double v, double lo, double hi) { return !(v >= lo) ? lo : (v > hi ? hi : v); };
    const double gain = std::pow(10., clampNaN(c.level, -60., 12.) * .05);
    const double balance = clampNaN(c.balance * .01, -1., 1.);
    const std::array<double, 3> target{gain * (1. - std::max(0., balance)) * (c.invertL ? -1. : 1.),
                                       gain * (1. + std::min(0., balance)) * (c.invertR ? -1. : 1.),
                                       1. + clampNaN(c.stereo * .01, -1., 1.)};
    const int mode = std::clamp(static_cast<int>(clampNaN(c.extra.utilityMode, 0., 3.)), 0, 3);
    const double skew = clampNaN(c.extra.utilitySkew, -20., 20.) * .001 * mRate;
    const double delay = clampNaN(c.fineDelay, 0., 20.) * .001 * mRate;
    if (mFirst)
    {
      mValue = mTarget = target;
      mIncrement = {};
      mDelay = delay;
      mSkew = skew;
      mMode = {}; mMode[mode] = 1.;
      mFirst = false;
    }
    // Each new target starts a 5 ms linear ramp from the current value: a fixed slope
    // let small but audible jumps, such as -60 dB, finish in under a millisecond.
    // Delay slews separately at .25 sample/sample.
    for (int j = 0; j < 3; ++j)
      if (target[j] != mTarget[j])
      {
        mTarget[j] = target[j];
        mIncrement[j] = std::abs(target[j] - mValue[j]) * mStep;
      }
    for (int i = 0; i < frames; ++i)
    {
      for (int j = 0; j < 3; ++j)
        mValue[j] += std::clamp(mTarget[j] - mValue[j], -mIncrement[j], mIncrement[j]);
      const double l = left[i], r = right ? right[i] : l;
      for (int j = 0; j < 4; ++j) mMode[j] += std::clamp((mode == j ? 1. : 0.) - mMode[j], -mStep, mStep);
      mSkew += std::clamp(skew - mSkew, -.25, .25);
      mDelay += std::clamp(delay - mDelay, -.25, .25);
      mHistory[0][mIndex] = l; mHistory[1][mIndex] = r;
      const auto read = [&](int ch, double d) {
        const size_t size = mHistory[ch].size();
        const double maxDelay = static_cast<double>(size - 4);
        d = clampNaN(d, 0., maxDelay);
        if (d == 0.) return mHistory[ch][mIndex];
        const auto at = [&](size_t off) {
          return mHistory[ch][mIndex >= off ? mIndex - off : size - (off - mIndex)];
        };
        if (d < 1.)
        {
          // Causal 3-point Lagrange for sub-sample delays (no future sample available).
          const double y0 = at(0), y1 = at(1), y2 = at(2);
          return y0 * (.5 * (1. - d) * (2. - d)) + y1 * (d * (2. - d)) + y2 * (-.5 * d * (1. - d));
        }
        const size_t whole = static_cast<size_t>(d);
        const double t = d - static_cast<double>(whole);
        const double a = at(whole - 1), b = at(whole), c = at(whole + 1), d4 = at(whole + 2);
        return b + .5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d4 + t * (3. * (b - c) + d4 - a)));
      };
      const double originalL = read(0, mDelay + std::max(0., -mSkew));
      const double originalR = read(1, mDelay + std::max(0., mSkew));
      const double dl = (mMode[0] + mMode[2]) * originalL + (mMode[1] + mMode[3]) * originalR;
      const double dr = (mMode[0] + mMode[3]) * originalR + (mMode[1] + mMode[2]) * originalL;
      if (++mIndex == mHistory[0].size()) mIndex = 0;
      const double mid = .5 * (dl + dr), side = .5 * (dl - dr) * mValue[2];
      left[i] = (mid + side) * mValue[0];
      if (right)
        right[i] = (mid - side) * mValue[1];
    }
  }
  // Lane-alignment fast path: skips UtilityControls construction, gain/balance/width math,
  // and mode crossfades while preserving bit-identical fractional delay history and slew.
  void ProcessDelayOnly(double* left, double* right, int frames, double delayMs)
  {
    if (mHistory[0].empty() || mHistory[1].empty() || frames <= 0) return;
    const auto clampNaN = [](double v, double lo, double hi) { return !(v >= lo) ? lo : (v > hi ? hi : v); };
    const double delay = clampNaN(delayMs, 0., 20.) * .001 * mRate;
    if (mFirst)
    {
      mDelay = delay;
      mFirst = false;
    }
    const size_t size = mHistory[0].size();
    const double maxDelay = static_cast<double>(size - 4);
    if (mDelay == 0. && delay == 0.)
    {
      for (int i = 0; i < frames; ++i)
      {
        const double l = left[i], r = right ? right[i] : l;
        mHistory[0][mIndex] = l;
        mHistory[1][mIndex] = r;
        if (++mIndex == size) mIndex = 0;
      }
      return;
    }
    const auto read = [&](int ch, double d) {
      d = clampNaN(d, 0., maxDelay);
      if (d == 0.) return mHistory[ch][mIndex];
      const auto at = [&](size_t off) {
        return mHistory[ch][mIndex >= off ? mIndex - off : size - (off - mIndex)];
      };
      if (d < 1.)
      {
        const double y0 = at(0), y1 = at(1), y2 = at(2);
        return y0 * (.5 * (1. - d) * (2. - d)) + y1 * (d * (2. - d)) + y2 * (-.5 * d * (1. - d));
      }
      const size_t whole = static_cast<size_t>(d);
      const double t = d - static_cast<double>(whole);
      const double a = at(whole - 1), b = at(whole), c = at(whole + 1), d4 = at(whole + 2);
      return b + .5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d4 + t * (3. * (b - c) + d4 - a)));
    };
    for (int i = 0; i < frames; ++i)
    {
      const double l = left[i], r = right ? right[i] : l;
      mDelay += std::clamp(delay - mDelay, -.25, .25);
      mHistory[0][mIndex] = l;
      mHistory[1][mIndex] = r;
      left[i] = read(0, mDelay);
      if (right)
        right[i] = read(1, mDelay);
      if (++mIndex == size) mIndex = 0;
    }
  }

private:
  std::array<double, 3> mValue{1., 1., 1.}, mTarget{1., 1., 1.}, mIncrement{};
  double mStep = 1. / 240.;
  bool mFirst = true;
  std::array<std::vector<double>, 2> mHistory;
  size_t mIndex = 0;
  double mRate = 48000., mDelay = 0., mSkew = 0.;
  std::array<double, 4> mMode{1., 0., 0., 0.};
};
