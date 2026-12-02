#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <type_traits>
#include "../AudioDSPTools/dsp/RecursiveLinearFilter.h"

struct EQControls
{
  double bass = 0., mid = 0., treble = 0., highPass = 0., lowPass = 20000., presence = 0.;
  double irLevel = -18.;
  double midFrequency = 800.;
};

// First-order bilinear Butterworth high/low-pass (6 dB/octave, -3.01 dB at cutoff).
template <bool HighPass>
class OnePoleCutCoefficients : public recursive_linear_filter::Biquad
{
public:
  void SetParams(const recursive_linear_filter::BiquadParams& params) override
  {
    const double g = std::tan(.5 * params.GetOmega0());
    if constexpr (HighPass)
      this->_AssignCoefficients(1. + g, g - 1., 0., 1., -1., 0.);
    else
      this->_AssignCoefficients(1. + g, g - 1., 0., g, g, 0.);
  }
};

// RBJ Audio EQ Cookbook low/high-pass equations (12 dB/octave, Butterworth Q).
// Mathematical formulas: https://www.w3.org/TR/audio-eq-cookbook/
// Formula reference copyright (c) 2021 W3C (MIT, ERCIM, Keio, Beihang).
// New C++ implementation; reference notice retained in ThirdPartyNotices.txt.
template <bool HighPass>
class CutCoefficients : public recursive_linear_filter::Biquad
{
public:
  void SetParams(const recursive_linear_filter::BiquadParams& params) override
  {
    const double omega = params.GetOmega0(), cosine = params.GetCosW(omega), alpha = params.GetAlpha(omega);
    const double b0 = (1. + (HighPass ? cosine : -cosine)) * .5;
    this->_AssignCoefficients(1. + alpha, -2. * cosine, 1. - alpha, b0, (HighPass ? -2. : 2.) * b0, b0);
  }
};

// Passive 3-pole RC amp tone stack (Blackface AB763, Plexi 1959, Top Boost AC30).
// Original C++ bilinear discretization of the classic TMB passive network (Yeh & Smith,
// DAFx-06 topology; no third-party code). Loudness-normalized so noon (0/0/0 dB) sits
// near unity perceived gain while preserving authentic interactive Bass/Mid/Treble curves.
class PassiveToneStack
{
public:
  struct Spec
  {
    double r4, r1, rt, rb, rm, c1, c2, c3, norm;
  };
  static constexpr Spec SpecFor(int voicing)
  {
    if (voicing == 1) // Blackface (AB763 Twin/Deluxe Reverb)
      return {38.e3, 100.e3, 250.e3, 250.e3, 10.e3, 250.e-12, 100.e-9, 47.e-9, 5.53350109};
    if (voicing == 2) // Plexi (1959 Super Lead / JTM45)
      return {1.3e3, 33.e3, 250.e3, 1.e6, 25.e3, 470.e-12, 22.e-9, 22.e-9, 1.76197605};
    // Top Boost (AC30 interactive tone stack with variable mid)
    return {1.3e3, 100.e3, 1.e6, 1.e6, 22.e3, 50.e-12, 22.e-9, 22.e-9, 3.36511569};
  }
  void Reset() { mX = {}; mY = {}; }
  void Configure(double rate, int voicing, double bassDB, double midDB, double trebleDB, double midFreq)
  {
    const auto s = SpecFor(voicing);
    const double scale = 800. / std::clamp(midFreq, 100., 4000.);
    const double c1 = s.c1 * scale, c2 = s.c2 * scale, c3 = s.c3 * scale;
    const double ub = (std::clamp(bassDB, -12., 12.) + 12.) / 24.;
    const double um = (std::clamp(midDB, -12., 12.) + 12.) / 24.;
    const double ut = (std::clamp(trebleDB, -12., 12.) + 12.) / 24.;
    const double b = .04 + .96 * ub * ub; // Audio-taper bass pot
    const double m = .04 + .96 * um;
    const double t = .04 + .96 * ut;
    const double rb = b * s.rb, rm = m * s.rm;
    const double r1 = s.r1, r4 = s.r4, rt = s.rt;
    const double c = 2. * std::max(1., rate), cSq = c * c, cCu = cSq * c;
    const double b1 = (t * c1 * rt + (c1 + c2) * rb + (c1 + c2 + c3) * rm) * c;
    const double b2 = (c1 * c2 * (t * r1 * rt + (r1 + rt) * (rb + rm))
                     + c1 * c3 * (t * r1 * rt + r1 * rb + (r1 + rt + rb) * rm)
                     + c2 * c3 * rb * rm) * cSq;
    const double b3 = (c1 * c2 * c3 * rb * (t * r1 * rt + (r1 + rt) * rm)) * cCu;
    const double a0 = 1.;
    const double a1 = (c1 * (r4 + rt + rb + rm) + c2 * (r1 + r4 + rb + rm) + c3 * (r1 + r4 + rm)) * c;
    const double a2 = (c1 * c2 * (r1 * r4 + rt * (r1 + r4) + (r1 + rt) * (rb + rm))
                     + c1 * c3 * (r1 * r4 + rt * (r1 + r4) + (r1 + r4) * rb + (r1 + rt + rb) * rm)
                     + c2 * c3 * rb * (r1 + r4 + rm)) * cSq;
    const double a3 = (c1 * c2 * c3 * rb * (r1 * r4 + rt * (r1 + r4) + (r1 + rt) * rm)) * cCu;
    const double A0 = a0 + a1 + a2 + a3;
    const double inv = 1. / A0;
    const double gain = inv * s.norm;
    mB = {(b1 + b2 + b3) * gain, (b1 - b2 - 3. * b3) * gain, (-b1 - b2 + 3. * b3) * gain, (-b1 + b2 - b3) * gain};
    mA = {(3. * a0 + a1 - a2 - 3. * a3) * inv, (3. * a0 - a1 - a2 + 3. * a3) * inv, (a0 - a1 + a2 - a3) * inv};
  }
  double Tick(double x)
  {
    // Direct Form I keeps state in coefficient-independent input/output histories so
    // live Mid freq and Bass/Mid/Treble automation never injects state-mismatch bursts.
    const double y = mB[0] * x + mB[1] * mX[0] + mB[2] * mX[1] + mB[3] * mX[2]
                     - mA[0] * mY[0] - mA[1] * mY[1] - mA[2] * mY[2];
    if (!std::isfinite(y)) { mX = {}; mY = {}; return 0.; }
    mX[2] = mX[1]; mX[1] = mX[0]; mX[0] = x;
    mY[2] = mY[1]; mY[1] = mY[0]; mY[0] = std::abs(y) < 1.e-30 ? 0. : y;
    return mY[0];
  }
  std::complex<double> At(double hz, double rate) const
  {
    const auto z = std::polar(1., -2. * 3.14159265358979323846 * hz / rate);
    const auto num = mB[0] + z * (mB[1] + z * (mB[2] + z * mB[3]));
    const auto den = 1. + z * (mA[0] + z * (mA[1] + z * mA[2]));
    return num / den;
  }

private:
  std::array<double, 4> mB{};
  std::array<double, 3> mA{}, mX{}, mY{};
};

// Reuse MIT AudioDSPTools' coefficient implementations, with scalar histories instead
// of its multichannel buffer API. Coefficient updates and ticks allocate nothing.
template <class Filter>
class ScalarFilter : public Filter
{
  static_assert(std::is_base_of_v<recursive_linear_filter::Biquad, Filter>,
                "ScalarFilter has exactly two input/output history samples and requires a biquad");
public:
  void Reset()
  {
    mX = {};
    mY = {};
  }
  double Tick(double x)
  {
    double y = this->mInputCoefficients[0] * x;
    // Biquad fixes both coefficient arrays at three entries. Preserve the
    // accumulation order without dynamic vector-size loops on every sample.
    y += this->mInputCoefficients[1] * mX[0];
    y += this->mInputCoefficients[2] * mX[1];
    y += this->mOutputCoefficients[1] * mY[0];
    y += this->mOutputCoefficients[2] * mY[1];
    if (!std::isfinite(y))
    {
      mX = {};
      mY = {};
      return 0.;
    }
    mX[1] = mX[0];
    mX[0] = x;
    mY[1] = mY[0];
    mY[0] = std::abs(y) < 1.e-30 ? 0. : y;
    return mY[0];
  }
  const std::array<double, 2>& StateX() const { return mX; }
  const std::array<double, 2>& StateY() const { return mY; }

private:
  std::array<double, 2> mX{}, mY{};
};

// Lightweight value-type 1-pole and 2-pole cut filters (zero heap/vtable footprint inside ChannelDSP).
struct OnePoleFilter
{
  void Reset() { mX1 = mY1 = 0.; }
  void Configure(double rate, double hz, bool highPass)
  {
    const double g = std::tan(3.14159265358979323846 * std::min(hz, .49 * rate) / std::max(1., rate));
    const double inv = 1. / (1. + g);
    mB0 = (highPass ? 1. : g) * inv;
    mB1 = (highPass ? -1. : g) * inv;
    mA1 = (1. - g) * inv;
  }
  double Tick(double x)
  {
    const double y = mB0 * x + mB1 * mX1 + mA1 * mY1;
    if (!std::isfinite(y)) { mX1 = mY1 = 0.; return 0.; }
    mX1 = x;
    mY1 = std::abs(y) < 1.e-30 ? 0. : y;
    return mY1;
  }
  double mB0 = 1., mB1 = 0., mA1 = 0., mX1 = 0., mY1 = 0.;
};

struct RawCutBiquad
{
  void Reset() { mX = {}; mY = {}; }
  void Configure(double rate, double hz, double q, bool highPass)
  {
    const double omega = 2. * 3.14159265358979323846 * std::min(hz, .49 * rate) / std::max(1., rate);
    const double cosine = std::cos(omega), alpha = std::sin(omega) / (2. * q);
    const double inv = 1. / (1. + alpha);
    const double b0 = (1. + (highPass ? cosine : -cosine)) * .5 * inv;
    mB = {b0, (highPass ? -2. : 2.) * b0, b0};
    mA = {2. * cosine * inv, -(1. - alpha) * inv};
  }
  double Tick(double x)
  {
    double y = mB[0] * x + mB[1] * mX[0] + mB[2] * mX[1] + mA[0] * mY[0] + mA[1] * mY[1];
    if (!std::isfinite(y)) { mX = {}; mY = {}; return 0.; }
    mX[1] = mX[0]; mX[0] = x;
    mY[1] = mY[0]; mY[0] = std::abs(y) < 1.e-30 ? 0. : y;
    return mY[0];
  }
  std::array<double, 3> mB{1., 0., 0.};
  std::array<double, 2> mA{}, mX{}, mY{};
};

class SlotEQ
{
public:
  // Butterworth Q values for 12, 18 and 24 dB/oct cascades (all -3.01 dB at cutoff).
  static constexpr double kQ12 = .7071067811865476;
  static constexpr double kQ24A = .5411961001461970;
  static constexpr double kQ24B = 1.3065629648763766;

  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mSmoothing = std::exp(-1. / (.005 * mRate));
    mFadeStep = 1. / std::max(1., .01 * mRate);
    mBass.Reset();
    mMid.Reset();
    mTreble.Reset();
    mStack.Reset();
    mPrevStack.Reset();
    mHP.Reset();
    mLP.Reset();
    mHP1.Reset();
    mLP1.Reset();
    mHP2.Reset();
    mLP2.Reset();
    mPrevHP.Reset();
    mPrevLP.Reset();
    mPrevHP1.Reset();
    mPrevLP1.Reset();
    mPrevHP2.Reset();
    mPrevLP2.Reset();
    mVoicing = 0;
    mSlope = 1;
    mFadeFrom = 0;
    mFade = 1.;
    mFirst = true;
    mDirty = false;
    mCounter = 0;
  }
  void Process(double* samples, int frames, bool cuts, const EQControls& c, int toneVoicing = 0, int cutSlope = 1)
  {
    const int voicing = cuts ? 0 : std::clamp(toneVoicing, 0, 3);
    const int slope = cuts ? std::clamp(cutSlope, 0, 3) : 1;
    const std::array<double, 4> target =
      cuts ? std::array<double, 4>{std::clamp(c.highPass, 0., 300.), std::clamp(c.lowPass, 2000., 20000.),
                                   std::clamp(c.presence, -6., 6.), 800.}
           : std::array<double, 4>{
               std::clamp(c.bass, -12., 12.), std::clamp(c.mid, -12., 12.), std::clamp(c.treble, -12., 12.), std::clamp(c.midFrequency, 100., 4000.)};
    if (mFirst)
    {
      mCurrent = target;
      mVoicing = voicing;
      mSlope = slope;
      mFadeFrom = cuts ? slope : voicing;
      mFade = 1.;
      mHPMix = target[0] > 0. ? 1. : 0.;
      mLPMix = target[1] < 20000. ? 1. : 0.;
      Update(cuts);
      mFirst = false;
    }
    else if (!cuts && voicing != mVoicing)
    {
      if (mVoicing != 0) mPrevStack = mStack;
      mFadeFrom = mVoicing;
      mVoicing = voicing;
      mFade = 0.;
      if (mVoicing == 0) { mBass.Reset(); mMid.Reset(); mTreble.Reset(); }
      else mStack.Reset();
      Update(false);
    }
    else if (cuts && slope != mSlope)
    {
      mPrevHP.Reset(); mPrevLP.Reset();
      mPrevHP1 = mHP1; mPrevLP1 = mLP1;
      mPrevHP2 = mHP2; mPrevLP2 = mLP2;
      if (mSlope == 1 || mSlope == 2 || mSlope == 3)
      {
        const double hpHz = std::max(1., mCurrent[0]), lpHz = std::min(.49 * mRate, mCurrent[1]);
        const double q = mSlope == 1 ? kQ12 : mSlope == 2 ? 1. : kQ24A;
        mPrevHP.Configure(mRate, hpHz, q, true);
        mPrevLP.Configure(mRate, lpHz, q, false);
        mPrevHP.mX = mHP.StateX(); mPrevHP.mY = mHP.StateY();
        mPrevLP.mX = mLP.StateX(); mPrevLP.mY = mLP.StateY();
      }
      mFadeFrom = mSlope;
      mSlope = slope;
      mFade = 0.;
      mHP.Reset(); mLP.Reset();
      mHP1.Reset(); mLP1.Reset();
      mHP2.Reset(); mLP2.Reset();
      Update(true);
    }
    for (int i = 0; i < frames; ++i)
    {
      bool changed = false;
      for (int j = 0; j < 4; ++j)
      {
        const double next =
          std::abs(mCurrent[j] - target[j]) < 1.e-7 ? target[j] : target[j] + mSmoothing * (mCurrent[j] - target[j]);
        changed |= next != mCurrent[j];
        mCurrent[j] = next;
      }
      mDirty |= changed;
      if (mCounter++ == 0 && mDirty)
      {
        Update(cuts);
        mDirty = false;
      }
      mCounter %= 16;
      if (cuts)
      {
        mHPMix = Approach(mHPMix, target[0] > 0. ? 1. : 0.);
        mLPMix = Approach(mLPMix, target[1] < 20000. ? 1. : 0.);
        const double in = samples[i];
        double out = 0.;
        if (mSlope == 1 && mFade >= 1.)
        {
          // Exact released 12 dB/oct Butterworth path.
          const double hp = mHP.Tick(in);
          const double x = in + mHPMix * (hp - in);
          const double lp = mLP.Tick(x);
          out = x + mLPMix * (lp - x);
        }
        else
        {
          out = TickCuts(in, mSlope, mHP1, mHP, mHP2, mLP1, mLP, mLP2);
          if (mFade < 1.)
          {
            const double prev = TickCuts(in, mFadeFrom, mPrevHP1, mPrevHP, mPrevHP2, mPrevLP1, mPrevLP, mPrevLP2);
            mFade = std::min(1., mFade + mFadeStep);
            out = prev + mFade * (out - prev);
          }
        }
        samples[i] = mTreble.Tick(out);
      }
      else
      {
        const double in = samples[i];
        if (mVoicing == 0 && mFade >= 1.)
          samples[i] = mTreble.Tick(mMid.Tick(mBass.Tick(in)));
        else if (mFade >= 1.)
          samples[i] = mStack.Tick(in);
        else
        {
          const double activeOut = (mVoicing == 0 || mFadeFrom == 0) ? mTreble.Tick(mMid.Tick(mBass.Tick(in))) : 0.;
          const double prev = mFadeFrom == 0 ? activeOut : mPrevStack.Tick(in);
          const double next = mVoicing == 0 ? activeOut : mStack.Tick(in);
          mFade = std::min(1., mFade + mFadeStep);
          samples[i] = prev + mFade * (next - prev);
        }
      }
    }
  }

private:
  template <class HPBiquad, class LPBiquad>
  double TickCuts(double in, int slope,
                  OnePoleFilter& hp1, HPBiquad& hp, RawCutBiquad& hp2,
                  OnePoleFilter& lp1, LPBiquad& lp, RawCutBiquad& lp2) const
  {
    double hpOut = in;
    if (slope == 0) hpOut = hp1.Tick(in);
    else if (slope == 1) hpOut = hp.Tick(in);
    else if (slope == 2) hpOut = hp.Tick(hp1.Tick(in));
    else hpOut = hp2.Tick(hp.Tick(in));
    const double x = in + mHPMix * (hpOut - in);
    double lpOut = x;
    if (slope == 0) lpOut = lp1.Tick(x);
    else if (slope == 1) lpOut = lp.Tick(x);
    else if (slope == 2) lpOut = lp.Tick(lp1.Tick(x));
    else lpOut = lp2.Tick(lp.Tick(x));
    return x + mLPMix * (lpOut - x);
  }
  double Approach(double value, double target) const
  {
    const double step = 1. / (.005 * mRate);
    return value < target ? std::min(target, value + step) : std::max(target, value - step);
  }
  void Update(bool cuts)
  {
    const auto frequency = [this](double hz) { return std::min(hz, .4 * mRate); };
    if (cuts)
    {
      const double hpHz = std::max(1., mCurrent[0]), lpHz = std::min(.49 * mRate, mCurrent[1]);
      using Params = recursive_linear_filter::BiquadParams;
      if (mSlope == 0 || mSlope == 2) { mHP1.Configure(mRate, hpHz, true); mLP1.Configure(mRate, lpHz, false); }
      if (mSlope == 1)
      {
        mHP.SetParams(Params(mRate, hpHz, kQ12, 0.));
        mLP.SetParams(Params(mRate, lpHz, kQ12, 0.));
      }
      else if (mSlope == 2)
      {
        mHP.SetParams(Params(mRate, hpHz, 1., 0.));
        mLP.SetParams(Params(mRate, lpHz, 1., 0.));
      }
      else if (mSlope == 3)
      {
        mHP.SetParams(Params(mRate, hpHz, kQ24A, 0.));
        mHP2.Configure(mRate, hpHz, kQ24B, true);
        mLP.SetParams(Params(mRate, lpHz, kQ24A, 0.));
        mLP2.Configure(mRate, lpHz, kQ24B, false);
      }
      if (mFade < 1.)
      {
        if (mFadeFrom == 0 || mFadeFrom == 2) { mPrevHP1.Configure(mRate, hpHz, true); mPrevLP1.Configure(mRate, lpHz, false); }
        if (mFadeFrom >= 1)
        {
          const double q = mFadeFrom == 1 ? kQ12 : mFadeFrom == 2 ? 1. : kQ24A;
          mPrevHP.Configure(mRate, hpHz, q, true);
          mPrevLP.Configure(mRate, lpHz, q, false);
        }
        if (mFadeFrom == 3)
        {
          mPrevHP2.Configure(mRate, hpHz, kQ24B, true);
          mPrevLP2.Configure(mRate, lpHz, kQ24B, false);
        }
      }
      mTreble.SetParams(Params(mRate, frequency(3500.), .707, mCurrent[2]));
    }
    else
    {
      if (mVoicing == 0 || (mFade < 1. && mFadeFrom == 0))
      {
        mBass.SetParams(recursive_linear_filter::BiquadParams(mRate, frequency(150.), .707, mCurrent[0]));
        mMid.SetParams(recursive_linear_filter::BiquadParams(mRate, frequency(mCurrent[3]), .7, mCurrent[1]));
        mTreble.SetParams(recursive_linear_filter::BiquadParams(mRate, frequency(3000.), .707, mCurrent[2]));
      }
      if (mVoicing != 0)
        mStack.Configure(mRate, mVoicing, mCurrent[0], mCurrent[1], mCurrent[2], mCurrent[3]);
      if (mFade < 1. && mFadeFrom != 0)
        mPrevStack.Configure(mRate, mFadeFrom, mCurrent[0], mCurrent[1], mCurrent[2], mCurrent[3]);
    }
  }
  ScalarFilter<recursive_linear_filter::LowShelf> mBass;
  ScalarFilter<recursive_linear_filter::Peaking> mMid;
  ScalarFilter<recursive_linear_filter::HighShelf> mTreble;
  PassiveToneStack mStack, mPrevStack;
  ScalarFilter<CutCoefficients<true>> mHP;
  ScalarFilter<CutCoefficients<false>> mLP;
  RawCutBiquad mHP2, mLP2, mPrevHP, mPrevLP, mPrevHP2, mPrevLP2;
  OnePoleFilter mHP1, mLP1, mPrevHP1, mPrevLP1;
  std::array<double, 4> mCurrent{};
  double mRate = 48000., mSmoothing = 0., mHPMix = 0., mLPMix = 0.;
  double mFade = 1., mFadeStep = 0.;
  int mCounter = 0, mVoicing = 0, mSlope = 1, mFadeFrom = 0;
  bool mFirst = true, mDirty = false;
};
