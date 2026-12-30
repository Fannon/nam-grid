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
// no published code or calibration copied. Four unequal coupled springs run staggered
// cascades of first-order allpasses stretched by K samples inside a feedback loop. Below
// the cutoff fs/(2K) (~4.4 kHz) group delay rises with frequency so every echo is a chirp;
// staggered dispersion and lengths thicken the wash into a multi-spring tank, while two
// shorter modulated splash loops carry early high-frequency attack shimmer.
class SpringChirp
{
public:
  static constexpr int kSprings = 4, kStages = 84, kSplashStages = 24;
  static constexpr double kCutoff = 4400., kModDepthSeconds = .00022, kSplashModSeconds = .00012;
  static constexpr double kHighDecayRatio = .35;
  static constexpr std::array<double, kSprings> kEcho{.0437, .0541, .0667, .0793}; // seconds per round trip
  static constexpr std::array<double, 2> kSplashEcho{.0173, .0239};
  static constexpr std::array<double, kSprings> kDispersionScale{.88, 1.00, 1.08, .95};
  void Reset(double rate)
  {
    mRate = rate;
    mEffectiveStretch = std::max(1.2, rate / (2. * kCutoff));
    mStretch = std::max(1, static_cast<int>(std::floor(mEffectiveStretch - .2)));
    const double delta = mEffectiveStretch - mStretch;
    mFracC = (1. - delta) / (1. + delta);
    const int modMargin = static_cast<int>(std::ceil(rate * kModDepthSeconds)) + 8;
    const int splashMargin = static_cast<int>(std::ceil(rate * kSplashModSeconds)) + 8;
    mCascade.assign(static_cast<size_t>(kStages * mStretch), {});
    for (int s = 0; s < kSprings; ++s)
      mLoop[s].Reset(static_cast<int>(std::ceil(rate * kEcho[s])) + modMargin);
    for (int s = 0; s < 2; ++s)
      mSplashLoop[s].Reset(static_cast<int>(std::ceil(rate * kSplashEcho[s])) + splashMargin);
    // Matched Butterworth filters at the split between the chirp and splash.
    const double w = 2. * grid_fx::pi * std::min(kCutoff, .45 * rate) / rate, alpha = std::sin(w) / std::sqrt(2.);
    const double a0 = 1. + alpha, cosW = std::cos(w);
    mLowPass = {(1. - cosW) * .5 / a0, (1. - cosW) / a0, (1. - cosW) * .5 / a0};
    mHighPass = {(1. + cosW) * .5 / a0, -(1. + cosW) / a0, (1. + cosW) * .5 / a0};
    mA = {-2. * cosW / a0, (1. - alpha) / a0};
    mSplashLoopHP = std::exp(-2. * grid_fx::pi * 800. / rate);
    mConfigured = false;
    mLastDecay = mLastDrip = mLastDamping = -1.;
    Clear();
  }
  // Called on Reset and when the tank is switched in, so it never resumes a stale tail.
  void Clear()
  {
    std::fill(mCascade.begin(), mCascade.end(), SpringPairs{});
    mFracState = {};
    for (auto& l : mLoop) l.Clear();
    for (auto& l : mSplashLoop) l.Clear();
    mSplash = {}; mDampState = mDamp = mModPhase = {};
    mSplashDamp = mSplashHP = mSplashPhase = {};
    mChirpFilterState = {};
    mSplashFilterState = {};
    mIndex = 0;
  }
  // Decay is seconds to -60 dB; drip 0..1 sets the chirp strength; damping is a one-pole coefficient.
  void Configure(double decay, double drip, double damping)
  {
    if (mConfigured && decay == mLastDecay && drip == mLastDrip && damping == mLastDamping)
      return;
    mLastDecay = decay; mLastDrip = drip; mLastDamping = damping; mConfigured = true;
    mDamping = damping;
    const double w = 2. * grid_fx::pi * 1000. / mRate * mEffectiveStretch;
    const double cosW = std::cos(w);
    for (int s = 0; s < kSprings; ++s)
    {
      const double a1 = .45 * drip * kDispersionScale[s];
      mA1[s] = a1;
      mFeedthrough[s] = 1. - a1 * a1;
      // Loop time: the echo plus the cascade's group delay at 1 kHz, so the 1 kHz band decays as set.
      const double perStage = mEffectiveStretch * (1. - a1 * a1) / (1. + a1 * a1 + 2. * a1 * cosW);
      mGain[s] = std::pow(.001, (kEcho[s] + kStages * perStage / mRate) / decay);
      mHighRatio[s] = std::pow(mGain[s], 1. / kHighDecayRatio - 1.);
    }
    for (int s = 0; s < 2; ++s)
      mSplashGain[s] = .82 * std::pow(.001, (kSplashEcho[s] + kSplashStages * 1.5 / mRate) / decay);
  }
  // Stereo excitation; distributes across four coupled dispersive springs and returns stereo.
  std::array<double, 2> Tick(const std::array<double, 2>& input, double live = 1.)
  {
    // Orthogonal two-stage bridge coupling: keeps strong individual spring identity while
    // weaving energy across all four springs without changing total loop norm.
    constexpr double kPairCos = .9605906651092427, kPairSin = .2779668582852692; // ~16.1 deg
    constexpr double kCrossCos = .9759167619387474, kCrossSin = .2181432413965425; // ~12.6 deg
    const double p0 = kPairCos * mDamp[0] + kPairSin * mDamp[1];
    const double p1 = -kPairSin * mDamp[0] + kPairCos * mDamp[1];
    const double p2 = kPairCos * mDamp[2] + kPairSin * mDamp[3];
    const double p3 = -kPairSin * mDamp[2] + kPairCos * mDamp[3];
    const std::array<double, kSprings> coupled{
      kCrossCos * p0 + kCrossSin * p2,
      kCrossCos * p1 + kCrossSin * p3,
      -kCrossSin * p0 + kCrossCos * p2,
      -kCrossSin * p1 + kCrossCos * p3
    };
    const std::array<double, kSprings> send{
      .75 * input[0],
      .75 * input[1],
      .64 * input[0] + .11 * input[1],
      .11 * input[0] + .64 * input[1]
    };
    SpringPairs dispersed{{
      {send[0] + mGain[0] * live * coupled[0], send[1] + mGain[1] * live * coupled[1]},
      {send[2] + mGain[2] * live * coupled[2], send[3] + mGain[3] * live * coupled[3]}
    }};
    auto* slots = mCascade.data() + mIndex * kStages;
#if defined(_M_X64) || defined(__SSE2__)
    const auto fraction = _mm_set1_pd(mFracC);
    const auto coeff0 = _mm_loadu_pd(mA1.data()), coeff1 = _mm_loadu_pd(mA1.data() + 2);
    const auto feed0 = _mm_loadu_pd(mFeedthrough.data()), feed1 = _mm_loadu_pd(mFeedthrough.data() + 2);
    const auto sign = _mm_set1_pd(-0.), limit = _mm_set1_pd(1.e-30);
    const auto flush = [&](const __m128d value) {
      return _mm_andnot_pd(_mm_cmplt_pd(_mm_andnot_pd(sign, value), limit), value);
    };
    auto sig0 = _mm_loadu_pd(dispersed[0].data()), sig1 = _mm_loadu_pd(dispersed[1].data());
    for (int stage = 0; stage < kStages; ++stage)
    {
      for (int p = 0; p < 2; ++p)
      {
        auto* slot = slots[stage][p].data();
        auto* state = mFracState[stage][p].data();
        const auto old = _mm_loadu_pd(slot);
        const auto delayed = _mm_add_pd(_mm_mul_pd(fraction, old), _mm_loadu_pd(state));
        _mm_storeu_pd(state, flush(_mm_sub_pd(old, _mm_mul_pd(fraction, delayed))));
        const auto coeff = p == 0 ? coeff0 : coeff1;
        const auto feed = p == 0 ? feed0 : feed1;
        auto& sig = p == 0 ? sig0 : sig1;
        const auto next = flush(_mm_sub_pd(sig, _mm_mul_pd(coeff, delayed)));
        sig = _mm_add_pd(_mm_mul_pd(coeff, sig), _mm_mul_pd(feed, delayed));
        _mm_storeu_pd(slot, next);
      }
    }
    _mm_storeu_pd(dispersed[0].data(), sig0);
    _mm_storeu_pd(dispersed[1].data(), sig1);
#elif defined(__aarch64__) || defined(_M_ARM64)
    const auto coeff0 = vld1q_f64(mA1.data()), coeff1 = vld1q_f64(mA1.data() + 2);
    const auto feed0 = vld1q_f64(mFeedthrough.data()), feed1 = vld1q_f64(mFeedthrough.data() + 2);
    const auto limit = vdupq_n_f64(1.e-30), zero = vdupq_n_f64(0.);
    const auto flush = [&](float64x2_t value) {
      return vbslq_f64(vcltq_f64(vabsq_f64(value), limit), zero, value);
    };
    auto sig0 = vld1q_f64(dispersed[0].data()), sig1 = vld1q_f64(dispersed[1].data());
    for (int stage = 0; stage < kStages; ++stage)
    {
      for (int p = 0; p < 2; ++p)
      {
        auto* slot = slots[stage][p].data();
        auto* state = mFracState[stage][p].data();
        const auto old = vld1q_f64(slot);
        const auto delayed = vfmaq_n_f64(vld1q_f64(state), old, mFracC);
        vst1q_f64(state, flush(vfmsq_n_f64(old, delayed, mFracC)));
        const auto coeff = p == 0 ? coeff0 : coeff1;
        const auto feed = p == 0 ? feed0 : feed1;
        auto& sig = p == 0 ? sig0 : sig1;
        const auto next = flush(vfmsq_f64(sig, delayed, coeff));
        sig = vfmaq_f64(vmulq_f64(delayed, feed), sig, coeff);
        vst1q_f64(slot, next);
      }
    }
    vst1q_f64(dispersed[0].data(), sig0);
    vst1q_f64(dispersed[1].data(), sig1);
#else
    for (int stage = 0; stage < kStages; ++stage)
    {
      auto& slot = slots[stage];
      auto& state = mFracState[stage];
      for (int s = 0; s < kSprings; ++s)
      {
        const int p = s >> 1, l = s & 1;
        const double old = slot[p][l], delayed = mFracC * old + state[p][l];
        state[p][l] = grid_fx::Flush(old - mFracC * delayed);
        const double next = grid_fx::Flush(dispersed[p][l] - mA1[s] * delayed);
        dispersed[p][l] = mA1[s] * next + delayed;
        slot[p][l] = next;
      }
    }
#endif
    constexpr std::array<double, kSprings> kModHz{.31, .41, .53, .67};
    std::array<double, kSprings> chirps{};
    for (int s = 0; s < kSprings; ++s)
    {
      mLoop[s].Push(dispersed[s >> 1][s & 1]);
      const double delay = mRate * kEcho[s] + kModDepthSeconds * mRate * std::sin(mModPhase[s]);
      const double tail = mLoop[s].ReadCubic(delay);
      const double chirp = FilterReturn(tail, mLowPass, mChirpFilterState[s]);
      chirps[s] = chirp;
      // Contractive high-shelf damping decouples Damping from Decay across long spring tails.
      const double lp = grid_fx::Flush(chirp + mDamping * (mDampState[s] - chirp));
      mDampState[s] = lp;
      mDamp[s] = mHighRatio[s] * chirp + (1. - mHighRatio[s]) * lp;
      mModPhase[s] += 2. * grid_fx::pi * kModHz[s] / mRate;
      if (mModPhase[s] >= 2. * grid_fx::pi) mModPhase[s] -= 2. * grid_fx::pi;
    }

    // Early splash loops: shorter modulated paths with in-loop high-pass keep pick
    // shimmer tight against the attack without building static low-mid combs.
    constexpr double kSplashCos = .96, kSplashSin = .28;
    const std::array<double, 2> splashFb{
      kSplashCos * mSplashDamp[0] + kSplashSin * mSplashDamp[1],
      -kSplashSin * mSplashDamp[0] + kSplashCos * mSplashDamp[1]
    };
    constexpr std::array<double, 2> kSplashModHz{.79, 1.07};
    std::array<double, 2> out{
      .55 * (chirps[0] + chirps[2]) + .15 * (chirps[1] - chirps[3]),
      .55 * (chirps[1] + chirps[3]) + .15 * (chirps[0] - chirps[2])
    };
    // Advance the two independent splash paths together through each stage.
    std::array<double, 2> h;
    for (int s = 0; s < 2; ++s)
      h[s] = .5 * input[s] + mSplashGain[s] * live * splashFb[s];
    for (int stage = 0; stage < kSplashStages; ++stage)
    {
      const double g = .52 + .16 * (stage / 23.);
      for (int s = 0; s < 2; ++s)
      {
        const double next = grid_fx::Flush(h[s] + g * mSplash[stage][s]);
        h[s] = -g * next + mSplash[stage][s];
        mSplash[stage][s] = next;
      }
    }
    for (int s = 0; s < 2; ++s)
    {
      mSplashLoop[s].Push(h[s]);
      const double splashDelay = mRate * kSplashEcho[s] + kSplashModSeconds * mRate * std::sin(mSplashPhase[s]);
      const double splash = mSplashLoop[s].ReadCubic(splashDelay);
      mSplashHP[s] = grid_fx::Flush(splash + mSplashLoopHP * (mSplashHP[s] - splash));
      const double high = splash - mSplashHP[s];
      mSplashDamp[s] = grid_fx::Flush(high + mDamping * (mSplashDamp[s] - high));
      mSplashPhase[s] += 2. * grid_fx::pi * kSplashModHz[s] / mRate;
      if (mSplashPhase[s] >= 2. * grid_fx::pi) mSplashPhase[s] -= 2. * grid_fx::pi;
      out[s] += .34 * FilterReturn(splash, mHighPass, mSplashFilterState[s]);
    }
    if (++mIndex == mStretch) mIndex = 0;
    return out;
  }

  bool ReadsFit() const
  {
    for (int s = 0; s < kSprings; ++s)
    {
      const double minDelay = mRate * (kEcho[s] - kModDepthSeconds);
      const double maxDelay = mRate * (kEcho[s] + kModDepthSeconds);
      if (minDelay < 2. || maxDelay > mLoop[s].MaxDelay() - 1.) return false;
    }
    for (int s = 0; s < 2; ++s)
    {
      const double minDelay = mRate * (kSplashEcho[s] - kSplashModSeconds);
      const double maxDelay = mRate * (kSplashEcho[s] + kSplashModSeconds);
      if (minDelay < 2. || maxDelay > mSplashLoop[s].MaxDelay() - 1.) return false;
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
  using SpringPairs = std::array<SpringPair, 2>;
  std::vector<SpringPairs> mCascade;
  std::array<SpringPairs, kStages> mFracState{};
  std::array<grid_fx::DelayLine, kSprings> mLoop;
  std::array<grid_fx::DelayLine, 2> mSplashLoop;
  std::array<SpringPair, kSplashStages> mSplash{};
  std::array<std::array<double, 2>, kSprings> mChirpFilterState{};
  std::array<std::array<double, 2>, 2> mSplashFilterState{};
  std::array<double, 3> mLowPass{}, mHighPass{};
  std::array<double, 2> mA{}, mSplashGain{}, mSplashDamp{}, mSplashHP{}, mSplashPhase{};
  std::array<double, kSprings> mA1{}, mFeedthrough{}, mGain{}, mHighRatio{}, mDamp{}, mDampState{}, mModPhase{};
  double mRate = 48000., mEffectiveStretch = 5., mFracC = 0., mDamping = 0., mSplashLoopHP = 0.;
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
      mTankTap[tank] = mTank[tank].ClampedTap(rate * kTankLength[tank]);
      for (int section = 0; section < 16; ++section)
      {
        mDispersion[tank][section].Reset(static_cast<int>(.001 * rate) + 4);
        // Fixed taps stay within the cubic margin. Even the longest is only 0.711 ms.
        mStretch[tank][section] = DispersionLine::FractionalTap(
          std::max(2., rate * (.00037 + .000021 * section + .000013 * tank)));
      }
    }
  }
  void Process(double* left, double* right, int frames, const UtilityControls& controls, bool draining = false)
  {
    mControls.Target(controls.spring, uSpringDecay);
    mPredelayControl.Target({controls.extra.springPredelay}, uSpringPredelay);
    mTone.Target({controls.reverb[2]}, uReverbTone);
    mStereo.Target({controls.stereoReverb ? 1. : 0.}, uReverbStereo);
    constexpr std::array<double, 3> pan{.85, .5, .15};
    const double hp = mHpCoeff;
    // Tank: Classic or Dispersive. A switch crossfades smoothly over 30 ms; the incoming
    // engine starts silent, and only the selected engine runs once the fade completes.
    const double tank = controls.extra.springTank >= .5 ? 1. : 0.;
    if (mFirstTank) { mTankWeight = tank; mFirstTank = false; }
    else if (tank == 1. && mTankWeight == 0.) mChirp.Clear();
    else if (tank == 0. && mTankWeight == 1.) ClearClassic();
    const double tankStep = 1. / (.03 * mRate);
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
            mFeedback[t] = std::pow(.001, (kTankLength[t] + .009) / c[0]);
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
      const double weight = mTankWeight * mTankWeight * (3. - 2. * mTankWeight);
      const double live = mDrain.Tick(draining);
      double wetLeft = 0., wetRight = 0.;
      for (int tank = 0; tank < 3 && mTankWeight < 1.; ++tank)
      {
        const double tap = mTank[tank].ReadInRange(mTankTap[tank]);
        mDamp[tank] = grid_fx::Flush(tap + mDamping * (mDamp[tank] - tap));
        double wave = .4 * (1. - weight) * (pan[tank] * send[0] + (1. - pan[tank]) * send[1]) + mFeedback[tank] * live * mDamp[tank];
        for (int section = 0; section < 16; ++section)
        {
          auto& allpass = mDispersion[tank][section];
          const double a = .15 + .5 * c[2] * .01;
          const double delayed = allpass.ReadCubicInRange(mStretch[tank][section]);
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
        const double chirpGain = weight * kChirpInput;
        const auto springs = mChirp.Tick({chirpGain * (springPan[0] * send[0] + (1. - springPan[0]) * send[1]),
                                          chirpGain * (springPan[1] * send[0] + (1. - springPan[1]) * send[1])}, live);
        const double chirpLeft = springPan[0] * springs[0] + springPan[1] * springs[1];
        const double chirpRight = (1. - springPan[0]) * springs[0] + (1. - springPan[1]) * springs[1];
        wetLeft += weight * (chirpLeft - wetLeft);
        wetRight += weight * (chirpRight - wetRight);
      }
      const double mid = .5 * (wetLeft + wetRight), side = .5 * (wetLeft - wetRight) * width;
      const double mix = c[3] * .01, output = mOutput(c[4] * .05, [](double x) { return std::pow(10., x); });
      left[i] = mMixLaw.Apply(((1. - mix) * dry[0] + mix * (mid + side)) * output, dry[0], mix, output);
      if (right)
        right[i] = mMixLaw.Apply(((1. - mix) * dry[1] + mix * (mid - side)) * output, dry[1], mix, output);
    }
  }
  void Clear()
  {
    ClearClassic();
    mChirp.Clear();
    for (auto& line : mPredelay) line.Clear();
    mInputLow = {}; mDrivePrev = {}; mDriveLogCosh = {}; mTankWeight = 0.; mFirstTank = true;
  }
  bool ReadsFit() const { return mChirp.ReadsFit(); }

private:
  // Matches the Dispersive tank's wet level to Classic's on played material.
  static constexpr double kChirpInput = .88;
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
  static constexpr std::array<double, 3> kTankLength{.0473, .0617, .0791};
  std::array<grid_fx::DelayLine, 3> mTank;
  std::array<grid_fx::DelayLine::FractionalTap, 3> mTankTap;
  using DispersionLine = grid_fx::BasicDelayLine<double, true>;
  std::array<std::array<DispersionLine, 16>, 3> mDispersion;
  std::array<std::array<DispersionLine::FractionalTap, 16>, 3> mStretch{};
  std::array<double, 2> mInputLow{}, mDrivePrev{}, mDriveLogCosh{};
  std::array<double, 3> mDamp{}, mFeedback{};
  grid_fx::Memo mDrive, mOutput;
  double mRate = 48000., mDamping = 0., mHpCoeff = 0.;
  double mLastTone = -1., mLastDecay = -1., mLastDrip = -1.;
  int mCounter = 0;
};
