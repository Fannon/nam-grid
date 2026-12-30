#pragma once
#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <memory>
#include <vector>
#include "EffectParameters.h"
#include "ExactMemo.h"
#include "dsp/Antiderivative.h"
#include "dsp/OversampledMix.h"
#include "dsp/TapeReadHead.h"
#include "TempoSync.h"

// Original MIT implementations for nam-grid. No third-party plugin SDK or DSP
// runtime. Fractional delay memory is sized exclusively in Reset, off audio.
namespace grid_fx
{
constexpr double pi = 3.14159265358979323846;
inline double Flush(double x)
{ return std::abs(x) < 1.e-30 ? 0. : x; }
template <typename Sample, bool PowerOfTwo = false>
class BasicDelayLine
{
public:
  void Reset(int capacity)
  {
    const auto size = static_cast<size_t>(std::max(4, capacity + 3));
    mData.assign(PowerOfTwo ? std::bit_ceil(size) : size, 0.);
    if constexpr (PowerOfTwo) mMask = mData.size() - 1;
    mIndex = 0;
    mMaxDelay = static_cast<double>(size - 2);
    mMaxInt = static_cast<int64_t>(size - 2);
  }
  // Silence the line without reallocating (realtime-safe).
  void Clear() { std::fill(mData.begin(), mData.end(), 0.); mIndex = 0; }
  // NaN-safe value clamp. MSVC keeps value ternaries in registers;
  // reference-returning std::clamp costs measurably in reverb loops.
  double Read(double delay) const { return ReadInRange(ClampedTap(delay)); }
  double ReadInt(int64_t whole) const
  {
    whole = whole < 1 ? 1 : (whole > mMaxInt ? mMaxInt : whole);
    const auto w = static_cast<size_t>(whole);
    return ReadIntInRange(w);
  }
  // For fixed taps whose bounds were established at preparation time.
  double ReadIntInRange(size_t whole) const
  {
    return static_cast<double>(mData[Index(whole)]);
  }
  // Precondition: 1 <= delay <= MaxDelay(), e.g. already clamped by the caller.
  double ReadInRange(double delay) const
  {
    // Split the integer offset before wrapping: adding the ring size to a tiny
    // negative fractional position can round up to size(), an out-of-bounds read.
    // Signed conversions are single x64 instructions (unsigned ones are not on MSVC);
    // the clamped value is positive and exactly representable either way.
    return ReadInRange(FractionalTap(delay));
  }
  // A fixed delay can reuse the integer offset and interpolation fraction
  // until its position changes. The same range precondition applies.
  struct FractionalTap
  {
    explicit FractionalTap(double delay) : whole(static_cast<int64_t>(delay)), fraction(delay - static_cast<double>(whole)) {}
    FractionalTap() = default;
    int64_t whole = 1;
    double fraction = 0.;
  };
  FractionalTap ClampedTap(double delay) const
  {
    return FractionalTap(!(delay >= 1.) ? 1. : (delay > mMaxDelay ? mMaxDelay : delay));
  }
  double ReadInRange(FractionalTap tap) const
  {
    const auto a = Index(static_cast<size_t>(tap.whole));
    const auto b = PowerOfTwo ? (a - 1) & Mask() : (a == 0 ? mData.size() - 1 : a - 1);
    const double first = mData[a], second = mData[b];
    return first + tap.fraction * (second - first);
  }
  // Four-point cubic interpolation for moving audio taps. The outer samples
  // are bounded by the prepared ring, including during timing automation.
  double ReadCubic(double delay) const
  {
    if (mMaxDelay < 3.)
      return Read(delay);
    const double maxCubic = mMaxDelay > 3. ? mMaxDelay - 1. : 2.;
    delay = !(delay >= 2.) ? 2. : (delay > maxCubic ? maxCubic : delay);
    return ReadCubicInRange(delay);
  }
  // Precondition: 2 <= delay <= MaxDelay() - 1.
  double ReadCubicInRange(double delay) const
  {
    return ReadCubicInRange(FractionalTap(delay));
  }
  double ReadCubicInRange(FractionalTap tap) const
  {
    const auto whole = static_cast<size_t>(tap.whole);
    const double t = tap.fraction;
    const size_t size = mData.size();
    const size_t ib = Index(whole);
    const size_t ia = PowerOfTwo ? (ib + 1) & Mask() : (ib + 1 == size ? 0 : ib + 1);
    const size_t ic = PowerOfTwo ? (ib - 1) & Mask() : (ib == 0 ? size - 1 : ib - 1);
    const size_t id = PowerOfTwo ? (ib - 2) & Mask() : (ic == 0 ? size - 1 : ic - 1);
    const double a = static_cast<double>(mData[ia]);
    const double b = static_cast<double>(mData[ib]);
    const double c = static_cast<double>(mData[ic]);
    const double d = static_cast<double>(mData[id]);
    return b + .5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d
                                    + t * (3. * (b - c) + d - a)));
  }
  double ReadSmooth(double delay) const { return !(delay >= 2.) ? Read(delay) : ReadCubic(delay); }
  void Push(double x)
  {
    mData[mIndex] = static_cast<Sample>(Flush(x));
    if constexpr (PowerOfTwo) mIndex = (mIndex + 1) & Mask();
    else if (++mIndex == mData.size()) mIndex = 0;
  }
  double MaxDelay() const { return mMaxDelay; }

private:
  // The opt-in power-of-two storage removes wrap branches from moving taps
  // while keeping the same usable delay range. Other lines keep compact rings.
  size_t Mask() const { return mMask; }
  size_t Index(size_t delay) const
  {
    if constexpr (PowerOfTwo) return (mIndex - delay) & Mask();
    return mIndex >= delay ? mIndex - delay : mData.size() - (delay - mIndex);
  }

  std::vector<Sample> mData;
  size_t mIndex = 0, mMask = 0;
  double mMaxDelay = 0.; // Cached: size_t -> double is not a single x64 conversion.
  int64_t mMaxInt = 0;
};
using DelayLine = BasicDelayLine<double>;

template <size_t N>
class SmoothControls
{
public:
  void Reset(double rate)
  {
    const double safeRate = std::isfinite(rate) ? std::max(1., rate) : 48000.;
    mCoefficient = std::exp(-1. / (.02 * safeRate));
    mFirst = true;
    mMoving = true;
  }
  void Target(const std::array<double, N>& values, int offset, bool synced = false)
  {
    for (size_t j = 0; j < N; ++j)
    {
      const auto& p = kEffectParameters[offset + j];
      const double fallback = mFirst ? p.initial : mTarget[j];
      const double target = !std::isfinite(values[j]) ? fallback
        : (synced && j == 0 ? values[j] : std::clamp(values[j], p.minimum, p.maximum));
      if constexpr (N > 3) mMoving |= target != mTarget[j];
      mTarget[j] = target;
    }
    if (mFirst)
    {
      mValue = mTarget;
      mFirst = false;
    }
  }
  void Target(const std::array<double, N>& values, const std::array<int, N>& ids)
  {
    for (size_t j = 0; j < N; ++j)
    {
      const auto& p = kEffectParameters[ids[j]];
      const double fallback = mFirst ? p.initial : mTarget[j];
      const double target = !std::isfinite(values[j]) ? fallback
        : std::clamp(values[j], p.minimum, p.maximum);
      if constexpr (N > 3) mMoving |= target != mTarget[j];
      mTarget[j] = target;
    }
    if (mFirst) { mValue = mTarget; mFirst = false; }
  }
  const std::array<double, N>& Tick()
  {
    // Small banks use the short vectorizable recurrence directly. Larger
    // banks amortize the fixed-point check across their additional controls.
    if constexpr (N > 3) if (!mMoving) return mValue;
    bool moving = false;
    for (size_t j = 0; j < N; ++j)
    {
      double next = mTarget[j] + mCoefficient * (mValue[j] - mTarget[j]);
      if (mTarget[j] == 0. && std::abs(next) < 1.e-12) next = 0.;
      if constexpr (N > 3) moving |= next != mValue[j];
      mValue[j] = next;
    }
    if constexpr (N > 3) mMoving = moving;
    return mValue;
  }
  double Value(size_t j) const { return mValue[j]; }
  // Moves one smoothed value without gliding, e.g. to a tap that is crossfaded in.
  void Snap(size_t j, double value)
  {
    mValue[j] = value;
    mMoving = true;
  }

private:
  std::array<double, N> mValue{}, mTarget{};
  double mCoefficient = 0.;
  bool mFirst = true;
  bool mMoving = true;
};
class MixLaw
{
public:
  void Reset(double rate) { mStep = 1. / std::max(1., .02 * rate); mValue = 0.; mFirst = true; }
  void Tick(bool constantDry)
  {
    const double target = constantDry ? 1. : 0.;
    if (mFirst) { mValue = target; mFirst = false; }
    else if (mValue < target) mValue = std::min(target, mValue + mStep);
    else if (mValue > target) mValue = std::max(target, mValue - mStep);
  }
  double Apply(double linear, double dry, double mix, double output = 1.) const
  {
    // Preserve the released expression and its rounding exactly in Linear mode.
    return mValue == 0. || mix == 0. ? linear : linear + (mValue * mix * dry) * output;
  }
private:
  double mValue = 0., mStep = 1.;
  bool mFirst = true;
};

class WetDucker
{
public:
  void Reset(double rate) { mRate = rate; mEnv = 0.; mAttack = std::exp(-1. / (.003 * rate)); mRelease = std::exp(-1. / (.15 * rate)); }
  double Tick(double left, double right, double amount)
  {
    const double peak = std::max(std::abs(left), std::abs(right));
    mEnv = Flush(peak + (peak > mEnv ? mAttack : mRelease) * (mEnv - peak));
    return 1. / (1. + amount * .12 * mEnv);
  }
private:
  double mRate = 48000., mEnv = 0., mAttack = 0., mRelease = 0.;
};
// Feedback scale that falls to zero over 5 ms once a bypassed slot starts draining and
// returns over 5 ms. Cutting circulating repeats at once writes a step into the delay
// line, which re-enabling within one repeat would play back as a click.
class DrainRamp
{
public:
  void Reset(double rate) { mStep = 1. / std::max(1., .005 * rate); mValue = 1.; }
  double Tick(bool draining)
  { return mValue = draining ? std::max(0., mValue - mStep) : std::min(1., mValue + mStep); }
private:
  double mStep = 1. / 240., mValue = 1.;
};
} // namespace grid_fx

class SlotDelay
{
public:
  void Reset(double rate)
  {
    mMixLaw.Reset(rate);
    mRate = rate;
    mLine.Reset(static_cast<int>(rate * 8.1));
    mControls.Reset(rate);
    mExtras.Reset(rate);
    mPing.Reset(rate);
    mLP = mLP2 = mDC = mEnv = mPhase = 0.; mSaturator.Reset(); mDuckRelease.Reset(rate); mDrain.Reset(rate);
    mCounter = 0;
    mTapeHead.Reset();
    mFade = 1.;
    mFadeStep = 1. / std::max(1., kFadeSeconds * rate);
    mJump = mHasTime = false;
    mVoiceMix = {}; mCapture = {}; mVoiceStep = 1. / std::max(1., .01 * rate);
    mConverters = {};
    mConverters[0].Configure(rate, 24000., 2048.);
    mConverters[1].Configure(rate, 12000., 128.);
  }
  void Process(double* samples, int frames, SlotEffect effect, const UtilityControls& controls,
               SlotDelay* right = nullptr, double* rightSamples = nullptr, bool draining = false)
  {
    mDuckRelease.Target({controls.extra.duckRelease}, uDuckRelease);
    auto values = controls.delay;
    if (controls.sync)
      values[0] = grid_tempo::Seconds(controls.tempo, controls.division) * 1000.;
    mControls.Target(values, uDelayTime, controls.sync);
    // Crossfade (Digital Delay): a Time step above kJumpMs in one control update, e.g. a host
    // jump, a division change or a knob drag, reads the new tap at once and fades to it instead
    // of gliding (Doppler). Smaller steps, such as modulation quanta and gradual tempo changes,
    // still glide. A step during a fade holds the new tap and fades again once this one ends.
    const auto& range = kEffectParameters[uDelayTime];
    const double time = !std::isfinite(values[0]) ? (mHasTime ? mTime : range.initial)
      : (controls.sync ? values[0] : std::clamp(values[0], range.minimum, range.maximum));
    const bool tape = effect == SlotEffect::TapeDelay;
    const bool crossfade = effect == SlotEffect::DigitalDelay && controls.extra.delayTimeChange >= .5;
    if (crossfade && !mJump && mHasTime && std::abs(time - mTime) > kJumpMs)
    {
      mJump = true;
      mHold = mControls.Value(0);
    }
    mJump = mJump && crossfade;
    mTime = time;
    mHasTime = true;
    mExtras.Target({controls.delayMotion, controls.delayOutput}, uDelayMotion);
    mPing.Target({right && controls.pingPong ? 1. : 0.}, uDelayPingPong);
    if (!tape) mTapeHead.Reset();
    // Digital Delay's Voice samples, holds and quantizes each repeat inside the loop, so
    // later repeats degrade further. Clean skips the converter, keeping its exact output.
    const int voice = effect == SlotEffect::DigitalDelay
      ? std::clamp(static_cast<int>(controls.DelayOption(uDigitalDelayVoice)), 0, 2) : 0;
    const double dcCoefficient = std::exp(-2. * grid_fx::pi * 70. / mRate);
    const double envelopeAttack = std::exp(-1. / (.003 * mRate));
    const bool analog = effect == SlotEffect::AnalogDelay;
    for (int i = 0; i < frames; ++i)
    {
      mMixLaw.Tick(controls.constantDry);
      if (mJump && mFade >= 1.) [[unlikely]]
      {
        // Before Tick: the outgoing tap keeps the position it had, without a step.
        mFrom = mControls.Value(0);
        mControls.Snap(0, mTime);
        mFade = 0.;
        mJump = false;
      }
      const auto& c = mControls.Tick();
      double fade = 1.;
      if (mFade < 1.) [[unlikely]]
      {
        if (mJump) mControls.Snap(0, mHold);
        mFade = std::min(1., mFade + mFadeStep);
        fade = mFade * mFade * (3. - 2. * mFade); // Equal-gain smoothstep, flat at both ends.
      }
      const auto& extra = mExtras.Tick();
      const double ping = mPing.Tick()[0], live = mDrain.Tick(draining);
      const double envelopeRelease = mDuckPole(-1. / (.001 * mDuckRelease.Tick()[0] * mRate), [](double x) { return std::exp(x); });
      const double character = c[3] * .01, mix = c[4] * .01;
      if (mCounter++ % 32 == 0)
      {
        const double cutoff = analog ? c[2] * (1. - .6 * character) : c[2];
        mDamping = std::exp(-2. * grid_fx::pi * std::min(cutoff, .4 * mRate) / mRate);
      }
      mCounter %= 32;
      mPhase += .67 / mRate;
      if (mPhase >= 1.)
        mPhase -= 1.;
      // Digital Delay modulates the two channels in opposite directions, like a rack chorus-echo.
      const double flutter =
        effect == SlotEffect::DigitalDelay
          ? extra[0] * .01 * mRate * .0017 * std::sin(2. * grid_fx::pi * mPhase)
          : extra[0] * .01 * mRate * (effect == SlotEffect::TapeDelay ? .0015 : .0008)
              * (std::sin(2. * grid_fx::pi * mPhase)
                 + (effect == SlotEffect::TapeDelay ? .15 * std::sin(2. * grid_fx::pi * mPhase * 7.) : 0.));
      const double tap = c[0] * .001 * mRate;
      const double tapeTap = tape ? mTapeHead.Tick(tap + flutter) : 0.;
      const bool converter = voice || mVoiceMix[0] > 0. || mVoiceMix[1] > 0.;
      bool capture[2]{};
      if (converter) [[unlikely]]
        for (int v = 0; v < 2; ++v)
        {
          const double previous = mVoiceMix[v];
          mVoiceMix[v] = voice == v + 1 ? std::min(1., mVoiceMix[v] + mVoiceStep)
                                        : std::max(0., mVoiceMix[v] - mVoiceStep);
          if (mVoiceMix[v] > 0.)
          {
            mCapture[v] += mConverters[v].step;
            capture[v] = mCapture[v] >= 1.;
            if (capture[v]) mCapture[v] -= 1.;
          }
          else if (previous > 0.)
          {
            mConverters[v].Clear();
            if (right) right->mConverters[v].Clear();
            mCapture[v] = 0.;
          }
        }
      const double x[2]{samples[i], right ? rightSamples[i] : 0.};
      double wet[2]{};
      SlotDelay* channels[2]{this, right};
      const int count = right ? 2 : 1;
      // Read both tanks before either write: cross-feedback has no block delay.
      for (int ch = 0; ch < count; ++ch)
      {
        auto& tank = *channels[ch];
        const double move = ch == 1 && effect == SlotEffect::DigitalDelay ? -flutter : flutter;
        double read = tank.mLine.ReadSmooth(tape ? tapeTap : tap + move);
        // The feedback path takes the same blend, so repeats switch without a chirp too.
        if (fade < 1.) [[unlikely]]
        {
          const double old = tank.mLine.ReadSmooth(mFrom * .001 * mRate + move);
          read = old + fade * (read - old);
        }
        if (converter) [[unlikely]]
        {
          const double input = read;
          for (int v = 0; v < 2; ++v)
            if (mVoiceMix[v] > 0.)
              read += mVoiceMix[v] * (tank.mConverters[v].Tick(input, capture[v]) - input);
        }
        double& playback = analog ? tank.mLP2 : tank.mLP;
        wet[ch] = playback = grid_fx::Flush(read + mDamping * (playback - read));
        if (effect != SlotEffect::DigitalDelay)
        {
          if (character > 0.)
          {
            const double drive = 1. + 3. * character;
            const double sat = tank.mSaturator.Tanh(wet[ch] * drive) / drive;
            const double engage = std::min(1., character * 5.);
            wet[ch] += engage * (sat - wet[ch]);
          }
          else
            tank.mSaturator.Prime(wet[ch]);
        }
      }
      const double send[2]{(1. - ping) * x[0] + ping * .5 * (x[0] + x[1]), (1. - ping) * x[1]};
      const double output = mOutput(extra[1] * .05, [](double x) { return std::pow(10., x); });
      for (int ch = 0; ch < count; ++ch)
      {
        auto& tank = *channels[ch];
        const double feedback = (1. - ping) * wet[ch] + ping * wet[1 - ch];
        const double loopIn = send[ch] + c[1] * .01 * live * feedback;
        if (effect == SlotEffect::DigitalDelay)
          tank.mLine.Push(loopIn);
        else
        {
          tank.mDC = grid_fx::Flush(loopIn + dcCoefficient * (tank.mDC - loopIn));
          double record = loopIn - tank.mDC;
          // Split the two analog poles around the moving tap so treble is
          // filtered before fast playback can fold it into the audible band.
          if (analog) record = tank.mLP = grid_fx::Flush(record + mDamping * (tank.mLP - record));
          tank.mLine.Push(record);
        }
        const double peak = (1. - ping) * std::abs(x[ch]) + ping * std::max(std::abs(x[0]), std::abs(x[1]));
        tank.mEnv = grid_fx::Flush(peak + (peak > tank.mEnv ? envelopeAttack : envelopeRelease) * (tank.mEnv - peak));
        const double duck = effect == SlotEffect::DigitalDelay ? 1. / (1. + character * 12. * tank.mEnv) : 1.;
        (ch == 0 ? samples : rightSamples)[i] = mMixLaw.Apply(((1. - mix) * x[ch] + mix * wet[ch] * duck) * output, x[ch], mix, output);
      }
    }
  }

private:
  static constexpr double kJumpMs = 1., kFadeSeconds = .03;
  // Rack: 12 bits at 24 kHz. Lo-fi: 8 bits at 12 kHz. Gentle one-pole filters band-limit
  // around the hold; truncation toward zero keeps sub-LSB signals from circulating.
  struct Converter
  {
    double step = 1., inPole = 0., outPole = 0., levels = 1.;
    std::array<double, 3> state{};
    double held = 0., one = 0., two = 0.;
    void Configure(double rate, double clock, double quantization)
    {
      step = std::min(clock / rate, 1.);
      inPole = std::exp(-2. * grid_fx::pi * std::min(.36 * clock, .45 * rate) / rate);
      outPole = std::exp(-2. * grid_fx::pi * std::min(.45 * clock, .45 * rate) / rate);
      levels = quantization;
    }
    double Tick(double x, bool capture)
    {
      for (auto& y : state) x = y = grid_fx::Flush(x + inPole * (y - x));
      if (capture) held = std::trunc(x * levels) / levels;
      one = grid_fx::Flush(held + outPole * (one - held));
      return two = grid_fx::Flush(one + outPole * (two - one));
    }
    void Clear() { state = {}; held = one = two = 0.; }
  };
  std::array<Converter, 2> mConverters{};
  std::array<double, 2> mCapture{}, mVoiceMix{};
  double mVoiceStep = 1.;
  grid_fx::MixLaw mMixLaw;
  grid_fx::DelayLine mLine;
  grid_fx::TapeReadHead mTapeHead;
  grid_adaa::Average mSaturator;
  grid_fx::SmoothControls<5> mControls;
  grid_fx::SmoothControls<2> mExtras;
  grid_fx::SmoothControls<1> mPing, mDuckRelease;
  grid_fx::DrainRamp mDrain;
  grid_fx::Memo mDuckPole;
  grid_fx::Memo mOutput;
  double mRate = 48000., mLP = 0., mLP2 = 0., mDC = 0., mEnv = 0., mPhase = 0., mDamping = 0.;
  // Time-change crossfade: progress (1 when idle), outgoing tap and pending jump, in ms.
  double mFade = 1., mFadeStep = 1., mFrom = 0., mTime = 0., mHold = 0.;
  bool mJump = false, mHasTime = false;
  int mCounter = 0;
};

class SlotModulation
{
public:
  void Reset(double rate)
  {
    mRate = rate;
    mLine.Reset(static_cast<int>(.06 * rate));
    mControls.Reset(rate);
    mSpread.Reset(rate); mExtension.Reset(rate); mCrossover.Reset(rate); mRise = 0.; mSplit = {};
    mPhase = mFeedback = mEnv = mTone = 0.;
    mAllpass = {}; mFirstStages = true; mStageWeights = {0., 1., 0., 0.};
    mCounter = 0; mFirstVoices = true; mVoices = 0.;
    mFirstPhaser = true; mCoefficient = mCoefficientStep = 0.;
    mFirstMode = true;
    mFlangeJet = 0.; mFlangeSign = 1.;
    mTremWeights = {1., 0., 0., 0.}; mOptEnv = 0.;
    mOptRise = 1. - std::exp(-1. / (.012 * std::max(1., rate)));
    mOptFall = 1. - std::exp(-1. / (.032 * std::max(1., rate)));
    mBrownBlend = 0.; mBrownG = 0.; mBrownLP = {}; mBrownHP = {};
    mVibHP = mVibFast = mVibSlow = 0.; mVibLockout = 0; mVibResetting = false; mPrevVibOnset = false;
    mVibHPPole = std::exp(-2. * grid_fx::pi * 120. / std::max(1., rate));
  }
  void Process(double* samples, int frames, SlotEffect effect, const UtilityControls& controls, bool right = false)
  {
    auto values = controls.modulation;
    if (controls.sync)
      values[0] = 1. / grid_tempo::Seconds(controls.tempo, controls.division);
    mControls.Target(values, uModRate, controls.sync);
    mSpread.Target({right && effect != SlotEffect::Vibrato ? (effect == SlotEffect::Chorus ? controls.chorusSpread : controls.extra.modSpread) : 0.}, uChorusSpread);
    mExtension.Target({controls.extra.chorusDelay, controls.extra.flangerDelay, controls.extra.vibratoRise},
      std::array<int, 3>{uChorusDelay, uFlangerDelay, uVibratoRise});
    if (effect == SlotEffect::HarmonicTremolo) mCrossover.Target({controls.extra.harmonicCrossover}, uHarmonicCrossover);
    const int stages = std::clamp(static_cast<int>(controls.extra.phaserStages), 0, 3);
    if (mFirstStages) { mStageWeights = {}; mStageWeights[stages] = 1.; mFirstStages = false; }
    const double voices = effect == SlotEffect::Chorus && controls.extra.chorusVoices >= .5 ? 1. : 0.;
    if (mFirstVoices) { mVoices = voices; mFirstVoices = false; }
    const int flangeMode = effect == SlotEffect::Flanger ? std::clamp(controls.flangerMode, 0, 2) : 0;
    const double flangeJetTarget = flangeMode > 0 ? 1. : 0.;
    const double flangeSignTarget = flangeMode == 2 ? -1. : 1.;
    const int tremMode = effect == SlotEffect::Tremolo ? std::clamp(controls.tremoloMode, 0, 3) : 0;
    const double brownTarget = effect == SlotEffect::HarmonicTremolo && controls.harmonicTremMode >= 1 ? 1. : 0.;
    const bool vibOnsetMode = effect == SlotEffect::Vibrato && controls.vibratoRetrigger >= 1;
    if (mFirstMode)
    {
      mFlangeJet = flangeJetTarget;
      mFlangeSign = flangeSignTarget;
      mTremWeights = {}; mTremWeights[tremMode] = 1.;
      mBrownBlend = brownTarget;
      mPrevVibOnset = vibOnsetMode;
      mFirstMode = false;
    }
    if (vibOnsetMode && !mPrevVibOnset)
    {
      // Switching Gate -> Onset mid-note must not treat a cold detector as a fresh attack.
      mVibFast = mVibSlow = mEnv;
      mVibLockout = std::max(1, static_cast<int>(.12 * mRate));
      mVibResetting = false;
    }
    mPrevVibOnset = vibOnsetMode;
    const double modeStep = 1. / (.005 * mRate);
    const double envelopeAttack = std::exp(-1. / (.005 * mRate)), envelopeRelease = std::exp(-1. / (.15 * mRate));
    const double vibSlowRelease = std::exp(-1. / (.18 * mRate));
    for (int i = 0; i < frames; ++i)
    {
      const auto& c = mControls.Tick();
      const auto& extension = mExtension.Tick();
      const double x = samples[i];
      if (vibOnsetMode && extension[2] > 0.)
      {
        mVibHP = grid_fx::Flush(x + mVibHPPole * (mVibHP - x));
        const double det = std::abs(x - mVibHP);
        mVibFast = grid_fx::Flush(det + (det > mVibFast ? envelopeAttack : envelopeRelease) * (mVibFast - det));
        mVibSlow = grid_fx::Flush(det + (det > mVibSlow ? envelopeRelease : vibSlowRelease) * (mVibSlow - det));
        if (mVibLockout > 0) --mVibLockout;
        if (det > .003 && mVibFast > .003 && mVibFast > mVibSlow * 2.2 && mVibLockout == 0 && mRise > .15)
        {
          mVibResetting = true;
          mVibLockout = std::max(1, static_cast<int>(.12 * mRate));
        }
        if (mEnv < .001) { mRise = std::max(0., mRise - 1. / (.02 * mRate)); mVibResetting = false; }
        else if (mVibResetting)
        {
          mRise = std::max(0., mRise - 1. / (.015 * mRate));
          if (mRise <= .02) mVibResetting = false;
        }
        else mRise = std::min(1., mRise + 1. / (extension[2] * .001 * mRate));
      }
      else
      {
        mVibResetting = false;
        if (mEnv < .001) mRise = std::max(0., mRise - 1. / (.02 * mRate));
        else mRise = extension[2] <= 0. ? 1. : std::min(1., mRise + 1. / (extension[2] * .001 * mRate));
      }
      const double depth = c[1] * .01 * (effect == SlotEffect::Vibrato && extension[2] > 0. ? mRise : 1.), character = c[3] * .01, mix = c[4] * .01;
      const double peak = std::abs(x);
      mEnv = grid_fx::Flush(peak + (peak > mEnv ? envelopeAttack : envelopeRelease) * (mEnv - peak));
      if (effect == SlotEffect::Tremolo)
        for (int j = 0; j < 4; ++j)
          mTremWeights[j] += std::clamp((j == tremMode ? 1. : 0.) - mTremWeights[j], -modeStep, modeStep);
      const double tremSpeedBoost = effect == SlotEffect::Tremolo && !controls.sync
        ? mTremWeights[0] * character * std::min(3., mEnv * 6.) : 0.;
      mPhase += c[0] * (1. + tremSpeedBoost) / mRate;
      if (mPhase >= 1.)
        mPhase -= 1.;
      const double phase = mPhase + .005 * mSpread.Tick()[0];
      const bool needLfo = effect != SlotEffect::Phaser
        && (effect != SlotEffect::Tremolo || mTremWeights[0] > 0. || mTremWeights[1] > 0.);
      const double lfo = needLfo ? std::sin(2. * grid_fx::pi * phase) : 0.;
      double wet = x;
      if (effect == SlotEffect::Tremolo)
      {
        if (mTremWeights[0] >= 1.)
        {
          const double shape = 1. + 5. * character;
          wet = x * (1. - .5 * depth * (1. + std::tanh(shape * lfo) / mShape(shape, [](double s) { return std::tanh(s); })));
        }
        else
        {
          double dip = 0.;
          if (mTremWeights[0] > 0.)
          {
            const double shape = 1. + 5. * character;
            dip += mTremWeights[0] * .5 * (1. + std::tanh(shape * lfo) / mShape(shape, [](double s) { return std::tanh(s); }));
          }
          if (mTremWeights[1] > 0.)
          {
            const double optDrive = std::pow(std::clamp(.5 * (1. + lfo), 0., 1.), 1. + 1.2 * character);
            mOptEnv = grid_fx::Flush(mOptEnv + (optDrive > mOptEnv ? mOptRise : mOptFall) * (optDrive - mOptEnv));
            dip += mTremWeights[1] * mOptEnv;
          }
          if (mTremWeights[2] > 0. || mTremWeights[3] > 0.)
          {
            const double p = phase - std::floor(phase);
            if (mTremWeights[2] > 0.)
            {
              const double apex = .5 - .35 * character;
              const double tri = p < apex ? p / apex : (1. - p) / (1. - apex);
              dip += mTremWeights[2] * tri;
            }
            if (mTremWeights[3] > 0.)
            {
              const double minEdge = std::min(.24, .002 * c[0]);
              const double edge = std::max(minEdge, .16 * (1. - .85 * character));
              double sq = 0.;
              if (p < edge) sq = .5 - .5 * std::cos(grid_fx::pi * p / edge);
              else if (p < .5) sq = 1.;
              else if (p < .5 + edge) sq = .5 + .5 * std::cos(grid_fx::pi * (p - .5) / edge);
              dip += mTremWeights[3] * sq;
            }
          }
          wet = x * (1. - depth * dip);
        }
      }
      else if (effect == SlotEffect::HarmonicTremolo)
      {
        const double crossover = mCrossover.Tick()[0];
        if (mCounter++ % 16 == 0)
        {
          mSplitG = std::tan(grid_fx::pi * std::min(crossover, .4 * mRate) / mRate);
          mSplitA = 1. / (1. + mSplitG * (mSplitG + 2.));
          mBrownG = mSplitG / (1. + mSplitG);
        }
        mCounter %= 16;
        mBrownBlend += std::clamp(brownTarget - mBrownBlend, -modeStep, modeStep);
        const double shape = 1. + 5. * character;
        const double swing = std::tanh(shape * lfo) / mShape(shape, [](double s) { return std::tanh(s); });
        double classicWet = x;
        if (mBrownBlend < 1.)
        {
          // Critically damped (Q 0.5) TPT low-pass; the treble band is the exact remainder, so
          // the bands always sum to the input and Depth 0 is the input itself.
          const double band = mSplitA * (mSplit[0] + mSplitG * (x - mSplit[1]));
          const double low = mSplit[1] + mSplitG * band;
          mSplit[0] = grid_fx::Flush(2. * band - mSplit[0]);
          mSplit[1] = grid_fx::Flush(2. * low - mSplit[1]);
          // Bass dips while treble returns, then the reverse: two gains in opposite phase.
          classicWet = x - depth * (.5 * (1. + swing) * low + .5 * (1. - swing) * (x - low));
        }
        if (mBrownBlend <= 0.)
          wet = classicWet;
        else
        {
          // Brownface 6G9 voicing: two cascaded 1-pole TPT RC low-pass stages (-90 deg at
          // crossover) summed with two cascaded 1-pole TPT RC high-pass stages (+90 deg at
          // crossover) create a true 180-degree sweeping phase-cancellation notch.
          double lp = x, hp = x;
          for (double& s : mBrownLP) { const double v = mBrownG * (lp - s); lp = v + s; s = grid_fx::Flush(lp + v); }
          for (double& s : mBrownHP) { const double v = mBrownG * (hp - s); const double low1 = v + s; s = grid_fx::Flush(low1 + v); hp -= low1; }
          const double gLow = 1. - depth * .5 * (1. + swing);
          const double gHigh = 1. - depth * .5 * (1. - swing);
          const double brown = gLow * lp + gHigh * hp;
          const double engage = std::min(1., depth * 4.);
          const double brownWet = x + engage * (brown - x);
          wet = mBrownBlend >= 1. ? brownWet : classicWet + mBrownBlend * (brownWet - classicWet);
        }
      }
      else if (effect == SlotEffect::Phaser)
      {
        if (mCounter++ % 16 == 0)
        {
          const auto coefficientAt = [&](double ahead) {
            const double p = phase + ahead * c[0] / mRate;
            const double wave = std::sin(2. * grid_fx::pi * p);
            const double f = std::min(.35 * mRate, 650. * std::exp2(wave * depth * 2.2 + character));
            const double t = std::tan(grid_fx::pi * f / mRate);
            return (t - 1.) / (t + 1.);
          };
          if (mFirstPhaser)
          {
            mCoefficient = coefficientAt(0.);
            mFirstPhaser = false;
          }
          mCoefficientStep = (coefficientAt(16.) - mCoefficient) * (1. / 16.);
        }
        mCounter %= 16;
        const double a = mCoefficient;
        mCoefficient += mCoefficientStep;
        wet = x + c[2] * .01 * mFeedback;
        // Stop inactive stages on the sample their fade ends, independent of host block size.
        const int stageLimit = std::max(std::array<int, 4>{4, 6, 8, 12}[stages], mStageWeights[3] > 0. ? 12 : mStageWeights[2] > 0. ? 8 : mStageWeights[1] > 0. ? 6 : 4);
        std::array<double, 4> taps{};
        for (int stage = 0; stage < stageLimit; ++stage)
        {
          auto& state = mAllpass[stage];
          const double y = a * wet + state;
          state = grid_fx::Flush(wet - a * y);
          wet = y;
          if (stage == 3) taps[0] = wet;
          if (stage == 5) taps[1] = wet;
          if (stage == 7) taps[2] = wet;
          if (stage == 11) taps[3] = wet;
        }
        wet = 0.;
        for (int j = 0; j < 4; ++j)
        {
          mStageWeights[j] += std::clamp((j == stages ? 1. : 0.) - mStageWeights[j], -modeStep, modeStep);
          wet += mStageWeights[j] * taps[j];
        }
        mFeedback = std::tanh(wet);
      }
      else
      {
        const bool flange = effect == SlotEffect::Flanger;
        const bool vibrato = effect == SlotEffect::Vibrato;
        if (flange)
        {
          mFlangeJet += std::clamp(flangeJetTarget - mFlangeJet, -modeStep, modeStep);
          mFlangeSign += std::clamp(flangeSignTarget - mFlangeSign, -2. * modeStep, 2. * modeStep);
        }
        const double centre = flange ? extension[1] * .001 : vibrato ? .008 : extension[0] * .001;
        const double excursion = flange ? .0025 : vibrato ? .006 : .006;
        const double wobble = character == 0. ? lfo : (1. - .25 * character) * lfo + .25 * character * std::sin(4. * grid_fx::pi * phase + .7);
        double delaySec = centre + excursion * depth * wobble;
        if (flange && mFlangeJet > 0.)
        {
          // Exponential sweep anchored down to 0.15 ms for jet flanging.
          const double high = std::max(.0004, extension[1] * .001);
          constexpr double low = .00015;
          const double span = mJetSpan(high / low, [](double ratio) { return std::log2(ratio); });
          const double jetDelay = high * std::exp2(-.5 * depth * span * (1. - lfo));
          delaySec += mFlangeJet * (jetDelay - delaySec);
        }
        wet = mLine.ReadSmooth(mRate * delaySec);
        // Chorus 3 voices: two more taps a third of a cycle apart, at their own depth and
        // delay. Their delays differ by milliseconds, so the voices add by power: 1/sqrt(3)
        // keeps the wet level of one voice. Switching modes fades over 5 ms.
        mVoices += std::clamp(voices - mVoices, -modeStep, modeStep);
        if (mVoices > 0.)
        {
          double sum = wet;
          for (const auto& voice : kChorusVoices)
          {
            const double p = phase + voice.phase;
            const double s1 = std::sin(2. * grid_fx::pi * p);
            const double motion = character == 0. ? s1 : (1. - .25 * character) * s1 + .25 * character * std::sin(4. * grid_fx::pi * p + .7);
            sum += mLine.ReadSmooth(mRate * (centre + voice.delay + excursion * depth * voice.depth * motion));
          }
          wet += mVoices * (sum * .5773502691896258 - wet);
        }
        const double classicHz = 12000. - 9000. * character;
        const double toneHz = flange && mFlangeJet > 0.
          ? classicHz + mFlangeJet * (mJetToneHz(character, [](double ch) { return 14000. * std::exp2(-2.65 * ch); }) - classicHz)
          : classicHz;
        const double tone = mToneCoefficient(-2. * grid_fx::pi * std::min(toneHz, .45 * mRate) / mRate,
                                             [](double x) { return std::exp(x); });
        mTone = grid_fx::Flush(wet + tone * (mTone - wet));
        wet += character * (mTone - wet);
        const double fbSign = flange && mFlangeJet > 0.
          ? (1. - 2. * character) + mFlangeJet * (mFlangeSign - (1. - 2. * character))
          : (1. - 2. * character);
        mLine.Push(x + (flange ? c[2] * .01 * fbSign * std::tanh(wet) : 0.));
      }
      samples[i] = effect == SlotEffect::Vibrato ? wet : (1. - mix) * x + mix * wet;
    }
  }

private:
  struct ChorusVoice
  {
    double phase, depth, delay; // cycle offset, share of Depth, added base delay in seconds
  };
  static constexpr ChorusVoice kChorusVoices[]{{1. / 3., .85, .0023}, {2. / 3., .7, .0011}};
  grid_fx::DelayLine mLine;
  grid_fx::SmoothControls<5> mControls;
  grid_fx::SmoothControls<1> mSpread;
  grid_fx::SmoothControls<3> mExtension;
  grid_fx::SmoothControls<1> mCrossover;
  std::array<double, 2> mSplit{};
  double mSplitG = 0., mSplitA = 1.;
  double mBrownBlend = 0., mBrownG = 0.;
  std::array<double, 2> mBrownLP{}, mBrownHP{};
  double mRise = 0.;
  double mVibHP = 0., mVibHPPole = 0., mVibFast = 0., mVibSlow = 0.;
  int mVibLockout = 0;
  bool mVibResetting = false, mPrevVibOnset = false;
  std::array<double, 4> mStageWeights{0., 1., 0., 0.};
  bool mFirstStages = true;
  std::array<double, 12> mAllpass{};
  grid_fx::Memo mShape, mToneCoefficient, mJetSpan, mJetToneHz;
  double mRate = 48000., mPhase = 0., mFeedback = 0., mEnv = 0., mTone = 0., mCoefficient = 0., mCoefficientStep = 0., mVoices = 0.;
  double mFlangeJet = 0., mFlangeSign = 1.;
  std::array<double, 4> mTremWeights{1., 0., 0., 0.};
  double mOptEnv = 0., mOptRise = 0., mOptFall = 0.;
  int mCounter = 0;
  bool mFirstVoices = true, mFirstPhaser = true, mFirstMode = true;
};

#include "dsp/MagneticTape.h"
class SlotTape
{
public:
  static int FactorForRate(double rate) { return rate < 176400. ? 4 : 2; }

  void Reset(double rate, int factor = 0)
  {
    mRate = std::isfinite(rate) ? std::clamp(rate, 1., 1'000'000.) : 48000.;
    // The aliasing audit can run the magnetic core at the native rate.
    const int oversampling = factor == 1 ? 1 : FactorForRate(mRate);
    mTape.Reset(mRate * oversampling, grid_tape::moduleProfile);
    mTape.SetDriveGain(1.);
    mTape.SetBump(grid_tape::moduleProfile.bump);
    if (oversampling == 4)
    {
      if (!mFilters4) mFilters4 = std::make_unique<Filters<4>>();
      mFilters4->Reset();
    }
    else mFilters4.reset();
    if (oversampling == 2)
    {
      if (!mFilters2) mFilters2 = std::make_unique<Filters<2>>();
      mFilters2->Reset();
    }
    else mFilters2.reset();
    // Size the transport for the widest Wow/Flutter setting up front; changing
    // the depths later only moves the read head.
    mTransport.Reset(mRate);
    mControls.Reset(mRate);
    mMotion.Reset(mRate);
    mMixBypass.Reset(mRate);
    mMakeup = std::pow(10., grid_tape::moduleProfile.makeupDB * .05);
    mHeadroomGain = 1.;
    mHeadroomStep = (kGuitarHeadroom - 1.) / (.005 * mRate);
    mHeadroomInit = false;
  }

  void Process(double* samples, int frames, const UtilityControls& controls)
  {
    if (!samples || frames <= 0)
      return;
    mControls.Target(controls.tape, uTapeDrive);
    const std::array<double, 2> motion{controls.tapeWow, controls.tapeFlutter};
    mMotion.Target(motion, uTapeWow);
    mMixBypass.Target(controls.tape[2] > 0.);
    const double targetHeadroom = controls.tapeHeadroom == 1 ? kGuitarHeadroom : 1.;
    if (!mHeadroomInit) { mHeadroomGain = targetHeadroom; mHeadroomInit = true; }

    for (int i = 0; i < frames; ++i)
    {
      const auto& c = mControls.Tick();
      const auto& m = mMotion.Tick();
      const double drive = mDrive(c[0] * .05, [](double x) { return std::pow(10., x); });
      // Bump 25% keeps the voicing's own head bump; 0% removes it and 100% doubles it.
      const double bump = (c[1] <= 25. ? c[1] / 25. : 1. + (c[1] - 25.) / 75.)
                        * grid_tape::moduleProfile.bump;
      const double mix = std::clamp(c[2] * .01, 0., 1.);
      const double output = mOutput(c[3] * .05, [](double x) { return std::pow(10., x); });
      const double dry = samples[i];

      if (mHeadroomGain != targetHeadroom)
        mHeadroomGain = targetHeadroom > mHeadroomGain ? std::min(targetHeadroom, mHeadroomGain + mHeadroomStep)
                                                       : std::max(targetHeadroom, mHeadroomGain - mHeadroomStep);
      const double headroom = mHeadroomGain;

      mTape.SetDriveGain(drive);
      mTape.SetBump(bump);
      mMixBypass.Tick();
      if (mMixBypass.IsDry())
      {
        samples[i] = dry * output;
        continue;
      }
      const bool partialMix = mix < 1.;
      double alignedDry = dry;
      const auto record = [this](double input) { return mTape.Tick(input); };
      const double driven = dry * headroom;
      double wet = mFilters4 ? mFilters4->Tick(driven, record, partialMix, alignedDry)
                 : mFilters2 ? mFilters2->Tick(driven, record, partialMix, alignedDry)
                             : record(driven);
      // Unscale headroom before the variable wow/flutter delay so headroom switches
      // do not skew across delayed samples in the transport line.
      wet = mTransport.Tick(wet * mMakeup / headroom, m[0] * grid_tape::kWowMsPerPercent,
                            m[1] * grid_tape::kFlutterMsPerPercent);
      const double blended = mix == 1. ? wet : alignedDry + mix * (wet - alignedDry);
      samples[i] = mMixBypass.Apply(dry, blended) * output;
    }
  }
private:
  static constexpr double kGuitarHeadroom = 3.9810717055349722; // +12 dB pre-drive / -12 dB post-trim.
  template <int Factor>
  struct Filters
  {
    void Reset() { wet.Reset(); dry.Reset(); }

    template <typename Record>
    double Tick(double input, Record record, bool partialMix, double& drySample)
    {
      dry.Push(drySample);
      if (partialMix)
        drySample = dry.Filtered();
      return wet.Tick(input, record);
    }

    grid_oversampling::FIR<Factor, 32> wet;
    grid_oversampling::LinearReference<Factor> dry;
  };
  grid_tape::RecordPlayback mTape;
  grid_tape::PlaybackTransport mTransport;
  std::unique_ptr<Filters<4>> mFilters4;
  std::unique_ptr<Filters<2>> mFilters2;
  grid_oversampling::MixBypass mMixBypass;
  grid_fx::SmoothControls<4> mControls;
  grid_fx::SmoothControls<2> mMotion;
  grid_fx::Memo mDrive, mOutput;
  double mMakeup = 1., mHeadroomGain = 1., mHeadroomStep = 0.;
  double mRate = 48000.;
  bool mHeadroomInit = false;
};
