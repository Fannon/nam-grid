#pragma once
#include "SlotTimeEffects.h"
#include "dsp/PedalDrive.h"

// Voiced, oversampled drive, with independent stereo instances in NAMStage.
// Low keep subtracts a complementary low band before the entire drive/EQ path
// and restores it afterward. Restored lows and outer dry pass through unshifted.
class SlotPedalDrive
{
public:
  // The minimum-phase filters need no lookahead, so the pedal adds no latency and
  // needs no dry/Low keep delay lines to stay aligned with the rest of the grid.
  static constexpr int latency = grid_pedal::Oversampler4x::latency;
  // Explicit ADAA on/off is an offline comparison hook for the aliasing tests,
  // not a saved control; production always resets with the treatment enabled.
  void Reset(double rate, bool antialiasRodent = true)
  {
    mRate = std::max(1., rate);
    mAntialiasRodent = antialiasRodent;
    mControls.Reset(mRate);
    mLevelMatch.Reset(mRate);
    mOversampler.Reset();
    mCoefficients.Reset(4. * mRate);
    mVoices = {};
    mWeights = {};
    mLowState = mBodyState = mPrevious = mDC = mToneState = 0.;
    mCounter = 0;
    mFirst = true;
    mCached.fill(-1.e30);
  }
  void Process(double* samples, int frames, const UtilityControls& controls)
  {
    if (frames <= 0)
      return;
    mControls.Target(controls.pedal, uPedalStyle);
    mLevelMatch.Target({controls.pedalLevelMatch}, uPedalLevelMatch);
    const int style = static_cast<int>(std::clamp(controls.pedal[0], 0., double(effect_modes::pedalCount - 1)));
    if (mFirst)
    {
      mWeights[style] = 1.;
      mFirst = false;
    }
    else if (mWeights[style] == 0.)
      mVoices[style] = {};
    for (int i = 0; i < frames; ++i)
    {
      const auto& c = mControls.Tick();
      // Gains follow every smoothed sample (16-sample steps made zipper noise);
      // filter poles and the character voice keep their 16-sample schedule.
      if (c[1] != mCached[1])
      {
        mDrive = std::pow(10., c[1] * .05);
        mRootDrive = std::sqrt(mDrive);
        mCached[1] = c[1];
      }
      if (c[3] != mCached[3])
      {
        mBody = std::pow(10., c[3] * .05) - 1.;
        mCached[3] = c[3];
      }
      if (c[6] != mCached[6])
      {
        mOutput = std::pow(10., c[6] * .05);
        mCached[6] = c[6];
      }
      if (mCounter == 0)
      {
        if (c[2] != mCached[2])
          mTonePole = std::exp(-2. * grid_pedal::pi * std::min(c[2], .4 * mRate) / (4. * mRate));
        if (c[4] != mCached[4])
          mSplitPole = std::exp(-2. * grid_pedal::pi * std::min(c[4], .4 * mRate) / mRate);
        if (c[8] != mCached[8])
          mCharacter.Reset(c[8] * .01);
        mCached = c;
      }
      mCounter = (mCounter + 1) % 16;
      const bool settled = mWeights[style] == 1.;
      if (!settled)
      {
        double others = 0.;
        for (int j = 0; j < effect_modes::pedalCount; ++j)
          if (j != style)
          {
            mWeights[j] = std::max(0., mWeights[j] - 1. / (.02 * mRate));
            others += mWeights[j];
          }
        mWeights[style] = 1. - others;
      }
      const double match = mLevelMatch.Tick()[0];
      const auto voiceGain = [&](int voice) {
        return match == 0. ? 1. : std::lerp(1., grid_pedal::LevelMatchGain(voice, c[1]), match);
      };
      const double level = voiceGain(style);
      const double input = samples[i];
      mLowState = grid_pedal::Flush(input + mSplitPole * (mLowState - input));
      const double kept = mLowState * c[5] * .01;
      const double dry = input, low = kept;
      const double processed = mOversampler.Tick(input - kept, [&](double x) {
        mBodyState = grid_pedal::Flush(x + mCoefficients.poles[grid_pedal::Coefficients::Body] * (mBodyState - x));
        x += mBody * mBodyState;
        double wet = 0.;
        if (settled)
          wet = level * mVoices[style].Tick(x, style, mDrive, mRootDrive, c[1] / 36., mCharacter, mCoefficients, mAntialiasRodent);
        else
          for (int j = 0; j < effect_modes::pedalCount; ++j)
            if (mWeights[j] > 0.)
              wet += mWeights[j] * (j == style ? level : voiceGain(j))
                     * mVoices[j].Tick(x, j, mDrive, mRootDrive, c[1] / 36., mCharacter, mCoefficients, mAntialiasRodent);
        mDC = grid_pedal::Flush(wet - mPrevious + mCoefficients.dc * mDC);
        mPrevious = wet;
        mToneState = grid_pedal::Flush(mDC + mTonePole * (mToneState - mDC));
        return mToneState;
      });
      samples[i] = (dry + c[7] * .01 * (processed + low - dry)) * mOutput;
    }
  }

private:
  grid_fx::SmoothControls<9> mControls;
  grid_fx::SmoothControls<1> mLevelMatch;
  grid_pedal::Oversampler4x mOversampler;
  grid_pedal::Coefficients mCoefficients;
  grid_pedal::Character mCharacter;
  std::array<grid_pedal::Voice, effect_modes::pedalCount> mVoices{};
  std::array<double, effect_modes::pedalCount> mWeights{};
  std::array<double, 9> mCached{};
  double mRate = 48000., mLowState = 0., mBodyState = 0., mPrevious = 0., mDC = 0., mToneState = 0.;
  double mDrive = 1., mRootDrive = 1., mTonePole = 0., mSplitPole = 0., mBody = 0., mOutput = 1.;
  int mCounter = 0;
  bool mFirst = true, mAntialiasRodent = true;
};
