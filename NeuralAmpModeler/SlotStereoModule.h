#pragma once
#include "SlotTimeEffects.h"
#include "dsp/StateVariableFilter.h"

// Original NAM Grid design. Riverflux Spatial EQ inspired the band-selective
// widening idea. Only the side changes, so both a mono fold and the timing
// of the direct guitar stay intact. All delay memory is prepared in Reset.
class SlotStereoModule
{
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mControls.Reset(mRate);
    mBand = {}; mProtect = {};
    mCounter = 0; mFrequency = mBandwidth = mCutoff = -1.;
    for (size_t i = 0; i < mTaps.size(); ++i)
      mTaps[i] = std::max(1, static_cast<int>(std::round(kTimes[i] * .001 * mRate)));
    mLine.Reset(mTaps.back());
  }

  static double Damping(double octaves)
  {
    const double ratio = std::exp2(.5 * octaves);
    return ratio - 1. / ratio;
  }

  void Process(double* left, double* right, int frames, const UtilityControls& c)
  {
    mControls.Target(c.extra.stereo, uStereoFrequency);
    for (int i = 0; i < frames; ++i)
    {
      const auto& v = mControls.Tick();
      if (mCounter == 0)
      {
        if (v[0] != mFrequency || v[1] != mBandwidth)
        {
          if (v[0] != mFrequency) mG = Pole(mFrequency = v[0]);
          if (v[1] != mBandwidth) mK = Damping(mBandwidth = v[1]);
          mBandCoeffs = Coefficients(mG, mK);
        }
        if (v[4] != mCutoff) mProtectCoeffs = Coefficients(Pole(mCutoff = v[4]), std::sqrt(2.));
      }
      mCounter = (mCounter + 1) % 16;
      // Skip all eight tap reads in mono. Keep the history and filter
      // decay current so returning to stereo never replays stale samples.
      if (!right)
      {
        mLine.Push(Filter(0, left[i]));
        Filter(1, 0.);
        continue;
      }
      const double l = left[i], r = right[i];
      const double mid = Filter(0, .5 * (l + r));
      const double side = Filter(1, .5 * (l - r));
      // Crossfade two fixed, irregular reflection patterns. Opposing signs
      // disperse transients and changing Depth never moves a read head.
      const auto tap = [&](int n) { return mLine.ReadIntInRange(mTaps[n]); };
      const double nearField = .42 * (tap(0) - tap(1)) + .24 * (tap(3) - tap(2));
      const double farField = .42 * (tap(4) - tap(6)) + .24 * (tap(7) - tap(5));
      mLine.Push(mid);
      const double depth = .01 * v[3], width = .01 * v[2];
      const double reflections = nearField + depth * (farField - nearField);
      const double delta = .01 * v[5] * (width * reflections + (width - 1.) * side);
      left[i] = l + delta;
      right[i] = r - delta;
    }
  }

private:
  double Pole(double hz) const { return std::tan(grid_fx::pi * std::min(hz / mRate, .45)); }
  double Filter(int ch, double input)
  {
    const double high = mProtect[ch].Tick(input, mProtectCoeffs).high;
    return mK * mBand[ch].Tick(high, mBandCoeffs).band;
  }

  static constexpr std::array<double, 8> kTimes{1.9, 3.7, 5.3, 8.9, 11.3, 16.7, 23.9, 32.3};
  std::array<int, 8> mTaps{};
  grid_fx::BasicDelayLine<double, true> mLine;
  grid_fx::SmoothControls<6> mControls;
  std::array<grid_filter::StateVariable, 2> mBand{}, mProtect{};
  double mRate = 48000., mFrequency = -1., mBandwidth = -1., mCutoff = -1.;
  using Coefficients = grid_filter::StateVariable::Coefficients;
  Coefficients mBandCoeffs, mProtectCoeffs;
  double mG = 0., mK = 0.;
  int mCounter = 0;
};
