#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace tape_study
{
// Record/playback architecture reference: Jatin Chowdhury, DAFx 2019.
// https://www.dafx.de/paper-archive/2019/DAFx2019_paper_3.pdf
// A compact phenomenological tape model for auditioning. A weighted bank of
// play operators models magnetic memory. The output follows a smooth bounded
// anhysteretic curve, with level-dependent treble loss from record pre-emphasis.
class Magnetics
{
public:
  void Reset(double rate, double memory)
  {
    mDomains.fill(0.);
    mMemory = std::clamp(memory, 0., 1.);
    mLeak = std::exp(-1. / (.018 * rate));
  }

  double Tick(double input)
  {
    constexpr std::array<double, 3> widths{.025, .09, .24};
    constexpr std::array<double, 3> weights{.16, .15, .12};
    double field = input;
    for (size_t i = 0; i < widths.size(); ++i)
    {
      mDomains[i] = std::clamp(mLeak * mDomains[i], input - widths[i], input + widths[i]);
      field += mMemory * weights[i] * (mDomains[i] - input);
    }
    return field / std::sqrt(1. + field * field);
  }

private:
  std::array<double, 3> mDomains{};
  double mMemory = 0., mLeak = 0.;
};

class RecordPlayback
{
public:
  void Reset(double rate)
  {
    mMagnetics.Reset(rate, 1.);
    constexpr double pi = 3.14159265358979323846;
    mRecordPole = std::exp(-2. * pi * 2800. / rate);
    mReproPole = std::exp(-2. * pi * 15000. / rate);
    mDC = std::exp(-2. * pi * 12. / rate);
    mRecordLow = mPreviousField = mDeEmphasis = mHighLoss = mDCLow = 0.;
    mBumpLow = mBumpBand = 0.;
    mBumpG = std::tan(pi * 78. / rate);
    mBumpA = 1. / (1. + mBumpG * (1.1 + mBumpG));
  }

  double Tick(double input, double drive, double bump)
  {
    // Record emphasis and its reciprocal, calibrated so low-level passage
    // stays flat before head loss and the added bump.
    constexpr double emphasis = .6;
    const double r = 1. + emphasis * mRecordPole;
    const double record = input + emphasis * mRecordPole * (input - mRecordLow);
    mRecordLow = input + mRecordPole * (mRecordLow - input);
    const double magnetic = mMagnetics.Tick(drive * record);
    mDeEmphasis = (magnetic - mRecordPole * mPreviousField
                  + (1. + emphasis) * mRecordPole * mDeEmphasis) / r;
    mPreviousField = magnetic;
    mHighLoss = mDeEmphasis + mReproPole * (mHighLoss - mDeEmphasis);
    mDCLow = mHighLoss + mDC * (mDCLow - mHighLoss);
    const double playback = mHighLoss - mDCLow;

    // A broad causal playback head bump near 78 Hz.
    const double band = mBumpA * (mBumpBand + mBumpG * (playback - mBumpLow));
    const double low = mBumpLow + mBumpG * band;
    mBumpBand = 2. * band - mBumpBand;
    mBumpLow = 2. * low - mBumpLow;
    return (playback + .75 * bump * band) / std::sqrt(drive);
  }

private:
  Magnetics mMagnetics;
  double mRecordPole = 0., mReproPole = 0., mDC = 0.;
  double mRecordLow = 0., mPreviousField = 0., mDeEmphasis = 0., mHighLoss = 0., mDCLow = 0.;
  double mBumpA = 0., mBumpG = 0., mBumpLow = 0., mBumpBand = 0.;
};
} // namespace tape_study
