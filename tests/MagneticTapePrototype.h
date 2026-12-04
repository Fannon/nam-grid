#pragma once

#include "SlotTimeEffects.h"
#include <cstdint>
#include <string_view>

namespace tape_study
{
struct Transport
{
  double wowMs;
  double flutterMs;
  double hiss;
  double dropout;
};

struct Profile
{
  std::string_view name;
  double recordGain;
  double memory;
  double emphasis;
  double lossHz;
  double bumpHz;
  double bump;
  Transport transport;
};

// Original voicings. The machine families describe the intended character
// and use their own gain, record/playback response and transport condition.
inline constexpr std::array<Profile, 4> profiles{{
  {"worn-cassette", 1.56, 1., .72, 3900., 104., .42, {2.6, .18, .020, .68}},
  {"clean-cassette", 1.06, .82, .60, 10500., 89., .24, {.35, .033, .0021, 0.}},
  {"warm-reel", .80, .68, .47, 14500., 69., .28, {.13, .013, .00065, 0.}},
  {"studio-reel", .48, .36, .34, 22000., 52., .09, {0., 0., 0., 0.}},
}};

// A weighted bank of play operators approximates magnetic memory. The state
// stays within a bounded distance of the input and leaks over time at rest.
class Magnetics
{
public:
  void Reset(double rate, double memory)
  {
    mDomains.fill(0.);
    mMemory = std::clamp(memory, 0., 1.);
    mLeak = std::exp(-1. / (.018 * rate));
  }

  double Field(double input)
  {
    constexpr std::array<double, 3> widths{.025, .09, .24};
    constexpr std::array<double, 3> weights{.16, .15, .12};
    double field = input;
    for (size_t i = 0; i < widths.size(); ++i)
    {
      mDomains[i] = std::clamp(mLeak * mDomains[i], input - widths[i], input + widths[i]);
      field += mMemory * weights[i] * (mDomains[i] - input);
    }
    return field;
  }

  // The earlier drive-only experiment continues to use this curve directly.
  double Tick(double input)
  {
    const double field = Field(input);
    return field / std::sqrt(1. + field * field);
  }

private:
  std::array<double, 3> mDomains{};
  double mMemory = 0., mLeak = 0.;
};

// Record and playback architecture reference: Jatin Chowdhury, DAFx 2019.
// https://www.dafx.de/paper-archive/2019/DAFx2019_paper_3.pdf
class RecordPlayback
{
public:
  void Reset(double rate, double drive, const Profile& profile)
  {
    mMagnetics.Reset(rate, profile.memory);
    mDrive = drive * profile.recordGain;
    mRecordPole = std::exp(-2. * grid_fx::pi * 2800. / rate);
    mReproPole = std::exp(-2. * grid_fx::pi * profile.lossHz / rate);
    mDC = std::exp(-2. * grid_fx::pi * 12. / rate);
    mEmphasis = profile.emphasis * mRecordPole;
    mInverseLead = 1. / (1. + mEmphasis);
    mReproFeedback = (1. + profile.emphasis) * mRecordPole;
    mRecordLow = mPreviousPlaybackInput = mDeEmphasis = mHighLoss = mDCLow = 0.;
    mPreviousHysteresisField = 0.;
    mPreviousNorm = 1.;
    mBumpLow = mBumpBand = 0.;
    mBumpGain = profile.bump;
    mBumpG = std::tan(grid_fx::pi * profile.bumpHz / rate);
    mBumpA = 1. / (1. + mBumpG * (1.1 + mBumpG));
  }

  double Tick(double input)
  {
    // Record emphasis and reciprocal playback EQ create level-dependent
    // extra saturation in the highs. The separate head loss stays at every level.
    const double record = input + mEmphasis * (input - mRecordLow);
    mRecordLow = grid_fx::Flush(input + mRecordPole * (mRecordLow - input));
    const double field = mMagnetics.Field(mDrive * record);

    // The antiderivative of x/sqrt(1 + x*x) is sqrt(1 + x*x). Rationalize
    // its divided difference to avoid subtracting nearly equal numbers.
    const double norm = std::sqrt(1. + field * field);
    const double magnetic = (field + mPreviousHysteresisField) / (norm + mPreviousNorm);
    mPreviousHysteresisField = field;
    mPreviousNorm = norm;

    mDeEmphasis = grid_fx::Flush((magnetic - mRecordPole * mPreviousPlaybackInput
                               + mReproFeedback * mDeEmphasis) * mInverseLead);
    mPreviousPlaybackInput = magnetic;
    mHighLoss = grid_fx::Flush(mDeEmphasis + mReproPole * (mHighLoss - mDeEmphasis));
    mDCLow = grid_fx::Flush(mHighLoss + mDC * (mDCLow - mHighLoss));
    const double playback = mHighLoss - mDCLow;
    const double band = mBumpA * (mBumpBand + mBumpG * (playback - mBumpLow));
    const double low = mBumpLow + mBumpG * band;
    mBumpBand = grid_fx::Flush(2. * band - mBumpBand);
    mBumpLow = grid_fx::Flush(2. * low - mBumpLow);
    return playback + mBumpGain * band;
  }

private:
  Magnetics mMagnetics;
  double mDrive = 1., mEmphasis = 0., mInverseLead = 1., mReproFeedback = 0.;
  double mRecordPole = 0., mReproPole = 0., mDC = 0.;
  double mRecordLow = 0., mPreviousPlaybackInput = 0., mDeEmphasis = 0., mHighLoss = 0., mDCLow = 0.;
  double mPreviousHysteresisField = 0., mPreviousNorm = 1.;
  double mBumpA = 0., mBumpG = 0., mBumpLow = 0., mBumpBand = 0., mBumpGain = 0.;
};

class PlaybackTransport
{
public:
  // Identical transport clocks share motion and dropouts. The noise seeds
  // are independent so the cassette hiss is not tied to the stereo center.
  void Reset(double rate, Transport settings, int channel = 0)
  {
    mRate = rate;
    mSettings = settings;
    const double excursion = .002 * (settings.wowMs + settings.flutterMs) * rate;
    mDelay.Reset(static_cast<int>(std::ceil(excursion)) + 8);
    mHissHighPassPole = std::exp(-2. * grid_fx::pi * 1200. / rate);
    mHissLowPassPole = std::exp(-2. * grid_fx::pi * 7300. / rate);
    mHissLow = mHissBand = 0.;
    mPhase = 0.;
    mUntilDropout = static_cast<int>(.31 * rate);
    mDropoutRemaining = 0;
    mDropoutLength = 1;
    mDropoutDepth = 0.;
    mNoiseSeed = channel == 0 ? 0x7f4a7c15u : 0x517cc1b7u;
    mDropoutSeed = 0x6d2b79f5u;
  }

  double Tick(double input)
  {
    if (mSettings.wowMs > 0. || mSettings.flutterMs > 0.)
    {
      // The three cyclic components share a 100-second repeat period.
      const double t = mPhase;
      mPhase += 1. / mRate;
      if (mPhase >= 100.) mPhase -= 100.;
      const double wow = .75 * std::sin(2. * grid_fx::pi * .49 * t)
                       + .25 * std::sin(2. * grid_fx::pi * .67 * t + .8);
      const double flutter = std::sin(2. * grid_fx::pi * 7.1 * t + .3);
      const double range = mSettings.wowMs + mSettings.flutterMs;
      const double travel = range + mSettings.wowMs * wow + mSettings.flutterMs * flutter;
      mDelay.Push(input);
      input = mDelay.ReadCubic(3. + .001 * mRate * travel);
    }

    if (mSettings.dropout > 0.)
    {
      if (mDropoutRemaining == 0 && --mUntilDropout <= 0)
      {
        mDropoutLength = static_cast<int>(mRate * (.030 + .075 * Random(mDropoutSeed)));
        mDropoutRemaining = mDropoutLength;
        mDropoutDepth = mSettings.dropout * (.60 + .40 * Random(mDropoutSeed));
        mUntilDropout = static_cast<int>(mRate * (.18 + .55 * Random(mDropoutSeed)));
      }
      if (mDropoutRemaining > 0)
      {
        const double phase = 1. - static_cast<double>(mDropoutRemaining) / mDropoutLength;
        input *= 1. - mDropoutDepth * (.5 - .5 * std::cos(2. * grid_fx::pi * phase));
        --mDropoutRemaining;
      }
    }

    if (mSettings.hiss > 0.)
    {
      const double noise = 2. * Random(mNoiseSeed) - 1.;
      mHissLow = noise + mHissHighPassPole * (mHissLow - noise);
      const double high = noise - mHissLow;
      mHissBand = high + mHissLowPassPole * (mHissBand - high);
      input += mSettings.hiss * mHissBand;
    }
    return input;
  }

private:
  static double Random(uint32_t& seed)
  {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (seed >> 8) * (1. / 16777216.);
  }

  Transport mSettings{};
  grid_fx::DelayLine mDelay;
  double mRate = 48000., mPhase = 0.;
  double mHissHighPassPole = 0., mHissLowPassPole = 0., mHissLow = 0., mHissBand = 0.;
  int mUntilDropout = 0, mDropoutLength = 1, mDropoutRemaining = 0;
  double mDropoutDepth = 0.;
  uint32_t mNoiseSeed = 0, mDropoutSeed = 0;
};
} // namespace tape_study
