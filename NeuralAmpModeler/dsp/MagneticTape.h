#pragma once

// Original magnetic tape record/playback prototype, moved out of the offline
// audition study. The architecture follows the record emphasis, magnetic memory,
// playback loss and head-bump layout described by Jatin Chowdhury (DAFx 2019):
// https://www.dafx.de/paper-archive/2019/DAFx2019_paper_3.pdf
// The voicings, magnetisation bank and transport are NAM Grid originals; no
// third-party tape plugin code is included.

#include "../SlotTimeEffects.h"
#include <array>

namespace grid_tape
{
struct Profile
{
  double recordGain;
  double memory;
  double emphasis;
  double lossHz;
  double bumpHz;
  double bump;
  double makeupDB; // Static playback trim so Drive 0 dB stays near bypass level.
};

// The Tape module's single voicing: a clean machine with enough record
// sensitivity and head bump to colour guitar, while Wow/Flutter and Bump stay
// under the player's control. Static makeup keeps Drive 0 dB at bypass level.
inline constexpr Profile moduleProfile{
  1.0, .52, .40, 18000., 62., .20, 1.26};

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

private:
  std::array<double, 3> mDomains{};
  double mMemory = 0., mLeak = 0.;
};

class RecordPlayback
{
public:
  void Reset(double rate, const Profile& profile)
  {
    mProfile = &profile;
    mMagnetics.Reset(rate, profile.memory);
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

  // Linear gain before the magnetic stage. The wrapper smooths this per sample;
  // profile.recordGain is the machine's own sensitivity.
  void SetDriveGain(double gain) { mDrive = gain * mProfile->recordGain; }

  // Head-bump amount. Bump 25% keeps the voicing's own value.
  void SetBump(double gain) { mBumpGain = gain; }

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
  const Profile* mProfile = &moduleProfile;
  Magnetics mMagnetics;
  double mDrive = 1., mEmphasis = 0., mInverseLead = 1., mReproFeedback = 0.;
  double mRecordPole = 0., mReproPole = 0., mDC = 0.;
  double mRecordLow = 0., mPreviousPlaybackInput = 0., mDeEmphasis = 0., mHighLoss = 0., mDCLow = 0.;
  double mPreviousHysteresisField = 0., mPreviousNorm = 1.;
  double mBumpA = 0., mBumpG = 0., mBumpLow = 0., mBumpBand = 0., mBumpGain = 0.;
};

inline constexpr double kMaxWowMs = 1.2, kMaxFlutterMs = .06;
inline constexpr double kWowMsPerPercent = kMaxWowMs * .01, kFlutterMsPerPercent = kMaxFlutterMs * .01;

inline double TransportDelayMs(double seconds, double wowMs, double flutterMs)
{
  double travelMs = 0.;
  if (wowMs > 0.)
  {
    const double wow = .75 * std::sin(2. * grid_fx::pi * .49 * seconds)
                     + .25 * std::sin(2. * grid_fx::pi * .67 * seconds + .8);
    travelMs = wowMs * (1. + wow);
  }
  if (flutterMs > 0.)
    travelMs += flutterMs * (1. + std::sin(2. * grid_fx::pi * 7.1 * seconds + .3));
  return travelMs;
}

class PlaybackTransport
{
public:
  void Reset(double rate)
  {
    mSamplesPerMs = .001 * rate;
    mPhaseStep = 1. / rate;
    mPhase = 0.;
    const double maxDelay = 2. * mSamplesPerMs * (kMaxWowMs + kMaxFlutterMs);
    mDelay.Reset(static_cast<int>(std::ceil(maxDelay)) + 4);
  }

  double Tick(double input, double wowMs, double flutterMs)
  {
    // Keep the clock and history running when motion is off so automation can
    // bring the read head in continuously from the current sample.
    mDelay.Push(input);
    const double t = mPhase;
    mPhase += mPhaseStep;
    if (mPhase >= 100.) mPhase -= 100.;
    if (wowMs == 0. && flutterMs == 0.)
      return input;

    // DelayLine's most recently written sample is at an offset of one.
    return mDelay.ReadSmooth(1. + mSamplesPerMs * TransportDelayMs(t, wowMs, flutterMs));
  }

private:
  grid_fx::DelayLine mDelay;
  double mSamplesPerMs = 48., mPhaseStep = 1. / 48000., mPhase = 0.;
};
} // namespace grid_tape
