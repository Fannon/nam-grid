#pragma once
#include "../SlotTimeEffects.h"
#include "HalfbandOversampling.h"
#include "Antiderivative.h"

namespace grid_roadmap
{
class Limiter
{
  struct Oversampling
  {
    std::array<grid_oversampling::IIR<4>, 2> four;
    std::array<grid_oversampling::IIR<2>, 2> two;
  };
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mFactor = rate < 88200. ? 4 : 2;
    mFast = mSlow = mPostGain = 1.; mHeld = 1.; mHold = mPostHold = 0; mReduction = 0.;
    mAttack = std::exp(-1. / (.0003 * mRate * mFactor));
    mSlowAttack = std::exp(-1. / (.05 * mRate * mFactor));
    mOversampling = std::make_unique<Oversampling>();
    for (auto& f : mOversampling->four) f.Reset();
    for (auto& f : mOversampling->two) f.Reset();
    mPreviousClip = {}; mPreviousSafety = {};
    mClipperSlew = 0.;
    mSlewRelease = std::exp(-1. / (.001 * mRate * mFactor));
    mControls.Reset(mRate); mClip.Reset(mRate); mInput.Reset(mRate);
    mMode.Reset(mRate);
  }
  static double SoftClip(double x, double ceiling, double amount = 1.)
  { return ceiling * Shape(x / ceiling, 1. - .29205421562 * std::clamp(amount, 0., 1.)); }

  void Process(double* l, double* r, int n, const UtilityControls& c, bool* ceilingCrossed = nullptr)
  {
    mControls.Target(c.limiter, uLimiterCeiling);
    mClip.Target({c.limiterClip}, uLimiterClip);
    mInput.Target({c.extra.limiterInput}, uLimiterInput);
    mMode.Target({double(c.limiterMode)}, uLimiterMode);
    double minimum = 1.;
    for (int i = 0; i < n; ++i)
    {
      const auto& v = mControls.Tick();
      const double input = mInputGain(mInput.Tick()[0], [](double db) { return std::pow(10., db / 20.); });
      const double ceiling = mCeiling(v[0], [](double db) { return std::pow(10., db / 20.); });
      const double clip = mClip.Tick()[0] * .01;
      const double mode = mMode.Tick()[0];
      const double release = mRelease(v[1], [&](double ms) { return std::exp(-1. / (.001 * ms * mRate * mFactor)); });
      const double slowRelease = mSlowRelease(release, [](double r) { return std::sqrt(std::sqrt(r)); });
      const double invCeiling = 1. / ceiling, inScale = input * invCeiling;
      std::array<double, 2> x{l[i] * inScale, r ? r[i] * inScale : 0.};
      double sampleGain = 1.;
      if (mFactor == 4) ProcessOversampled(mOversampling->four, x, r != nullptr, clip, mode, release, slowRelease, sampleGain, ceilingCrossed);
      else ProcessOversampled(mOversampling->two, x, r != nullptr, clip, mode, release, slowRelease, sampleGain, ceilingCrossed);
      // Reconstruction may overshoot a bounded high-rate signal. A shared
      // emergency trim enforces the host-sample ceiling and retains stereo balance.
      const double peak = std::max(std::abs(x[0]), std::abs(x[1]));
      const double target = peak > 1. ? 1. / peak : 1.;
      if (target < mPostGain)
      {
        mPostGain = target;
        mPostHold = std::max(1, int(.002 * mRate));
      }
      else if (mPostHold > 0) --mPostHold;
      else
      {
        const double two = release * release, postRelease = mFactor == 4 ? two * two : two;
        mPostGain = std::min(target, 1. + postRelease * (mPostGain - 1.));
      }
      const double safety = mPostGain;
      minimum = std::min(minimum, sampleGain * safety);
      l[i] = x[0] * safety * ceiling;
      if (r) r[i] = x[1] * safety * ceiling;
    }
    mReduction = -20. * std::log10(std::max(1.e-12, minimum));
  }
  double Reduction() const { return mReduction; }

private:
  // Unity up to knee, then a quadratic bend reaches a flat ceiling with a
  // continuous first derivative. knee=1 is an ordinary hard clip.
  static double Shape(double x, double knee)
  {
    const double a = std::abs(x), width = 1. - knee;
    if (a <= knee) return x;
    if (a >= 2. - knee) return std::copysign(1., x);
    const double d = a - knee;
    return std::copysign(knee + d - d * d / (4. * width), x);
  }
  static double Integral(double x, double knee)
  {
    const double a = std::abs(x), width = 1. - knee;
    if (a <= knee) return .5 * x * x;
    const double d = std::min(a - knee, 2. * width);
    return .5 * knee * knee + knee * d + .5 * d * d
           - (width > 0. ? d * d * d / (12. * width) : 0.) + std::max(0., a - (2. - knee));
  }
  // Controls move, so recompute both interval ends with the same current curve.
  static double Average(double x, double previous, double knee)
  {
    const double delta = x - previous;
    if (std::abs(delta) < 1.e-6 * (1. + std::abs(x))) return Shape(.5 * (x + previous), knee);
    return (Integral(x, knee) - Integral(previous, knee)) / delta;
  }
  static double ShapeLinked(double* pair, std::array<double, 2>& previous, double knee, double blend, bool stereo,
                            double ceiling = 1., double inverseCeiling = 1.)
  {
    const double mean[]{.5 * (pair[0] + previous[0]), .5 * (pair[1] + previous[1])};
    const int master = stereo && std::abs(mean[1]) > std::abs(mean[0]) ? 1 : 0;
    const double shaped = ceiling * Average(pair[master] * inverseCeiling, previous[master] * inverseCeiling, knee);
    const double gain = std::abs(mean[master]) > 1.e-12 ? std::clamp(shaped / mean[master], 0., 1.) : 1.;
    for (int ch = 0; ch < (stereo ? 2 : 1); ++ch)
    {
      previous[ch] = pair[ch];
      pair[ch] += blend * (mean[ch] * gain - pair[ch]);
    }
    return gain;
  }
  template <int Factor>
  void ProcessOversampled(std::array<grid_oversampling::IIR<Factor>, 2>& filters,
                          std::array<double, 2>& x, bool stereo, double clip, double mode,
                          double release, double slowRelease, double& minimum, bool* ceilingCrossed)
  {
    auto left = filters[0].Upsample(x[0]);
    std::array<double, Factor> right{};
    if (stereo) right = filters[1].Upsample(x[1]);
    // Both channels are already scaled by the smoothed Input gain and Ceiling.
    // Latch the event in the current meter bin before any clipping or gain reduction.
    if (ceilingCrossed && !*ceilingCrossed)
      for (int p = 0; p < Factor && !*ceilingCrossed; ++p)
        *ceilingCrossed = std::abs(left[p]) > 1. || std::abs(right[p]) > 1.;
    for (int p = 0; p < Factor; ++p)
    {
      double pair[]{left[p], right[p]};
      const double preclip = clip * (1. - mode);
      if (preclip > 0.) ShapeLinked(pair, mPreviousClip, .70794578438, preclip, stereo);
      else mPreviousClip = {pair[0], pair[1]};
      const double peak = std::max(std::abs(pair[0]), std::abs(pair[1]));
      const double target = peak > 1. ? 1. / peak : 1.;
      if (target < mHeld) { mHeld = target; mHold = int(.002 * mRate * Factor); }
      else if (mHold > 0) --mHold;
      else mHeld = 1. + release * (mHeld - 1.);
      mFast = mHeld + (mHeld < mFast ? mAttack : release) * (mFast - mHeld);
      const double slow = 1. - .45 * (1. - mHeld);
      mSlow = slow + (slow < mSlow ? mSlowAttack : slowRelease) * (mSlow - slow);
      const double gain = (1. - mode) * std::min(mFast, mSlow) + mode;
      pair[0] *= gain; pair[1] *= gain;
      const double knee = .98 + mode * ((1. - .29205421562 * clip) - .98);
      double shapeCeiling = 1.;
      if (mode > 0.)
      {
        // Fast, hot transitions are most likely to overshoot the
        // reconstruction filter. Give Clipper a short, stereo-linked
        // margin there while keeping its slow-signal transfer intact.
        const double leftSlew = std::abs(pair[0] - mPreviousSafety[0]);
        const double rightSlew = stereo ? std::abs(pair[1] - mPreviousSafety[1]) : 0.;
        mClipperSlew = std::max(std::max(leftSlew, rightSlew), mClipperSlew * mSlewRelease);
        const double risk = std::clamp((mClipperSlew - .08) * 5., 0., 1.);
        constexpr double kClipperReserve = .8413951416451951; // 1.5 dB
        shapeCeiling += mode * risk * (kClipperReserve - 1.);
      }
      else mClipperSlew = 0.;
      const double shapedGain = ShapeLinked(pair, mPreviousSafety, knee, 1., stereo,
                                            shapeCeiling, 1. / shapeCeiling);
      minimum = std::min(minimum, gain * (1. - mode + mode * shapedGain));
      left[p] = pair[0]; right[p] = pair[1];
    }
    x[0] = filters[0].Downsample(left);
    if (stereo) x[1] = filters[1].Downsample(right);
  }
  std::unique_ptr<Oversampling> mOversampling;
  std::array<double, 2> mPreviousClip{}, mPreviousSafety{};
  grid_fx::SmoothControls<2> mControls;
  grid_fx::SmoothControls<1> mInput, mClip, mMode;
  grid_fx::Memo mInputGain, mCeiling, mRelease, mSlowRelease;
  double mRate = 48000., mAttack = 0., mSlowAttack = 0., mFast = 1., mSlow = 1., mHeld = 1., mPostGain = 1., mReduction = 0.;
  double mClipperSlew = 0., mSlewRelease = 0.;
  int mFactor = 4, mHold = 0, mPostHold = 0;
};
}
