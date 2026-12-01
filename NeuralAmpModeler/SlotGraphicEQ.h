#pragma once
#include "SlotTimeEffects.h"
#include "GraphicEQVoicing.h"

// Original MIT seven-band graphic EQ with symmetric TPT peaking bells.
// Bandwidth follows the spacing between centres. Coefficients interpolate across
// each 16-sample control interval; voicing changes glide in octaves. Flat bands
// return input exactly while their histories continue running.

class SlotGraphicEQ
{
public:
  static constexpr int kBands = graphic_eq::kBands;
  void Reset(double rate)
  {
    mRate = std::max(1., rate); mControls.Reset(mRate);
    mState = {}; mApplied = mTarget = {}; mStep.fill({0., 0., 0., 0.}); mCounter = 0; mVoicing = -1; mCoeffVoicing = -1;
    mLastBandDB.fill(std::numeric_limits<double>::quiet_NaN());
    mBandGain.fill(1.);
    mGlide = std::exp(-1. / (.01 * mRate / kUpdate));
    mFirst = true;
    mInterpolating = false;
  }
  void Process(double* l, double* r, int n, const UtilityControls& c)
  {
    mControls.Target(c.graphicEQ, uGraphicBand1);
    const int voicing = graphic_eq::Voicing(c.graphicVoicing);
    if (mVoicing < 0) mCentres = graphic_eq::kCentres[voicing]; // Start on the saved voicing, no glide.
    mVoicing = voicing;
    for (int i = 0; i < n; ++i)
    {
      const auto& v = mControls.Tick();
      if (mCounter++ % kUpdate == 0) Update(v);
      mCounter %= kUpdate;
      if (mInterpolating)
        for (int b = 0; b < kBands; ++b) mApplied[b].Advance(mStep[b]);
      double x = l[i], y = r ? r[i] : 0.;
      for (int b = 0; b < kBands; ++b)
      {
        x = mState[0][b].Tick(x, mApplied[b]);
        if (r) y = mState[1][b].Tick(y, mApplied[b]);
      }
      const double level = mLevel(v[kBands] * .05, [](double d) { return std::pow(10., d); });
      l[i] = x * level;
      if (r) r[i] = y * level;
    }
  }
private:
  static constexpr int kUpdate = 16;
  void Update(const std::array<double, kBands + 1>& v)
  {
    const auto& target = graphic_eq::kCentres[mVoicing];
    bool allSettled = true;
    mInterpolating = false;
    for (int b = 0; b < kBands; ++b)
    {
      bool coeffChanged = false;
      if (mCoeffVoicing != mVoicing || mCentres[b] != target[b])
      {
        // Glide in octaves, so a voicing change sweeps rather than jumps.
        mCentres[b] = std::exp2(std::log2(target[b]) + mGlide * (std::log2(mCentres[b]) - std::log2(target[b])));
        if (std::abs(mCentres[b] / target[b] - 1.) < 1.e-6) mCentres[b] = target[b];
        if (mCentres[b] != target[b]) allSettled = false;
        mG[b] = std::tan(grid_fx::pi * std::min(mCentres[b], .45 * mRate) / mRate);
        mK[b] = 1. / graphic_eq::Q(mVoicing, b);
        coeffChanged = true;
      }
      // Land exactly on the previous target before advancing the next interval.
      mApplied[b] = mTarget[b];
      if (v[b] != mLastBandDB[b])
      {
        mLastBandDB[b] = v[b];
        mBandGain[b] = std::pow(10., v[b] * .05);
        coeffChanged = true;
      }
      if (coeffChanged)
      {
        mTarget[b] = grid_peaking::Coefficients::Make(mG[b], mK[b], mBandGain[b]);
        if (mFirst)
          mApplied[b] = mTarget[b];
        else
          mInterpolating = true;
      }
      mStep[b] = mFirst ? grid_peaking::Coefficients{0., 0., 0., 0.}
                        : grid_peaking::Coefficients::Step(mApplied[b], mTarget[b], 1. / kUpdate);
    }
    mFirst = false;
    if (allSettled) mCoeffVoicing = mVoicing;
  }
  grid_fx::SmoothControls<kBands + 1> mControls;
  grid_fx::Memo mLevel;
  std::array<std::array<grid_peaking::State, kBands>, 2> mState{};
  std::array<double, kBands> mCentres{}, mG{}, mK{};
  std::array<grid_peaking::Coefficients, kBands> mApplied{}, mTarget{}, mStep{};
  std::array<double, kBands> mLastBandDB{}, mBandGain{};
  double mRate = 48000., mGlide = 0.;
  int mCounter = 0, mVoicing = -1, mCoeffVoicing = -1;
  bool mFirst = true, mInterpolating = false;
};
