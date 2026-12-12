#pragma once
#include "ReverbPrimitives.h"

namespace grid_reverb
{
// A rack hall's early field, from strong nearby wall returns to quieter,
// darker paths overlapping the first recirculating tank arrivals.
class HallReflections
{
public:
  struct Tap
  {
    double seconds;
    Stereo gain;
    int source;
  };

  inline static constexpr std::array<Tap, 16> kTaps{{
    {.0110, { .490,  .055}, 0}, {.0140, { .068,  .470}, 1},
    {.0181, { .108,  .245}, 0}, {.0217, { .251,  .095}, 1},
    {.0244, { .182,  .095}, 0}, {.0282, { .061,  .178}, 1},
    {.0323, { .142,  .063}, 1}, {.0356, { .046,  .146}, 0},
    {.0391, {-.127, -.043}, 0}, {.0439, {-.043, -.119}, 1},
    {.0488, { .052,  .100}, 1}, {.0524, { .097,  .031}, 0},
    {.0576, {-.049, -.077}, 0}, {.0629, {-.072, -.042}, 1},
    {.0677, { .031,  .059}, 0}, {.0720, { .057,  .025}, 1},
  }};

  static constexpr double ArrivalSeconds(const Tap& tap, double position)
  { return tap.seconds * Depth(position); }

  static constexpr double DistanceGain(double position) { return 1.2 - .4 * position; }

  void Reset(double maximumClock)
  {
    const int capacity = static_cast<int>(std::ceil(maximumClock * ArrivalSeconds(kTaps.back(), 1.)));
    for (auto& band : mHistory)
      for (auto& channel : band) channel.Reset(capacity);
    mState = {};
    mClock = mPosition = -1.;
    mFade = 1.;
  }

  void Configure(double clock, double position, double early)
  {
    mGain = .30 * early * DistanceGain(position);
    if (clock == mClock && position == mPosition) return;

    mTargetScale = clock * Depth(position);
    if (mClock < 0.)
    {
      mScale = mTargetScale;
      mTo = TapSamples(mScale);
    }
    mClock = clock;
    mPosition = position;
    mFadeStep = 1. / std::max(1., .04 * clock);
    // Longer paths represent extra absorption at the distant surfaces.
    mPole = {Coefficient(11000. * std::exp2(-1.6 * position), clock),
             Coefficient(7800. * std::exp2(-2. * position), clock)};
  }

  Stereo Tick(const Stereo& input)
  {
    if (mFade >= 1. && std::abs(mTargetScale - mScale) * kTaps.back().seconds >= .25)
    {
      // Crossfade the whole reflection field without sweeping any read heads.
      mFrom = mTo;
      mScale = mTargetScale;
      mTo = TapSamples(mScale);
      mFade = 0.;
    }

    Stereo output{};
    if (mGain > 0.)
    {
      output = Read(mTo);
      if (mFade < 1.)
      {
        const auto from = Read(mFrom);
        for (int ch = 0; ch < 2; ++ch) output[ch] = from[ch] + mFade * (output[ch] - from[ch]);
      }
      for (double& value : output) value *= mGain;
    }
    mFade = std::min(1., mFade + mFadeStep);
    // Keep history ready when Early level is automated up from zero.
    for (int band = 0; band < 2; ++band)
      for (int ch = 0; ch < 2; ++ch)
        mHistory[band][ch].Push(LowPass(input[ch], mState[band][ch], mPole[band]));
    return output;
  }

private:
  using Samples = std::array<double, kTaps.size()>;
  static constexpr double Depth(double position) { return .65 + .85 * position; }

  static Samples TapSamples(double scale)
  {
    Samples samples{};
    for (size_t i = 0; i < samples.size(); ++i)
      samples[i] = std::max(1., kTaps[i].seconds * scale);
    return samples;
  }

  Stereo Read(const Samples& samples) const
  {
    Stereo field{};
    for (size_t i = 0; i < kTaps.size(); ++i)
    {
      const auto& tap = kTaps[i];
      const double sample = mHistory[i >= kTaps.size() / 2][tap.source].ReadInRange(samples[i]);
      field[0] += tap.gain[0] * sample;
      field[1] += tap.gain[1] * sample;
    }
    return field;
  }

  std::array<std::array<grid_fx::DelayLine, 2>, 2> mHistory;
  std::array<Stereo, 2> mState{};
  Stereo mPole{};
  Samples mFrom{}, mTo{};
  double mClock = -1., mPosition = -1., mScale = 0., mTargetScale = 0., mGain = 0.;
  double mFade = 1., mFadeStep = 1.;
};
} // namespace grid_reverb
