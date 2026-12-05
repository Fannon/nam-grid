#pragma once
#include "SlotTimeEffects.h"

// Original NAM Grid MIT moving-read-head pitch shifter. A short overlap hides
// history jumps; matching preceding stereo waveforms at each jump reduces the
// periodic cancellations of fixed, half-window-spaced heads on sustained notes.
// The search uses only past samples, has a fixed bound and allocates in Reset.
namespace pitch_shift
{
class Grains
{
public:
  void Reset(double rate)
  {
    mCompact = false;
    mRate = std::max(1., rate); for (auto& line : mLine) line.Reset(static_cast<int>(.12 * mRate) + 8);
    mDelay = .025 * mRate; mNext = mDelay; mFade = 1.;
    mFadeSeconds = .004;
    mFastEnv = mSlowEnv = 0.;
    mFastAtt = std::exp(-1. / (.001 * mRate));
    mFastRel = std::exp(-1. / (.008 * mRate));
    mSlowAtt = std::exp(-1. / (.025 * mRate));
    mSlowRel = std::exp(-1. / (.06 * mRate));
  }
  // Doubler uses shorter asymmetric centers and cubic moving taps. The
  // default pitch-shift path keeps its released timing and interpolation.
  void Compact(double seconds)
  {
    const double center = seconds * mRate;
    if (!mCompact) { mDelay = mNext = center; mFade = 1.; }
    else
    {
      const double shift = center - mCenter;
      mDelay = std::max(1., mDelay + shift);
      mNext = std::max(1., mNext + shift);
    }
    mCenter = center;
    mCompact = true;
  }
  void Clear()
  {
    for (auto& line : mLine) line.Clear();
    mDelay = mNext = .025 * mRate;
    mFade = 1.;
  }
  double NextDelay() const { return mNext; }
  double MaxDelay() const { return mLine[0].MaxDelay(); }
  std::array<double, 2> Tick(double l, double r, double ratio, bool stereo, int mode = 0)
  {
    mLine[0].Push(l); if (stereo) mLine[1].Push(r);
    const int activeMode = mCompact ? 0 : std::clamp(mode, 0, 2);
    const bool tight = activeMode == 1, smooth = activeMode == 2;
    if (tight)
    {
      const double peak = stereo ? std::max(std::abs(l), std::abs(r)) : std::abs(l);
      mFastEnv = grid_fx::Flush(peak + (peak > mFastEnv ? mFastAtt : mFastRel) * (mFastEnv - peak));
      mSlowEnv = grid_fx::Flush(peak + (peak > mSlowEnv ? mSlowAtt : mSlowRel) * (mSlowEnv - peak));
    }
    // An upward read head burns through history at ratio - 1 samples per
    // tick. Give Tight longer overlaps and more usable history on upshifts
    // so short, repeated splices do not dominate the transposed notes.
    const bool tightUp = tight && ratio > 1.;
    const double fadeSec = smooth  ? std::min(.014, .022 / std::max(1., ratio - 1.))
                         : tightUp ? std::min(.012, .0035 * ratio)
                         : tight   ? .0035
                                   : .004;
    const double lower = mCompact ? std::max(.004 * mRate, mCenter - .006 * mRate)
                                  : 2. + fadeSec * mRate * std::max(1., ratio - 1.);
    const double upper = mCompact ? mCenter + .006 * mRate : smooth ? .085 * mRate : tight ? .032 * mRate : .046 * mRate;
    bool needSplice = false;
    if (mFade >= 1.)
    {
      if (tight)
      {
        const bool transient = mFastEnv > .005 && mFastEnv > mSlowEnv * 2.;
        const double softLower = lower + .005 * mRate;
        const double hardUpper = .044 * mRate;
        needSplice = mDelay < lower || mDelay > hardUpper
                     || (!transient && (mDelay < softLower || mDelay > upper));
      }
      else
        needSplice = mDelay < lower || mDelay > upper;
    }
    if (needSplice)
    {
      const double target = mCompact ? (ratio > 1. ? mCenter + .003 * mRate : lower + .003 * mRate)
                          : smooth   ? (ratio > 1. ? .074 * mRate : std::max(lower + .012 * mRate, .020 * mRate))
                          : tightUp  ? (.030 + .012 * std::min(3., ratio - 1.)) * mRate
                          : tight    ? std::max(lower + .004 * mRate, .009 * mRate)
                                     : (ratio > 1. ? .045 * mRate : .012 * mRate);
      const double searchRadius = mCompact ? .003 : smooth ? .024 : tightUp ? .020 : tight ? .012 : .016;
      const double spacingSec = smooth ? .00045 : .00025;
      const double minGuard = smooth && ratio > 1. ? lower + .025 * mRate
                            : tightUp             ? lower + .014 * mRate
                                                   : 2.;
      const double maxGuard = smooth && ratio < 1. ? upper - .025 * mRate
                            : tight && ratio < 1.  ? upper - .008 * mRate
                                                   : 1.e12;
      mNext = Match(target, stereo, searchRadius, spacingSec, minGuard, maxGuard);
      mFadeSeconds = fadeSec;
      mFade = 0.;
    }
    const double blend = mFade >= 1. ? 1. : .5 - .5 * std::cos(grid_fx::pi * mFade);
    std::array<double, 2> out{};
    for (int ch = 0; ch < (stereo ? 2 : 1); ++ch)
    {
      const double a = mLine[ch].ReadCubic(mDelay);
      out[ch] = mFade >= 1. ? a : a + blend * (mLine[ch].ReadCubic(mNext) - a);
    }
    const double step = 1. - ratio;
    const double baseFadeStep = 1. / (mFadeSeconds * mRate);
    if (mFade < 1.)
    {
      // On an abrupt upward pitch jump, finish the outgoing fade smoothly before
      // mDelay hits the 1-sample floor instead of clamping mid-fade.
      const double fadeStep = step < 0.
        ? std::max(baseFadeStep, (1. - mFade) * (-step) / std::max(1., mDelay - 1.))
        : baseFadeStep;
      mDelay = std::max(1., mDelay + step);
      mNext = std::max(1., mNext + step);
      mFade = std::min(1., mFade + fadeStep);
      if (mFade >= 1.) mDelay = mNext;
    }
    else
      mDelay = std::max(1., mDelay + step);
    return out;
  }
private:
  double Match(double target, bool stereo, double searchRadius = .016, double spacingSec = .00025,
               double minGuard = 2., double maxGuard = 1.e12) const
  {
    constexpr int taps = 32;
    const int channels = stereo ? 2 : 1;
    const int spacing = std::max(1, static_cast<int>(spacingSec * mRate));
    std::array<std::array<double, taps>, 2> reference{};
    double energy = 0.;
    for (int ch = 0; ch < channels; ++ch)
      for (int i = 0; i < taps; ++i)
      { const double x = reference[ch][i] = mLine[ch].Read(mDelay + i * spacing); energy += x * x; }
    const int64_t maxDelay = std::max<int64_t>(
      2, static_cast<int64_t>(mLine[0].MaxDelay()) - 1 - static_cast<int64_t>(taps - 1) * spacing);
    const int64_t minDelay = std::clamp<int64_t>(static_cast<int64_t>(std::llround(minGuard)), 2, maxDelay);
    const int64_t topDelay = std::clamp<int64_t>(static_cast<int64_t>(std::llround(maxGuard)), minDelay, maxDelay);
    if (energy < 1.e-12)
      return std::clamp(target, static_cast<double>(minDelay), static_cast<double>(topDelay));
    const int stride = std::max(1, static_cast<int>(mRate / 6000.));
    const int radius = static_cast<int>(searchRadius * mRate);
    const int64_t center = static_cast<int64_t>(std::llround(target));
    const int64_t lo = std::max(minDelay, center - radius);
    const int64_t hi = std::max(lo, std::min(topDelay, center + radius));
    const auto errorInt = [&](int64_t delay) {
      double sum = 0.;
      for (int ch = 0; ch < channels; ++ch)
        for (int i = 0; i < taps; ++i)
        { const double d = reference[ch][i] - mLine[ch].ReadInt(delay + static_cast<int64_t>(i) * spacing); sum += d * d; }
      // Prefer a regular grain length when more than one period matches equally.
      return sum + energy * 1.e-8 * std::abs(static_cast<double>(delay) - target) / mRate;
    };
    int64_t bestInt = std::clamp(center, lo, hi);
    double score = errorInt(bestInt);
    for (int64_t cand = lo; cand <= hi; cand += stride)
    {
      if (cand == bestInt) continue;
      const double e = errorInt(cand);
      if (e < score) { score = e; bestInt = cand; }
    }
    if (hi > lo && (hi - lo) % stride != 0)
    {
      const double e = errorInt(hi);
      if (e < score) { score = e; bestInt = hi; }
    }
    int step = stride;
    while (step > 1)
    {
      step = (step + 1) / 2;
      const int64_t cur = bestInt;
      if (const int64_t left = cur - step; left >= lo)
      {
        const double el = errorInt(left);
        if (el < score) { score = el; bestInt = left; }
      }
      if (const int64_t right = cur + step; right <= hi)
      {
        const double er = errorInt(right);
        if (er < score) { score = er; bestInt = right; }
      }
    }
    double best = static_cast<double>(bestInt);
    if (bestInt > lo && bestInt < hi)
    {
      const double a = errorInt(bestInt - 1), b = score, c = errorInt(bestInt + 1);
      const double curvature = a - 2. * b + c;
      if (curvature > 1.e-20) best += std::clamp(.5 * (a - c) / curvature, -1., 1.);
    }
    return std::clamp(best, static_cast<double>(lo), static_cast<double>(hi));
  }
  std::array<grid_fx::DelayLine, 2> mLine;
  double mRate = 48000., mDelay = 1200., mNext = 1200., mFade = 1., mCenter = 600.;
  double mFadeSeconds = .004;
  double mFastEnv = 0., mSlowEnv = 0., mFastAtt = 0., mFastRel = 0., mSlowAtt = 0., mSlowRel = 0.;
  bool mCompact = false;
};
} // namespace pitch_shift

// Fixed interval for both channels; no pitch/key tracking, mono sum or dry
// delay. Pre-filtering anti-aliases upward shifts; output high cut is post-shift only.
class SlotPitchShift
{
public:
  void Reset(double rate)
  {
    mRate = std::max(1., rate); mControls.Reset(mRate); mGrains.Reset(mRate);
    mPre = {}; mPost = {}; mPitchBlend = 0.; mFirst = true;
    mCounter = 0; mLastCutoff = -1.; mLastTone = -1.;
  }
  void Process(double* l, double* r, int n, const UtilityControls& c)
  {
    mControls.Target(c.pitchShift, uPitchInterval);
    const double pitchTarget = std::abs(c.pitchShift[0] + .01 * c.pitchShift[1]) > 1.e-4 ? 1. : 0.;
    if (mFirst) { mPitchBlend = pitchTarget; mFirst = false; }
    for (int i = 0; i < n; ++i)
    {
      const auto& v = mControls.Tick();
      const double pitch = v[0] + .01 * v[1];
      const double ratio = mRatio(pitch / 12., [](double x) { return std::exp2(x); });
      mPitchBlend += std::clamp(pitchTarget - mPitchBlend, -1. / (.02 * mRate), 1. / (.02 * mRate));
      if (mCounter++ == 0)
      {
        const double cutoff = .4 * mRate / std::max(1., ratio);
        if (cutoff != mLastCutoff)
        {
          const double g = std::tan(grid_fx::pi * cutoff / mRate);
          for (int b = 0; b < 2; ++b)
          { const double k = b ? .7653668647301795 : 1.8477590650225735;
            mA1[b] = 1. / (1. + g * (g + k)); mA2[b] = g * mA1[b]; mA3[b] = g * mA2[b]; }
          mLastCutoff = cutoff;
        }
        if (v[2] != mLastTone)
        { mLow = std::exp(-2. * grid_fx::pi * std::min(v[2], .4 * mRate) / mRate); mLastTone = v[2]; }
      }
      mCounter %= 16;
      const double dryL = l[i], dryR = r ? r[i] : dryL;
      const double preL = Filter(dryL, 0), preR = r ? Filter(dryR, 1) : preL;
      auto wet = mGrains.Tick(preL, preR, ratio, r != nullptr, c.pitchMode);
      // Land on exact dry after the inaudible final part of a Mix fade.
      const double mix = c.pitchShift[4] <= 0. && v[4] < 1.e-10 ? 0. : v[4] * .01;
      const double output = mOutput(v[3] * .05, [](double db) { return std::pow(10., db); });
      const double toneBlend = std::clamp((16000. - v[2]) / 1000., 0., 1.);
      for (int ch = 0; ch < (r ? 2 : 1); ++ch)
      {
        const double dry = ch ? dryR : dryL;
        const double raw = dry + mPitchBlend * (wet[ch] - dry);
        double toned = raw;
        for (auto& pole : mPost[ch])
        { pole = grid_fx::Flush(toned + mLow * (pole - toned)); toned = pole; }
        const double postWeight = toneBlend + mPitchBlend * (1. - toneBlend);
        const double voice = raw + postWeight * (toned - raw);
        (ch ? r[i] : l[i]) = mix == 0. || (mPitchBlend == 0. && toneBlend == 0.)
          ? dry * output : (dry + mix * (voice - dry)) * output;
      }
    }
  }
private:
  struct State { double a = 0., b = 0.; };
  // Andrew Simper's TPT state-variable low-pass equations; see notices.
  double Filter(double x, int ch)
  {
    for (int b = 0; b < 2; ++b)
    {
      auto& s = mPre[ch][b]; const double v3 = x - s.b;
      const double v1 = mA1[b] * s.a + mA2[b] * v3;
      const double v2 = s.b + mA2[b] * s.a + mA3[b] * v3;
      s.a = grid_fx::Flush(2. * v1 - s.a); s.b = grid_fx::Flush(2. * v2 - s.b); x = v2;
    }
    return x;
  }
  pitch_shift::Grains mGrains;
  grid_fx::SmoothControls<5> mControls;
  grid_fx::Memo mOutput, mRatio;
  std::array<std::array<State, 2>, 2> mPre{};
  std::array<std::array<double, 2>, 2> mPost{};
  std::array<double, 2> mA1{}, mA2{}, mA3{};
  double mRate = 48000., mLow = 0., mLastCutoff = -1., mLastTone = -1., mPitchBlend = 0.;
  int mCounter = 0; bool mFirst = true;
};
