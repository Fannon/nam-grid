#pragma once
#include "dsp/OversampledMix.h"
#include "dsp/PeakingEQ.h"
#include "SlotEQ.h"
#include "dsp/StateVariableFilter.h"
#include "dsp/HalfbandOversampling.h"
#include "EffectParameters.h"
#include "SlotTimeEffects.h"

// Reuses the same MIT AudioDSPTools peak coefficients and smoothed cut filters as SlotEQ.
class NotchCoefficients : public recursive_linear_filter::Biquad
{
public:
  void SetParams(const recursive_linear_filter::BiquadParams& p) override
  {
    const double omega = p.GetOmega0(), cosine = p.GetCosW(omega), alpha = p.GetAlpha(omega);
    _AssignCoefficients(1. + alpha, -2. * cosine, 1. - alpha, 1., -2. * cosine, 1.);
  }
};
// RBJ band-pass with constant 0 dB peak gain.
class BandPassCoefficients : public recursive_linear_filter::Biquad
{
public:
  void SetParams(const recursive_linear_filter::BiquadParams& p) override
  {
    const double omega = p.GetOmega0(), cosine = p.GetCosW(omega), alpha = p.GetAlpha(omega);
    _AssignCoefficients(1. + alpha, -2. * cosine, 1. - alpha, alpha, 0., -alpha);
  }
};
// Parametric EQ end bands. Reuses the RBJ coefficient implementations above and
// in MIT AudioDSPTools. Frequencies, Q and shelf gain smooth over 5 ms; changing
// Cut/Shelf crossfades between independently maintained filter histories.
class SlotParametricCuts
{
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mSmoothing = std::exp(-1. / (.005 * mRate));
    mCurrent = {0., 20000., .7071067811865476, .7071067811865476, 0.};
    mHP.Reset(); mLP.Reset(); mShelf.Reset();
    mHPMix = mLPMix = mShelfMix = 0.; mCounter = 0; mDirty = false;
    Update();
  }
  void Process(double* samples, int frames, const UtilityControls& c, const EQControls& eq)
  {
    const std::array<double, 5> target{std::clamp(eq.highPass, 0., 300.), std::clamp(eq.lowPass, 2000., 20000.),
      std::clamp(c.paramLowQ, .1, 4.), std::clamp(c.paramHighQ, .1, 4.), std::clamp(c.paramShelfGain, -12., 12.)};
    for (int i = 0; i < frames; ++i)
    {
      for (size_t j = 0; j < target.size(); ++j)
      {
        const double next = std::abs(mCurrent[j] - target[j]) < 1.e-7 ? target[j]
          : target[j] + mSmoothing * (mCurrent[j] - target[j]);
        mDirty |= next != mCurrent[j]; mCurrent[j] = next;
      }
      if (mCounter++ == 0 && mDirty) { Update(); mDirty = false; }
      mCounter %= 16;
      mHPMix = Approach(mHPMix, target[0] > 0. ? 1. : 0.);
      mLPMix = Approach(mLPMix, target[1] < 20000. ? 1. : 0.);
      mShelfMix = Approach(mShelfMix, c.paramLowMode == 1 ? 1. : 0.);
      const double hp = mHP.Tick(samples[i]), shelf = mShelf.Tick(samples[i]);
      const double low = hp + mShelfMix * (shelf - hp);
      const double x = samples[i] + mHPMix * (low - samples[i]);
      const double lp = mLP.Tick(x);
      samples[i] = x + mLPMix * (lp - x);
    }
  }
private:
  double Approach(double value, double target) const
  { return value + std::clamp(target - value, -1. / (.005 * mRate), 1. / (.005 * mRate)); }
  void Update()
  {
    using Params = recursive_linear_filter::BiquadParams;
    const double low = std::min(std::max(1., mCurrent[0]), .4 * mRate);
    mHP.SetParams(Params(mRate, low, mCurrent[2], 0.));
    mShelf.SetParams(Params(mRate, low, mCurrent[2], mCurrent[4]));
    mLP.SetParams(Params(mRate, std::min(.49 * mRate, mCurrent[1]), mCurrent[3], 0.));
  }
  ScalarFilter<CutCoefficients<true>> mHP;
  ScalarFilter<CutCoefficients<false>> mLP;
  ScalarFilter<recursive_linear_filter::LowShelf> mShelf;
  std::array<double, 5> mCurrent{};
  double mRate = 48000., mSmoothing = 0., mHPMix = 0., mLPMix = 0., mShelfMix = 0.;
  int mCounter = 0;
  bool mDirty = false;
};

class SlotParametricEQ
{
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mSmoothing = std::exp(-1. / (.005 * mRate));
    mCurrent = {800., 0., .7};
    mBell = {};
    mNotch = {};
    mMode = 0.;
    Update();
    mCuts.Reset(rate);
  }
  void Process(double* samples, int frames, const UtilityControls& c, EQControls cuts)
  {
    mCuts.Process(samples, frames, c, cuts);
    const std::array<double, 3> target{
      std::clamp(c.frequency, 20., 20000.), std::clamp(c.gain, -12., 12.), std::clamp(c.q, .1, 20.)};
    for (int i = 0; i < frames; ++i)
    {
      bool moved = false;
      for (int j = 0; j < 3; ++j)
      {
        const double next =
          std::abs(mCurrent[j] - target[j]) < 1.e-7 ? target[j] : target[j] + mSmoothing * (mCurrent[j] - target[j]);
        moved |= next != mCurrent[j];
        mCurrent[j] = next;
      }
      if (moved) Update();
      const double bell = mBell.Tick(samples[i], mBellCoeffs), notch = mNotch.Tick(samples[i], mNotchCoeffs);
      mMode += std::clamp((c.eqMode >= .5 ? 1. : 0.) - mMode, -1. / (.005 * mRate), 1. / (.005 * mRate));
      samples[i] = bell + mMode * (notch - bell);
    }
  }

private:
  void Update()
  {
    const double g = std::tan(grid_fx::pi * std::min(mCurrent[0], .4 * mRate) / mRate);
    const double k = 1. / mCurrent[2];
    const double gain = std::pow(10., mCurrent[1] * .05);
    mBellCoeffs = grid_peaking::Coefficients::Make(g, k, gain);
    mNotchCoeffs = grid_peaking::Coefficients::MakeNotch(g, k);
  }
  grid_peaking::State mBell{}, mNotch{};
  grid_peaking::Coefficients mBellCoeffs{}, mNotchCoeffs{};
  SlotParametricCuts mCuts;
  std::array<double, 3> mCurrent{};
  double mRate = 48000., mSmoothing = 0.;
  double mMode = 0.;
};

class SlotBoost
{
public:
  static int FactorForRate(double rate) { return rate < 88200. ? 4 : rate < 176400. ? 2 : 1; }
  static std::complex<double> AntialiasResponse(double hz, double rate)
  {
    const int factor = FactorForRate(rate);
    const auto filter = factor == 4 ? grid_oversampling::FIR<4, 32>::Response(hz, factor * rate)
                      : factor == 2 ? grid_oversampling::FIR<2, 32>::Response(hz, factor * rate)
                                    : std::complex<double>(1.);
    return filter * filter;
  }
  static double Shape(double input, double gain, double headroom, double bias)
  {
    const double offset = std::tanh(bias);
    const double u = input * gain / headroom;
    return headroom * (std::tanh(u + bias) - offset) / (1. - offset * offset);
  }
  static double Transfer(double input, int voicing, double gain, double extraBias = 0.)
  {
    if (voicing == 1) return Shape(input, gain, 1.6, .22);
    if (voicing == 2) return Shape(input, gain, .95, std::min(.55, .28 + extraBias));
    return input * gain;
  }
  // Explicit factor is an offline comparison hook for aliasing tests (and factor=1 lets
  // SlotTubeBoost reuse SlotBoost for linear pre-tone without allocating oversamplers).
  void Reset(double rate, int factor = 0)
  {
    mRate = std::isfinite(rate) ? std::clamp(rate, 1., 1'000'000.) : 48000.;
    mFactor = factor == 1 || factor == 2 || factor == 4 ? factor : FactorForRate(mRate);
    if (mFactor == 2)
    {
      mOversample4.reset();
      if (!mOversample2) mOversample2 = std::make_unique<grid_oversampling::FIR<2, 32>>();
      mOversample2->Reset();
    }
    else if (mFactor == 4)
    {
      mOversample2.reset();
      if (!mOversample4) mOversample4 = std::make_unique<grid_oversampling::FIR<4, 32>>();
      mOversample4->Reset();
    }
    else
    {
      mOversample2.reset();
      mOversample4.reset();
    }
    mSmooth = std::exp(-1. / (.005 * mRate));
    mFadeStep = 1. / std::max(1., .01 * mRate);
    mDCCoefficient = std::exp(-2. * 3.14159265358979323846 * 5. / mRate);
    mEnvAttack = std::exp(-1. / (.003 * mRate));
    mEnvRelease = std::exp(-1. / (.06 * mRate));
    mGain = 1.;
    mTilt = 0.;
    mDC = mEnv = 0.;
    mCount = 0;
    mVoicing = mPrevVoicing = 0;
    mFade = 1.;
    mFirst = true;
    mLow.Reset();
    mHigh.Reset();
    mMid.Reset(); mMidGain = 0.;
    mJfetLow.Reset(); mJfetHigh.Reset();
    mRangeHP.Reset(); mRangeBell.Reset(); mRangeLP.Reset();
    using Params = recursive_linear_filter::BiquadParams;
    mJfetLow.SetParams(Params(mRate, std::min(180., .4 * mRate), .707, 1.5));
    mJfetHigh.SetParams(Params(mRate, std::min(3200., .4 * mRate), .707, 1.2));
    mRangeHP.Configure(mRate, std::min(420., .4 * mRate), true);
    mRangeBell.SetParams(Params(mRate, std::min(2400., .4 * mRate), .65, 4.));
    mRangeLP.Configure(mRate, std::min(8500., .45 * mRate), false);
    Update();
    mCoefficientsDirty = false;
    mCut.Reset(mRate);
    mCut.Process(nullptr, 0, true, {});
  }
  void Process(double* samples, int frames, const UtilityControls& c, const EQControls& eq)
  {
    ProcessScalars(samples, frames, c.boost, c.tilt, c.extra.boostMidGain, c.boostVoicing, eq.highPass);
  }
  void ProcessScalars(double* samples, int frames, double boostDb, double tiltDb, double midGainDb, int boostVoicing, double highPassHz)
  {
    EQControls cuts;
    cuts.highPass = highPassHz;
    mCut.Process(samples, frames, true, cuts);
    const double gain = std::pow(10., (std::isfinite(boostDb) ? std::clamp(boostDb, 0., 18.) : 0.) * .05);
    const double tilt = std::isfinite(tiltDb) ? std::clamp(tiltDb, -6., 6.) : 0.;
    const double midGain = std::isfinite(midGainDb) ? std::clamp(midGainDb, -12., 12.) : 0.;
    const int voicing = std::clamp(boostVoicing, 0, 2);
    if (mFirst)
    {
      mVoicing = mPrevVoicing = voicing;
      mFade = 1.;
      mFirst = false;
    }
    else if (voicing != mVoicing)
    {
      if (mVoicing == 0 && voicing != 0)
      {
        if (mOversample2) mOversample2->Reset();
        if (mOversample4) mOversample4->Reset();
        mDC = mEnv = 0.;
      }
      if (voicing == 1) { mJfetLow.Reset(); mJfetHigh.Reset(); }
      else if (voicing == 2) { mRangeHP.Reset(); mRangeBell.Reset(); mRangeLP.Reset(); }
      mPrevVoicing = mVoicing;
      mVoicing = voicing;
      mFade = 0.;
    }
    for (int i = 0; i < frames; ++i)
    {
      mGain = std::abs(mGain - gain) < 1.e-9 ? gain : gain + mSmooth * (mGain - gain);
      const double previousTilt = mTilt, previousMidGain = mMidGain;
      mTilt = std::abs(mTilt - tilt) < 1.e-7 ? tilt : tilt + mSmooth * (mTilt - tilt);
      mMidGain = std::abs(mMidGain - midGain) < 1.e-7 ? midGain : midGain + mSmooth * (mMidGain - midGain);
      mCoefficientsDirty |= mTilt != previousTilt || mMidGain != previousMidGain;
      if (mCount++ % 16 == 0 && mCoefficientsDirty)
      {
        Update();
        mCoefficientsDirty = false;
      }
      mCount %= 16;
      const double tilted = mHigh.Tick(mLow.Tick(samples[i]));
      // Keep mMid in the gain-scaled domain across every voicing and crossfade so
      // switching Clean <-> JFET/Rangemaster never rescales saved filter history.
      double out = tilted * mGain;
      const double mid = mMid.Tick(out);
      if (mMidGain != 0.) out = mid;
      if (mVoicing == 0 && mFade >= 1.)
      {
        // Exact released Clean Boost path.
        samples[i] = out;
        continue;
      }
      const double cleanOut = out;
      const auto voiceEQ = [&](int v, double x) {
        if (v == 1) return mJfetHigh.Tick(mJfetLow.Tick(x));
        if (v == 2) return mRangeLP.Tick(mRangeBell.Tick(mRangeHP.Tick(x)));
        return x;
      };
      double pre = 0., headroom = 1.6, bias = .22;
      if (mFade < 1.) mFade = std::min(1., mFade + mFadeStep);
      const bool needNonlin = mVoicing != 0 || mPrevVoicing != 0;
      double nonlinOut = cleanOut;
      if (needNonlin)
      {
        if (mVoicing != 0 && mPrevVoicing != 0 && mFade < 1.)
        {
          const double prevPre = voiceEQ(mPrevVoicing, cleanOut);
          const double nextPre = voiceEQ(mVoicing, cleanOut);
          pre = prevPre + mFade * (nextPre - prevPre);
          const double prevH = mPrevVoicing == 1 ? 1.6 : .95, nextH = mVoicing == 1 ? 1.6 : .95;
          headroom = prevH + mFade * (nextH - prevH);
          const double peak = std::min(2., std::abs(pre));
          mEnv = grid_fx::Flush(peak + (peak > mEnv ? mEnvAttack : mEnvRelease) * (mEnv - peak));
          const double rangeBias = std::min(.55, .28 + .14 * std::min(1., mEnv));
          const double prevB = mPrevVoicing == 1 ? .22 : rangeBias;
          const double nextB = mVoicing == 1 ? .22 : rangeBias;
          bias = prevB + mFade * (nextB - prevB);
        }
        else
        {
          const int activeV = mVoicing != 0 ? mVoicing : mPrevVoicing;
          pre = voiceEQ(activeV, cleanOut);
          headroom = activeV == 1 ? 1.6 : .95;
          if (activeV == 2)
          {
            const double peak = std::min(2., std::abs(pre));
            mEnv = grid_fx::Flush(peak + (peak > mEnv ? mEnvAttack : mEnvRelease) * (mEnv - peak));
            bias = std::min(.55, .28 + .14 * std::min(1., mEnv));
          }
          else bias = .22;
        }
        const double offset = mBiasOffset(bias, [](double v) { return std::tanh(v); });
        const double invSlope = 1. / (1. - offset * offset);
        const double invHeadroom = 1. / headroom;
        const auto shape = [&](double x) { return headroom * (std::tanh(x * invHeadroom + bias) - offset) * invSlope; };
        const double shaped = mFactor == 2 ? mOversample2->Tick(pre, shape)
                            : mFactor == 4 ? mOversample4->Tick(pre, shape) : shape(pre);
        mDC = shaped + mDCCoefficient * (mDC - shaped);
        if (std::abs(mDC) < 1.e-30) mDC = 0.;
        nonlinOut = shaped - mDC;
      }
      if (mFade >= 1. || (mVoicing != 0 && mPrevVoicing != 0))
        samples[i] = mVoicing == 0 ? cleanOut : nonlinOut;
      else
      {
        const double fromOut = mPrevVoicing == 0 ? cleanOut : nonlinOut;
        const double toOut = mVoicing == 0 ? cleanOut : nonlinOut;
        samples[i] = fromOut + mFade * (toOut - fromOut);
      }
    }
  }

private:
  void Update()
  {
    const double hz = std::min(800., .4 * mRate);
    mLow.SetParams(recursive_linear_filter::BiquadParams(mRate, hz, .707, -mTilt));
    mHigh.SetParams(recursive_linear_filter::BiquadParams(mRate, hz, .707, mTilt));
    mMid.SetParams(recursive_linear_filter::BiquadParams(mRate, std::min(800., .4 * mRate), .7, mMidGain));
  }
  std::unique_ptr<grid_oversampling::FIR<2, 32>> mOversample2;
  std::unique_ptr<grid_oversampling::FIR<4, 32>> mOversample4;
  ScalarFilter<recursive_linear_filter::LowShelf> mLow, mJfetLow;
  ScalarFilter<recursive_linear_filter::HighShelf> mHigh, mJfetHigh;
  ScalarFilter<recursive_linear_filter::Peaking> mMid, mRangeBell;
  OnePoleFilter mRangeHP, mRangeLP;
  grid_fx::Memo mBiasOffset;
  double mMidGain = 0.;
  SlotEQ mCut;
  double mSmooth = 0., mFadeStep = 0., mDCCoefficient = 0., mEnvAttack = 0., mEnvRelease = 0.;
  double mGain = 1., mTilt = 0., mDC = 0., mEnv = 0., mFade = 1., mRate = 48000.;
  int mCount = 0, mFactor = 1, mVoicing = 0, mPrevVoicing = 0;
  bool mCoefficientsDirty = false, mFirst = true;
};

// Original tube-inspired waveshaper: biased soft saturation with a DC blocker.
// This is a character boost, not a circuit model of a particular tube pedal.
class SlotTubeBoost
{
public:
  static double Transfer(double input, double drive, double bias)
  {
    const double offset=std::tanh(bias);
    return (std::tanh(input*drive+bias)-offset)/(1.-offset*offset);
  }
  static std::complex<double> AntialiasResponse(double hz, double rate)
  {
    const int factor = FactorForRate(rate);
    const auto filter = factor == 4 ? grid_oversampling::FIR<4, 32>::Response(hz, factor * rate)
                      : factor == 2 ? grid_oversampling::FIR<2, 32>::Response(hz, factor * rate)
                                    : std::complex<double>(1.);
    return filter * filter;
  }
  static int FactorForRate(double rate) { return rate < 88200. ? 4 : rate < 176400. ? 2 : 1; }
  // The explicit factor is an offline comparison hook for the aliasing tests,
  // not a saved control; production always uses FactorForRate.
  void Reset(double rate, int factor = 0)
  {
    mRate = std::max(1., rate);
    mFactor = factor == 1 || factor == 2 || factor == 4 ? factor : FactorForRate(rate);
    if (mFactor == 2)
    {
      mOversample4.reset(); mDry4.reset();
      if (!mOversample2) mOversample2 = std::make_unique<grid_oversampling::FIR<2, 32>>();
      if (!mDry2) mDry2 = std::make_unique<grid_oversampling::LinearReference<2>>();
      mOversample2->Reset(); mDry2->Reset();
    }
    else if (mFactor == 4)
    {
      mOversample2.reset(); mDry2.reset();
      if (!mOversample4) mOversample4 = std::make_unique<grid_oversampling::FIR<4, 32>>();
      if (!mDry4) mDry4 = std::make_unique<grid_oversampling::LinearReference<4>>();
      mOversample4->Reset(); mDry4->Reset();
    }
    else
    {
      mOversample2.reset(); mOversample4.reset();
      mDry2.reset(); mDry4.reset();
    }
    mMixBypass.Reset(mRate);
    mTone.Reset(rate, 1);
    mSmooth = std::exp(-1. / (.005 * std::max(1., rate)));
    mDCCoefficient = std::exp(-2. * 3.14159265358979323846 * 5. / std::max(1., rate));
    mGridAttack = std::exp(-1. / (.003 * mRate));
    mGridRelease = std::exp(-1. / (.06 * mRate));
    mDrive = 1.;
    mBias = mDC = mGridEnv = 0.;
    mMix = 1.;
    mOutput = 1.; mPostLow = 0.; mPostCut.Reset(rate);
  }
  void Process(double* samples, const double* dry, int frames, const UtilityControls& c, const EQControls& eq)
  {
    mPostCut.Target({c.extra.tubeHighCut}, uTubeHighCut);
    mTone.ProcessScalars(samples, frames, 0., c.tilt, 0., 0, eq.highPass);
    const double drive = std::pow(10., std::clamp(c.tube[0], 0., 24.) * .05);
    const double bias = .35 * std::clamp(c.tube[1] * .01, 0., 1.);
    const double mix = std::clamp(c.tube[2] * .01, 0., 1.);
    const double output = std::pow(10., std::clamp(c.tube[3], -18., 18.) * .05);
    mMixBypass.Target(mix > 0.);
    for (int i = 0; i < frames; ++i)
    {
      mDrive = std::abs(mDrive - drive) < 1.e-9 ? drive : drive + mSmooth * (mDrive - drive);
      mBias = std::abs(mBias - bias) < 1.e-9 ? bias : bias + mSmooth * (mBias - bias);
      mMix = std::abs(mMix - mix) < 1.e-9 ? mix : mix + mSmooth * (mMix - mix);
      mOutput = std::abs(mOutput - output) < 1.e-9 ? output : output + mSmooth * (mOutput - output);
      const double peak = std::min(2., std::abs(samples[i]) * mDrive);
      mGridEnv = grid_fx::Flush(peak + (peak > mGridEnv ? mGridAttack : mGridRelease) * (mGridEnv - peak));
      const double effBias = mBias > 0. ? std::min(1.35, mBias * (1. + .35 * std::max(0., mGridEnv - .35))) : 0.;
      const double offset = mBiasOffset(effBias, [](double v) { return std::tanh(v); });
      const double invSlope = 1. / (1. - offset * offset);
      const auto shape = [&](double x) { return (std::tanh(x * mDrive + effBias) - offset) * invSlope; };
      double shaped = mFactor == 2 ? mOversample2->Tick(samples[i], shape)
                    : mFactor == 4 ? mOversample4->Tick(samples[i], shape) : shape(samples[i]);
      const double cutoff = mPostCut.Tick()[0];
      const double pole = mPostPole(-6.283185307179586 * std::min(cutoff, .45 * mRate) / mRate, [](double x) { return std::exp(x); });
      mPostLow = grid_fx::Flush(shaped + pole * (mPostLow - shaped));
      const double cutBlend = std::clamp((20000. - cutoff) / 1000., 0., 1.);
      shaped += cutBlend * (mPostLow - shaped);
      mDC = shaped + mDCCoefficient * (mDC - shaped);
      if (std::abs(mDC) < 1.e-30)
        mDC = 0.;
      double blended = dry[i] + mMix * (shaped - mDC - dry[i]);
      if (mFactor > 1)
      {
        if (mFactor == 2) mDry2->Push(dry[i]); else mDry4->Push(dry[i]);
        mMixBypass.Tick();
        if (mMix != 1. && !mMixBypass.IsDry())
        {
          const double alignedDry = mFactor == 2 ? mDry2->Filtered() : mDry4->Filtered();
          blended = alignedDry + mMix * (shaped - mDC - alignedDry);
        }
        blended = mMixBypass.Apply(dry[i], blended);
      }
      samples[i] = blended * mOutput;
    }
  }

private:
  std::unique_ptr<grid_oversampling::FIR<2, 32>> mOversample2;
  std::unique_ptr<grid_oversampling::FIR<4, 32>> mOversample4;
  std::unique_ptr<grid_oversampling::LinearReference<2>> mDry2;
  std::unique_ptr<grid_oversampling::LinearReference<4>> mDry4;
  grid_oversampling::MixBypass mMixBypass;
  grid_fx::Memo mBiasOffset;
  int mFactor = 4;
  grid_fx::SmoothControls<1> mPostCut;
  grid_fx::Memo mPostPole;
  double mRate = 48000., mPostLow = 0.;
  SlotBoost mTone;
  double mSmooth = 0., mDCCoefficient = 0., mDrive = 1., mBias = 0., mDC = 0., mMix = 1., mOutput = 1.;
  double mGridEnv = 0., mGridAttack = 0., mGridRelease = 0.;
};

class SlotEnvelopeFilter
{
  struct LadderPath
  {
    grid_oversampling::IIR<4> four;
    grid_oversampling::IIR<2> two;
    std::array<double, 4> state{};
  };
public:
  static int LadderFactorForRate(double rate) { return rate < 88200. ? 4 : 2; }
  void Reset(double rate)
  {
    mRate = std::isfinite(rate) && rate > 0. ? std::clamp(rate, 1., 1'000'000.) : 48000.;
    mSmooth = std::exp(-1. / (.005 * mRate));
    mAttack = std::exp(-1. / (.003 * mRate));
    mRelease = std::exp(-1. / (.08 * mRate)); mDecayMs = 80.;
    mEnv = 0.;
    mOutput = mMix = 1.; mFirstLevel = true;
    mCut = 2500.;
    mQ = .7;
    mDepth = 0.;
    mWeights = {1., 0., 0., 0., 0., 0.}; mFirstMode = true;
    mLastSensParam = mLastOutParam = std::numeric_limits<double>::quiet_NaN();
    mSweep = {};
    mFilter = {}; mFormant = {};
    mLadder = std::make_unique<std::array<LadderPath, 2>>();
    for (auto& path : *mLadder) { path.four.Reset(); path.two.Reset(); }
    mLadderActive = mFormantActive = false;
    // The sample rate can change while the cutoff in Hz stays the same.
    mAppliedCut = mLadderCut = mFormantCut = -1.;
    mLadderFactor = LadderFactorForRate(mRate);
    Update();
  }
  void Process(double* samples, int frames, const UtilityControls& c, double* right = nullptr)
  {
    const int mode = std::clamp(c.filterMode, 0, 5);
    if (mFirstMode && frames > 0)
    {
      mWeights = {}; mWeights[mode] = 1.; mFirstMode = false;
    }
    // Sensitivity scales the detector only; 0 dB keeps the released response, which
    // sweeps fully from -12 dBFS peaks. Decay is the release time constant.
    const double decay = std::clamp(c.extra.filterDecay, 20., 2000.);
    if (decay != mDecayMs) { mDecayMs = decay; mRelease = std::exp(-1. / (.001 * decay * mRate)); }
    if (c.extra.filterSensitivity != mLastSensParam)
    {
      mLastSensParam = c.extra.filterSensitivity;
      mSensitivity = 4. * std::pow(10., std::clamp(c.extra.filterSensitivity, -24., 24.) / 20.);
    }
    const double sensitivity = mSensitivity;
    const double direction = c.extra.filterDown >= .5 ? -1. : 1.;
    if (c.extra.filterOutput != mLastOutParam)
    {
      mLastOutParam = c.extra.filterOutput;
      mOutputTarget = std::pow(10., std::clamp(c.extra.filterOutput, -24., 24.) / 20.);
    }
    const double output = mOutputTarget;
    const double mix = std::clamp(c.extra.filterMix, 0., 100.) * .01;
    if (mFirstLevel) { mOutput = output; mMix = mix; mFirstLevel = false; }
    for (int i = 0; i < frames; ++i)
    {
      const double dry = std::isfinite(samples[i]) ? samples[i] : 0.;
      const double inputRight = right ? right[i] : dry;
      const double dryRight = std::isfinite(inputRight) ? inputRight : 0.;
      const double peak = std::max(std::abs(dry), std::abs(dryRight));
      mEnv = peak + (peak > mEnv ? mAttack : mRelease) * (mEnv - peak);
      if (std::abs(mEnv) < 1.e-30) mEnv = 0.;
      const double depth = direction * std::clamp(c.envelope, 0., 4.);
      mDepth = std::abs(mDepth - depth) < 1.e-7 ? depth : depth + mSmooth * (mDepth - depth);
      const double maxCutoff = .4 * mRate;
      const double mod = mDepth * std::min(1., mEnv * sensitivity);
      const double factor = mod == 0. ? 1. : mSweep(mod, [](double x) { return std::exp2(x); });
      const double hz = std::clamp(std::clamp(c.cutoff, 40., 12000.) * factor,
                                   std::min(20., maxCutoff), maxCutoff);
      mCut = std::abs(mCut - hz) < 1.e-7 ? hz : hz + mSmooth * (mCut - hz);
      const double targetQ = std::clamp(c.resonance, .5, 4.);
      mQ = std::abs(mQ - targetQ) < 1.e-7 ? targetQ : targetQ + mSmooth * (mQ - targetQ);
      for (int j = 0; j < 6; ++j)
      {
        const double target = j == mode ? 1. : 0.;
        mWeights[j] = std::abs(mWeights[j] - target) < 1.e-12 ? target : target + mSmooth * (mWeights[j] - target);
      }
      const bool ladderActive = mWeights[3] > 1.e-12, formantActive = mWeights[5] > 1.e-12;
      if (ladderActive && !mLadderActive)
        for (auto& path : *mLadder)
        {
          path.state = {};
          path.four.Reset(); path.two.Reset();
        }
      if (formantActive && !mFormantActive) mFormant = {};
      const bool modeEnabled = (ladderActive && !mLadderActive) || (formantActive && !mFormantActive);
      mLadderActive = ladderActive; mFormantActive = formantActive;
      if (std::min(.4 * mRate, mCut) != mAppliedCut || mQ != mAppliedQ || modeEnabled)
        Update(ladderActive, formantActive);
      mOutput = std::abs(mOutput - output) < 1.e-9 ? output : output + mSmooth * (mOutput - output);
      mMix = std::abs(mMix - mix) < 1.e-9 ? mix : mix + mSmooth * (mMix - mix);
      for (int ch = 0; ch < (right ? 2 : 1); ++ch)
      {
        const double input = ch ? dryRight : dry;
        const auto filtered = mFilter[ch].Tick(input, mG, mInvQ);
        double wet = mWeights[0] * filtered.low + mWeights[1] * filtered.high
                     + mWeights[2] * filtered.band * mBandGain
                     + mWeights[4] * (filtered.low + filtered.high);
        if (ladderActive)
        {
          auto& path = (*mLadder)[ch];
          const auto process = [&](double sample) { return Ladder(sample, ch); };
          const double ladder = mLadderFactor == 4 ? path.four.Tick(input, process) : path.two.Tick(input, process);
          wet += mWeights[3] * ladder;
        }
        if (formantActive)
        {
          const double a = mFormant[ch][0].Tick(input, mFormantG[0], mInvQ).band;
          const double b = mFormant[ch][1].Tick(input, mFormantG[1], mInvQ).band;
          wet += mWeights[5] * .5 * (a + b);
        }
        const double processed = (mMix == 1. ? wet : input + mMix * (wet - input)) * mOutput;
        if (ch) right[i] = processed; else samples[i] = processed;
      }
    }
  }
  double AppliedCutoff() const { return mAppliedCut; }
  double AppliedResonance() const { return mAppliedQ; }

private:
  void Update(bool needLadder = true, bool needFormant = true)
  {
    const double cut = std::min(.4 * mRate, mCut);
    const bool cutChanged = cut != mAppliedCut;
    mAppliedCut = cut; mAppliedQ = mQ;
    mInvQ = 1. / mAppliedQ;
    mBandGain = std::max(1., mInvQ);
    if (cutChanged)
      mG = std::tan(grid_fx::pi * mAppliedCut / mRate);
    if (needLadder)
    {
      if (mLadderCut != mAppliedCut)
      {
        mLadderCut = mAppliedCut;
        mLadderG = std::tan(grid_fx::pi * mAppliedCut / (mLadderFactor * mRate));
        mLadderG1 = mLadderG / (1. + mLadderG);
        mLadderOneMinusG = 1. - mLadderG1;
        mLadderG2 = mLadderG1 * mLadderG1;
        mLadderG3 = mLadderG2 * mLadderG1;
        mLadderG4 = mLadderG2 * mLadderG2;
      }
      mLadderFeedback = 3.8 * (mAppliedQ - .5) / 3.5;
      mLadderFbG4 = mLadderFeedback * mLadderG4;
      mLadderOutGain = 1. + mLadderFeedback;
    }
    if (needFormant && mFormantCut != mAppliedCut)
    {
      mFormantCut = mAppliedCut;
      for (int i = 0; i < 2; ++i)
        mFormantG[i] = std::tan(grid_fx::pi * std::min(.4 * mRate, mAppliedCut * (i ? 1.5 : .6)) / mRate);
    }
  }
  // Four trapezoidal one-poles with an implicit nonlinear feedback boundary.
  // Newton solves that scalar boundary before any state is advanced.
  double Ladder(double x, int ch)
  {
    auto& z = (*mLadder)[ch].state;
    const double g = mLadderG1, oneMinusG = mLadderOneMinusG, feedback = mLadderFeedback;
    const double g4 = mLadderG4, fbG4 = mLadderFbG4;
    const double history = oneMinusG * (z[3] + g * z[2] + mLadderG2 * z[1] + mLadderG3 * z[0]);
    double out = history;
    for (int iteration = 0; iteration < 4; ++iteration)
    {
      const double driven = std::tanh(x - feedback * out);
      out -= (out - g4 * driven - history) / (1. + fbG4 * (1. - driven * driven));
    }
    double stage = std::tanh(x - feedback * out);
    for (double& state : z)
    {
      const double next = g * stage + oneMinusG * state;
      state = grid_fx::Flush(2. * next - state);
      stage = next;
    }
    return stage * mLadderOutGain;
  }
  std::array<grid_filter::StateVariable, 2> mFilter;
  std::array<std::array<grid_filter::StateVariable, 2>, 2> mFormant;
  std::unique_ptr<std::array<LadderPath, 2>> mLadder;
  std::array<double, 2> mFormantG{};
  double mG = 0., mLadderG = 0., mInvQ = 1. / .7, mBandGain = 1. / .7;
  double mLadderCut = -1., mFormantCut = -1.;
  double mLadderG1 = 0., mLadderOneMinusG = 1., mLadderG2 = 0., mLadderG3 = 0., mLadderG4 = 0.;
  double mLadderFeedback = 0., mLadderFbG4 = 0., mLadderOutGain = 1.;
  int mLadderFactor = 4;
  bool mLadderActive = false, mFormantActive = false;
  std::array<double, 6> mWeights{1., 0., 0., 0., 0., 0.};
  bool mFirstMode = true;
  double mRate = 48000., mSmooth = 0., mAttack = 0., mRelease = 0., mEnv = 0., mCut = 2500., mQ = .7, mDepth = 0.;
  double mDecayMs = 80., mOutput = 1., mMix = 1.;
  double mLastSensParam = std::numeric_limits<double>::quiet_NaN(), mSensitivity = 4.;
  double mLastOutParam = std::numeric_limits<double>::quiet_NaN(), mOutputTarget = 1.;
  grid_fx::Memo mSweep;
  bool mFirstLevel = true;
  double mAppliedCut = 2500., mAppliedQ = .7;
};

// A volume pedal: Position (or the slot's MIDI CC) sweeps the gain from Heel level to Toe
// level along a power curve in amplitude. Curve 0 is an audio taper (position squared, so
// -12 dB at half travel); -100 rises fast (square root) and +100 holds back (8th power).
// Heel level -60 dB mutes. Smoothing hides the 128 steps of a MIDI pedal.
class SlotVolumePedal
{
public:
  void Reset(double rate)
  {
    mRate = std::isfinite(rate) ? std::clamp(rate, 1., 1'000'000.) : 48000.;
    mFirst = true; mSmoothingMs = -1.; mPosition = 1.;
  }
  static double Gain(double position, const std::array<double, 6>& v, bool invert = false)
  {
    const double k = std::exp2(1. + 2. * std::clamp(v[1], -100., 100.) * .01);
    const double heel = v[2] <= -60. ? 0. : std::pow(10., std::clamp(v[2], -60., 0.) / 20.);
    const double toe = std::pow(10., std::clamp(v[3], -24., 12.) / 20.);
    const double raw = std::clamp(position, 0., 1.);
    const double pos = invert ? 1. - raw : raw;
    return heel + (toe - heel) * std::pow(pos, k);
  }
  void Process(double* x, int frames, const UtilityControls& c)
  {
    const auto& v = c.extra.volumePedal;
    mPosition = c.midiPedal >= 0. ? std::min(1., c.midiPedal) : std::clamp(v[0], 0., 100.) * .01;
    const double target = Gain(mPosition, v, c.volumeInvert);
    if (v[4] != mSmoothingMs)
    {
      mSmoothingMs = v[4];
      mSmooth = std::exp(-1. / (.001 * std::clamp(v[4], 1., 500.) * mRate));
    }
    if (mFirst) { mGain = target; mFirst = false; }
    for (int i = 0; i < frames; ++i)
    {
      mGain = target + mSmooth * (mGain - target);
      if (std::abs(mGain - target) < 1.e-9) mGain = target;
      x[i] *= mGain;
    }
  }
  double Position() const { return mPosition; }
  double CurrentGain() const { return mGain; }

private:
  double mRate = 48000., mSmooth = 0., mSmoothingMs = -1., mGain = 1., mPosition = 1.;
  bool mFirst = true;
};

class SlotAutoSwell
{
public:
  void Reset(double rate)
  {
    mRate = rate;
    mEnv = mFastEnv = mSlowEnv = mGain = mHold = mRetriggerGuard = mOnsetFrom = mPrevShaped = 0.;
    mOnset = 1.; mOnsetRate = 0.; mExtras.Reset(rate);
    mOpen = false;
    mRetriggerMode = 0;
    mAttack = std::exp(-1. / (.001 * rate));
    mRelease = std::exp(-1. / (.03 * rate));
    mFastRelease = std::exp(-1. / (.015 * rate));
    mSlowAttack = std::exp(-1. / (.06 * rate));
    mSlowRelease = std::exp(-1. / (.25 * rate));
    mSmoothing = std::exp(-1. / (.02 * rate));
    mOnsetStep = 1. / std::max(1., .002 * rate);
    mDipStep = 1. / std::max(1., .005 * rate);
    for (auto& hp : mDetHP) { hp.Reset(); hp.Configure(rate, 120., true); }
    mFirst = true;
    mLastThresholdDB = std::numeric_limits<double>::quiet_NaN();
    mLastRiseMs = mLastReleaseMs = -1.;
    mValueMoving = true;
    mLastGain = mLastCurve = -1.;
    mLastShaped = 0.;
    mTarget = {};
  }
  void Process(double* samples, int frames, const UtilityControls& c, double* right = nullptr)
  {
    mExtras.Target({c.extra.swellCurve, c.extra.swellHold, c.extra.swellMix}, std::array<int, 3>{uSwellCurve, uSwellHold, uSwellMix});
    // Smooth the derived threshold/rates so automation has no block-sized steps.
    // Exponentials stay outside the sample loop and the envelope stays per sample.
    const double thresh = std::clamp(c.threshold, -72., -12.);
    const double rise = std::clamp(c.rise, 10., 2000.);
    const double release = std::clamp(c.release, 20., 800.);
    const int retrigger = std::clamp(c.swellRetrigger, 0, 1);
    if (thresh != mLastThresholdDB) { mLastThresholdDB = thresh; mTarget[0] = std::pow(10., thresh / 20.); mValueMoving = true; }
    if (rise != mLastRiseMs) { mLastRiseMs = rise; mTarget[1] = 1. / (mRate * .001 * rise); mValueMoving = true; }
    if (release != mLastReleaseMs) { mLastReleaseMs = release; mTarget[2] = std::exp(-1. / (mRate * .001 * release)); mValueMoving = true; }
    if (mFirst) { mValue = mTarget; mFirst = false; mValueMoving = false; mRetriggerMode = retrigger; }
    else if (retrigger != mRetriggerMode)
    {
      mRetriggerMode = retrigger;
      if (retrigger == 1)
      {
        mFastEnv = mSlowEnv = mEnv;
        mRetriggerGuard = .06 * mRate;
        for (auto& hp : mDetHP) hp.Reset();
      }
    }
    for (int i = 0; i < frames; ++i)
    {
      if (mValueMoving)
      {
        bool moving = false;
        for (int j = 0; j < 3; ++j)
        {
          const double next = mTarget[j] + mSmoothing * (mValue[j] - mTarget[j]);
          moving |= next != mValue[j];
          mValue[j] = next;
        }
        mValueMoving = moving;
      }
      const auto& extra = mExtras.Tick();
      double peak = 0.;
      if (mRetriggerMode == 1)
      {
        const double dl = std::abs(mDetHP[0].Tick(samples[i]));
        peak = right ? std::max(dl, std::abs(mDetHP[1].Tick(right[i]))) : dl;
        mFastEnv = peak + (peak > mFastEnv ? mAttack : mFastRelease) * (mFastEnv - peak);
        mSlowEnv = peak + (peak > mSlowEnv ? mSlowAttack : mSlowRelease) * (mSlowEnv - peak);
        if (std::abs(mFastEnv) < 1.e-30) mFastEnv = 0.;
        if (std::abs(mSlowEnv) < 1.e-30) mSlowEnv = 0.;
        if (mRetriggerGuard > 0.) mRetriggerGuard = std::max(0., mRetriggerGuard - 1.);
      }
      else
        peak = right ? std::max(std::abs(samples[i]), std::abs(right[i])) : std::abs(samples[i]);
      mEnv = peak + (peak > mEnv ? mAttack : mRelease) * (mEnv - peak);
      if (std::abs(mEnv) < 1.e-30) mEnv = 0.;
      const bool wasOpen = mOpen;
      bool retriggered = false;
      if (mRetriggerMode == 1 && mOpen && mRetriggerGuard <= 0. && mFastEnv >= mValue[0] && mFastEnv > mSlowEnv * 2.2)
      {
        retriggered = true;
        mGain = 0.;
        mHold = extra[1] * .001 * mRate;
        mRetriggerGuard = .06 * mRate;
      }
      else if (mEnv >= mValue[0])
      {
        mOpen = true;
        mHold = extra[1] * .001 * mRate;
        if (!wasOpen) mRetriggerGuard = .06 * mRate;
      }
      else if (mEnv < mValue[0] * .707 && --mHold <= 0.)
      {
        mOpen = false;
        mHold = 0.;
      }
      mGain = mOpen ? std::min(1., mGain + mValue[1]) : mGain * mValue[2];
      if (mGain < 1.e-30) mGain = 0.;
      double rawShaped = mGain;
      if (extra[0] != 1. && mGain != 0. && mGain != 1.)
      {
        if (mGain != mLastGain || extra[0] != mLastCurve)
        {
          mLastGain = mGain;
          mLastCurve = extra[0];
          mLastShaped = std::pow(mGain, extra[0]);
        }
        rawShaped = mLastShaped;
      }
      // Curves < 1 have infinite slope at zero gain; re-arm a 2 ms onset blend from the
      // current shaped gain on every closed-to-open edge (and a 5 ms dip on legato onset
      // retrigger), leaving release tails untouched and keeping Rise Curve continuous across 1.0.
      if ((!wasOpen && mOpen) || retriggered)
      {
        mOnsetFrom = mPrevShaped;
        mOnset = 0.;
        mOnsetRate = retriggered ? mDipStep : mOnsetStep;
      }
      if (mOnset < 1.) mOnset = std::min(1., mOnset + (mOnsetRate > 0. ? mOnsetRate : mOnsetStep));
      const double shaped = mOnset < 1. ? mOnsetFrom + mOnset * (rawShaped - mOnsetFrom) : rawShaped;
      mPrevShaped = shaped;
      const double applied = extra[2] == 100. ? shaped : 1. + extra[2] * .01 * (shaped - 1.);
      samples[i] *= applied;
      if (right) right[i] *= applied;
    }
  }

private:
  grid_fx::SmoothControls<3> mExtras;
  std::array<OnePoleFilter, 2> mDetHP{};
  double mRate = 48000., mEnv = 0., mFastEnv = 0., mSlowEnv = 0., mGain = 0., mHold = 0., mRetriggerGuard = 0.;
  double mOnset = 1., mOnsetStep = 1., mDipStep = 1., mOnsetRate = 0., mOnsetFrom = 0., mPrevShaped = 0.;
  std::array<double, 3> mValue{}, mTarget{};
  double mAttack = 0., mRelease = 0., mFastRelease = 0., mSlowAttack = 0., mSlowRelease = 0., mSmoothing = 0.;
  double mLastThresholdDB = std::numeric_limits<double>::quiet_NaN(), mLastRiseMs = -1., mLastReleaseMs = -1.;
  double mLastGain = -1., mLastCurve = -1., mLastShaped = 0.;
  int mRetriggerMode = 0;
  bool mFirst = true, mValueMoving = true;
  bool mOpen = false;
};
