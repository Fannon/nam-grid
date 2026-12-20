#pragma once
#include "dsp/ConsoleColour.h"
#include <bit>
#include "DelayGrainLaunch.h"
#include "SpaceTapeTransport.h"
#include "SlotGuitarEffects.h"
#include "SlotPitchShift.h"

// Original NAM Grid MIT delay designs. The tape recorder uses the attributed
// soft saturation and the same minimum-phase oversampling as LoFi Tape.
// See docs/module-implementation.md for design and hardware references.
namespace expanded_delay
{
inline double Blend(double from, double to, double amount) { return from + amount * (to - from); }
inline double LowPass(double x, double& state, double pole)
{ return state = grid_fx::Flush(x + pole * (state - x)); }
inline double Pole(double hz, double rate)
{ return std::exp(-2. * grid_fx::pi * std::min(hz, .45 * rate) / rate); }
inline double Limit(double x, double knee = 1.5)
{
  const double excess = std::max(0., std::abs(x) - knee);
  return x - std::copysign(excess * excess / (.45 + excess), x);
}

// Long rings use float storage, with double interpolation and filter states.
using Line = grid_fx::BasicDelayLine<float>;

// Each tap has its own transition. A tempo jump or a large move of a single
// tap crossfades the old and new reads, including the signal returned to the
// loop. Small changes still glide. One pending jump may replace an older one.
class TapChange
{
public:
  void Reset(double rate)
  {
    *this = {};
    mJump = .002 * rate;
    mStep = 1. / (.03 * rate);
    mPole = std::exp(-1. / (.02 * rate));
  }
  void Tick(double target)
  {
    if (!mStarted)
    {
      mTo = mLastTarget = target;
      mStarted = true;
    }
    mPending |= std::abs(target - mLastTarget) > mJump;
    mLastTarget = target;
    if (mFade == 1.)
    {
      if (mPending && std::abs(target - mTo) > mJump)
      {
        mFrom = mTo;
        mTo = target;
        mFade = 0.;
      }
      else
        mTo = target + mPole * (mTo - target);
      mPending = false;
    }
    mFade = std::min(1., mFade + mStep);
  }
  double Read(const Line& line, double modulation = 0.) const
  {
    const double tap = line.ReadSmooth(mTo + modulation);
    if (mFade == 1.) return tap;
    const double weight = mFade * mFade * (3. - 2. * mFade);
    return Blend(line.ReadSmooth(mFrom + modulation), tap, weight);
  }
private:
  double mFrom = 0., mTo = 0., mLastTarget = 0., mFade = 1.;
  double mJump = 0., mStep = 0., mPole = 0.;
  bool mStarted = false, mPending = false;
};

// Up to six overlapping Hann grains driven by Density (2 at 0% up to 6 at 100%).
// Positions and window increments are latched at launch so automation cannot step
// a currently audible read head. At density 0, two complementary grains run half a
// cycle apart (exact COLA, used by Pitch Delay Reverse). Grain starts are
// deterministic and independent of callback partitioning.
class Slices
{
public:
  // Pool headroom lets previously launched long grains finish their Hann fade-out
  // cleanly when Grain shrinks suddenly, while steady-state overlap stays 2..6.
  static constexpr int kPoolGrains = 16;
  void Reset(double rate)
  {
    *this = {};
    mRate = rate;
  }
  void Read(const Line& source, double delay,
            double length, double speed, double scatter, bool reverse,
            bool glitch, int channel, double& result, double modulation = 0., double density = 0.,
            double* wetBoost = nullptr)
  {
    const double overlap = 2. + 4. * std::clamp(density, 0., 1.);
    if (channel == 0)
    {
      const double frames = GrainLauncher::Frames(length, mRate);
      const double interval = std::max(4., frames / overlap);
      if (!mStarted)
      {
        LaunchSlot(0, source.MaxDelay(), delay, length, speed, scatter, reverse, glitch);
        mGrains[0].phase = .5;
        LaunchSlot(1, source.MaxDelay(), delay, length, speed, scatter, reverse, glitch);
        mSpawnCountdown = interval;
        mStarted = true;
      }
      else
      {
        if (mSpawnCountdown > interval) mSpawnCountdown = interval;
        if (mSpawnCountdown <= 0.)
        {
          int slot = 0;
          double oldest = -1.;
          for (int g = 0; g < kPoolGrains; ++g)
          {
            if (!mActive[g]) { slot = g; break; }
            if (mGrains[g].phase > oldest) { oldest = mGrains[g].phase; slot = g; }
          }
          LaunchSlot(slot, source.MaxDelay(), delay, length, speed, scatter, reverse, glitch);
          mSpawnCountdown += interval;
          if (mSpawnCountdown <= 0.) mSpawnCountdown = interval;
        }
      }
    }
    double sum = 0., sumW = 0.;
    if (channel == 0)
    {
      for (int g = 0; g < kPoolGrains; ++g)
      {
        if (!mActive[g]) { mCachedWeight[g] = 0.; continue; }
        const double w = .5 - .5 * std::cos(2. * grid_fx::pi * mGrains[g].phase);
        mCachedWeight[g] = w;
        sum += w * source.ReadSmooth(mGrains[g].age + modulation);
        sumW += w;
      }
      mCachedCohDenom = std::max(1., sumW);
      if (wetBoost)
      {
        const double uncorr = std::clamp(scatter * 4. + (reverse ? 1. : 0.) + std::abs(speed - 1.) * 4., 0., 1.);
        const double powerDenom = std::sqrt(mCachedCohDenom);
        const double denom = mCachedCohDenom + uncorr * (powerDenom - mCachedCohDenom);
        mCachedWetBoost = mCachedCohDenom / denom;
        *wetBoost = mCachedWetBoost;
      }
    }
    else
    {
      for (int g = 0; g < kPoolGrains; ++g)
      {
        if (!mActive[g]) continue;
        sum += mCachedWeight[g] * source.ReadSmooth(mGrains[g].age + modulation + mGrains[g].offset);
      }
      if (wetBoost) *wetBoost = mCachedWetBoost;
    }
    // Keep the returned grain sum strictly passive (<= 1.0 even for coherent periodic input)
    // so feedback loops always decay below 100% Feedback; apply constant-power makeup only to
    // the audible wet output tap outside the feedback return.
    result = sum / mCachedCohDenom;
  }
  void Advance()
  {
    for (int g = 0; g < kPoolGrains; ++g)
    {
      if (!mActive[g]) continue;
      mGrains[g].age += mGrains[g].step;
      mGrains[g].phase += mIncrement[g];
      if (mGrains[g].phase >= 1.) mActive[g] = false;
    }
    mSpawnCountdown -= 1.;
    mPosition += 1.;
  }
private:
  void LaunchSlot(int slot, double limit, double delay, double length, double speed, double scatter, bool reverse, bool glitch)
  {
    mGrains[slot] = mLauncher.Launch(mRate, mPosition, limit, delay, length, speed, scatter, reverse, glitch);
    mIncrement[slot] = 1. / GrainLauncher::Frames(length, mRate);
    mActive[slot] = true;
  }
  GrainLauncher mLauncher;
  std::array<GrainLauncher::Grain, kPoolGrains> mGrains{};
  std::array<double, kPoolGrains> mIncrement{}, mCachedWeight{};
  std::array<bool, kPoolGrains> mActive{};
  double mRate = 48000., mPosition = 0., mSpawnCountdown = 0.;
  double mCachedCohDenom = 1., mCachedWetBoost = 1.;
  bool mStarted = false;
};

// The four-pole input filter suppresses foldback when pitched grains read faster
// than real time. Coefficients update at a fixed cadence independent of blocks.
class PitchLowPass
{
public:
  void Configure(double hz, double rate)
  {
    if (hz == mFrequency) return;
    mFrequency = hz;
    const double g = std::tan(grid_fx::pi * hz / rate);
    for (size_t i = 0; i < mStages.size(); ++i)
    {
      auto& s = mStages[i];
      const double k = i ? .7653668647301795 : 1.8477590650225735;
      s.a1 = 1. / (1. + g * (g + k)); s.a2 = g * s.a1; s.a3 = g * s.a2;
    }
  }
  double Tick(double x)
  {
    for (auto& s : mStages)
    {
      const double v3 = x - s.b;
      const double v1 = s.a1 * s.a + s.a2 * v3;
      const double v2 = s.b + s.a2 * s.a + s.a3 * v3;
      s.a = grid_fx::Flush(2. * v1 - s.a);
      s.b = grid_fx::Flush(2. * v2 - s.b);
      x = v2;
    }
    return x;
  }
private:
  struct Stage { double a = 0., b = 0., a1 = 0., a2 = 0., a3 = 0.; };
  std::array<Stage, 2> mStages{};
  double mFrequency = -1.;
};
} // namespace expanded_delay

class SlotExpandedDelay
{
  using Stereo = std::array<double, 2>;
public:
  void Reset(double rate, int block, SlotEffect effect)
  {
    mEffect = effect;
    mRate = rate;
    const int count = effect == SlotEffect::PatternDelay ? 4 : 1;
    // Host sync reaches eight seconds. Grains can read older audio than Time: about
    // 2 s for a long, pitched reverse grain. Slices clamps every read to the line.
    const double seconds = effect == SlotEffect::GranularDelay ? 11. : effect == SlotEffect::PitchDelay ? 10. : 8.025;
    for (auto& channel : mChannel)
    {
      channel = {};
      for (int line = 0; line < count; ++line)
        channel.line[line].Reset(static_cast<int>(std::ceil(rate * seconds)));
      if (effect == SlotEffect::SpaceTapeEcho) channel.tape.Reset();
      if (effect == SlotEffect::BucketBrigade) channel.bbd.Reset();
    }
    if (effect == SlotEffect::SpaceTapeEcho)
    {
      mSpring.Reset(rate);
      mSpringInput[0].assign(block, 0.);
      mSpringInput[1].assign(block, 0.);
    }
    // A fresh tank is silent, so a Spring that starts at 0% never runs.
    mSpringDrain = static_cast<int64_t>(4. * rate);
    mSpringIdle = mSpringDrain;
    if (effect == SlotEffect::PitchDelay)
    {
      mPitch.Reset(rate);
      mRightPitch.Reset(rate);
    }
    if (effect == SlotEffect::GranularDelay)
    {
      mPitch.Reset(rate);
      for (int ch = 0; ch < 2; ++ch)
      {
        mChannel[ch].octaveFilter.Configure(std::min(10000., .21 * rate), rate);
        for (int stage = 0; stage < 4; ++stage)
          mChannel[ch].diffuser[stage].Reset(static_cast<int>(std::ceil(rate * kShimmerDiffusion[ch][stage])) + 2);
      }
    }
    mSlices.Reset(rate);
    mControls.Reset(rate); mOptions.Reset(rate); mExtras.Reset(rate); mPan.Reset(rate);
    mMix.Reset(rate); mDrain.Reset(rate);
    mMode = -1; mModeGain = 1.; mCounter = 0; mPitchHold = 0;
    mLayerGain = 1.; mLayerHold = 0;
    mPhase = 0.;
    if (effect == SlotEffect::SpaceTapeEcho) mTransport.Reset(rate);
    for (auto& tap : mTaps) tap.Reset(rate);
    mDC = expanded_delay::Pole(28., rate);
    mCompAttack = std::exp(-1. / (.0015 * rate));
    mCompRelease = std::exp(-1. / (.08 * rate));
  }

  void Process(double* left, double* right, int frames, const UtilityControls& c, bool draining)
  {
    using namespace expanded_delay;
    auto values = c.delay;
    if (c.sync) values[0] = 1000. * grid_tempo::Seconds(c.tempo, c.division);
    mControls.Target(values, uDelayTime, c.sync);
    mOptions.Target(c.expandedDelay, uSpaceHeads);
    mExtras.Target({c.delayMotion, c.delayOutput}, {uDelayMotion, uDelayOutput});
    const int modeControl = ExpandedDelayModeControl(mEffect);
    const int targetMode = std::clamp(static_cast<int>(c.DelayOption(modeControl)), 0,
                                      static_cast<int>(EffectChoices(modeControl).size()) - 1);
    const double pitchTarget = c.DelayOption(uEchoInterval) == 0. ? 0. : 1.;
    if (mMode < 0)
    {
      mMode = targetMode;
      mPitchGain = pitchTarget;
    }
    const bool tape = mEffect == SlotEffect::SpaceTapeEcho;
    if (tape) mPan.Target(c.extra.tapePan, uTapeEchoPan);
    const bool analog = mEffect == SlotEffect::BucketBrigade;
    const bool pitch = mEffect == SlotEffect::PitchDelay;
    const bool granular = mEffect == SlotEffect::GranularDelay;
    const bool fx = mEffect == SlotEffect::FeedbackFXDelay;
    const bool pattern = mEffect == SlotEffect::PatternDelay;
    const int channels = right ? 2 : 1;
    // Reuse the classic spring as a wet-only parallel path. Its input comes
    // from the original playing, independently of echo head selection. At 0%
    // the spring stops listening, rings out in silence (over -150 dB at its
    // 1.55 s decay), then parks. Raised again, it resumes from a silent tank.
    const bool listening = tape && c.DelayOption(uEchoSpring) > 0.;
    if (listening) mSpringIdle = 0;
    const bool spring = tape && mSpringIdle < mSpringDrain;
    if (spring)
    {
      if (listening)
      {
        std::copy_n(left, frames, mSpringInput[0].data());
        if (right) std::copy_n(right, frames, mSpringInput[1].data());
      }
      else
      {
        std::fill_n(mSpringInput[0].data(), frames, 0.);
        if (right) std::fill_n(mSpringInput[1].data(), frames, 0.);
        mSpringIdle += frames;
      }
      mSpring.Process(mSpringInput[0].data(), right ? mSpringInput[1].data() : nullptr, frames, mSpringControls);
    }
    for (int i = 0; i < frames; ++i)
    {
      const auto& v = mControls.Tick();
      const auto& options = mOptions.Tick();
      const auto& extra = mExtras.Tick();
      const auto option = [&](int p) { return options[p - uSpaceHeads]; };
      const double live = mDrain.Tick(draining);
      mMix.Tick(c.constantDry);
      // Selector transitions dip the wet signal and feedback. The dry path
      // stays at its current Mix gain and the stored echoes keep their timing.
      const double transition = 1. / (.012 * mRate);
      mModeGain = mMode == targetMode ? std::min(1., mModeGain + transition) : std::max(0., mModeGain - transition);
      if (mModeGain == 0. && mMode != targetMode)
      {
        if (pitch && targetMode != 1)
        {
          // The stereo and independent shifters ran on different histories in the old mode.
          // Cleared, they restart with a step once audio reaches their read heads, so the
          // shifted voice stays silent until their histories are full and then fades in.
          mPitch.Clear();
          mRightPitch.Clear();
          mPitchGain = 0.;
          mPitchHold = static_cast<int>(std::ceil(.085 * mRate));
        }
        if (granular && targetMode == kGrainShimmer)
        {
          // Start the octave layer and the loop diffusion from silence. The shifter
          // output steps in once its history reaches the read head, so hold the layer
          // until then and fade it in.
          mPitch.Clear();
          for (auto& channel : mChannel)
            for (auto& stage : channel.diffuser) stage.Clear();
          mLayerGain = 0.;
          mLayerHold = static_cast<int>(std::ceil(.05 * mRate));
        }
        mMode = targetMode;
        mSlices.Reset(mRate);
        mCounter = 0;
      }
      if (tape) mTransport.Tick(v[0], extra[0] * .01);
      const double ms = tape ? mTransport.TimeMs() : v[0];
      const double time = ms * .001 * mRate;
      if (!tape && !analog && !granular)
      {
        const double target = std::clamp(values[0], 5., c.sync ? 8000. : 4000.) * .001 * mRate;
        if (pattern)
          for (int tap = 0; tap < 4; ++tap)
            mTaps[tap].Tick(target * .01 * std::clamp(c.DelayOption(uTapTime1 + tap), 5., 100.));
        else
        {
          mTaps[0].Tick(target);
          if (pitch)
            mTaps[1].Tick(std::max(2., target - std::clamp((values[0] - 10.) * .001, 0., .025) * mRate));
        }
      }
      double motionRate = option(uEchoRate);
      if (fx && mMode != 3 && c.DelayOption(uEchoRateSync) >= .5) motionRate *= grid_tempo::Tempo(c.tempo) / 60.;
      if (analog && mMode == 2) motionRate *= 4.;
      if (fx && mMode == 3) motionRate = option(uEchoRingRate);
      if (analog || pitch || fx || (pattern && mMode == 3))
      {
        mPhase += motionRate / mRate;
        mPhase -= std::floor(mPhase);
      }
      if (mCounter == 0)
      {
        double tone = v[2];
        if (tape) tone *= std::clamp(std::sqrt(420. / ms), .55, 1.45);
        if (analog)
        {
          constexpr std::array<double, 5> widths{.70, 1., .96, 1.5, .84};
          tone = std::min(tone, 4300. * std::clamp(std::sqrt(330. / v[0]), .38, 1.65) * widths[mMode]);
        }
        if (pattern && mMode == 3) tone *= .8;
        mTone = Pole(tone, mRate);
        // Keep the record filter wider than playback to retain the upper mids.
        if (analog) mRecordTone = Pole(1.5 * tone, mRate);
        // The low cut thins each pass. Slower settings retain more bass and roll off more treble.
        mLowCut = Pole(tape ? 110. * std::clamp(std::sqrt(420. / ms), .7, 1.4) : 42., mRate);
        mRatio = std::exp2(option(uEchoInterval) / 12.);
        if (pitch || granular)
        {
          // Granular Shimmer reads at Interval and an octave above it. In
          // Stereo Octaves, each voice only needs protection for its own rate.
          const bool octaves = pitch && mMode == 2;
          const int voices = octaves ? 2 : channels;
          for (int ch = 0; ch < voices; ++ch)
          {
            const double fastest = octaves && ch == 1 ? 1. / mRatio
                                 : granular && mMode == kGrainShimmer ? 2. * mRatio : mRatio;
            const double cutoff = std::min(tone, .39 * mRate / std::max(1., fastest));
            mChannel[ch].pitchFilter.Configure(cutoff, mRate);
          }
        }
        if (fx && mMode < 2) ConfigureSweep();
      }
      mCounter = (mCounter + 1) % 16;
      const Stereo dry{left[i], right ? right[i] : left[i]};
      const int heads = tape ? std::popcount(spaceHeads[mMode]) : 1;
      static constexpr std::array<double, 5> kInvSqrtHeads{0., 1., .7071067811865476, .5773502691896258, .5};
      const double headGain = heads >= 0 && heads <= 4 ? kInvSqrtHeads[heads] : 1. / std::sqrt(static_cast<double>(heads));
      // Normalize the tape return by the sum of the enabled head gains.
      const double feedback = (tape ? SpaceTapeFeedback(v[1]) : analog ? BBDFeedback(v[1]) : .01 * v[1]) * live * mModeGain * headGain;
      Stereo wet{};
      if (pattern)
      {
        if (mMode == 3) mDrumMotion = std::sin(2. * grid_fx::pi * mPhase);
        wet = Pattern(dry, feedback, option, channels);
      }
      else
      {
        Stereo direct{}, pitchFeed{}, shifted{};
        double grainWetBoost = 1.;
        const double wave = analog || pitch || fx ? std::sin(2. * grid_fx::pi * mPhase) : 0.;
        for (int ch = 0; ch < channels; ++ch)
        {
          auto& channel = mChannel[ch];
          if (tape)
          {
            const unsigned mask = spaceHeads[mMode];

            for (int head = 0; head < 3; ++head)
              if (mask & (1u << head))
                direct[ch] += headGain * channel.line[0].ReadSmooth(mTransport.Tap() * HeadFraction(head));
          }
          else if (granular)
          {
            mSlices.Read(channel.line[0], time, option(uGrainLength), mRatio, option(uGrainScatter) * .01, mMode == 1, mMode == 2, ch, direct[ch], 0., option(uGrainDensity) * .01, &grainWetBoost);
          }
          else
          {
            const double stereo = ch ? -1. : 1.;
            const double bbdWave = (analog && ch == 1) ? std::cos(2. * grid_fx::pi * mPhase) : wave;
            const double movement = analog ? extra[0] * .01 * (mMode == 0 ? .00035 : .0024) * bbdWave
              : pitch ? option(uEchoDetune) * .00013 * wave * stereo : 0.;
            if (pitch && mMode == 1)
              mSlices.Read(channel.line[0], time, std::clamp(ms, 60., 1000.), mRatio, 0., true, false, ch, shifted[ch], mRate * movement);
            direct[ch] = analog ? channel.line[0].ReadSmooth(time + mRate * movement)
                                : mTaps[0].Read(channel.line[0], mRate * movement);
            if (pitch && mMode != 1)
              pitchFeed[ch] = mTaps[1].Read(channel.line[0], mRate * movement);
          }
        }
        if (granular || (pitch && mMode == 1)) mSlices.Advance();
        if (granular && mMode == kGrainShimmer)
        {
          // Each echo carries an octave layer at equal power. Fed back, the layer
          // is shifted again on every pass, so the repeats climb in octaves.
          // Band-limit what the shifter doubles: earlier octave layers in the line would
          // otherwise fold back above Nyquist.
          const double a = mChannel[0].octaveFilter.Tick(direct[0]);
          const double b = right ? mChannel[1].octaveFilter.Tick(direct[1]) : 0.;
          const auto octave = mPitch.Tick(a, b, 2., right != nullptr);
          if (mLayerHold > 0) --mLayerHold;
          else mLayerGain = std::min(1., mLayerGain + 1. / (.03 * mRate));
          for (int ch = 0; ch < channels; ++ch) direct[ch] = (1. - .22 * mLayerGain) * direct[ch] + .56 * mLayerGain * octave[ch];
        }
        if (pitch && mMode != 1)
        {
          // Keep the shifter current even at unison or zero blend. Its history and the
          // direct tap have different phases, so fade between them as Interval leaves or reaches zero.
          if (mPitchHold > 0) --mPitchHold;
          else mPitchGain += std::clamp(pitchTarget - mPitchGain, -transition, transition);
          const double a = mChannel[0].pitchFilter.Tick(pitchFeed[0]);
          if (mMode == 2)
          {
            // Mono feeds the same echo into both filters before summing the
            // two pitched voices. Each filter keeps its own history.
            const double b = mChannel[1].pitchFilter.Tick(pitchFeed[right ? 1 : 0]);
            const double first = mPitch.Tick(a, 0., mRatio, false)[0];
            const double second = mRightPitch.Tick(b, 0., 1. / mRatio, false)[0];
            if (right)
              shifted = {first, second};
            else
              shifted[0] = .5 * (first + second);
          }
          else
          {
            const double b = right ? mChannel[1].pitchFilter.Tick(pitchFeed[1]) : 0.;
            shifted = mPitch.Tick(a, b, mRatio, right != nullptr);
          }
        }
        for (int ch = 0; ch < channels; ++ch)
        {
          auto& channel = mChannel[ch];
          double echo = direct[ch];
          if (pitch)
          {
            // A zero interval in forward playback is direct, with optional
            // detune. At other intervals keep a distinct unshifted voice.
            const double gain = mMode == 1 ? 1. : mPitchGain;
            echo = Blend(echo, shifted[ch], option(uEchoShiftBlend) * .01 * gain);
          }
          if (analog)
          {
            echo = LowPass(echo, channel.inBand, mTone);
            const double envelope = Envelope(echo, channel.expand);
            echo *= std::max(.045, envelope);
          }
          if (fx) echo = FeedbackEffect(echo, channel, ch, wave, option);
          echo = LowPass(echo, channel.tone, mTone);
          const double loop = echo - LowPass(echo, channel.low, mLowCut);
          wet[ch] = tape ? loop : granular ? echo * grainWetBoost : echo;
          double send = dry[ch] + feedback * Limit(loop);
          if (tape || analog) send -= LowPass(send, channel.dc, mDC);
          if (tape)
          {
            const double drive = 1. + .037 * v[3];
            const double invDrive = 1. / drive;
            // Clamp at the curve's peak, where its slope is zero: louder playing then
            // saturates smoothly instead of folding back to quieter echoes.
            send = channel.tape.Tick(send, [drive, invDrive](double x) {
              return grid_colour::SoftLimit(x * drive, .86) * invDrive;
            });
          }
          if (analog)
          {
            // Bright content outside the clock passband should have less
            // influence on the compressor that feeds the BBD saturation.
            send = LowPass(send, channel.recordBand, mRecordTone);
            const double envelope = Envelope(send, channel.compress);
            const double compressed = send / std::sqrt(std::max(.002025, envelope));
            const double drive = .7 + .013 * v[3] + (mMode == 4 ? .8 : 0.);
            const double invDrive = 1. / drive;
            send = channel.bbd.Tick(compressed, [drive, invDrive](double x) { return std::tanh(drive * x) * invDrive; });
          }
          if (granular && mMode == kGrainShimmer)
          {
            // Diffuse only what returns: the first repeat stays clear and every
            // later pass smears further into a wash. Bounded allpasses keep the level.
            double returned = send - dry[ch];
            for (int stage = 0; stage < 4; ++stage)
            {
              auto& line = channel.diffuser[stage];
              const double delayed = line.Read(mRate * kShimmerDiffusion[ch][stage]);
              const double y = delayed - .55 * returned;
              line.Push(returned + .55 * y);
              returned = y;
            }
            send = dry[ch] + returned;
          }
          if (granular || (pitch && mMode == 1)) send = channel.pitchFilter.Tick(send);
          channel.line[0].Push(send);
        }
      }
      // Stereo pan transfers the far channel to the near one, preserving
      // the folded sum. Only the returns move, never the feedback or dry.
      if (tape && right)
      {
        const auto& pan = mPan.Tick();
        const auto place = [](double& l, double& r, double position) {
          if (position == 0.) return;
          const double transfer = .01 * position * (position > 0. ? l : r);
          l -= transfer;
          r += transfer;
        };
        place(wet[0], wet[1], pan[0]);
        if (spring) place(mSpringInput[0][i], mSpringInput[1][i], pan[1]);
      }
      const double mix = v[4] * .01;
      const double output = mOutput(extra[1] * .05, [](double x) { return std::pow(10., x); });
      for (int ch = 0; ch < channels; ++ch)
      {
        double sample = wet[ch] * mModeGain;
        if (spring) sample += option(uEchoSpring) * .01 * mSpringInput[ch][i];
        (ch ? right[i] : left[i]) = mMix.Apply((dry[ch] + mix * (sample - dry[ch])) * output, dry[ch], mix, output);
      }
    }
  }

  // Test hook: whether the parallel spring still processes audio.
  bool SpringRunning() const { return mSpringIdle < mSpringDrain; }

private:
  struct Channel
  {
    std::array<expanded_delay::Line, 4> line;
    grid_oversampling::FIR<4, 32> tape;
    grid_oversampling::FIR<2, 32> bbd;
    expanded_delay::PitchLowPass pitchFilter;
    std::array<grid_fx::DelayLine, 4> diffuser;
    expanded_delay::PitchLowPass octaveFilter;
    std::array<double, 4> tapTone{}, tapBass{}, phaser{};
    double tone = 0., low = 0., dc = 0., inBand = 0., recordBand = 0., compress = 0., expand = 0.;
    double sweepIc1 = 0., sweepIc2 = 0., phaserFeedback = 0.;
  };
  const UtilityControls mSpringControls = [] {
    UtilityControls controls;
    controls.spring = {1.55, 0., 48., 100., 0.};
    controls.reverb[2] = 4700.;
    return controls;
  }();

  double Envelope(double x, double& state) const
  {
    const double peak = std::abs(x);
    return expanded_delay::LowPass(peak, state, peak > state ? mCompAttack : mCompRelease);
  }
  void ConfigureSweep()
  {
    for (int ch = 0; ch < 2; ++ch)
    {
      const double position = .5 + .5 * std::sin(2. * grid_fx::pi * (mPhase + ch * .17));
      const double frequency = 180. * std::exp2(5.2 * position);
      const double g = std::tan(grid_fx::pi * std::min(.4 * mRate, frequency) / mRate);
      mSweepG[ch] = g;
      mAllpass[ch] = (1. - g) / (1. + g);
    }
  }
  template<class Option>
  double FeedbackEffect(double x, Channel& c, int ch, double wave, Option option)
  {
    using namespace expanded_delay;
    const double depth = option(uEchoDepth) * .01;
    if (mMode == 3)
    {
      const double carrier = ch ? std::cos(2. * grid_fx::pi * mPhase) : wave;
      return x * Blend(1., carrier, depth);
    }
    if (mMode == 2) return x * (1. - depth * (.5 + .5 * (ch ? -wave : wave)));
    const double resonance = option(uEchoResonance) * .01;
    if (mMode == 0)
    {
      // Normalized TPT SVF bandpass: unity peak at every Q so feedback stays bounded.
      const double g = mSweepG[ch];
      const double k = 1. / (.7071067811865475 + 7.2928932188134525 * resonance);
      const double a1 = 1. / (1. + g * (g + k));
      const double a2 = g * a1, a3 = g * a2;
      const double v3 = x - c.sweepIc2;
      const double v1 = a1 * c.sweepIc1 + a2 * v3;
      const double v2 = c.sweepIc2 + a2 * c.sweepIc1 + a3 * v3;
      c.sweepIc1 = grid_fx::Flush(2. * v1 - c.sweepIc1);
      c.sweepIc2 = grid_fx::Flush(2. * v2 - c.sweepIc2);
      return Blend(x, k * v1, depth);
    }
    // 4-stage allpass phaser with soft-limited feedback; (1 - fb) normalization keeps
    // resonant peaks at unity while preserving full notch cancellation at every Resonance.
    const double fb = .75 * resonance;
    const double phaseIn = x + fb * c.phaserFeedback;
    double phase = phaseIn;
    const double a = mAllpass[ch];
    for (auto& state : c.phaser)
    {
      const double next = grid_fx::Flush(phase + a * state);
      phase = state - a * next;
      state = next;
    }
    c.phaserFeedback = std::tanh(phase);
    const double wet = .5 * (1. - fb) * (phaseIn + phase);
    return Blend(x, wet, depth);
  }
  template<class Option>
  Stereo Pattern(const Stereo& dry, double feedback, Option option, int channels)
  {
    using namespace expanded_delay;
    std::array<double, 4> gains{};
    double sum = 0., power = 0.;
    for (int tap = 0; tap < 4; ++tap)
    {
      gains[tap] = option(uTapLevel1 + tap) * .01;
      sum += gains[tap];
      power += gains[tap] * gains[tap];
    }
    const double normalization = 1. / std::sqrt(std::max(1., power));
    Stereo wet{};
    for (int ch = 0; ch < channels; ++ch)
    {
      auto& c = mChannel[ch];
      std::array<double, 4> loop{};
      double swell = 0.;
      for (int tap = 0; tap < 4; ++tap)
      {
        const double wobble = mMode == 3 ? mRate * .00018 * mDrumMotion * (tap + 1) : 0.;
        const double value = mTaps[tap].Read(c.line[tap], wobble);
        const double filtered = LowPass(value, c.tapTone[tap], mTone);
        const double sample = mMode == 3 ? Limit(1.5 * filtered, .55) / 1.5 : filtered;
        const double pan = channels == 2 ? option(uTapPan1 + tap) * .0001 * option(uEchoWidth) : 0.;
        wet[ch] += sample * gains[tap] * (1. - std::max(0., ch ? -pan : pan)) * normalization;
        loop[tap] = sample - LowPass(sample, c.tapBass[tap], mLowCut);
        swell += loop[tap] * gains[tap];
      }
      swell /= std::max(1., sum);
      // Orthogonal Householder scattering: -tap plus half of the sum.
      // In Swell and Drum the amplitude weights sum to at most one.
      const double halfSum = .5 * (loop[0] + loop[1] + loop[2] + loop[3]);
      for (int tap = 0; tap < 4; ++tap)
      {
        const double returned = mMode == 0 ? loop[3] : mMode == 2 ? halfSum - loop[tap] : swell;
        c.line[tap].Push(dry[ch] + feedback * Limit(returned));
      }
    }
    return wet;
  }

  // Granular Delay's Shimmer mode and its loop diffusion, in seconds per stage and channel.
  static constexpr int kGrainShimmer = 3;
  inline static constexpr double kShimmerDiffusion[2][4]{{.0047, .0073, .0113, .0171}, {.0053, .0079, .0107, .0163}};
  SlotEffect mEffect = SlotEffect::SpaceTapeEcho;
  std::array<Channel, 2> mChannel;
  SlotSpring mSpring;
  std::array<std::vector<double>, 2> mSpringInput;
  pitch_shift::Grains mPitch, mRightPitch;
  expanded_delay::Slices mSlices;
  grid_fx::SmoothControls<5> mControls;
  grid_fx::SmoothControls<uDigitalDelayVoice - uSpaceHeads + 1> mOptions;
  grid_fx::SmoothControls<2> mExtras, mPan;
  grid_fx::MixLaw mMix;
  grid_fx::DrainRamp mDrain;
  grid_fx::Memo mOutput;
  Stereo mSweepG{}, mAllpass{};
  double mRate = 48000., mModeGain = 1., mTone = 0., mLowCut = 0., mDC = 0.;
  std::array<expanded_delay::TapChange, 4> mTaps;
  double mCompAttack = 0., mCompRelease = 0., mRecordTone = 0.;
  expanded_delay::TapeTransport mTransport;
  double mPhase = 0.;
  double mPitchGain = 0., mRatio = 1., mDrumMotion = 0., mLayerGain = 1.;
  int mMode = -1, mCounter = 0, mPitchHold = 0, mLayerHold = 0;
  int64_t mSpringIdle = 0, mSpringDrain = 0;
};
