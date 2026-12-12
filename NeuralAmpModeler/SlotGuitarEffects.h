#pragma once
#include "SlotTimeEffects.h"
#include "dsp/Antiderivative.h"
#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#elif defined(_M_ARM64) && defined(_MSC_VER)
#include <arm64_neon.h>
#elif defined(__aarch64__)
#include <arm_neon.h>
#endif

// Original MIT implementations. Mathematical references/provenance are in
// docs/module-implementation.md; no third-party implementation is copied.
class SlotWah
{
public:
  static double CenterHz(int voicing, double posNorm, double rangeNorm, double rate)
  {
    const double r = std::exp2(rangeNorm);
    const double heel = voicing == 1 ? 320. * r : voicing == 2 ? 275. * r : 250. * r;
    const double ratio = voicing == 1 ? 5.8 : voicing == 2 ? 5.3 : 6.8;
    return std::min(.35 * rate, heel * std::pow(ratio, posNorm));
  }
  static double EffectiveQ(int voicing, double baseQ, double posNorm)
  {
    if (voicing == 1) return std::max(.5, baseQ * (.72 + .65 * posNorm));
    if (voicing == 2) return std::max(.5, baseQ * (.85 + .35 * std::sin(grid_fx::pi * posNorm)));
    return baseQ;
  }
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mControls.Reset(mRate);
    mInductor.Reset();
    mPrevInductor.Reset();
    mS1 = mS2 = mPrevU = mPosition = 0.;
    mPrevS1 = mPrevS2 = mPrevPrevU = 0.;
    mPosCoeff = std::exp(-1. / (.005 * mRate));
    mFadeStep = 1. / std::max(1., .01 * mRate);
    mVoicing = mPrevVoicing = 0;
    mVoiceMemo = {}; mPrevVoiceMemo = {};
    mFade = 1.;
    mPosInit = false;
  }
  void Process(double* samples, int frames, const UtilityControls& controls)
  {
    mControls.Target(controls.wah, uWahPosition);
    const double targetPos = controls.wahMidiPedal >= 0. ? std::min(1., controls.wahMidiPedal) * 100. : controls.wah[0];
    const int voicing = std::clamp(controls.wahVoicing, 0, 2);
    if (!mPosInit)
    {
      mPosition = targetPos;
      mVoicing = mPrevVoicing = voicing;
      mFade = 1.;
      mPosInit = true;
    }
    else if (voicing != mVoicing)
    {
      mPrevS1 = mS1; mPrevS2 = mS2; mPrevPrevU = mPrevU; mPrevInductor = mInductor;
      mPrevVoicing = mVoicing;
      mVoicing = voicing;
      mS1 = mS2 = mPrevU = 0.;
      mInductor.Reset();
      mFade = 0.;
    }
    for (int i = 0; i < frames; ++i)
    {
      const auto& c = mControls.Tick();
      // Dedicated 5 ms smoother keeps foot-pedal sweeps responsive while avoiding zipper steps.
      mPosition = std::abs(targetPos - mPosition) < 1.e-9
        ? targetPos
        : targetPos + mPosCoeff * (mPosition - targetPos);
      const double x = samples[i];
      const double pos = std::clamp(mPosition * .01, 0., 1.);
      const double rangeNorm = c[2] * .01;
      const double mix = c[3] * .01;
      const double outGain = mOutput(c[4] * .05, [](double exponent) { return std::pow(10., exponent); });
      double wet = 0.;
      if (mVoicing == 0 && mFade >= 1.)
      {
        // Exact released Classic wah path.
        const double heel = 250. * mRange(rangeNorm, [](double v) { return std::exp2(v); });
        const double hz = std::min(.35 * mRate, heel * mSweep(pos, [](double v) { return std::pow(6.8, v); }));
        const double g = mWarp(grid_fx::pi * hz / mRate, [](double v) { return std::tan(v); }), k = 1. / c[1];
        const double band = (mS1 + g * (x - mS2)) / (1. + g * (g + k));
        const double low = mS2 + g * band;
        mS1 = grid_fx::Flush(2. * band - mS1);
        mS2 = grid_fx::Flush(2. * low - mS2);
        static constexpr double kInductorDrive = 1.5;
        const double u = band * kInductorDrive;
        const double satBand = band + (mInductor.Tanh(u) - .5 * (u + mPrevU)) / kInductorDrive;
        mPrevU = u;
        wet = .35 * x + 1.65 * k * satBand;
      }
      else
      {
        wet = TickVoicing(mVoicing, x, pos, c[1], rangeNorm, mS1, mS2, mPrevU, mInductor, mVoiceMemo);
        if (mFade < 1.)
        {
          const double prevWet = TickVoicing(mPrevVoicing, x, pos, c[1], rangeNorm, mPrevS1, mPrevS2, mPrevPrevU, mPrevInductor, mPrevVoiceMemo);
          mFade = std::min(1., mFade + mFadeStep);
          wet = prevWet + mFade * (wet - prevWet);
        }
      }
      samples[i] = ((1. - mix) * x + mix * wet) * outGain;
    }
  }
  double Position() const { return std::clamp(mPosition * .01, 0., 1.); }

private:
  struct VoiceMemo
  {
    int voicing = -1;
    double pos = -1., baseQ = -1., rangeNorm = -1., g = 0., k = 1.;
  };
  double TickVoicing(int voicing, double x, double pos, double baseQ, double rangeNorm,
                     double& s1, double& s2, double& prevU, grid_adaa::Average& inductor, VoiceMemo& memo) const
  {
    if (memo.voicing != voicing || memo.pos != pos || memo.baseQ != baseQ || memo.rangeNorm != rangeNorm)
    {
      memo.voicing = voicing; memo.pos = pos; memo.baseQ = baseQ; memo.rangeNorm = rangeNorm;
      const double hz = CenterHz(voicing, pos, rangeNorm, mRate);
      memo.g = std::tan(grid_fx::pi * hz / mRate);
      memo.k = 1. / EffectiveQ(voicing, baseQ, pos);
    }
    const double g = memo.g, k = memo.k;
    const double band = (s1 + g * (x - s2)) / (1. + g * (g + k));
    const double low = s2 + g * band;
    const double high = x - k * band - low;
    s1 = grid_fx::Flush(2. * band - s1);
    s2 = grid_fx::Flush(2. * low - s2);
    const double drive = voicing == 1 ? 1.8 : voicing == 2 ? 1.35 : 1.5;
    const double u = band * drive;
    const double satBand = band + (inductor.Tanh(u) - .5 * (u + prevU)) / drive;
    prevU = u;
    if (voicing == 1) return .18 * x + .38 * high + 1.45 * k * satBand; // Crybaby: high-pass-biased rolloff
    if (voicing == 2) return .26 * x + .42 * high + 1.35 * k * satBand; // Vox: warmer open high-pass-biased skirt
    return .35 * x + 1.65 * k * satBand;
  }
  grid_fx::SmoothControls<5> mControls;
  grid_adaa::Average mInductor, mPrevInductor;
  grid_fx::Memo mRange, mSweep, mWarp, mOutput;
  VoiceMemo mVoiceMemo, mPrevVoiceMemo;
  double mRate = 48000., mS1 = 0., mS2 = 0., mPrevU = 0., mPosition = 0., mPosCoeff = 0.;
  double mPrevS1 = 0., mPrevS2 = 0., mPrevPrevU = 0., mFade = 1., mFadeStep = 0.;
  int mVoicing = 0, mPrevVoicing = 0;
  bool mPosInit = false;
};

// Dispersive spring tank after the parametric structure of Valimaki, Parker and Abel,
// "Parametric spring reverberation effect" (JAES 58(7/8), 2010); original implementation,
// no published code or calibration copied. Each of two springs runs a long cascade of
// first-order allpasses stretched by K samples inside a feedback loop. Below the spring's
// cutoff fs/(2K) (~4.4 kHz) its group delay rises with frequency, so every echo is a chirp:
// lows arrive first, highs later (the "drip"). A low-pass removes the cascade's images
// above the cutoff; a shorter plain-allpass loop adds the high-frequency splash.
class SpringChirp
{
public:
  static constexpr int kStages = 100, kSplashStages = 24;
  static constexpr double kCutoff = 4400., kModDepthSeconds = .00015;
  static constexpr std::array<double, 2> kEcho{.0563, .0691}; // seconds per round trip
  void Reset(double rate)
  {
    mRate = rate;
    mEffectiveStretch = std::max(1.2, rate / (2. * kCutoff));
    mStretch = std::max(1, static_cast<int>(std::floor(mEffectiveStretch - .2)));
    const double delta = mEffectiveStretch - mStretch;
    mFracC = (1. - delta) / (1. + delta);
    const int modMargin = static_cast<int>(std::ceil(rate * kModDepthSeconds)) + 8;
    mCascade.assign(static_cast<size_t>(kStages * mStretch), {});
    for (int s = 0; s < 2; ++s)
    {
      mLoop[s].Reset(static_cast<int>(std::ceil(rate * kEcho[s])) + modMargin);
      mSplashLoop[s].Reset(static_cast<int>(std::ceil(rate * kEcho[s] * .9)) + 8);
    }
    // Matched Butterworth filters at the split between the chirp and splash.
    const double w = 2. * grid_fx::pi * std::min(kCutoff, .45 * rate) / rate, alpha = std::sin(w) / std::sqrt(2.);
    const double a0 = 1. + alpha, cosW = std::cos(w);
    mLowPass = {(1. - cosW) * .5 / a0, (1. - cosW) / a0, (1. - cosW) * .5 / a0};
    mHighPass = {(1. + cosW) * .5 / a0, -(1. + cosW) / a0, (1. + cosW) * .5 / a0};
    mA = {-2. * cosW / a0, (1. - alpha) / a0};
    mConfigured = false;
    mLastDecay = mLastDrip = mLastDamping = -1.;
    Clear();
  }
  // Called on Reset and when the tank is switched in, so it never resumes a stale tail.
  void Clear()
  {
    std::fill(mCascade.begin(), mCascade.end(), SpringPair{});
    mFracState = {};
    for (auto& l : mLoop) l.Clear();
    for (auto& l : mSplashLoop) l.Clear();
    mSplash = {}; mTail = mDamp = mSplashDamp = mModPhase = {};
    mChirpFilterState = mSplashFilterState = {};
    mIndex = 0;
  }
  // Decay is seconds to -60 dB; drip 0..1 sets the chirp strength; damping is a one-pole coefficient.
  void Configure(double decay, double drip, double damping)
  {
    if (mConfigured && decay == mLastDecay && drip == mLastDrip && damping == mLastDamping)
      return;
    mLastDecay = decay; mLastDrip = drip; mLastDamping = damping; mConfigured = true;
    mA1 = .45 * drip; // 0: plain delays; the audible chirp is strongest near 0.45
    mDamping = damping;
    // Loop time: the echo plus the cascade's group delay at 1 kHz, so the 1 kHz band decays as set.
    const double w = 2. * grid_fx::pi * 1000. / mRate * mEffectiveStretch;
    const double perStage = mEffectiveStretch * (1. - mA1 * mA1) / (1. + mA1 * mA1 + 2. * mA1 * std::cos(w));
    for (int s = 0; s < 2; ++s)
    {
      mGain[s] = std::pow(.001, (kEcho[s] + kStages * perStage / mRate) / decay);
      mSplashGain[s] = std::pow(.001, (kEcho[s] * .9 + kSplashStages * 1.5 / mRate) / decay);
    }
  }
  // Mono excitation per spring; returns the two springs' outputs.
  std::array<double, 2> Tick(const std::array<double, 2>& input, double live = 1.)
  {
    std::array<double, 2> out{};
    // Chirp loops: nested Thiran-interpolated stretched allpasses with mild orthogonal
    // stereo coupling and low-pass filtering inside the loop to suppress images >4.4 kHz.
    constexpr double kCos = .9901475429766743, kSin = .14002800840280097;
    const double fb0 = kCos * mDamp[0] + kSin * mDamp[1];
    const double fb1 = -kSin * mDamp[0] + kCos * mDamp[1];
    SpringPair dispersed{input[0] + mGain[0] * live * fb0, input[1] + mGain[1] * live * fb1};
    auto* slots = mCascade.data() + mIndex * kStages;
#if defined(_M_X64) || defined(__SSE2__)
    const auto fraction = _mm_set1_pd(mFracC), coefficient = _mm_set1_pd(mA1);
    const auto feedthrough = _mm_set1_pd(1. - mA1 * mA1);
    const auto sign = _mm_set1_pd(-0.), limit = _mm_set1_pd(1.e-30);
    const auto flush = [&](const __m128d value) {
      return _mm_andnot_pd(_mm_cmplt_pd(_mm_andnot_pd(sign, value), limit), value);
    };
    auto signal = _mm_loadu_pd(dispersed.data());
    for (int stage = 0; stage < kStages; ++stage)
    {
      auto* slot = slots[stage].data();
      auto* state = mFracState[stage].data();
      const auto old = _mm_loadu_pd(slot);
      const auto delayed = _mm_add_pd(_mm_mul_pd(fraction, old), _mm_loadu_pd(state));
      _mm_storeu_pd(state, flush(_mm_sub_pd(old, _mm_mul_pd(fraction, delayed))));
      const auto next = flush(_mm_sub_pd(signal, _mm_mul_pd(coefficient, delayed)));
      // Advance the cascade independently of the flushed state store.
      signal = _mm_add_pd(_mm_mul_pd(coefficient, signal), _mm_mul_pd(feedthrough, delayed));
      _mm_storeu_pd(slot, next);
    }
    _mm_storeu_pd(dispersed.data(), signal);
#elif defined(__aarch64__) || defined(_M_ARM64)
    const double feedthrough = 1. - mA1 * mA1;
    const auto limit = vdupq_n_f64(1.e-30), zero = vdupq_n_f64(0.);
    const auto flush = [&](float64x2_t value) {
      return vbslq_f64(vcltq_f64(vabsq_f64(value), limit), zero, value);
    };
    auto signal = vld1q_f64(dispersed.data());
    for (int stage = 0; stage < kStages; ++stage)
    {
      auto* slot = slots[stage].data();
      auto* state = mFracState[stage].data();
      const auto old = vld1q_f64(slot);
      const auto delayed = vfmaq_n_f64(vld1q_f64(state), old, mFracC);
      vst1q_f64(state, flush(vfmsq_n_f64(old, delayed, mFracC)));
      const auto next = flush(vfmsq_n_f64(signal, delayed, mA1));
      // Expand a * (signal - a * delayed) + delayed so the next stage
      // does not wait on the denormal-protected state store.
      signal = vfmaq_n_f64(vmulq_n_f64(delayed, feedthrough), signal, mA1);
      vst1q_f64(slot, next);
    }
    vst1q_f64(dispersed.data(), signal);
#else
    for (int stage = 0; stage < kStages; ++stage)
    {
      // Interleave the two independent springs for contiguous state access
      // and vectorization across springs, keeping each cascade in stage order.
      auto& slot = slots[stage];
      auto& state = mFracState[stage];
      for (int spring = 0; spring < 2; ++spring)
      {
        const double old = slot[spring], delayed = mFracC * old + state[spring];
        state[spring] = grid_fx::Flush(old - mFracC * delayed);
        const double next = grid_fx::Flush(dispersed[spring] - mA1 * delayed);
        dispersed[spring] = mA1 * next + delayed;
        slot[spring] = next;
      }
    }
#endif
    const double splashFb0 = kCos * mSplashDamp[0] + kSin * mSplashDamp[1];
    const double splashFb1 = -kSin * mSplashDamp[0] + kCos * mSplashDamp[1];
    const std::array<double, 2> splashFb{splashFb0, splashFb1};
    constexpr std::array<double, 2> kModHz{.37, .53};
    for (int s = 0; s < 2; ++s)
    {
      mLoop[s].Push(dispersed[s]);
      const double delay = mRate * kEcho[s] + kModDepthSeconds * mRate * std::sin(mModPhase[s]);
      mTail[s] = mLoop[s].ReadCubic(delay);
      const double chirp = FilterReturn(mTail[s], mLowPass, mChirpFilterState[s]);
      mDamp[s] = grid_fx::Flush(chirp + mDamping * (mDamp[s] - chirp));
      mModPhase[s] += 2. * grid_fx::pi * kModHz[s] / mRate;
      if (mModPhase[s] >= 2. * grid_fx::pi) mModPhase[s] -= 2. * grid_fx::pi;
      // Short allpass loop: the high-pass keeps midrange energy in the main chirp.
      double h = .5 * input[s] + mSplashGain[s] * live * splashFb[s];
      for (int stage = 0; stage < kSplashStages; ++stage)
      {
        const double g = .52 + .16 * (stage / 23.);
        const double next = grid_fx::Flush(h + g * mSplash[s][stage]);
        h = -g * next + mSplash[s][stage];
        mSplash[s][stage] = next;
      }
      mSplashLoop[s].Push(h);
      const double splash = mSplashLoop[s].Read(mRate * kEcho[s] * .9);
      mSplashDamp[s] = grid_fx::Flush(splash + mDamping * (mSplashDamp[s] - splash));
      out[s] = chirp + .3 * FilterReturn(splash, mHighPass, mSplashFilterState[s]);
    }
    if (++mIndex == mStretch) mIndex = 0;
    return out;
  }

  bool ReadsFit() const
  {
    for (int s = 0; s < 2; ++s)
    {
      const double minDelay = mRate * (kEcho[s] - kModDepthSeconds);
      const double maxDelay = mRate * (kEcho[s] + kModDepthSeconds);
      if (minDelay < 2. || maxDelay > mLoop[s].MaxDelay() - 1.) return false;
    }
    return true;
  }

private:
  double FilterReturn(double input, const std::array<double, 3>& b, std::array<double, 2>& state) const
  {
    const double output = b[0] * input + state[0];
    state[0] = grid_fx::Flush(b[1] * input - mA[0] * output + state[1]);
    state[1] = grid_fx::Flush(b[2] * input - mA[1] * output);
    return output;
  }

  using SpringPair = std::array<double, 2>;
  std::vector<SpringPair> mCascade;
  std::array<SpringPair, kStages> mFracState{};
  std::array<grid_fx::DelayLine, 2> mLoop, mSplashLoop;
  std::array<std::array<double, kSplashStages>, 2> mSplash{};
  std::array<std::array<double, 2>, 2> mChirpFilterState{}, mSplashFilterState{};
  std::array<double, 3> mLowPass{}, mHighPass{};
  std::array<double, 2> mA{}, mGain{}, mSplashGain{}, mTail{}, mDamp{}, mSplashDamp{}, mModPhase{};
  double mRate = 48000., mEffectiveStretch = 5., mFracC = 0., mA1 = .65, mDamping = 0.;
  double mLastDecay = -1., mLastDrip = -1., mLastDamping = -1.;
  int mStretch = 5, mIndex = 0;
  bool mConfigured = false;
};

// Three unequal waveguide-style tanks with stretched allpass dispersion in each
// feedback loop. Drip changes dispersion, not a generic reverb's modulation depth.
// This is a spring-inspired effect, not a calibrated model of a particular tank.
class SlotSpring
{
public:
  void Reset(double rate)
  {
    mMixLaw.Reset(rate);
    mDrain.Reset(rate);
    mRate = rate;
    mControls.Reset(rate);
    mTone.Reset(rate);
    mStereo.Reset(rate);
    mInputLow = {}; mDrivePrev = {}; mPredelayControl.Reset(rate);
    for (auto& line : mPredelay) line.Reset(static_cast<int>(rate * .201));
    mDamp = {};
    mDriveLogCosh = {};
    mHpCoeff = std::exp(-2. * grid_fx::pi * 130. / mRate);
    mLastTone = mLastDecay = mLastDrip = -1.;
    mCounter = 0;
    mChirp.Reset(rate); mTankWeight = 0.; mFirstTank = true;
    for (int tank = 0; tank < 3; ++tank)
    {
      mTank[tank].Reset(static_cast<int>(.1 * rate));
      for (int section = 0; section < 16; ++section)
      {
        mDispersion[tank][section].Reset(static_cast<int>(.001 * rate));
        mStretch[tank][section] = std::max(1., rate * (.00037 + .000021 * section + .000013 * tank));
      }
    }
  }
  void Process(double* left, double* right, int frames, const UtilityControls& controls, bool draining = false)
  {
    mControls.Target(controls.spring, uSpringDecay);
    mPredelayControl.Target({controls.extra.springPredelay}, uSpringPredelay);
    mTone.Target({controls.reverb[2]}, uReverbTone);
    mStereo.Target({controls.stereoReverb ? 1. : 0.}, uReverbStereo);
    constexpr std::array<double, 3> length{.0473, .0617, .0791};
    constexpr std::array<double, 3> pan{.85, .5, .15};
    const double hp = mHpCoeff;
    // Tank: Classic or Dispersive. A switch crossfades over 20 ms; the incoming engine
    // starts silent, and only the selected engine runs once the fade completes.
    const double tank = controls.extra.springTank >= .5 ? 1. : 0.;
    if (mFirstTank) { mTankWeight = tank; mFirstTank = false; }
    else if (tank == 1. && mTankWeight == 0.) mChirp.Clear();
    else if (tank == 0. && mTankWeight == 1.) ClearClassic();
    const double tankStep = 1. / (.02 * mRate);
    for (int i = 0; i < frames; ++i)
    {
      mMixLaw.Tick(controls.constantDry);
      const auto& c = mControls.Tick();
      const double tone = mTone.Tick()[0], width = right ? mStereo.Tick()[0] : 0.;
      if (mCounter++ % 32 == 0)
      {
        if (tone != mLastTone || c[0] != mLastDecay || c[2] != mLastDrip)
        {
          mLastTone = tone; mLastDecay = c[0]; mLastDrip = c[2];
          mDamping = std::exp(-2. * grid_fx::pi * std::min(tone, .4 * mRate) / mRate);
          for (int t = 0; t < 3; ++t)
            mFeedback[t] = std::pow(.001, (length[t] + .009) / c[0]);
          mChirp.Configure(c[0], c[2] * .01, mDamping);
        }
      }
      mCounter %= 32;
      const double dry[2]{left[i], right ? right[i] : left[i]};
      double send[2]{};
      const double predelay = mPredelayControl.Tick()[0];
      const double drive = mDrive(c[1] * .05, [](double x) { return std::pow(10., x); });
      const auto logCosh = [](double x) {
        const double ax = std::abs(x);
        return ax + std::log1p(std::exp(-2. * ax)) - .6931471805599453;
      };
      for (int ch = 0; ch < 2; ++ch)
      {
        mInputLow[ch] = grid_fx::Flush(dry[ch] + hp * (mInputLow[ch] - dry[ch]));
        const double driven = drive * (dry[ch] - mInputLow[ch]);
        const double curLogCosh = logCosh(driven);
        const double diff = driven - mDrivePrev[ch];
        const double excited = std::abs(diff) > 1.e-6
          ? (curLogCosh - mDriveLogCosh[ch]) / diff
          : std::tanh(.5 * (driven + mDrivePrev[ch]));
        mDrivePrev[ch] = driven;
        mDriveLogCosh[ch] = curLogCosh;
        const double delaySamples = predelay * .001 * mRate;
        const double delayed = mPredelay[ch].Read(std::max(1., delaySamples));
        mPredelay[ch].Push(excited);
        send[ch] = delaySamples < 1. ? excited + delaySamples * (delayed - excited) : delayed;
      }
      mTankWeight += std::clamp(tank - mTankWeight, -tankStep, tankStep);
      const double live = mDrain.Tick(draining);
      double wetLeft = 0., wetRight = 0.;
      for (int tank = 0; tank < 3 && mTankWeight < 1.; ++tank)
      {
        const double tap = mTank[tank].Read(mRate * length[tank]);
        mDamp[tank] = grid_fx::Flush(tap + mDamping * (mDamp[tank] - tap));
        double wave = .4 * (pan[tank] * send[0] + (1. - pan[tank]) * send[1]) + mFeedback[tank] * live * mDamp[tank];
        for (int section = 0; section < 16; ++section)
        {
          auto& allpass = mDispersion[tank][section];
          const double a = .15 + .5 * c[2] * .01;
          const double delayed = allpass.Read(mStretch[tank][section]);
          const double dispersed = delayed - a * wave;
          allpass.Push(wave + a * dispersed);
          wave = dispersed;
        }
        mTank[tank].Push(wave);
        wetLeft += pan[tank] * tap;
        wetRight += (1. - pan[tank]) * tap;
      }
      if (mTankWeight > 0.)
      {
        constexpr std::array<double, 2> springPan{.8, .2};
        const auto springs = mChirp.Tick({kChirpInput * (springPan[0] * send[0] + (1. - springPan[0]) * send[1]),
                                          kChirpInput * (springPan[1] * send[0] + (1. - springPan[1]) * send[1])}, live);
        const double chirpLeft = springPan[0] * springs[0] + springPan[1] * springs[1];
        const double chirpRight = (1. - springPan[0]) * springs[0] + (1. - springPan[1]) * springs[1];
        wetLeft += mTankWeight * (chirpLeft - wetLeft);
        wetRight += mTankWeight * (chirpRight - wetRight);
      }
      const double mid = .5 * (wetLeft + wetRight), side = .5 * (wetLeft - wetRight) * width;
      const double mix = c[3] * .01, output = mOutput(c[4] * .05, [](double x) { return std::pow(10., x); });
      left[i] = mMixLaw.Apply(((1. - mix) * dry[0] + mix * (mid + side)) * output, dry[0], mix, output);
      if (right)
        right[i] = mMixLaw.Apply(((1. - mix) * dry[1] + mix * (mid - side)) * output, dry[1], mix, output);
    }
  }
  bool ReadsFit() const { return mChirp.ReadsFit(); }

private:
  // Matches the Dispersive tank's wet level to Classic's on played material.
  static constexpr double kChirpInput = .45;
  void ClearClassic()
  {
    for (auto& line : mTank) line.Clear();
    for (auto& tank : mDispersion) for (auto& line : tank) line.Clear();
    mDamp = {};
  }
  SpringChirp mChirp;
  double mTankWeight = 0.;
  bool mFirstTank = true;
  grid_fx::MixLaw mMixLaw;
  grid_fx::DrainRamp mDrain;
  grid_fx::SmoothControls<5> mControls;
  grid_fx::SmoothControls<1> mTone, mStereo;
  grid_fx::SmoothControls<1> mPredelayControl;
  std::array<grid_fx::DelayLine, 2> mPredelay;
  std::array<grid_fx::DelayLine, 3> mTank;
  std::array<std::array<grid_fx::DelayLine, 16>, 3> mDispersion;
  std::array<std::array<double, 16>, 3> mStretch{};
  std::array<double, 2> mInputLow{}, mDrivePrev{}, mDriveLogCosh{};
  std::array<double, 3> mDamp{}, mFeedback{};
  grid_fx::Memo mDrive, mOutput;
  double mRate = 48000., mDamping = 0., mHpCoeff = 0.;
  double mLastTone = -1., mLastDecay = -1., mLastDrip = -1.;
  int mCounter = 0;
};
