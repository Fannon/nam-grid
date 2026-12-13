#pragma once
#include <algorithm>
#include <cmath>

namespace grid_fx
{
// The delay is measured backwards from a write head that advances by one
// sample per tick. Its change subtracts from tape playback speed.
class TapeReadHead
{
public:
  void Reset() { *this = {}; }
  double Tick(double target)
  {
    if (!std::isfinite(target)) [[unlikely]] return mTap;
    target = std::max(1., target);
    if (!mInitialized) [[unlikely]]
    {
      mInitialized = true;
      return mTap = target;
    }
    // Limit the combined time and wow/flutter trajectory to forward playback
    // between one eighth and twice normal speed, even on a large Time jump.
    return mTap = std::clamp(target, mTap - 1., mTap + .875);
  }
  double Tap() const { return mTap; }

private:
  double mTap = 1.;
  bool mInitialized = false;
};
}
