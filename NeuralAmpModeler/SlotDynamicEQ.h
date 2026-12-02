#pragma once
#include "SlotTimeEffects.h"
#include "dsp/PeakingEQ.h"

// Original MIT implementation. A fixed-width normalized TPT band-pass feeds the
// linked detector. A separate symmetric peaking section applies its reduction,
// keeping the selected bandwidth at deep cuts without changing detector tuning.
// TPT SVF equations: Andrew Simper,
// https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf (equations, no copied code).
class SlotDynamicEQ
{
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate); mControls.Reset(mRate);
    mState = {}; mBellState = {}; mFirstAudio = true;
    mAudioG = mAudioK = mStepG = mStepK = 0.;
    mADet = 1.;
    mPower = mReduction = mMaxReduction = 0.; mCounter = 0;
    mShape = -1; mVoice = 1.;
    mLastFreq = mLastQ = mLastAttack = mLastRelease = -1.;
  }
  void Process(double* left, double* right, int frames, const UtilityControls& c, bool = false)
  {
    mControls.Target(c.dynamicEQ, uDynamicEQFrequency);
    const int shape = std::clamp(c.dynamicEQShape, 0, 2);
    if (mShape < 0) mShape = shape;
    double minimumGain = 1.;
    for (int i = 0; i < frames; ++i)
    {
      const auto& v = mControls.Tick();
      const double step = 1. / (.01 * mRate);
      mVoice = shape == mShape ? std::min(1., mVoice + step) : std::max(0., mVoice - step);
      if (mVoice == 0. && shape != mShape)
      {
        mState = {}; mBellState = {};
        mPower = mReduction = 0.;
        mShape = shape;
      }
      if (mCounter++ % 16 == 0)
      {
        bool coeffChanged = false;
        if (v[0] != mLastFreq)
        {
          mLastFreq = v[0];
          const double frequency = std::clamp(v[0], 20., .4 * mRate);
          mG = std::tan(grid_fx::pi * frequency / mRate);
          constexpr double kDet = 1.4142135623730950488;
          mADet = 1. / (1. + mG * (mG + kDet));
          // About two band periods: fast enough for pick bursts, slow enough that
          // low bands do not modulate their own cycles. 0.5 ms to 25 ms.
          mRMS = std::exp(-1. / (std::clamp(2. / frequency, .0005, .025) * mRate));
          coeffChanged = true;
        }
        if (v[1] != mLastQ)
        {
          mLastQ = v[1];
          mK = 1. / std::clamp(v[1], .2, 12.);
          coeffChanged = true;
        }
        if (coeffChanged) mA = 1. / (1. + mG * (mG + mK));
        if (mFirstAudio) { mAudioG = mG; mAudioK = mK; mFirstAudio = false; }
        mStepG = (mG - mAudioG) / 16.; mStepK = (mK - mAudioK) / 16.;
        if (v[4] != mLastAttack) { mLastAttack = v[4]; mAttack = std::exp(-1. / (.001 * v[4] * mRate)); }
        if (v[5] != mLastRelease) { mLastRelease = v[5]; mRelease = std::exp(-1. / (.001 * v[5] * mRate)); }
      }
      mCounter %= 16;
      const double dryL = left[i], dryR = right ? right[i] : dryL;
      const double bandL = Detect(dryL, mState[0]);
      const double bandR = right ? Detect(dryR, mState[1]) : bandL;
      // Max power never cancels anti-phase stereo. Peak-calibrated RMS on a sine.
      const double power = 2. * std::max(bandL * bandL, bandR * bandR);
      mPower = grid_fx::Flush(power + mRMS * (mPower - power));
      constexpr double kKnee = 6., kHalfKnee = 3.;
      const double over = (mPower <= 1.e-18 ? -180. : 10. * std::log10(mPower)) - v[2];
      double rawReduction = 0.;
      if (over >= kHalfKnee) rawReduction = .75 * over;
      else if (over > -kHalfKnee)
      {
        const double x = over + kHalfKnee;
        rawReduction = .75 * x * x / (2. * kKnee);
      }
      const double target = std::clamp(rawReduction, 0., v[3]); // 4:1, 6 dB soft knee, bounded range.
      const double coefficient = target > mReduction ? mAttack : mRelease;
      mReduction = grid_fx::Flush(target + coefficient * (mReduction - target));
      const double blend = v[7] * .01 * mVoice;
      const double gain = mGain(-mReduction * .05, [](double x) { return std::pow(10., x); });
      const double mixedGain = 1. + blend * (gain - 1.);
      minimumGain = std::min(minimumGain, mixedGain);
      mAudioG += mStepG; mAudioK += mStepK;
      double wetL = dryL, wetR = dryR;
      if (mShape == 0)
      {
        const auto bell = grid_peaking::Coefficients::Make(mAudioG, mAudioK, gain);
        wetL = mBellState[0].Tick(dryL, bell);
        wetR = right ? mBellState[1].Tick(dryR, bell) : wetL;
      }
      else
      {
        const auto shelf = mShape == 1
          ? grid_peaking::ShelfCoefficients::MakeLowShelf(mAudioG, mAudioK, gain)
          : grid_peaking::ShelfCoefficients::MakeHighShelf(mAudioG, mAudioK, gain);
        wetL = mBellState[0].TickShelf(dryL, shelf);
        wetR = right ? mBellState[1].TickShelf(dryR, shelf) : wetL;
      }
      const double output = mOutput(v[6] * .05, [](double x) { return std::pow(10., x); });
      left[i] = (dryL + blend * (wetL - dryL)) * output;
      if (right) right[i] = (dryR + blend * (wetR - dryR)) * output;
    }
    mMaxReduction = -20. * std::log10(minimumGain);
  }
  double Reduction() const { return mMaxReduction; }
private:
  struct State { double a = 0., b = 0.; };
  double Detect(double x, State& s) const
  {
    if (mShape == 0)
    {
      const double band = mA * (s.a + mG * (x - s.b));
      const double low = s.b + mG * band;
      s.a = grid_fx::Flush(2. * band - s.a); s.b = grid_fx::Flush(2. * low - s.b);
      return mK * band;
    }
    constexpr double kDet = 1.4142135623730950488;
    const double band = mADet * (s.a + mG * (x - s.b));
    const double low = s.b + mG * band;
    s.a = grid_fx::Flush(2. * band - s.a); s.b = grid_fx::Flush(2. * low - s.b);
    return mShape == 1 ? low : x - kDet * band - low;
  }
  std::array<State, 2> mState{};
  std::array<grid_peaking::State, 2> mBellState{};
  double mAudioG = 0., mAudioK = 0., mStepG = 0., mStepK = 0., mVoice = 1.;
  bool mFirstAudio = true;
  grid_fx::SmoothControls<8> mControls;
  grid_fx::Memo mGain, mOutput;
  double mRate = 48000., mG = 0., mK = 1., mA = 1., mADet = 1., mRMS = 0., mPower = 0.;
  double mAttack = 0., mRelease = 0., mReduction = 0., mMaxReduction = 0.;
  double mLastFreq = -1., mLastQ = -1., mLastAttack = -1., mLastRelease = -1.;
  int mCounter = 0, mShape = -1;
};
