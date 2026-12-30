#pragma once
#include "../../SlotTimeEffects.h"
#include <cassert>

namespace grid_reverb
{
using Stereo = std::array<double, 2>;
using Field = std::array<double, 8>;

// Two fixed read positions, coalesced over a 40 ms crossfade. Size automation
// changes reflection spacing without sweeping a read head through old audio.
// Linear reads are the default. Long modulated lines can opt into cubic
// interpolation to reduce high-frequency loss on repeated fractional reads.
class MovingDelay
{
public:
  void Reset(double rate, double maximumSeconds)
  {
    mLine.Reset(static_cast<int>(std::ceil(rate * maximumSeconds)) + 8);
    mFrom = mTo = 1.; mFromTap = mToTap = {};
    mStep = 1. / std::max(1., .04 * rate); mFade = 1.; mFirst = true; mClipped = false;
  }
  // Silence the prepared ring without reallocating or forgetting its tap layout.
  void Clear() { mLine.Clear(); mFrom = mTo = 1.; mFromTap = mToTap = {}; mFade = 1.; mFirst = true; mClipped = false; }
  double Read(double samples)
  {
    if (!mFirst && mFade >= 1. && samples == mTo)
      return mLine.ReadInRange(mToTap);
    const double maximum = mLine.MaxDelay();
    mClipped |= !(samples >= 1.) || samples > maximum;
    samples = !(samples >= 1.) ? 1. : (samples > maximum ? maximum : samples); // NaN-safe clamp, without std::clamp reference cost
    SetPosition(samples);
    if (mFade >= 1.) return mLine.ReadInRange(mToTap);
    const double from = mLine.ReadInRange(mFromTap), to = mLine.ReadInRange(mToTap);
    const double value = from + mFade * (to - from);
    mFade = std::min(1., mFade + mStep);
    return value;
  }
  enum class Interpolation { Linear, Cubic };

  // Crossfade base delay jumps (Time/tempo automation) while applying continuous
  // modulation smoothly within each tap.
  template <Interpolation mode = Interpolation::Linear>
  double Read(double baseSamples, double offsetSamples)
  {
    const double maximum = mLine.MaxDelay();
    const auto clamp = [maximum](double s) { return !(s >= 1.) ? 1. : (s > maximum ? maximum : s); };
    mClipped |= !(baseSamples + offsetSamples >= 1.) || baseSamples + offsetSamples > maximum;
    SetPosition(clamp(baseSamples));
    const auto tap = [&](double position) {
      const double delay = clamp(position + offsetSamples);
      if constexpr (mode == Interpolation::Cubic)
      {
        // Keep the requested timing near either end of the prepared ring,
        // where a four-point read would have to move the tap.
        if (delay >= 2. && delay <= maximum - 1.) return mLine.ReadCubicInRange(delay);
      }
      return mLine.ReadInRange(delay);
    };
    if (mFade >= 1.) return tap(mTo);
    const double from = tap(mFrom), to = tap(mTo);
    const double value = from + mFade * (to - from);
    mFade = std::min(1., mFade + mStep);
    return value;
  }
  void Push(double value) { mLine.Push(value); }
  // An extra read-only output tap; it leaves the crossfaded read position alone.
  using TapPosition = grid_fx::DelayLine::FractionalTap;
  TapPosition ClampedTap(double samples) const { return mLine.ClampedTap(samples); }
  double Tap(TapPosition position) const { return mLine.ReadInRange(position); }
  bool Clipped() const { return mClipped; }
private:
  void SetPosition(double samples)
  {
    if (mFirst)
    {
      mFrom = mTo = samples;
      mFromTap = mToTap = TapPosition(samples);
      mFirst = false;
    }
    else if (mFade >= 1. && std::abs(samples - mTo) >= .25)
    {
      mFrom = mTo;
      mFromTap = mToTap;
      mTo = samples;
      mToTap = TapPosition(samples);
      mFade = 0.;
    }
  }
  grid_fx::DelayLine mLine;
  TapPosition mFromTap, mToTap;
  double mFrom = 1., mTo = 1., mFade = 1., mStep = 1.;
  bool mFirst = true, mClipped = false;
};
class Allpass
{
public:
  void Reset(double rate, double maximumSeconds) { mDelay.Reset(rate, maximumSeconds); }
  void Clear() { mDelay.Clear(); }
  double Tick(double input, double delaySamples, double gain)
  {
    const double out = mDelay.Read(delaySamples) - gain * input;
    mDelay.Push(input + gain * out); return out;
  }
  // Attenuate stored energy for the time spent in the delay, including the
  // allpass's own recirculation. Used by Dense Plate's calibrated decay.
  double Tick(double input, double delaySamples, double gain, double decayGain)
  {
    const double out = decayGain * mDelay.Read(delaySamples) - gain * input;
    mDelay.Push(input + gain * out); return out;
  }
  template <MovingDelay::Interpolation mode = MovingDelay::Interpolation::Linear>
  double Tick(double input, double baseSamples, double offsetSamples, double gain, double decayGain)
  {
    const double out = decayGain * mDelay.Read<mode>(baseSamples, offsetSamples) - gain * input;
    mDelay.Push(input + gain * out); return out;
  }
  bool Clipped() const { return mDelay.Clipped(); }
  // Output tap inside the allpass delay, as in Dattorro's plate.
  MovingDelay::TapPosition ClampedTap(double samples) const { return mDelay.ClampedTap(samples); }
  double Tap(MovingDelay::TapPosition position) const { return mDelay.Tap(position); }
private:
  MovingDelay mDelay;
};

// Orthogonal two-channel allpass, following the stereo diffuser construction
// used by Julian Parker's MIT JPverb/Greyhole algorithms. It includes rotation
// in the delayed path instead of treating left/right as unrelated mono tanks.
class StereoAllpass
{
public:
  void Reset(double rate, double secondsL, double secondsR, double angle = .7853981633974483)
  {
    mSeconds = {secondsL, secondsR}; mRate = rate;
    mCos = std::cos(angle); mSin = std::sin(angle);
    for (int ch = 0; ch < 2; ++ch) mDelay[ch].Reset(rate, mSeconds[ch] * 2. + .005);
  }
  void Clear() { for (auto& line : mDelay) line.Clear(); }
  Stereo Tick(Stereo input, double size, double gain)
  {
    const double a = mDelay[0].Read(std::max(1., mRate * mSeconds[0] * size));
    const double b = mDelay[1].Read(std::max(1., mRate * mSeconds[1] * size));
    Stereo rotated{mCos * a - mSin * b, mSin * a + mCos * b};
    for (int ch = 0; ch < 2; ++ch)
    {
      const double out = rotated[ch] - gain * input[ch];
      mDelay[ch].Push(input[ch] + gain * out); input[ch] = out;
    }
    return input;
  }
  // Cloud's calibrated decay: whole-sample reads, so no interpolation low-pass accumulates
  // around the loop, and each stored sample loses the decay for its time in the delay.
  Stereo Tick(Stereo input, const Stereo& samples, const Stereo& decayGain, double gain)
  {
    const double a = decayGain[0] * mDelay[0].Read(samples[0]);
    const double b = decayGain[1] * mDelay[1].Read(samples[1]);
    Stereo rotated{mCos * a - mSin * b, mSin * a + mCos * b};
    for (int ch = 0; ch < 2; ++ch)
    {
      const double out = rotated[ch] - gain * input[ch];
      mDelay[ch].Push(input[ch] + gain * out); input[ch] = out;
    }
    return input;
  }
  // Whole-sample delays at this size, matching Tick's (seconds * size) scaling.
  Stereo Samples(double size) const
  { return {std::max(1., std::round(mRate * mSeconds[0] * size)), std::max(1., std::round(mRate * mSeconds[1] * size))}; }
  bool Clipped() const { return mDelay[0].Clipped() || mDelay[1].Clipped(); }
private:
  std::array<MovingDelay, 2> mDelay;
  Stereo mSeconds{};
  double mRate = 48000., mCos = 0., mSin = 0.;
};
inline void Hadamard(Field& x)
{
  for (int span = 1; span < 8; span *= 2)
    for (int base = 0; base < 8; base += span * 2)
      for (int j = 0; j < span; ++j)
      {
        const double a = x[base + j], b = x[base + span + j];
        x[base + j] = a + b; x[base + span + j] = a - b;
      }
  for (auto& value : x) value *= .3535533905932738;
}
inline double LowPass(double input, double& state, double coefficient)
{ return state = grid_fx::Flush(input + coefficient * (state - input)); }
inline double Coefficient(double cutoff, double rate)
{ return std::exp(-2. * grid_fx::pi * std::clamp(cutoff, 1., .4 * rate) / rate); }
} // namespace grid_reverb
