#pragma once
#include "../SlotEQ.h"
#include "../SlotTimeEffects.h"

// Original NAM Grid feed-forward gain cell. The sidechain and the gain are
// shared. Only the high-pass and the nonlinear residual need channel history.
class ButterComp
{
public:
  explicit ButterComp(double rate) : mRate(std::max(1., rate))
  {
    for (auto& filter : mHighPass)
      filter.SetParams(recursive_linear_filter::BiquadParams(mRate, std::min(85., .45 * mRate), std::sqrt(.5), 0.));
    mRmsStep = Step(.012);
    mPeakFall = std::exp(-1. / (.005 * mRate));
    mGainStep = Step(.001);
    mMakeupStep = Step(.015, interval);
    mColourStep = Step(.005);
    mWarmthLowPass = Step(1. / (2. * grid_fx::pi * 5000.));
    mDcStep = Step(1. / (2. * grid_fx::pi * 5.));
    mControls.Reset(mRate);
  }

  double Process(double* left, double* right, int frames, const UtilityControls& controls)
  {
    mControls.Target({controls.butter[0], controls.butter[1], controls.butter[2], controls.butterSpeed},
                     {uButterCompress, uButterOutput, uButterMix, uButterSpeed});
    double minimumGain = 1.;
    for (int i = 0; i < frames; ++i)
    {
      const auto& c = mControls.Tick();
      const double l = std::isfinite(left[i]) ? left[i] : 0.;
      const double r = right && std::isfinite(right[i]) ? right[i] : 0.;
      const double peakL = Detect(l, 0);
      const double peak = right ? std::max(peakL, Detect(r, 1)) : peakL;
      mPeak = std::max(peak, grid_fx::Flush(mPeak * mPeakFall));
      if (mPhase == 0)
      {
        Configure(c[0] * .01, c[3], controls.butterStyle);
        UpdateGain(std::sqrt(right ? std::max(mPower[0], mPower[1]) : mPower[0]));
      }
      mPhase = (mPhase + 1) % interval;
      mGain += mGainStep * (mTargetGain - mGain);
      mWetGain += mGainStep * (mTargetWet - mWetGain);
      mColour += mColourStep * (mTargetColour - mColour);
      const double mix = c[2] * .01;
      const double output = mOutput(c[1], [](double db) { return std::pow(10., db / 20.); });
      const bool active = c[0] > 0.;
      minimumGain = std::min(minimumGain, active ? 1. + mix * (mGain - 1.) : 1.);
      left[i] = Blend(l, 0, mix, active) * output;
      if (right) right[i] = Blend(r, 1, mix, active) * output;
    }
    return minimumGain;
  }

  // Exact steady-tone static transfer curve matching Configure() / ReductionDB() for the editor display.
  static double SteadyOutputDB(double inputDB, double amount, double mix, double outputDB)
  {
    amount = std::clamp(amount, 0., 1.);
    mix = std::clamp(mix, 0., 1.);
    if (amount <= 0. || mix <= 0.) return inputDB + outputDB;
    const double threshold = -8. - 26. * std::pow(amount, .75);
    const double slope = 1. - 1. / (1.5 + 3.5 * amount);
    const double engage = std::min(1., 10. * amount);
    const auto red = [&](double db) {
      const double over = db - threshold;
      if (over <= -9.) return 0.;
      return slope * (over >= 9. ? over : (over + 9.) * (over + 9.) / 36.);
    };
    const double makeup = engage * (red(-22.) + std::min(1., 4. * amount));
    const double wetGain = std::pow(10., (makeup - engage * red(inputDB)) * .05);
    return inputDB + outputDB + 20. * std::log10(std::max(1.e-9, 1. - mix + mix * wetGain));
  }

private:
  static constexpr int interval = 8;
  double Step(double seconds, int samples = 1) const { return -std::expm1(-samples / (seconds * mRate)); }

  double Detect(double x, int ch)
  {
    const double filtered = mHighPass[ch].Tick(x);
    mPower[ch] = grid_fx::Flush(mPower[ch] + mRmsStep * (filtered * filtered - mPower[ch]));
    return std::abs(filtered);
  }

  // Integrated linear slope across an 18 dB knee. Matches value and slope
  // at both edges and reaches the selected ratio on hot signals.
  double ReductionDB(double db) const
  {
    const double over = db - mThreshold;
    if (over <= -9.) return 0.;
    return mSlope * (over >= 9. ? over : (over + 9.) * (over + 9.) / 36.);
  }

  void Configure(double amount, double speed, int style)
  {
    if (mAmount != amount)
    {
      mAmount = amount;
      mThreshold = -8. - 26. * std::pow(amount, .75);
      mSlope = 1. - 1. / (1.5 + 3.5 * amount);
      // Cross continuously into unity even for signals above the initial knee.
      mEngage = std::min(1., 10. * amount);
      // A decaying guitar note spends much of its energy below its pick peak.
      mMakeupDB = mEngage * (ReductionDB(-22.) + std::min(1., 4. * amount));
    }
    if (mSpeed != speed || mStyle != style)
    {
      mSpeed = speed;
      mStyle = style;
      const double scale = std::exp2(1. - .02 * speed) * (style == 2 ? .55 : 1.);
      mAttackQuick = Step(.006 * scale, interval);
      mAttackRound = Step(.018 * scale, interval);
      mRelease = Step(.080 * scale, interval);
      mGlueStep = Step(.420 * scale, interval);
    }
  }

  void UpdateGain(double rms)
  {
    const double level = .65 * rms + .35 * mPeak;
    const double db = 20. * std::log10(std::max(1.e-12, level));
    const double target = ReductionDB(db);
    const double crest = std::clamp((mPeak / std::max(1.e-12, rms) - 1.4) / 2., 0., 1.);
    const double attack = mAttackRound + crest * (mAttackQuick - mAttackRound);
    mFast += (target > mFast ? attack : mRelease) * (target - mFast);
    mSlow += mGlueStep * (.45 * target - mSlow);
    // Rounded maximum at crossover, exactly zero when both branches rest.
    const double width = std::min(.5, std::min(mSlow, mFast));
    const double overlap = std::max(0., width - std::abs(mFast - mSlow));
    const double gr = mEngage * (std::max(mFast, mSlow) + (width > 0. ? .25 * overlap * overlap / width : 0.));
    mTargetGain = std::pow(10., -gr / 20.);
    // Fade makeup in from -70 to -58 dBFS and ease into it on the first pick.
    const double floor = std::clamp((db + 70.) / 12., 0., 1.);
    // A fixed reference preserves the level difference that the compressor
    // removes. Only the noise-floor fade follows the input level.
    const double makeup = mMakeupDB * floor * floor * (3. - 2. * floor);
    mMakeup += mMakeupStep * (makeup - mMakeup);
    mTargetWet = std::pow(10., (mMakeup - gr) / 20.);
    // Bring Cream forward at moderate reduction, tapering the extra
    // colour as the cell clamps down. Snap keeps a lighter attack accent.
    const double strength = mStyle == 1 ? 1. + .6 * mTargetGain : mStyle == 2 ? .32 : 0.;
    mTargetColour = strength * (1. - mTargetGain);
  }

  // First-order ADAA applied only to the asymmetric residual. On either
  // polarity it is quadratic up to full scale, then continues on its tangent.
  // Its interval mean leaves the direct linear sample phase intact at any Mix.
  static double Residual(double x)
  {
    const double a = std::abs(x);
    return (x >= 0. ? -.24 : .07) * (a < 1. ? a * a : 2. * a - 1.);
  }

  static double Primitive(double x)
  {
    const double a = std::abs(x);
    return (x >= 0. ? -.24 : -.07) * (a < 1. ? a * a * a / 3. : a * (a - 1.) + 1. / 3.);
  }

  double Blend(double x, int ch, double mix, bool active)
  {
    double colour = 0.;
    if (mColour > 1.e-12)
    {
      // Keep high harmonics of already-bright notes out of the gain cell.
      // These two 5 kHz poles filter only its excitation, never the main signal.
      auto& band = mWarmthBand[ch];
      const double previous = band[1];
      band[0] += mWarmthLowPass * (x - band[0]);
      band[1] += mWarmthLowPass * (band[0] - band[1]);
      const double dx = band[1] - previous;
      const double mean = std::abs(dx) < 1.e-6 * (1. + std::abs(previous)) ? Residual(.5 * (band[1] + previous))
                                                                         : (Primitive(band[1]) - Primitive(previous)) / dx;
      colour = mColour * mean;
    }
    else
      mWarmthBand[ch] = {x, x};
    mDC[ch] = grid_fx::Flush(mDC[ch] + mDcStep * (colour - mDC[ch]));
    if (!active || mix == 0.) return x;
    return x + mix * ((x + colour - mDC[ch]) * mWetGain - x);
  }

  double mRate, mRmsStep, mPeakFall, mGainStep, mMakeupStep, mColourStep, mWarmthLowPass, mDcStep;
  std::array<ScalarFilter<CutCoefficients<true>>, 2> mHighPass;
  std::array<double, 2> mPower{}, mDC{};
  std::array<std::array<double, 2>, 2> mWarmthBand{};
  grid_fx::SmoothControls<4> mControls;
  grid_fx::Memo mOutput;
  int mPhase = 0, mStyle = -1;
  double mAmount = -1., mSpeed = -1., mThreshold = 0., mSlope = 0., mEngage = 0., mMakeupDB = 0., mMakeup = 0.;
  double mAttackQuick = 0., mAttackRound = 0., mRelease = 0., mGlueStep = 0.;
  double mPeak = 0., mFast = 0., mSlow = 0., mGain = 1., mWetGain = 1., mColour = 0.;
  double mTargetGain = 1., mTargetWet = 1., mTargetColour = 0.;
};
