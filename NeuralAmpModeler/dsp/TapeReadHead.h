#pragma once
#include <algorithm>

namespace grid_fx
{
// The delay is measured backwards from a write head that advances by one
// sample per tick. Its change subtracts from tape playback speed.
class TapeReadHead
{
public:
  void Reset() { mTap = -1.; }
  double Tick(double target)
  {
    // Limit the combined time and wow/flutter trajectory to forward playback
    // between one eighth and twice normal speed, even on a large Time jump.
    mTap = mTap < 0. ? target : std::clamp(target, mTap - 1., mTap + .875);
    return mTap;
  }
  double Tap() const { return mTap; }

private:
  double mTap = -1.;
};
}
