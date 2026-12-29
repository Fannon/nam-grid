#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include "SlotTimeEffects.h"
#include "dsp/reverb/ReverbPrimitives.h"

// Original high-quality grid effects. The algorithms are informed by the MIT
// Shimwash (shimmer reverb), Junologue Chorus (Juno BBD ensemble) and Ruminant
// (frequency-shifting delay) projects, but this is a rate-scaled, double
// precision implementation with NAM Grid's control smoothing and lifecycle.
// Reference revisions consulted (MIT at each revision; see ThirdPartyNotices.txt):
//   twinpowers/schwung-shimwash             a27d7a215d9cb112d27c5eeb34d31c9e3304087f
//   charlesvestal/schwung-junologue-chorus  0b1ecd9d09daad91b5726899bd5e4cfe3f97cf06
//   mestela/schwung-ruminant                d6cdedcc1febc426bb3a06eeca74b768198f446c
namespace grid_hq
{
inline double SoftLimit(double x)
{
  // Keep the released transfer at signal levels where its cubic is safe.
  if (!(std::abs(x) <= 1.e100)) return x > 0. ? 1. : (x < 0. ? -1. : 0.);
  const double x2 = x * x;
  return x * (27. + x2) / (27. + 9. * x2);
}
inline double Tri(double phase)
{ return phase < .5 ? phase * 2. : 2. - phase * 2.; }

// Vintage I+II: Juno-60 recordings measured at 9.75 Hz and 3.3-3.7 ms:
// https://github.com/pendragon-andyh/Juno60/blob/master/Chorus/README.md
// Sine-like fast LFO, with the second BBD no longer inverted:
// https://www.florian-anwander.de/roland_string_choruses/
// The pinned Junologue reference above instead blends I and II; retained as mode 1.
class JunoChorus
{
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mLine.Reset(static_cast<int>(mRate * .012) + 8);
    mControls.Reset(mRate);
    mPre = mPost[0] = mPost[1] = 0.;
    mPhase[0] = mPhase[1] = 0.;
    mVintagePhase = mVintageGain = 0.;
    mWidth.Reset(rate);
    mGainA = .70710678;
    mGainB = .70710678;
    mMixSmoothing = std::exp(-1. / (.02 * mRate));
    mFirst = true;
  }
  void Process(double* l, double* r, int n, const UtilityControls& c)
  {
    mControls.Target(c.juno, uJunoMode);
    mWidth.Target({c.extra.junoWidth}, uJunoWidth);
    const double gainCoefficient = std::exp(-1. / (.01 * mRate));
    // Smooth the equal-power gains themselves: sqrt of a smoothed mix rising from 0%
    // has an infinite initial slope, so the wet voice jumped in.
    const double mixTarget = std::clamp(c.juno[1], kEffectParameters[uJunoMix].minimum, kEffectParameters[uJunoMix].maximum) * .01;
    const double dryTarget = std::sqrt(std::max(0., 1. - mixTarget)), wetTarget = std::sqrt(mixTarget);
    // Mode is a discrete voice selector; its gains smooth over 10 ms below, so
    // rounding the raw control avoids sweeping through intermediate modes on jumps.
    const int mode = std::clamp(static_cast<int>(std::lround(c.juno[0])), 0, 3);
    constexpr double modeGains[4][2]{{1., 0.}, {.70710678, .70710678}, {0., 1.}, {0., 0.}};
    const double vintageTarget = mode == 3 ? 1. : 0.;
    for (int i = 0; i < n; ++i)
    {
      const auto& v = mControls.Tick();
      if (mFirst)
      {
        mVintageGain = vintageTarget;
        mGainA = modeGains[mode][0];
        mGainB = modeGains[mode][1];
        mDryGain = dryTarget;
        mWetGain = wetTarget;
        mFirst = false;
      }
      mGainA = modeGains[mode][0] + gainCoefficient * (mGainA - modeGains[mode][0]);
      mGainB = modeGains[mode][1] + gainCoefficient * (mGainB - modeGains[mode][1]);
      mVintageGain = vintageTarget + gainCoefficient * (mVintageGain - vintageTarget);
      if (std::abs(mVintageGain - vintageTarget) < 1.e-12) mVintageGain = vintageTarget;
      const double brightness = v[2] * .01;
      const double preCutoff = std::min(.45 * mRate, 2000. + brightness * brightness * 18000.);
      const double postCutoff = std::min(.45 * mRate, 6000. + brightness * brightness * 14000.);
      const double preCoefficient =
        mPreCoefficient(-2. * grid_fx::pi * preCutoff / mRate, [](double x) { return std::exp(x); });
      const double postCoefficient =
        mPostCoefficient(-2. * grid_fx::pi * postCutoff / mRate, [](double x) { return std::exp(x); });
      const double dryL = l[i], dryR = r ? r[i] : dryL;
      const double mono = SoftLimit(.5 * (dryL + dryR));
      mPre = grid_fx::Flush(mono + preCoefficient * (mPre - mono));
      mLine.Push(mPre);
      mPhase[0] += .513 / mRate;
      mPhase[1] += .863 / mRate;
      if (mPhase[0] >= 1.)
        mPhase[0] -= 1.;
      if (mPhase[1] >= 1.)
        mPhase[1] -= 1.;
      constexpr double minimum = .00166, range = .00369;
      const double tap1L = mLine.ReadSmooth(mRate * (minimum + range * Tri(mPhase[0])));
      const double tap1R = mLine.ReadSmooth(mRate * (minimum + range * (1. - Tri(mPhase[0]))));
      const double tap2L = mLine.ReadSmooth(mRate * (minimum + range * Tri(mPhase[1])));
      const double tap2R = mLine.ReadSmooth(mRate * (minimum + range * (1. - Tri(mPhase[1]))));
      double wetL = tap1L * mGainA + tap2L * mGainB;
      double wetR = tap1R * mGainA + tap2R * mGainB;
      // Crossfade a separate tap; changing mode never jumps a running delay.
      // Skip the extra oscillator/read entirely for rigs using the original modes.
      if (mVintageGain != 0.)
      {
        mVintagePhase += 9.75 / mRate;
        if (mVintagePhase >= 1.) mVintagePhase -= 1.;
        const double delay = .0035 + .0002 * std::sin(2. * grid_fx::pi * mVintagePhase);
        const double vintage = mLine.ReadSmooth(mRate * delay) * mVintageGain;
        wetL += vintage;
        wetR += vintage;
      }
      mPost[0] = grid_fx::Flush(wetL + postCoefficient * (mPost[0] - wetL));
      mPost[1] = grid_fx::Flush(wetR + postCoefficient * (mPost[1] - wetR));
      wetL = mPost[0];
      wetR = mPost[1];
      const double width = mWidth.Tick()[0] * .01;
      if (width != 1.)
      {
        const double mid = .5 * (wetL + wetR), side = .5 * (wetL - wetR) * width;
        wetL = mid + side; wetR = mid - side;
      }
      // Snap the last rounding step so Mix 0% stays exactly dry after automation.
      const auto approach = [&](double gain, double target) {
        const double next = target + mMixSmoothing * (gain - target);
        return std::abs(next - target) < 1.e-12 ? target : next;
      };
      mDryGain = approach(mDryGain, dryTarget);
      mWetGain = approach(mWetGain, wetTarget);
      l[i] = dryL * mDryGain + wetL * mWetGain;
      if (r)
        r[i] = dryR * mDryGain + wetR * mWetGain;
    }
  }

private:
  grid_fx::DelayLine mLine;
  grid_fx::SmoothControls<3> mControls;
  grid_fx::SmoothControls<1> mWidth;
  grid_fx::Memo mPreCoefficient, mPostCoefficient;
  double mRate = 48000., mPre = 0., mPost[2]{}, mPhase[2]{}, mGainA = 1., mGainB = 0.;
  double mDryGain = .70710678, mWetGain = .70710678, mMixSmoothing = 0.;
  double mVintagePhase = 0., mVintageGain = 0.;
  bool mFirst = true;
};

// Four overlapping read grains under sin^2 windows a quarter apart. Grains that
// keep a fixed spacing cancel tones whose phase difference between grains is
// half a cycle (220 Hz at 25 ms), so each grain restarts at a random extra
// delay. The grains then sum incoherently: sin^2 power over four phases is a
// constant 1.5, so the output keeps unity power without flutter at the grain
// rate, and a power guard keeps it from exceeding the input. Each channel keeps
// its own ratio, grain phase, offsets and power estimate.
class PitchShifter
{
public:
  static constexpr int kGrains = 4;
  void Reset(double rate, double windowSeconds = .1, double rightOffset = .125, double jitterSeconds = .02)
  {
    mRate = std::max(1., rate);
    mWindow = std::max(64, static_cast<int>(mRate * windowSeconds));
    mJitter = std::max(0., mRate * jitterSeconds);
    mPowerDelay = GrainLine::FractionalTap(.5 * (mWindow + mJitter));
    for (auto& line : mLine)
      line.Reset(mWindow + static_cast<int>(mJitter) + 8);
    mPhase[0] = 0.;
    mPhase[1] = rightOffset - std::floor(rightOffset);
    mRatio = {1., 1.};
    mSeed = {0x2545f491u, 0x9e3779b9u};
    for (int ch = 0; ch < 2; ++ch)
      for (int g = 0; g < kGrains; ++g)
      {
        mOffset[ch][g] = Random(ch) * mJitter;
        mLast[ch][g] = GrainPhase(ch, g);
      }
    mSmoothing = std::exp(-1. / (.01 * mRate));
    mPowerSmoothing = std::exp(-1. / (.05 * mRate));
    mInPower = mOutPower = {};
    mGain = {kIncoherent, kIncoherent};
    mGainCounter = {};
    mGrainWindow = {};
    for (int ch = 0; ch < 2; ++ch) mGrainWindow[ch].Anchor(mPhase[ch]);
  }
  // Moves both channels' grain phases by `offset` of a window, for several shifters side by side.
  void Stagger(double offset)
  {
    for (int ch = 0; ch < 2; ++ch)
    {
      mPhase[ch] += offset;
      mPhase[ch] -= std::floor(mPhase[ch]);
      mGrainWindow[ch].Anchor(mPhase[ch]);
      for (int g = 0; g < kGrains; ++g) mLast[ch][g] = GrainPhase(ch, g);
    }
  }
  // Records input without producing output, so a muted shifter keeps a current history.
  void Feed(double input, int channel) { mLine[channel != 0 ? 1 : 0].Push(input); }
  double ProcessSample(double input, int channel, double semitones)
  {
    const int ch = channel != 0 ? 1 : 0;
    const double target = mTarget[ch](semitones / 12., [](double x) { return std::exp2(x); });
    // Each channel advances once per sample, including stereo Shimmer's two calls.
    double& ratio = mRatio[ch];
    ratio = target + mSmoothing * (ratio - target);
    mLine[ch].Push(input);
    if (std::abs(ratio - 1.) < 1.e-5)
      return input;
    const double movement = (1. - ratio) / mWindow;
    auto& phase = mPhase[ch];
    phase += movement;
    const bool wrapped = phase < 0. || phase >= 1.;
    if (wrapped) phase -= std::floor(phase);
    auto& grainWindow = mGrainWindow[ch];
    grainWindow.Advance(phase, movement, wrapped);
    // The four sin^2 windows share one sine/cosine pair. Rotating that pair
    // saves a trigonometric evaluation on each settled sample.
    const double s = grainWindow.sine, c = grainWindow.cosine;
    const std::array<double, kGrains> window{s * s, .5 * (s + c) * (s + c), c * c, .5 * (c - s) * (c - s)};
    double sum = 0.;
    for (int g = 0; g < kGrains; ++g)
    {
      const double phase = GrainPhase(ch, g);
      // A wrap moves the read across the whole window, where the window is silent.
      if (std::abs(phase - mLast[ch][g]) > .5) mOffset[ch][g] = Random(ch) * mJitter;
      mLast[ch][g] = phase;
      const double delay = std::max(1., phase * mWindow + mOffset[ch][g]);
      sum += window[g] * (delay < 2. ? mLine[ch].ReadInRange(delay) : mLine[ch].ReadCubicInRange(delay));
    }
    // Grains that happen to read coherent audio sum louder, by up to 1.63x. Inside
    // a feedback loop that would grow, so the output power follows the input
    // power over a few grains and never exceeds it.
    // Compare with the input the grains read on average, half a window plus half the jitter ago.
    const double read = mLine[ch].ReadInRange(mPowerDelay);
    mInPower[ch] = grid_fx::Flush(read * read + mPowerSmoothing * (mInPower[ch] - read * read));
    mOutPower[ch] = grid_fx::Flush(sum * sum + mPowerSmoothing * (mOutPower[ch] - sum * sum));
    // The estimates follow power over 50 ms; refreshing the gain every 16 samples is enough.
    if ((++mGainCounter[ch] & 15) == 0)
      mGain[ch] = mOutPower[ch] > 1.e-30 ? std::min(kIncoherent, std::sqrt(mInPower[ch] / mOutPower[ch])) : kIncoherent;
    return sum * mGain[ch];
  }

private:
  struct GrainWindow
  {
    double sine = 0., cosine = 1.;
    double step = 0., stepSine = 0., stepCosine = 1.;
    unsigned rotations = 0;

    void Anchor(double phase)
    {
      const double angle = grid_fx::pi * phase;
      sine = std::sin(angle);
      cosine = std::cos(angle);
      rotations = 0;
    }

    void Advance(double phase, double movement, bool wrapped)
    {
      if (wrapped || rotations == 255)
      {
        Anchor(phase);
        return;
      }
      if (movement != step)
      {
        step = movement;
        const double angle = grid_fx::pi * step;
        const double squared = angle * angle;
        if (squared <= .0001)
        {
          // At |angle| <= .01 the omitted terms are below 2e-18 for sine
          // and 3e-21 for cosine. Re-anchoring bounds accumulated rounding.
          stepSine = angle * (1. + squared * (-1. / 6. + squared / 120.));
          stepCosine = 1. + squared * (-.5 + squared * (1. / 24. - squared / 720.));
        }
        else
        {
          stepSine = std::sin(angle);
          stepCosine = std::cos(angle);
        }
      }
      const double nextSine = sine * stepCosine + cosine * stepSine;
      cosine = cosine * stepCosine - sine * stepSine;
      sine = nextSine;
      ++rotations;
    }
  };

  double GrainPhase(int ch, int g) const
  {
    const double phase = mPhase[ch] + g * (1. / kGrains);
    return phase >= 1. ? phase - 1. : phase;
  }
  double Random(int ch)
  {
    auto& seed = mSeed[ch];
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return (seed >> 8) * (1. / 16777216.);
  }
  using GrainLine = grid_fx::BasicDelayLine<double, true>;
  std::array<GrainLine, 2> mLine;
  GrainLine::FractionalTap mPowerDelay;
  std::array<grid_fx::Memo, 2> mTarget;
  double mRate = 48000., mSmoothing = 0., mJitter = 0., mPhase[2]{};
  std::array<std::array<double, kGrains>, 2> mOffset{}, mLast{};
  // 1/sqrt(1.5): unity power for incoherent grains.
  static constexpr double kIncoherent = .816496580927726;
  std::array<double, 2> mRatio{1., 1.}, mInPower{}, mOutPower{}, mGain{kIncoherent, kIncoherent};
  std::array<GrainWindow, 2> mGrainWindow{};
  std::array<uint32_t, 2> mGainCounter{};
  double mPowerSmoothing = 0.;
  std::array<uint32_t, 2> mSeed{0x2545f491u, 0x9e3779b9u};
  int mWindow = 4800;
};

// Shimmer reverb: two decorrelated eight-line tanks. In each tank, Amount
// crossfades the recirculation of four lines between their own signal and a
// pitch-shifted copy, so every pass moves part of the tail by Pitch while the
// loop gain never exceeds the Decay gain: layers climb for as long as the tail
// lasts and the tank stays stable at any Pitch. The shifted lines are band-
// limited before shifting up. This follows the principle of a pitch shifter
// inside the reverb feedback, as in classic studio shimmer designs.
class Shimmer
{
public:
  // Share of each shifted line's recirculation that is pitch-shifted, for
  // Amount 0-1. Exposed for the display.
  static double ShiftShare(double amount) { return kMaxShare * std::clamp(amount, 0., 1.); }
  static double DiffusionScale(double percent)
  {
    const double bloom = std::clamp(percent * .01, 0., 1.);
    return 1. + (kMaxDiffusionScale - 1.) * bloom * bloom;
  }
  // Time constant of the swell on the tank input, in seconds; zero at Bloom 0. The
  // two-pole rise reaches 90% after about 3.9 time constants (1.4 s at 100%).
  static double SwellSeconds(double percent)
  {
    const double bloom = std::clamp(percent * .01, 0., 1.);
    return kMaxSwell * bloom * bloom;
  }
  // Swell gain t seconds after a pick from silence: the display's onset shape.
  static double SwellGain(double percent, double t)
  {
    const double tau = SwellSeconds(percent);
    if (tau <= 0.) return 1.;
    const double x = std::max(0., t) / tau;
    return 1. - (1. + x) * std::exp(-x);
  }
  void Reset(double rate)
  {
    mMixLaw.Reset(rate);
    mRate = std::max(1., rate);
    mControls.Reset(mRate);
    mTank[0].Reset(mRate, 1., 0.);
    mTank[1].Reset(mRate, 1.037, .5);
    for (int ch = 0; ch < 2; ++ch)
      mInputLow[ch] = 0.;
    mFreeze = 0.;
    mCounter = 0;
    mShare = mShareTarget = 0.;
    mShareSmoothing = std::exp(-1. / (.02 * mRate));
    mDrain.Reset(mRate);
    mPeak = 0.; mSwell = {}; mSwellTau = -1.; mDensity = -1.;
    mPeakRelease = std::exp(-1. / (.05 * mRate));
    mTauSmoothing = std::exp(-32. / (.02 * mRate));
    mRise = 1.; mMakeup = 1.;
    mLastDecay = mLastDamp = mLastFreeze = mLastSetDensity = mLastSetTau = -1.;
    mLastPitch = std::numeric_limits<double>::quiet_NaN();
    mAntiAlias = {};
  }
  void Process(double* l, double* r, int n, const UtilityControls& c, bool draining = false)
  {
    mControls.Target(c.shimmer, uShimmerMix);
    // Stretch only the input diffusers. The feedback tank keeps its calibrated
    // decay and the dry path remains immediate. MovingDelay crossfades automation.
    const double diffusionScale = DiffusionScale(c.shimmerBloom);
    // Bloom also swells the tank input after each pick, as on swell reverbs: two
    // cascaded followers rise slowly toward the input's peak level but fall with it
    // at once, so their ratio to the peak fades a new note into the reverb and stays
    // at 1 while notes sustain or decay. Spreading the diffusers further instead
    // turned the swell into separate, audible repeats.
    const double tauTarget = SwellSeconds(c.shimmerBloom);
    const double densityTarget = std::clamp(c.shimmerDensity * .01, 0., 1.);
    if (mDensity < 0.) mDensity = densityTarget;
    if (mSwellTau < 0.) mSwellTau = tauTarget; // Reset starts at the setting; the first sample's control block sets the swell coefficients.
    const double freezeTarget = (!draining && c.shimmer[6] >= .5) ? 1. : 0.;
    const double coefficient = std::exp(-2. * grid_fx::pi * 100. / mRate);
    for (int i = 0; i < n; ++i)
    {
      mMixLaw.Tick(c.constantDry);
      const auto& v = mControls.Tick();
      mFreeze += std::clamp(freezeTarget - mFreeze, -1. / (.01 * mRate), 1. / (.01 * mRate));
      if (mCounter++ % 32 == 0)
      {
        const double live = 1. - mFreeze;
        if (v[3] != mLastPitch)
        {
          // Shifting up moves content above Nyquist: band-limit the shifted lines first.
          const double ratio = std::exp2(std::max(0., v[3]) / 12.);
          const double g = std::tan(grid_fx::pi * std::min(16000., .42 * mRate / ratio) / mRate);
          mAntiAlias.pole = g / (1. + g);
          // The two broad poles voice the octave layers. Above an octave,
          // blend in an additional two-pole filter as harmonics approach the
          // input limit for upshifting without folding.
          const double weight = std::clamp((v[3] - 12.) / 5., 0., 1.);
          if (weight == 0. && mAntiAlias.weight > 0.)
            for (auto& tank : mTank) tank.aliasExtra = {};
          mAntiAlias.weight = weight;
          if (weight > 0.)
          {
            const double extra = std::tan(grid_fx::pi * std::min(16000., .30 * mRate / ratio) / mRate);
            mAntiAlias.g = extra;
            mAntiAlias.a = 1. / (1. + extra * (extra + 1.4142135623730951));
          }
        }
        const bool decayDirty = v[1] != mLastDecay || mFreeze != mLastFreeze;
        const bool dampDirty = v[2] != mLastDamp || mFreeze != mLastFreeze;
        for (int ch = 0; ch < 2; ++ch)
        {
          auto& tank = mTank[ch];
          if (decayDirty)
          {
            for (int j = 0; j < 8; ++j)
            {
              const double normal = std::pow(10., -3. * tank.length[j] / std::max(.25, v[1]));
              tank.feedback[j] = std::min(.9995, normal + mFreeze * (.9995 - normal));
              // Damping shelves the treble relative to Decay, as in Hall and Room: above
              // it the tail decays at kHighDecayRatio of Decay, at any Decay. A fixed
              // low-pass per pass instead capped long tails, most of all in the mids.
              tank.highRatio[j] = std::pow(tank.feedback[j], 1. / kHighDecayRatio - 1.);
              tank.lowRatio[j] = 1. - tank.highRatio[j];
            }
          }
          if (dampDirty)
          {
            tank.damping = std::exp(-2. * grid_fx::pi * std::min(.45 * mRate, v[2] + mFreeze * (12000. - v[2])) / mRate);
            // Each pitched pass is darkened below Damping, so higher layers taper off
            // instead of piling up into a glassy top, as in classic studio shimmers.
            const double shiftCorner = std::clamp(.3 * (v[2] + mFreeze * (12000. - v[2])), 800., 6000.);
            tank.shiftPole = std::exp(-2. * grid_fx::pi * shiftCorner / mRate);
          }
          tank.modDepth = v[5] * .01 * .000625 * mRate;
          tank.live = live;
        }
        mLastPitch = v[3]; mLastDecay = v[1]; mLastDamp = v[2]; mLastFreeze = mFreeze;
        mDensity = densityTarget + mTauSmoothing * (mDensity - densityTarget);
        if (std::abs(mDensity - densityTarget) < 1.e-6) mDensity = densityTarget;
        if (mDensity != mLastSetDensity)
        {
          mLastSetDensity = mDensity;
          const double angle = kQuarterPi * DensityMix(mDensity);
          const double mixC = std::cos(angle), mixS = std::sin(angle);
          const double diffusion = .6 * (.25 + .75 * mDensity);
          const bool fullMix = mDensity >= 1.;
          for (auto& tank : mTank)
          {
            tank.fullMix = fullMix;
            tank.diffusion = diffusion;
            tank.mixC = mixC;
            tank.mixS = mixS;
          }
        }
        // Freeze holds the tail without adding new pitch layers.
        mShareTarget = ShiftShare(v[4] * .01) * live;
        mSwellTau = tauTarget + mTauSmoothing * (mSwellTau - tauTarget);
        if (tauTarget == 0. && mSwellTau < 1.e-6) mSwellTau = 0.;
        if (mSwellTau > 0. && mSwellTau != mLastSetTau)
        {
          mLastSetTau = mSwellTau;
          mRise = 1. - std::exp(-1. / (mSwellTau * mRate));
          // The swell holds back each note's attack, where a guitar note has most of
          // its energy; this makeup leaves a picked note about 4 dB below and a
          // sustained one about 2 dB above Bloom 0.
          mMakeup = std::pow(1. + mSwellTau / .02, .3);
        }
      }
      mCounter %= 32;
      mShare = mShareTarget + mShareSmoothing * (mShare - mShareTarget);
      const double dryL = l[i], dryR = r ? r[i] : dryL;
      // Draining ramps both pitched share and tank feedback to zero so bypassed tanks clear quickly.
      const double drain = mDrain.Tick(draining);
      const double share = mShare * drain;
      mInputLow[0] = grid_fx::Flush(dryL + coefficient * (mInputLow[0] - dryL));
      mInputLow[1] = grid_fx::Flush(dryR + coefficient * (mInputLow[1] - dryR));
      double inputL = (.75 * (dryL - mInputLow[0]) + .25 * (dryR - mInputLow[1])) * (1. - mFreeze);
      double inputR = (.25 * (dryL - mInputLow[0]) + .75 * (dryR - mInputLow[1])) * (1. - mFreeze);
      mPeak = grid_fx::Flush(std::max(std::max(std::abs(dryL), std::abs(dryR)), mPeak * mPeakRelease));
      if (mSwellTau > 0.)
      {
        mSwell[0] = mPeak > mSwell[0] ? mSwell[0] + mRise * (mPeak - mSwell[0]) : mPeak;
        mSwell[1] = mSwell[0] > mSwell[1] ? mSwell[1] + mRise * (mSwell[0] - mSwell[1]) : mSwell[0];
        const double gain = mMakeup * (mPeak > 1.e-12 ? mSwell[1] / mPeak : 1.);
        inputL *= gain;
        inputR *= gain;
      }
      else // Open, so raising Bloom during a note does not cut the tank input.
        mSwell = {mPeak, mPeak};
      const double wetL = kOutput * mTank[0].Process(inputL, share, v[3], diffusionScale, mAntiAlias, drain);
      const double mix = v[0] * .01;
      l[i] = mMixLaw.Apply(dryL + mix * (wetL - dryL), dryL, mix, 1.);
      if (r)
      {
        const double wetR = kOutput * mTank[1].Process(inputR, share, v[3], diffusionScale, mAntiAlias, drain);
        r[i] = mMixLaw.Apply(dryR + mix * (wetR - dryR), dryR, mix, 1.);
      }
    }
  }

private:
  // Output scaling puts the wet level about 3 dB above Room and Hall, so a moderate Mix
  // gives a clear shimmer. Matching a studio shimmer's level (+6 dB) was too much wet.
  static constexpr double kOutput = 2.55, kMaxShare = .5;
  // Bloom stretches the input diffusers at most this far: their longest stage stays
  // short enough to blur into the tail rather than repeat.
  static constexpr double kMaxDiffusionScale = 4.;
  static constexpr double kMaxSwell = .35, kQuarterPi = .7853981633974483;
  // Share of the full Hadamard rotation at a Density of 0-1. Echo density changes
  // mostly near no mixing, so the square spreads it over the knob.
  static double DensityMix(double density) { const double d = std::clamp(density, 0., 1.); return d * d; }
  // Treble above Damping decays at this share of Decay (the Hall and Room ratio).
  static constexpr double kHighDecayRatio = .35;
  grid_fx::MixLaw mMixLaw;
  struct AntiAlias
  {
    double pole = 0., weight = 0., g = 0., a = 0.;
  };
  AntiAlias mAntiAlias;
  struct Tank
  {
    static constexpr std::array<int, 4> kShifted{0, 3, 5, 6};
    std::array<grid_fx::BasicDelayLine<double, true>, 8> line;
    std::array<grid_reverb::Allpass, 4> diffuser;
    std::array<double, 8> length{}, lengthSamples{}, damp{}, feedback{}, highRatio{}, lowRatio{}, loopLow{};
    std::array<double, 8> lfoCos{}, lfoSin{}, stepCos{}, stepSin{};
    std::array<double, 4> shiftLow{};
    // Loop DC blocker, and the one-pole that darkens every pitched pass.
    double dcCut = 0., shiftPole = 0.;
    std::array<double, 4> diffuserSamples{};
    std::array<PitchShifter, 2> shifter;
    std::array<std::array<double, 2>, 4> alias{}, aliasExtra{}, crossPower{};
    std::array<double, 4> crossGain{1., 1., 1., 1.}, crossGainTarget{1., 1., 1., 1.};
    uint32_t counter = 0;
    double damping = 0., modDepth = 0., live = 1., powerSmoothing = 0., crossSmooth = 0., mRate = 48000.;
    // Density: input diffuser coefficient and the butterfly rotation (cos, sin).
    double diffusion = .6, mixC = .7071067811865476, mixS = .7071067811865476;
    bool fullMix = true;
    void Reset(double rate, double scale, double grainOffset)
    {
      mRate = std::max(1., rate);
      constexpr std::array<double, 8> base{.0297, .0371, .0411, .0437, .0531, .0617, .0719, .0797};
      constexpr std::array<double, 4> diffusion{.0043, .0067, .0091, .0137};
      for (int j = 0; j < 8; ++j)
      {
        length[j] = base[j] * scale;
        lengthSamples[j] = mRate * length[j];
        line[j].Reset(static_cast<int>(mRate * (.09 * scale + .002)) + 8);
        damp[j] = 0.;
        const double stepAngle = 2. * grid_fx::pi * (.13 + .043 * j) / mRate;
        stepCos[j] = std::cos(stepAngle);
        stepSin[j] = std::sin(stepAngle);
        const double initAngle = 2. * grid_fx::pi * (j * .137);
        lfoCos[j] = std::cos(initAngle);
        lfoSin[j] = std::sin(initAngle);
      }
      for (int j = 0; j < 4; ++j)
      {
        const double seconds = diffusion[j] * scale;
        diffuserSamples[j] = mRate * seconds;
        diffuser[j].Reset(mRate, seconds * kMaxDiffusionScale);
      }
      // Staggered grain phases decorrelate the four shifted lines.
      shifter[0].Reset(mRate, .1, .5, .02);
      shifter[1].Reset(mRate, .1, .5, .02);
      shifter[0].Stagger(grainOffset + .125);
      shifter[1].Stagger(grainOffset + .375);
      alias = aliasExtra = {};
      loopLow = {};
      shiftLow = {};
      dcCut = 1. - std::exp(-2. * grid_fx::pi * 5. / mRate);
      crossPower = {};
      crossGain = {1., 1., 1., 1.};
      crossGainTarget = {1., 1., 1., 1.};
      counter = 0;
      powerSmoothing = std::exp(-1. / (.05 * mRate));
      crossSmooth = 1. - std::exp(-1. / (.005 * mRate));
    }
    double Process(double input, double share, double semitones, double diffusionScale,
                   const AntiAlias& antiAlias, double drain)
    {
      for (int j = 0; j < 4; ++j)
        input = diffuser[j].Tick(input, diffuserSamples[j] * diffusionScale, diffusion);
      std::array<double, 8> taps{};
      double wet = 0.;
      const bool modulate = modDepth != 0.;
      const bool renorm = modulate && ((counter & 4095) == 0);
      for (int j = 0; j < 8; ++j)
      {
        double motion = 0.;
        if (modulate)
        {
          const double nc = lfoCos[j] * stepCos[j] - lfoSin[j] * stepSin[j];
          const double ns = lfoSin[j] * stepCos[j] + lfoCos[j] * stepSin[j];
          lfoCos[j] = nc;
          lfoSin[j] = ns;
          if (renorm)
          {
            const double inv = .5 * (3. - (lfoCos[j] * lfoCos[j] + lfoSin[j] * lfoSin[j]));
            lfoCos[j] *= inv;
            lfoSin[j] *= inv;
          }
          motion = modDepth * lfoSin[j];
        }
        const double delay = lengthSamples[j] + motion;
        const double tap = delay >= 2. ? line[j].ReadCubicInRange(delay) : line[j].Read(delay);
        damp[j] = grid_fx::Flush(tap + damping * (damp[j] - tap));
        const double shelved = highRatio[j] * tap + lowRatio[j] * damp[j];
        // The grains add a little DC on every pitched pass; without a blocker in the
        // loop it built up to a fifth of the tail's level. 5 Hz keeps low notes' decay.
        loopLow[j] = grid_fx::Flush(loopLow[j] + dcCut * (shelved - loopLow[j]));
        taps[j] = (shelved - loopLow[j]) * feedback[j] * drain;
        wet += (j % 2 ? -1. : 1.) * tap * .125;
      }
      // The shifters keep their history at zero share, so Amount changes glide in.
      const double pitch = semitones * live;
      // At high Amount, bring the shifted lines forward in the wet output.
      // Density still determines how the tank recirculates and blends its echoes.
      const double pitchBlend = .65 * std::clamp((share - .2) / .3, 0., 1.)
                                * std::min(1., std::abs(pitch) / 7.);
      double pitchedWet = 0.;
      const double detuneScale = pitch == 0. ? 0. : std::min(1., std::abs(pitch) / 12.);
      ++counter;
      const bool updateCrossGain = share >= 1.e-6 && (counter & 15) == 0;
      const double cap = updateCrossGain ? 1. / std::sqrt((1. - share) * (1. - share) + share * share) : 1.;
      for (int k = 0; k < 4; ++k)
      {
        double x = taps[kShifted[k]];
        for (auto& state : alias[k])
        {
          const double low = state + antiAlias.pole * (x - state);
          state = grid_fx::Flush(low + antiAlias.pole * (x - state));
          x = low;
        }
        if (antiAlias.weight > 0.)
        {
          // A trapezoidal Butterworth section keeps its integrator states
          // continuous when the cutoff follows the pitch glide.
          auto& [first, second] = aliasExtra[k];
          const double band = antiAlias.a * (first + antiAlias.g * (x - second));
          const double low = second + antiAlias.g * band;
          first = grid_fx::Flush(2. * band - first);
          second = grid_fx::Flush(2. * low - second);
          x += antiAlias.weight * (low - x);
        }
        if (share < 1.e-6)
        {
          shifter[k / 2].Feed(x, k % 2);
          shiftLow[k] = grid_fx::Flush(shiftPole * shiftLow[k]);
          continue;
        }
        const double dry = taps[kShifted[k]];
        // The four shifted lines spread 5 cents either side of the interval, so the
        // layers chorus slightly while staying in tune. A flat 20-50 cent voicing, as
        // measured on a studio shimmer, sounded out of tune. Smaller intervals spread
        // proportionally less; lines summed with opposite signs differ least, so the
        // first octave still comes through early.
        static constexpr double kDetune[4]{-.05, -.03, .03, .05};
        const double detuned = pitch + kDetune[k] * detuneScale;
        const double raw = shifter[k / 2].ProcessSample(x, k % 2, detuned);
        shiftLow[k] = grid_fx::Flush(raw + shiftPole * (shiftLow[k] - raw));
        const double shifted = shiftLow[k];
        if (pitchBlend > 0.) pitchedWet += (k % 2 ? -.25 : .25) * shifted;
        // A linear crossfade of two unrelated signals loses up to 3 dB per pass, which
        // would shorten the tail as Amount rises. Restore the line's power, but never
        // beyond it, so the shifted lines still decay at the Decay rate.
        const double y = dry + share * (shifted - dry);
        auto& power = crossPower[k];
        power[0] = grid_fx::Flush(dry * dry + powerSmoothing * (power[0] - dry * dry));
        power[1] = grid_fx::Flush(y * y + powerSmoothing * (power[1] - y * y));
        if (updateCrossGain)
          crossGainTarget[k] = power[1] > 1.e-30 ? std::min(cap, std::sqrt(power[0] / power[1])) : 1.;
        crossGain[k] += crossSmooth * (crossGainTarget[k] - crossGain[k]);
        taps[kShifted[k]] = y * crossGain[k];
      }
      if (fullMix)
      {
        for (int span = 1; span < 8; span *= 2)
          for (int base = 0; base < 8; base += span * 2)
            for (int j = 0; j < span; ++j)
            {
              const double a = taps[base + j], b = taps[base + j + span];
              taps[base + j] = a + b;
              taps[base + j + span] = a - b;
            }
        for (int j = 0; j < 8; ++j)
          line[j].Push(taps[j] * .3535533905932738 + input * (j % 3 == 0 ? -.2 : .2));
      }
      else
      {
        // Lower Density turns each butterfly from the Hadamard mix toward no mixing.
        // Every stage stays orthonormal, so the tank keeps its decay; a shifted line
        // keeps more of its own recirculation and climbs in clear steps.
        for (int span = 1; span < 8; span *= 2)
          for (int base = 0; base < 8; base += span * 2)
            for (int j = 0; j < span; ++j)
            {
              const double a = taps[base + j], b = taps[base + j + span];
              // The first stage pairs every shifted line with an unshifted one and stays
              // fully mixed, so the cascade keeps being fed; the wider stages fade out.
              const double cs = span == 1 ? .7071067811865476 : mixC, sn = span == 1 ? .7071067811865476 : mixS;
              taps[base + j] = cs * a + sn * b;
              taps[base + j + span] = sn * a - cs * b;
            }
        for (int j = 0; j < 8; ++j)
          line[j].Push(taps[j] + input * (j % 3 == 0 ? -.2 : .2));
      }
      if (pitchBlend > 0.) wet += pitchBlend * (pitchedWet - wet);
      return wet * 1.8;
    }
  };
  Tank mTank[2];
  grid_fx::SmoothControls<7> mControls;
  grid_fx::DrainRamp mDrain;
  double mRate = 48000., mInputLow[2]{}, mFreeze = 0., mShare = 0., mShareTarget = 0., mShareSmoothing = 0.;
  double mPeak = 0., mPeakRelease = 0., mSwellTau = -1., mTauSmoothing = 0., mRise = 1., mMakeup = 1., mDensity = -1.;
  double mLastDecay = -1., mLastDamp = -1., mLastPitch = std::numeric_limits<double>::quiet_NaN();
  double mLastFreeze = -1., mLastSetDensity = -1., mLastSetTau = -1.;
  std::array<double, 2> mSwell{};
  int mCounter = 0;
};

// Analytic-signal pair from two chains of second-order allpass sections, using
// Olli Niemitalo's published polyphase IIR Hilbert transformer coefficients
// (https://yehar.com/blog/?p=368). The quadrature output lags the in-phase output
// by 90 degrees within about 0.7 degrees from 30 Hz to 20 kHz at 44.1/48 kHz.
// Above 48 kHz, warp the allpasses and the unit-delay branch together to retain
// low-frequency image rejection. Every branch still has unity magnitude.

class HilbertPair
{
public:
  void Reset(double rate)
  {
    mInPhase = {}; mQuadrature = {}; mDelayed = 0.;
    mWarp = rate > 48000. ? (rate - 48000.) / (rate + 48000.) : 0.;
    mInPhaseCoefficients = Warp(inPhaseCoefficients, mWarp);
    mQuadratureCoefficients = Warp(quadratureCoefficients, mWarp);
  }
  // Returns {in-phase, quadrature}.
  std::array<double, 2> Process(double x)
  {
    if (mWarp == 0.)
    {
      const double quadrature = mDelayed;
      mDelayed = Chain<false>(mQuadrature, mQuadratureCoefficients, x);
      return {Chain<false>(mInPhase, mInPhaseCoefficients, x), quadrature};
    }
    const double current = Chain<true>(mQuadrature, mQuadratureCoefficients, x);
    const double quadrature = mDelayed - mWarp * current;
    mDelayed = grid_fx::Flush(current + mWarp * quadrature);
    return {Chain<true>(mInPhase, mInPhaseCoefficients, x), quadrature};
  }

private:
  struct Section { double x1 = 0., x2 = 0., y1 = 0., y2 = 0.; };
  using Sections = std::array<Section, 4>;
  static constexpr std::array<double, 4> inPhaseCoefficients{.4021921162426, .8561710882420, .9722909545651,
                                                             .9952884791278};
  static constexpr std::array<double, 4> quadratureCoefficients{.6923878, .9360654322959, .9882295226860,
                                                                .9987488452737};
  struct Coefficients { double b0 = 0., b1 = 0.; };
  using CoefficientSet = std::array<Coefficients, 4>;
  static CoefficientSet Warp(const std::array<double, 4>& original, double warp)
  {
    // Replace each unit delay by (z^-1 - warp) / (1 - warp*z^-1).
    // For the resulting second-order allpass, b2 = -1 and a0 = 1,
    // a1 = -b1 and a2 = -b0.
    CoefficientSet result{};
    const double squared = warp * warp;
    for (size_t j = 0; j < original.size(); ++j)
    {
      const double c = original[j] * original[j];
      const double divisor = 1. - c * squared;
      result[j] = {(c - squared) / divisor, 2. * warp * (1. - c) / divisor};
    }
    return result;
  }
  template <bool Warped>
  static double Chain(Sections& sections, const CoefficientSet& coefficients, double x)
  {
    for (size_t j = 0; j < sections.size(); ++j)
    {
      auto& s = sections[j];
      const auto [b0, b1] = coefficients[j];
      double value = b0 * (x + s.y2) - s.x2;
      if constexpr (Warped)
        value += b1 * (s.x1 + s.y1);
      const double y = grid_fx::Flush(value);
      s.x2 = s.x1; s.x1 = x;
      s.y2 = s.y1; s.y1 = y;
      x = y;
    }
    return x;
  }
  Sections mInPhase{}, mQuadrature{};
  CoefficientSet mInPhaseCoefficients{}, mQuadratureCoefficients{};
  double mDelayed = 0., mWarp = 0.;
};

class FrequencyShifter
{
public:
  // The single-sideband shift is unity gain, so the loop gain at Feedback 100% used to be
  // about one, bounded only by the soft limiter. The top of the invariant 0-100% range now
  // maps just below unity so a settled tail always decays. Repeated downward shifts fold
  // partials toward 0 Hz, where a loop gain of one would leave a standing near-DC tone and
  // offset; the feedback path therefore loses its low end, while the first, directly shifted
  // pass keeps it.
  static constexpr double kMaximumFeedback = .97;
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mControls.Reset(mRate);
    for (int ch = 0; ch < 2; ++ch)
    {
      mLine[ch].Reset(static_cast<int>(mRate * 1.05) + 8);
      mHilbert[ch].Reset(mRate);
      mLow[ch] = 0.;
      mFeedbackIn[ch] = mFeedbackOut[ch] = 0.;
    }
    mFeedbackPole = std::exp(-6.283185307179586 * kFeedbackHighPass / mRate);
    mCosine = 1.;
    mSine = 0.;
    mCosOffset = 1.;
    mSinOffset = 0.;
    mStepCos = 1.;
    mStepSin = 0.;
    mStepFreq = std::numeric_limits<double>::quiet_NaN();
    mLastOffset = -1.;
    mCounter = 0;
    mOscRenorm = 0;
    mFreqScale = 1.;
    mBipolarBlend = 0.;
    mFirstMode = true;
    mDrain.Reset(mRate);
  }
  void Process(double* l, double* r, int n, const UtilityControls& c, bool draining = false)
  {
    mControls.Target(c.shift, uShiftFrequency);
    const int shiftMode = std::clamp(c.shiftMode, 0, 3);
    const double freqScaleTarget = (shiftMode == 1 || shiftMode == 3) ? .01 : 1.;
    const double bipolarTarget = (shiftMode == 2 || shiftMode == 3) ? 1. : 0.;
    if (mFirstMode)
    {
      mFreqScale = freqScaleTarget;
      mBipolarBlend = bipolarTarget;
      mFirstMode = false;
    }
    const double scaleStep = 1. / (.01 * mRate);
    const double bipolarStep = 1. / (.005 * mRate);
    for (int i = 0; i < n; ++i)
    {
      const auto& v = mControls.Tick();
      mFreqScale += std::clamp(freqScaleTarget - mFreqScale, -scaleStep, scaleStep);
      mBipolarBlend += std::clamp(bipolarTarget - mBipolarBlend, -bipolarStep, bipolarStep);
      if (mCounter++ % 32 == 0 && v[5] != mLastOffset)
      {
        mLastOffset = v[5];
        const double offset = std::clamp(v[5], 0., 100.) * .01 * grid_fx::pi;
        mCosOffset = std::cos(offset);
        mSinOffset = std::sin(offset);
      }
      mCounter %= 32;
      const double effectiveFreq = std::clamp(v[0] * mFreqScale, -2000., 2000.);
      if (effectiveFreq != mStepFreq)
      {
        mStepFreq = effectiveFreq;
        const double radians = 2. * grid_fx::pi * effectiveFreq / mRate;
        mStepCos = std::cos(radians);
        mStepSin = std::sin(radians);
      }
      const double stepCos = mStepCos, stepSin = mStepSin;
      const double rightCosine = mCosine * mCosOffset - mSine * mSinOffset;
      const double rightSine = mSine * mCosOffset + mCosine * mSinOffset;
      const double delaySamples = std::max(1., v[2] * .001 * mRate);
      const double side = v[3] * .01;
      const double feedback = std::clamp(v[1], 0., 100.) * .01 * kMaximumFeedback * mDrain.Tick(draining);
      const double dryL = l[i], dryR = r ? r[i] : dryL;
      const double lowPole = mLowPole(-2. * grid_fx::pi * std::min(.45 * mRate, v[4]) / mRate,
                                     [](double x) { return std::exp(x); });
      double wet[2]{};
      for (int ch = 0; ch < (r ? 2 : 1); ++ch)
      {
        const double dry = ch ? dryR : dryL;
        const auto [inPhase, quadrature] = mHilbert[ch].Process(mLine[ch].ReadSmooth(delaySamples));
        const double cosine = ch ? rightCosine : mCosine, sine = ch ? rightSine : mSine;
        const double upper = inPhase * cosine - quadrature * sine;
        const double lower = inPhase * cosine + quadrature * sine;
        const double weight = .5 * (side + 1.);
        double shifted = lower + (upper - lower) * weight;
        if (ch == 1 && mBipolarBlend > 0.)
        {
          // Stereo Bipolar conjugates the right carrier (+f left, -f right), which swaps
          // upper and lower sidebands while preserving stereo phase offset and Side blend.
          const double bipolar = upper + (lower - upper) * weight;
          shifted += mBipolarBlend * (bipolar - shifted);
        }
        mLow[ch] = grid_fx::Flush(
          shifted + lowPole * (mLow[ch] - shifted));
        shifted = mLow[ch];
        mLine[ch].Push(dry + feedback * SoftLimit(FeedbackHighPass(shifted, ch)));
        wet[ch] = shifted;
      }
      const double mix = v[6] * .01;
      l[i] = dryL + mix * (wet[0] - dryL);
      if (r)
        r[i] = dryR + mix * (wet[1] - dryR);
      const double nextCosine = mCosine * stepCos - mSine * stepSin;
      mSine = mSine * stepCos + mCosine * stepSin;
      mCosine = nextCosine;
      if (++mOscRenorm >= 4096)
      {
        mOscRenorm = 0;
        const double inv = 1.5 - .5 * (mCosine * mCosine + mSine * mSine);
        mCosine *= inv;
        mSine *= inv;
      }
    }
  }

  // Read-only test hook for verifying periodic oscillator renormalization.
  double OscillatorNorm() const { return mCosine * mCosine + mSine * mSine; }

private:
  // One-pole DC blocker in the feedback path; the wet output keeps the shifted low end.
  static constexpr double kFeedbackHighPass = 20.;
  double FeedbackHighPass(double x, int ch)
  {
    const double y = x - mFeedbackIn[ch] + mFeedbackPole * mFeedbackOut[ch];
    mFeedbackIn[ch] = x;
    mFeedbackOut[ch] = grid_fx::Flush(y);
    return mFeedbackOut[ch];
  }
  std::array<grid_fx::DelayLine, 2> mLine;
  std::array<HilbertPair, 2> mHilbert;
  grid_fx::SmoothControls<7> mControls;
  grid_fx::Memo mLowPole;
  grid_fx::DrainRamp mDrain;
  double mRate = 48000., mCosine = 1., mSine = 0., mCosOffset = 1., mSinOffset = 0.;
  double mStepCos = 1., mStepSin = 0., mStepFreq = std::numeric_limits<double>::quiet_NaN(), mLastOffset = -1.;
  double mFeedbackPole = 1.;
  std::array<double, 2> mFeedbackIn{}, mFeedbackOut{};
  double mLow[2]{};
  double mFreqScale = 1., mBipolarBlend = 0.;
  int mCounter = 0, mOscRenorm = 0;
  bool mFirstMode = true;
};
} // namespace grid_hq
