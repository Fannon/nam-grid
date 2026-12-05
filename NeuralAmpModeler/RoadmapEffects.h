#pragma once
#include "SlotTimeEffects.h"
#include "dsp/PeakLimiter.h"
#include "dsp/StateVariableFilter.h"
#include "SlotPitchShift.h"
#include "dsp/BitQuantizer.h"
#include "dsp/OversampledMix.h"
#include <memory>

// Original NAM Grid DSP. All storage is prepared while processing is stopped.
// These are musical algorithms, not reproductions of commercial products.
namespace grid_roadmap
{
inline double Gain(double db) { return std::pow(10., db * .05); }
inline double Pole(double hz, double rate) { return std::exp(-2. * grid_fx::pi * std::min(hz, .45 * rate) / rate); }
// Identical expressions, cached on the complete pow/exp argument for per-sample use.
inline double Gain(grid_fx::Memo& memo, double db) { return memo(db * .05, [](double x) { return std::pow(10., x); }); }
inline double Pole(grid_fx::Memo& memo, double hz, double rate)
{ return memo(-2. * grid_fx::pi * std::min(hz, .45 * rate) / rate, [](double x) { return std::exp(x); }); }
inline double Low(double x, double& state, double coefficient)
{ return state = grid_fx::Flush(x + coefficient * (state - x)); }

class Rotary
{
public:
  void Reset(double rate)
  {
    mRate = rate; mPhase = mDrumPhase = 0.; mSpeed = .8; mDrumSpeed = .584;
    mSplit = {}; mShadow = {};
    mControls.Reset(rate); mOutputControls.Reset(rate);
    for (auto& line : mHorn) line.Reset(static_cast<int>(rate * .012));
    for (auto& line : mDrum) line.Reset(static_cast<int>(rate * .012));
    for (auto& filter : mDriveFilters) filter.Reset();
    for (auto& shaper : mDriveShape) shaper.Reset();
    mSplitG = std::tan(grid_fx::pi * std::min(800., .4 * rate) / rate);
  }
  void Process(double* l, double* r, int n, const UtilityControls& c)
  {
    mControls.Target(c.rotary, uRotarySlow);
    mOutputControls.Target({c.extra.rotaryBalance, c.extra.rotaryWetOutput}, {uRotaryBalance, uRotaryWetOutput});
    for (int i = 0; i < n; ++i)
    {
      const auto& v = mControls.Tick();
      const auto& output = mOutputControls.Tick();
      const double balance = output[0] * .01, wetGain = Gain(mWetGain, output[1]);
      const double speed = c.rotary[2] >= .5 ? v[1] : v[0];
      const double inertia = mInertia(v[3], [&](double seconds) { return std::exp(-1. / (seconds * mRate)); });
      const double drumInertia = std::sqrt(inertia);
      mSpeed = speed + inertia * (mSpeed - speed);
      mDrumSpeed = .73 * speed + drumInertia * (mDrumSpeed - .73 * speed);
      mPhase = std::fmod(mPhase + mSpeed / mRate, 1.);
      mDrumPhase = std::fmod(mDrumPhase + mDrumSpeed / mRate, 1.);
      const double dry[]{l[i], r ? r[i] : l[i]}, drive = Gain(mDrive, v[4]), mix = v[6] * .01;
      double wet[2]{};
      for (int ch = 0; ch < (r ? 2 : 1); ++ch)
      {
        const double angle = 2. * grid_fx::pi * (mPhase + (ch ? .25 * v[5] * .01 : 0.));
        const double drumAngle = 2. * grid_fx::pi * (mDrumPhase + (ch ? .25 * v[5] * .01 : 0.));
        const double voiced = mDriveFilters[ch].Tick(dry[ch], [&](double x) { return mDriveShape[ch].Tanh(x * drive); });
        const auto split = mSplit[ch].Tick(voiced, mSplitG, std::sqrt(2.));
        const double low = split.low, high = split.high;
        const double horn = mHorn[ch].ReadCubic(mRate * (.004 + .0005 * std::sin(angle)));
        const double drum = mDrum[ch].ReadCubic(mRate * (.003 + .0003 * std::sin(drumAngle)));
        mHorn[ch].Push(high); mDrum[ch].Push(low);
        const double facing = .5 + .5 * std::cos(angle);
        const double shadow = std::exp(-2. * grid_fx::pi * std::min(1800. + 8000. * facing, .4 * mRate) / mRate);
        const double shaded = Low(horn, mShadow[ch], shadow);
        wet[ch] = (1. - std::max(0., balance)) * drum * (.78 + .22 * std::cos(drumAngle))
                  + (1. + std::min(0., balance)) * shaded * (.32 + .68 * facing);
      }
      l[i] = dry[0] + mix * (wet[0] * wetGain - dry[0]);
      if (r) r[i] = dry[1] + mix * (wet[1] * wetGain - dry[1]);
    }
  }
private:
  grid_fx::SmoothControls<7> mControls;
  grid_fx::SmoothControls<2> mOutputControls;
  std::array<grid_fx::DelayLine, 2> mHorn, mDrum;
  std::array<grid_oversampling::IIR<2>, 2> mDriveFilters;
  std::array<grid_adaa::Average, 2> mDriveShape;
  std::array<grid_filter::StateVariable, 2> mSplit;
  std::array<double, 2> mShadow{};
  grid_fx::Memo mInertia, mDrive, mWetGain;
  double mRate = 48000., mPhase = 0., mDrumPhase = 0., mSpeed = .8, mDrumSpeed = .584, mSplitG = 0.;
};

class Vibe
{
public:
  void Reset(double rate)
  {
    mRate = rate; mPhase = mMode = 0.; mState = {}; mCounter = 0; mFirst = mFirstCoefficients = true;
    mVoicing = 0.; mBulb = .5;
    mBulbRise = 1. - std::exp(-1. / (.018 * std::max(1., rate)));
    mBulbFall = 1. - std::exp(-1. / (.055 * std::max(1., rate)));
    mBulbRise16 = std::exp(-16. / (.018 * std::max(1., rate)));
    mBulbFall16 = std::exp(-16. / (.055 * std::max(1., rate)));
    mControls.Reset(rate); mExtension.Reset(rate);
  }
  void Process(double* x, int n, const UtilityControls& c, bool right = false)
  {
    mExtension.Target({right ? c.extra.vibeSpread : 0.}, uVibeSpread);
    auto values = c.modulation;
    if (c.sync) values[0] = 1. / grid_tempo::Seconds(c.tempo, c.division);
    mControls.Target(values, uModRate, c.sync);
    const double voicingTarget = c.vibeVoicing >= 1 ? 1. : 0.;
    if (mFirst) { mMode = c.vibeMode >= .5 ? 1. : 0.; mVoicing = voicingTarget; mFirst = false; }
    constexpr double centers[]{180., 430., 1050., 2900.};
    // 1968 Shin-ei Uni-Vibe asymmetric capacitor ratios (two widely spaced lower poles and a
    // clustered upper-mid pair) paired with an incandescent bulb / CdS LDR slew.
    constexpr double centers68[]{85., 310., 1180., 1680.};
    const double modeStep = 1. / (.005 * mRate);
    for (int i = 0; i < n; ++i)
    {
      const auto& v = mControls.Tick();
      mPhase = std::fmod(mPhase + v[0] / mRate, 1.);
      mVoicing += std::clamp(voicingTarget - mVoicing, -modeStep, modeStep);
      // Unequal optical stages and a skewed lamp response produce the deep,
      // asymmetric pulse, distinct from the evenly swept general-purpose phaser.
      const auto& extra = mExtension.Tick();
      if (mVoicing > 0.)
      {
        const double phaseNow = mPhase + .005 * extra[0];
        const double drive = .5 * (1. + std::sin(2. * grid_fx::pi * phaseNow));
        mBulb = grid_fx::Flush(mBulb + (drive > mBulb ? mBulbRise : mBulbFall) * (drive - mBulb));
      }
      // Keep the LFO/control clocks sample-based; amortize expensive optical
      // filter coefficients over 16 samples, independently of host blocks. Each
      // quantum glides linearly to the coefficients 16 samples ahead, so the
      // sweep follows the per-sample curve without steps or added lag.
      if (mCounter == 0)
      {
        const auto coefficients = [&](double ahead, std::array<double, 4>& out) {
          const double phase = mPhase + ahead * v[0] / mRate + .005 * extra[0];
          const double sine = std::sin(2. * grid_fx::pi * phase);
          const double lamp = (sine + .28 * std::sin(4. * grid_fx::pi * phase + .6)) * v[1] * .01;
          double sweep68 = 0.;
          if (mVoicing > 0.)
          {
            const double drive = .5 * (1. + sine);
            const double bulb = ahead > 0. ? drive + (drive > mBulb ? mBulbRise16 : mBulbFall16) * (mBulb - drive) : mBulb;
            const double lux = std::pow(std::clamp(bulb, 0., 1.), 1.35);
            sweep68 = (lux - .42) * 2.1 * v[1] * .01 * (1.35 + v[3] * .014);
          }
          for (int j = 0; j < 4; ++j)
          {
            double aClassic = 0.;
            if (mVoicing < 1.)
            {
              const double f = std::min(.4 * mRate, centers[j] * std::exp2(lamp * (1.2 + v[3] * .012)));
              const double t = std::tan(grid_fx::pi * f / mRate);
              aClassic = (t - 1.) / (t + 1.);
            }
            if (mVoicing <= 0.)
              out[j] = aClassic;
            else
            {
              const double f68 = std::clamp(centers68[j] * std::exp2(sweep68), 30., .4 * mRate);
              const double t68 = std::tan(grid_fx::pi * f68 / mRate);
              const double a68 = (t68 - 1.) / (t68 + 1.);
              out[j] = mVoicing >= 1. ? a68 : aClassic + mVoicing * (a68 - aClassic);
            }
          }
        };
        if (mFirstCoefficients) { coefficients(0., mCoefficient); mFirstCoefficients = false; }
        std::array<double, 4> target;
        coefficients(16., target);
        for (int j = 0; j < 4; ++j) mCoefficientStep[j] = (target[j] - mCoefficient[j]) / 16.;
      }
      mCounter = (mCounter + 1) % 16;
      double wet = x[i];
      for (int j = 0; j < 4; ++j)
      {
        const double a = mCoefficient[j];
        mCoefficient[j] += mCoefficientStep[j];
        const double y = a * wet + mState[j];
        mState[j] = grid_fx::Flush(wet - a * y); wet = y;
      }
      mMode += std::clamp((c.vibeMode >= .5 ? 1. : 0.) - mMode, -modeStep, modeStep);
      const double voiced = .5 * (x[i] + wet) + .5 * mMode * (wet - x[i]);
      x[i] += v[4] * .01 * (voiced - x[i]);
    }
  }
private:
  grid_fx::SmoothControls<5> mControls;
  grid_fx::SmoothControls<1> mExtension;
  std::array<double, 4> mState{}, mCoefficient{}, mCoefficientStep{};
  double mRate = 48000., mPhase = 0., mMode = 0., mVoicing = 0., mBulb = .5;
  double mBulbRise = 0., mBulbFall = 0., mBulbRise16 = 0., mBulbFall16 = 0.;
  int mCounter = 0;
  bool mFirst = true, mFirstCoefficients = true;
};

class Octaver
{
public:
  void Reset(double rate)
  {
    mRate = rate; mEnv = mDetectEnv = mLastDetect = 0.; mPositive = false; mOne = mTwo = 1.;
    mTracking.Reset(); mTracking2.Reset();
    mTone = {}; mDcLow = {};
    mStereoPole = std::exp(-1. / (.005 * rate));
    mSideStep = 1. / std::max(1., .003 * rate);
    mMidPower = mSidePower = mBalance = mSideBlend = 0.;
    mSideSign = 1.;
    mTrackSide = false;
    mControls.Reset(rate); mTracker.Reset(rate);
  }
  void Process(double* l, double* r, int n, const UtilityControls& c)
  {
    mControls.Target(c.octaver, uOctDry);
    mTracker.Target({c.extra.octTrackingFilter}, uOctTrackingFilter);
    const double attack = std::exp(-1. / (.002 * mRate)), release = std::exp(-1. / (.04 * mRate));
    const double dc = Pole(20., mRate);
    for (int i = 0; i < n; ++i)
    {
      const auto& v = mControls.Tick();
      const double dryL = l[i], dryR = r ? r[i] : dryL;
      const double mono = r ? TrackingInput(dryL, dryR) : dryL;
      const double tracking = mTrackingG(mTracker.Tick()[0], [&](double hz) { return std::tan(grid_fx::pi * std::min(hz, .4 * mRate) / mRate); });
      const double detect = mTracking2.Tick(mTracking.Tick(mono, tracking, std::sqrt(2.)).low, tracking, std::sqrt(2.)).low;
      const double detectedPeak = std::abs(detect), peak = std::abs(mono);
      mEnv = grid_fx::Flush(peak + (peak > mEnv ? attack : release) * (mEnv - peak));
      mDetectEnv = grid_fx::Flush(detectedPeak + (detectedPeak > mDetectEnv ? attack : release) * (mDetectEnv - detectedPeak));
      const double hysteresis = std::max(1.e-9, mDetectEnv * .03);
      const double oldOne = mOne, oldTwo = mTwo;
      if (!mPositive && detect > hysteresis)
      {
        mPositive = true; mOne = -mOne;
        if (mOne > 0.) mTwo = -mTwo;
      }
      else if (mPositive && detect < -hysteresis) mPositive = false;
      // Integrate an edge at its interpolated detector crossing. This limits
      // the excitation before the two-pole reconstruction and DC blocker.
      const double crossing = std::clamp((hysteresis - mLastDetect) / std::max(1.e-15, detect - mLastDetect), 0., 1.);
      mLastDetect = detect;
      const double amplitude = mEnv * std::clamp((mEnv - 1.e-6) / 9.e-6, 0., 1.);
      const double g = mToneG(v[3], [&](double hz) { return std::tan(grid_fx::pi * std::min(hz, .4 * mRate) / mRate); });
      const double wave[]{oldOne == mOne ? mOne : crossing * oldOne + (1. - crossing) * mOne,
                          oldTwo == mTwo ? mTwo : crossing * oldTwo + (1. - crossing) * mTwo};
      double sub = 0.;
      for (int j = 0; j < 2; ++j)
      {
        const double low = mTone[j].Tick(wave[j] * amplitude, g, std::sqrt(2.)).low;
        mDcLow[j] = grid_fx::Flush(low + dc * (mDcLow[j] - low));
        sub += (low - mDcLow[j]) * v[j + 1] * .01;
      }
      const double gain = Gain(mGain, v[4]);
      l[i] = (dryL * v[0] * .01 + sub) * gain;
      if (r) r[i] = (dryR * v[0] * .01 + sub) * gain;
    }
  }
private:
  double TrackingInput(double left, double right)
  {
    const double mid = .5 * (left + right), side = .5 * (left - right);
    const auto observe = [this](double state, double value) {
      return grid_fx::Flush(value + mStereoPole * (state - value));
    };
    mMidPower = observe(mMidPower, mid * mid);
    mSidePower = observe(mSidePower, side * side);
    mBalance = observe(mBalance, mid * side);
    // A hard-panned note has equal mid and side power. Favor the side only
    // when the sum cancels, and hold its polarity for the whole transition.
    if (mTrackSide)
      mTrackSide = mSidePower > 2. * mMidPower;
    else if (mSidePower > 4. * mMidPower && mSidePower > 1.e-12)
    {
      if (mSideBlend == 0.) mSideSign = mBalance >= 0. ? 1. : -1.;
      mTrackSide = true;
    }
    mSideBlend += std::clamp(double(mTrackSide) - mSideBlend, -mSideStep, mSideStep);
    return mid + mSideBlend * (mSideSign * side - mid);
  }

  grid_fx::SmoothControls<5> mControls;
  grid_fx::SmoothControls<1> mTracker;
  grid_filter::StateVariable mTracking, mTracking2;
  std::array<grid_filter::StateVariable, 2> mTone;
  std::array<double, 2> mDcLow{};
  grid_fx::Memo mTrackingG, mToneG, mGain;
  double mRate = 48000., mEnv = 0., mDetectEnv = 0., mLastDetect = 0., mOne = 1., mTwo = 1.;
  double mStereoPole = 0., mSideStep = 0.;
  double mMidPower = 0., mSidePower = 0., mBalance = 0., mSideBlend = 0., mSideSign = 1.;
  bool mPositive = false, mTrackSide = false;
};

class Doubler
{
public:
  void Reset(double rate)
  {
    mRate = rate; mControls.Reset(rate); mExtension.Reset(rate); mHumanPhase = 0.; mWetLow = {};
    for (auto& grains : mGrains) grains.Reset(rate);
  }
  void Process(double* l, double* r, int n, const UtilityControls& c)
  {
    mControls.Target(c.doubler, uDoubleDetune);
    mExtension.Target({c.extra.doubleHumanize, c.extra.doubleHighCut}, std::array<int, 2>{uDoubleHumanize, uDoubleHighCut});
    for (int i = 0; i < n; ++i)
    {
      const auto& v = mControls.Tick();
      const double dry[]{l[i], r ? r[i] : l[i]}; double wet[2]{};
      const auto& extra = mExtension.Tick();
      mHumanPhase += 1. / mRate;
      if (mHumanPhase >= 1000.) mHumanPhase -= 1000.;
      for (int ch = 0; ch < 2; ++ch)
      {
        double drift = 0., pitchDrift = 0.;
        if (extra[0] > 0.)
        {
          const double t = mHumanPhase;
          drift = .65 * std::sin(2. * grid_fx::pi * t * (ch ? .173 : .137))
                  + .35 * std::sin(2. * grid_fx::pi * t * (ch ? .317 : .283) + .7);
          pitchDrift = .65 * std::sin(2. * grid_fx::pi * t * (ch ? .157 : .113) + 1.3)
                       + .35 * std::sin(2. * grid_fx::pi * t * (ch ? .331 : .271) + .4);
        }
        const double cents = (ch ? -v[0] : v[0]) + std::min(extra[0] * .04, .75 * v[0]) * pitchDrift;
        const double ratio = mRatio[ch](cents / 1200., [](double x) { return std::exp2(x); });
        // Delay separates the two grain centers. Human timing drift remains
        // independent of the matched pitch-grain transitions.
        const double center = std::clamp(.004 + v[1] * .001 * (ch ? 1. : .5) + extra[0] * .00002 * drift, .004, .055);
        mGrains[ch].Compact(center);
        wet[ch] = mGrains[ch].Tick(dry[ch], 0., ratio, false)[0];
        mWetLow[ch] = Low(wet[ch], mWetLow[ch], Pole(mTone, extra[1], mRate));
        const double cutBlend = std::clamp((20000. - extra[1]) / 1000., 0., 1.);
        wet[ch] += cutBlend * (mWetLow[ch] - wet[ch]);
      }
      const double mid = .5 * (wet[0] + wet[1]), side = .5 * (wet[0] - wet[1]) * v[2] * .01;
      const double mix = v[3] * .01, gain = Gain(mGain, v[4]);
      l[i] = (dry[0] + mix * (mid + side - dry[0])) * gain;
      if (r) r[i] = (dry[1] + mix * (mid - side - dry[1])) * gain;
    }
  }
private:
  std::array<pitch_shift::Grains, 2> mGrains;
  grid_fx::SmoothControls<2> mExtension;
  grid_fx::SmoothControls<5> mControls;
  grid_fx::Memo mTone, mGain;
  std::array<grid_fx::Memo, 2> mRatio;
  std::array<double, 2> mWetLow{};
  double mHumanPhase = 0., mRate = 48000.;
};

// Stereo history shared by reverse/hold/stutter. Reads are bounded, and overlap
// windows remove hard capture/repeat seams. A capture is transient audio, not state.
class Capture
{
public:
  void Reset(double rate, double maxSeconds = 8.1, SlotEffect effect = SlotEffect::NAM)
  {
    mMixLaw.Reset(rate);
    mRate = rate; mWrite = mStart = mPosition = mLength = mLoopPeriod = mRefresh = mAvailable = 0; mHeld = false; mCycleStart = true; mOverlapWritten = mOverlapNeeded = 0;
    mLastSeamFade = 0; mSeamCorrelation = 0.; mInSeam = false; mSeamScanCooldown = 0;
    mRevReady = false; mRevPhase = 0.; mRevOnset = 0.; mRevHPPole = Pole(70., rate);
    mRevHP = {}; mRevHead = {};
    mLow = {}; mWetGain = 0.; mTransition = 0; mLastWet = mTransitionFrom = {};
    mMaxWindow = std::max<size_t>(16, static_cast<size_t>(rate * maxSeconds));
    const bool needDoubleHistory = effect == SlotEffect::NAM || effect == SlotEffect::ReverseDelay;
    const size_t historySize = needDoubleHistory ? mMaxWindow * 2 + 8 : static_cast<size_t>(rate * maxSeconds * 1.25) + 4;
    for (auto& b : mHistory) b.assign(historySize, 0.);
    if (effect == SlotEffect::ReverseDelay)
      for (auto& b : mCaptured) std::vector<double>().swap(b);
    else
      for (auto& b : mCaptured) b.assign(historySize, 0.);
    mFreezePole = Pole(100., rate);
    mFreezeHP = {}; mFreezeAllpass = {}; mFreezeAllpassIndex = {};
    for (int ch = 0; ch < 2; ++ch)
      for (int section = 0; section < 2; ++section)
        mFreezeAllpass[ch][section].assign(std::max(2, int(rate * (section ? .0037 : .0013))), 0.);
    for (auto& b : mStutterTransition) b.assign(std::max(1, int(.005 * rate)), 0.);
    mFreeze.Reset(rate); mStutter.Reset(rate); mDelay.Reset(rate); mOutput.Reset(rate); mCaptureExtras.Reset(rate);
    mDrain.Reset(rate);
  }
  void Process(double* l, double* r, int n, SlotEffect effect, const UtilityControls& c, bool draining = false)
  {
    mFreeze.Target(c.freeze, uFreezeHold);
    mCaptureExtras.Target({c.extra.reverseFeedback, c.extra.freezeAttack, c.extra.freezeRelease},
      std::array<int, 3>{uReverseFeedback, uFreezeAttack, uFreezeRelease});
    auto stutter = c.stutter; auto delay = c.delay;
    if (c.sync)
    {
      stutter[0] = grid_tempo::Seconds(c.tempo, c.division) * 1000.;
      delay[0] = stutter[0];
    }
    mStutter.Target(stutter, uStutterTime, c.sync); mDelay.Target(delay, uDelayTime, c.sync);
    mOutput.Target({c.delayOutput}, uDelayOutput);
    for (int i = 0; i < n; ++i)
    {
      mMixLaw.Tick(c.constantDry);
      const auto& extra = mCaptureExtras.Tick();
      const double live = mDrain.Tick(draining);
      const auto& f = mFreeze.Tick(); const auto& s = mStutter.Tick(); const auto& d = mDelay.Tick();
      const bool freeze = effect == SlotEffect::Freeze, reverse = effect == SlotEffect::ReverseDelay;
      const bool hold = freeze && c.freeze[0] >= .5;
      const double seamless = effect == SlotEffect::Stutter ? std::clamp(s[1] - 99., 0., 1.) : 0.;
      const size_t length = static_cast<size_t>(std::clamp((freeze ? f[1] : reverse ? d[0] : s[0]) * .001 * mRate,
                                                        16., static_cast<double>(mMaxWindow)));
      const size_t capturedLength = effect == SlotEffect::Stutter ? length + length / 4 : length;
      const double dry[]{l[i], r ? r[i] : l[i]};
      // Append the continuation of a full-duty slice during its first quarter
      // cycle. The seam reads it only near the cycle's end, so no future samples
      // are required and the first repeat still starts after exactly Window.
      if (mOverlapWritten < mOverlapNeeded)
      {
        const size_t index = (mStart + mLoopPeriod + mOverlapWritten) % mCaptured[0].size();
        for (int ch = 0; ch < 2; ++ch) mCaptured[ch][index] = dry[ch];
        ++mOverlapWritten;
      }
      // Keep recording into mHistory continuously (including while Freeze is held, since
      // mCaptured owns the frozen bank) so chord-to-chord re-latching works immediately.
      for (int ch = 0; ch < 2; ++ch)
      {
        double fb = 0.;
        if (reverse)
        {
          mRevHP[ch] = grid_fx::Flush(mLastWet[ch] + mRevHPPole * (mRevHP[ch] - mLastWet[ch]));
          fb = extra[0] * .01 * (mLastWet[ch] - mRevHP[ch]) * live;
        }
        mHistory[ch][mWrite] = dry[ch] + fb;
      }
      if (++mWrite == mHistory[0].size()) mWrite = 0; // Avoid per-sample integer division.
      mAvailable = std::min(mHistory[0].size(), mAvailable + 1);
      const bool refreshEnabled = effect != SlotEffect::Stutter || c.extra.stutterHold < .5;
      const size_t refreshFrames = std::max(size_t{1}, mLoopPeriod) * 4;
      const bool refreshDue = !freeze && !reverse && (mLength == 0 || (refreshEnabled && ++mRefresh >= refreshFrames && mCycleStart));
      if (mAvailable >= length && ((hold && !mHeld) || refreshDue))
      {
        if (effect == SlotEffect::Stutter && mLength)
        {
          for (int ch = 0; ch < 2; ++ch)
            for (size_t j = 0; j < mStutterTransition[ch].size(); ++j)
            {
              const size_t position = (mPosition + j) % mLoopPeriod;
              const size_t oldFade = std::min(mLoopPeriod / 4, size_t(s[2] * .001 * mRate));
              const double sourcePosition = position + seamless * oldFade;
              const size_t whole = size_t(sourcePosition);
              const double fraction = sourcePosition - whole;
              const size_t index = (mStart + whole) % mCaptured[ch].size();
              const size_t next = (index + 1) % mCaptured[ch].size();
              const double gateEnd = mLoopPeriod * s[1] * .01;
              const double edge = std::max(1., std::min(double(mLoopPeriod) / 4., std::min(s[2] * .001 * mRate, .45 * gateEnd)));
              const double gate = .5 - .5 * std::cos(grid_fx::pi *
                std::clamp(std::min(position / edge, (gateEnd - position) / edge), 0., 1.));
              const double taper = gate + seamless * (1. - gate);
              const double source = mCaptured[ch][index] + fraction * (mCaptured[ch][next] - mCaptured[ch][index]);
              mStutterTransition[ch][j] = source * taper;
            }
        }
        // Swap complete banks rather than copying a potentially multi-second
        // window on the audio thread. Only the reserved overlap is filled afterward.
        for (int ch = 0; ch < 2; ++ch) mHistory[ch].swap(mCaptured[ch]);
        mLength = capturedLength; mLoopPeriod = length; mStart = (mWrite + mHistory[0].size() - length) % mHistory[0].size();
        mPosition = mRefresh = mAvailable = 0;
        mOverlapWritten = 0; mOverlapNeeded = capturedLength - length;
        mLastSeamFade = 0;
        mInSeam = false;
        mSeamScanCooldown = 0;
        mTransitionFrom = mLastWet; mTransition = std::max(1, static_cast<int>(.005 * mRate));
        if (hold) mHeld = true;
      }
      mCycleStart = false;
      if (!hold) mHeld = false;
      const double targetGain = freeze && !mHeld ? 0. : 1.;
      mWetGain += std::clamp(targetGain - mWetGain, -1. / ((freeze ? extra[2] * .001 : .005) * mRate), 1. / ((freeze ? extra[1] * .001 : .005) * mRate));
      const size_t fade = std::max(size_t{1}, std::min(mLoopPeriod / 4,
                                  static_cast<size_t>(mRate * .001 * (freeze ? f[2] : reverse ? 5. : s[2]))));
      const auto read = [&](int ch, size_t p) {
        // Same indices as modulo: callers pass p < mLength, and mStart, p < size.
        if (const size_t period = std::max(size_t{1}, mLength); p >= period) p %= period;
        if (reverse) p = mLength - 1 - p;
        const size_t index = mStart + p, size = mCaptured[ch].size();
        return mCaptured[ch][index >= size ? index - size : index];
      };
      const auto readFractional = [&](int ch, double position) {
        const size_t whole = size_t(position);
        const double fraction = position - whole;
        const double sample = read(ch, whole);
        return sample + fraction * (read(ch, whole + 1) - sample);
      };
      const double overlap = effect == SlotEffect::Stutter ? seamless * fade : double(fade);
      const bool inSeam = freeze && mLength > 0 && mPosition >= mLength - fade;
      if (mSeamScanCooldown > 0) --mSeamScanCooldown;
      if (inSeam && !mInSeam && (mHeld || mWetGain > 0.) && fade != mLastSeamFade && mSeamScanCooldown == 0)
      {
        // Estimate normalized seam correlation across at most 64 evenly spaced points on seam
        // entry so correlated sustained tones stay flat (no +3 dB bump) while uncorrelated
        // material avoids -3 dB dips, capped at 50 Hz under Crossfade automation.
        mLastSeamFade = fade;
        mSeamScanCooldown = std::max(1, static_cast<int>(.02 * mRate));
        const size_t samples = std::min(fade, size_t{64});
        double dot = 0., energyOut = 0., energyIn = 0.;
        for (size_t k = 0; k < samples; ++k)
        {
          const size_t offset = (k * fade) / samples;
          for (int ch = 0; ch < 2; ++ch)
          {
            const double outSample = read(ch, mLength - fade + offset);
            const double inSample = read(ch, offset);
            dot += outSample * inSample;
            energyOut += outSample * outSample;
            energyIn += inSample * inSample;
          }
        }
        const double denom = std::sqrt(energyOut * energyIn);
        mSeamCorrelation = denom > 1.e-18 ? std::clamp(dot / denom, 0., 1.) : 0.;
      }
      mInSeam = inSeam;
      double wet[2]{};
      if (reverse)
      {
        const size_t size = mHistory[0].size();
        if (!mRevReady && mAvailable >= length)
        {
          mRevReady = true; mRevPhase = .5; mRevOnset = 0.;
          mRevHead[0] = {mWrite, 0, true};
          mRevHead[1] = {mWrite, 0, true};
        }
        else if (mRevReady)
        {
          const double prevPhase = mRevPhase;
          mRevPhase += 1. / static_cast<double>(length);
          if (mRevPhase >= 1.) mRevPhase -= 1.;
          if (mRevPhase < prevPhase) mRevHead[0] = {mWrite, 0, true};
          if (prevPhase < .5 && mRevPhase >= .5) mRevHead[1] = {mWrite, 0, true};
          mRevOnset = std::min(1., mRevOnset + 1. / std::max(1., .005 * mRate));
        }
        if (mRevReady)
        {
          const double u0 = mRevPhase;
          const double u1 = mRevPhase < .5 ? mRevPhase + .5 : mRevPhase - .5;
          const double w0 = .5 - .5 * std::cos(2. * grid_fx::pi * u0);
          const double w1 = .5 - .5 * std::cos(2. * grid_fx::pi * u1);
          const double lpPole = Pole(mTone, d[2], mRate);
          for (int ch = 0; ch < 2; ++ch)
          {
            double sum = 0.;
            const double w[2]{w0, w1};
            for (int h = 0; h < 2; ++h)
            {
              const size_t offset = 1 + std::min(size - 2, mRevHead[h].age);
              const size_t idx = mRevHead[h].anchor >= offset ? mRevHead[h].anchor - offset : size - (offset - mRevHead[h].anchor);
              sum += w[h] * mHistory[ch][idx];
            }
            wet[ch] = mRevOnset * sum;
            wet[ch] = Low(wet[ch], mLow[ch], lpPole);
            mLastWet[ch] = wet[ch];
          }
          for (int h = 0; h < 2; ++h) ++mRevHead[h].age;
        }
      }
      else
      {
      for (int ch = 0; ch < 2; ++ch)
      {
        if (mLength)
        {
          wet[ch] = effect == SlotEffect::Stutter ? readFractional(ch, mPosition + overlap) : read(ch, mPosition);
          // Fade to the next loop's beginning before wrapping (ReverseDelay swaps banks via mTransition).
          if (overlap > 0. && mPosition >= mLoopPeriod - overlap)
          {
            const double position = mPosition - (mLoopPeriod - overlap);
            const double a = position / overlap;
            const double v = .5 - .5 * std::cos(grid_fx::pi * a), u = 1. - v;
            const double norm = freeze ? std::sqrt(u * u + v * v + 2. * mSeamCorrelation * u * v) : 1.;
            const double outW = u / norm, inW = v / norm;
            const double incoming = effect == SlotEffect::Stutter ? readFractional(ch, position) : read(ch, size_t(position));
            wet[ch] = wet[ch] * outW + incoming * inW;
          }
          if (!freeze)
          {
            const double gateEnd = mLoopPeriod * s[1] * .01;
            const double edge = std::max(1., std::min(double(fade), .45 * gateEnd));
            const double gate = .5 - .5 * std::cos(grid_fx::pi *
              std::clamp(std::min(mPosition / edge, (gateEnd - mPosition) / edge), 0., 1.));
            wet[ch] *= gate + seamless * (1. - gate);
          }
        }
        if (effect == SlotEffect::Stutter && mTransition > 0)
        {
          const size_t at = mStutterTransition[ch].size() - std::min(size_t(mTransition), mStutterTransition[ch].size());
          const double a = .5 - .5 * std::cos(grid_fx::pi * at / mStutterTransition[ch].size());
          wet[ch] = mStutterTransition[ch][at] + a * (wet[ch] - mStutterTransition[ch][at]);
        }
        if (freeze)
        {
          const double hp = mFreezePole;
          mFreezeHP[ch] = grid_fx::Flush(wet[ch] + hp * (mFreezeHP[ch] - wet[ch]));
          wet[ch] -= mFreezeHP[ch];
          for (int section = 0; section < 2; ++section)
          {
            auto& line = mFreezeAllpass[ch][section];
            auto& at = mFreezeAllpassIndex[ch][section];
            const double delayed = line[at], output = delayed - .25 * wet[ch];
            line[at] = grid_fx::Flush(wet[ch] + .25 * output);
            wet[ch] = output;
            if (++at == line.size()) at = 0;
          }
        }
        wet[ch] = Low(wet[ch], mLow[ch], Pole(mTone, freeze ? f[3] : 18000., mRate));
        if (mTransition > 0 && effect != SlotEffect::Stutter)
        {
          const double a = 1. - static_cast<double>(mTransition) / std::max(1, static_cast<int>(.005 * mRate));
          wet[ch] = mTransitionFrom[ch] + a * (wet[ch] - mTransitionFrom[ch]);
        }
        mLastWet[ch] = wet[ch];
      }
      if (mTransition > 0) --mTransition;
      if (mLength && ++mPosition >= mLoopPeriod)
      {
        mPosition = freeze ? std::min(fade, mLength - 1) : 0;
        mCycleStart = true;
      }
      }
      const double mix = (freeze ? f[4] : reverse ? d[4] : s[3]) * .01;
      const double appliedGain = freeze ? mWetGain * mWetGain * (3. - 2. * mWetGain) : mWetGain;
      const double output = mOutput.Tick()[0];
      const double gain = reverse ? Gain(mGain, output) : 1.;
      l[i] = mMixLaw.Apply((freeze ? dry[0] + mix * wet[0] * appliedGain : dry[0] + mix * (wet[0] * appliedGain - dry[0])) * gain, dry[0], reverse ? mix : 0., gain);
      if (r) r[i] = mMixLaw.Apply((freeze ? dry[1] + mix * wet[1] * appliedGain : dry[1] + mix * (wet[1] * appliedGain - dry[1])) * gain, dry[1], reverse ? mix : 0., gain);
    }
  }
private:
  grid_fx::MixLaw mMixLaw;
  std::array<std::vector<double>, 2> mStutterTransition;
  std::array<std::array<std::vector<double>, 2>, 2> mFreezeAllpass;
  std::array<std::array<size_t, 2>, 2> mFreezeAllpassIndex{};
  std::array<double, 2> mFreezeHP{};
  std::array<std::vector<double>, 2> mHistory;
  std::array<std::vector<double>, 2> mCaptured;
  grid_fx::SmoothControls<5> mFreeze, mDelay;
  grid_fx::SmoothControls<4> mStutter;
  grid_fx::SmoothControls<3> mCaptureExtras;
  grid_fx::DrainRamp mDrain;
  grid_fx::SmoothControls<1> mOutput;
  grid_fx::Memo mTone, mGain;
  std::array<double, 2> mLow{};
  size_t mOverlapWritten = 0, mOverlapNeeded = 0, mMaxWindow = 0;
  size_t mWrite = 0, mStart = 0, mPosition = 0, mLength = 0, mLoopPeriod = 0, mRefresh = 0, mAvailable = 0, mLastSeamFade = 0;
  double mFreezePole = 0., mRate = 48000., mWetGain = 0., mSeamCorrelation = 0.;
  bool mHeld = false, mInSeam = false, mCycleStart = true, mRevReady = false;
  double mRevPhase = 0., mRevOnset = 0., mRevHPPole = 0.;
  std::array<double, 2> mRevHP{};
  struct ReverseHead { size_t anchor = 0, age = 0; bool active = false; };
  std::array<ReverseHead, 2> mRevHead{};
  int mTransition = 0, mSeamScanCooldown = 0;
  std::array<double, 2> mLastWet{}, mTransitionFrom{};
};

class DualDelay
{
public:
  void Reset(double rate)
  {
    mMixLaw.Reset(rate);
    mRate = rate; mLow = {}; mFBHigh = {}; mPhase = {};
    mFBHighPole = std::exp(-2. * grid_fx::pi * 70. / std::max(1., rate));
    mControls.Reset(rate); mExtras.Reset(rate); mPing.Reset(rate); mOutput.Reset(rate); mMotion.Reset(rate);
    mDrain.Reset(rate);
    for (auto& line : mLine) line.Reset(static_cast<int>(16.1 * rate));
  }
  void Process(double* l, double* r, int n, const UtilityControls& c, bool draining = false)
  {
    auto values = c.delay;
    if (c.sync) values[0] = grid_tempo::Seconds(c.tempo, c.division) * 1000.;
    mControls.Target(values, uDelayTime, c.sync); mExtras.Target(c.dual, uDualRatio);
    mPing.Target({c.pingPong ? 1. : 0.}, uDelayPingPong);
    mOutput.Target({c.delayOutput}, uDelayOutput);
    mMotion.Target({c.delayMotion}, uDelayMotion);
    constexpr std::array<double, 2> kModRates{.55, .71};
    for (int i = 0; i < n; ++i)
    {
      mMixLaw.Tick(c.constantDry);
      const auto& v = mControls.Tick(); const auto& extra = mExtras.Tick();
      const double ping = mPing.Tick()[0], output = mOutput.Tick()[0], motion = mMotion.Tick()[0] * .01;
      const double live = mDrain.Tick(draining);
      const double dry[]{l[i], r ? r[i] : l[i]}; double wet[2]{};
      for (int ch = 0; ch < 2; ++ch)
      {
        double modSamples = 0.;
        if (motion > 0.)
        {
          modSamples = .00075 * mRate * motion * std::sin(2. * grid_fx::pi * mPhase[ch]);
          mPhase[ch] += kModRates[ch] / mRate;
          if (mPhase[ch] >= 1.) mPhase[ch] -= 1.;
        }
        wet[ch] = Low(mLine[ch].ReadSmooth(v[0] * .001 * mRate * (ch ? extra[0] : 1.) + modSamples), mLow[ch], Pole(mTone, v[2], mRate));
      }
      // Read both taps before either write so cross-feedback is sample accurate.
      // High-pass (~70 Hz) only the feedback path so first repeats stay full while stacked tails stay clear.
      const double send[]{(1. - ping) * dry[0] + ping * .5 * (dry[0] + dry[1]), (1. - ping) * dry[1]};
      for (int ch = 0; ch < 2; ++ch)
      {
        const double fb = (1. - ping) * wet[ch] + ping * wet[1 - ch];
        mFBHigh[ch] = grid_fx::Flush(fb + mFBHighPole * (mFBHigh[ch] - fb));
        mLine[ch].Push(send[ch] + v[1] * .01 * live * (fb - mFBHigh[ch]));
      }
      const double balance = extra[1] * .01, mix = v[4] * .01, gain = Gain(mGain, output);
      const double a = wet[0] * std::min(1., 2. * (1. - balance)), b = wet[1] * std::min(1., 2. * balance);
      l[i] = mMixLaw.Apply((dry[0] + mix * ((r ? a : .5 * (a + b)) - dry[0])) * gain, dry[0], mix, gain);
      if (r) r[i] = mMixLaw.Apply((dry[1] + mix * (b - dry[1])) * gain, dry[1], mix, gain);
    }
  }
private:
  grid_fx::MixLaw mMixLaw;
  grid_fx::SmoothControls<5> mControls;
  grid_fx::SmoothControls<2> mExtras;
  grid_fx::SmoothControls<1> mPing, mOutput, mMotion;
  grid_fx::DrainRamp mDrain;
  std::array<grid_fx::DelayLine, 2> mLine;
  std::array<double, 2> mLow{}, mFBHigh{}, mPhase{};
  grid_fx::Memo mTone, mGain;
  double mRate = 48000., mFBHighPole = 0.;
};

class Texture
{
public:
  static int RingFactorForRate(double rate) { return rate < 50000. ? 4 : rate < 100000. ? 2 : 1; }
  void Reset(double rate, SlotEffect effect = SlotEffect::RingMod)
  {
    mRate = std::max(1., rate); mPhase = mHeld = mLow = 0.; mCarrierWeights = {1., 0., 0.}; mFirstCarrier = true; mCrush.Reset(mRate); mRing.Reset(mRate); mCrushDrive.Reset(mRate); mCrushMode.Reset(mRate);
    mCrushPrevious = 0.; mReconstruct = {};
    mLfoPhase = 0.; mSweep = 0.; mLfoRate = 1.; mRingOut = 1.; mFirstLfo = true; mSmooth = std::exp(-1. / (.02 * mRate));
    mRingMixBypass.Reset(mRate);
    mRingFactor = effect == SlotEffect::Bitcrusher ? 1 : RingFactorForRate(mRate);
    if (mRingFactor > 1)
    {
      if (!mRingOS) mRingOS = std::make_unique<RingOversampler>();
      mRingOS->Reset();
    }
    else
      mRingOS.reset();
  }
  void Process(double* x, int n, SlotEffect effect, const UtilityControls& c)
  {
    const int shape = std::clamp(static_cast<int>(c.extra.ringShape), 0, 2);
    if (mFirstCarrier) { mCarrierWeights = {}; mCarrierWeights[shape] = 1.; mFirstCarrier = false; }
    mCrushDrive.Target({c.crushDrive}, uCrushDrive);
    mCrushMode.Target({double(c.crushMode)}, uCrushMode);
    mCrush.Target(c.crusher, uCrushBits); mRing.Target(c.ring, uRingFrequency);
    // The carrier LFO sweeps Frequency up to two octaves either way (Sweep 100%), in the
    // manner of a Moog MF-102; Sweep 0 keeps the released fixed carrier exactly.
    const double lfoRate = c.sync ? 1. / grid_tempo::Seconds(c.tempo, c.division) : std::clamp(c.extra.ringLfoRate, .05, 10.);
    const double sweep = 2. * std::clamp(c.extra.ringSweep, 0., 100.) * .01;
    // Ring Output trims the ring path after Mix; 0 dB multiplies by exactly 1.
    const double ringOut = std::pow(10., std::clamp(c.extra.ringOutput, -24., 24.) / 20.);
    if (mFirstLfo) { mLfoRate = lfoRate; mSweep = sweep; mRingOut = ringOut; mFirstLfo = false; }
    const bool crusher = effect == SlotEffect::Bitcrusher;
    const double osRate = mRate * static_cast<double>(mRingFactor);
    const auto polyBlep = [](double p, double dt) {
      if (dt <= 0.) return 0.;
      if (p < dt) { const double u = p / dt; return u + u - u * u - 1.; }
      if (p > 1. - dt) { const double v = (p - 1.) / dt; return v * v + v + v + 1.; }
      return 0.;
    };
    const auto polyBlamp = [](double p, double dt) {
      if (dt <= 0.) return 0.;
      if (p < dt) { const double v = 1. - p / dt; return (dt / 6.) * v * v * v; }
      if (p > 1. - dt) { const double u = (p - (1. - dt)) / dt; return (dt / 6.) * u * u * u; }
      return 0.;
    };
    for (int i = 0; i < n; ++i)
    {
      const auto& crush = mCrush.Tick(); const auto& ring = mRing.Tick();
      if (crusher)
      {
        const double drive = Gain(mCrushGain, mCrushDrive.Tick()[0]);
        const double mode = mCrushMode.Tick()[0];
        const double step = std::min(crush[1], mRate) / mRate;
        mPhase += step;
        if (mPhase >= 1.)
        {
          mPhase -= 1.;
          const double sample = drive * (x[i] + mPhase / step * (mCrushPrevious - x[i]));
          mHeld = grid_quantizer::Quantize(sample, crush[0], mode) / drive;
        }
        mCrushPrevious = x[i];
        const double g = mReconstructG(crush[2], [&](double hz) { return std::tan(grid_fx::pi * std::min(hz, .4 * mRate) / mRate); });
        const double two = mReconstruct[0].Tick(mHeld, g, std::sqrt(2.)).low;
        const double four = mReconstruct[1].Tick(two, g, std::sqrt(2.)).low;
        const double wet = two + std::max(0., mode - 1.) * (four - two);
        const double mix = crush[3] * .01;
        x[i] = (x[i] + mix * (wet - x[i])) * Gain(mGain, crush[4]);
      }
      else
      {
        mLfoRate = lfoRate + mSmooth * (mLfoRate - lfoRate);
        mSweep = sweep + mSmooth * (mSweep - sweep);
        if (std::abs(mSweep) < 1.e-9 && sweep == 0.) mSweep = 0.;
        double carrierHz = ring[0];
        if (mSweep != 0.)
        {
          mLfoPhase = std::fmod(mLfoPhase + mLfoRate / mRate, 1.);
          carrierHz = std::min(.45 * mRate, carrierHz * std::exp2(mSweep * std::sin(2. * grid_fx::pi * mLfoPhase)));
        }
        for (int j = 0; j < 3; ++j)
          mCarrierWeights[j] += std::clamp((shape == j ? 1. : 0.) - mCarrierWeights[j], -1. / (.005 * mRate), 1. / (.005 * mRate));
        mRingOut = ringOut + mSmooth * (mRingOut - ringOut);
        if (std::abs(mRingOut - ringOut) < 1.e-12) mRingOut = ringOut;
        // Keep the oversampled path active until smoothed Mix reaches zero, then crossfade
        // the phase-aligned dry reference back to exact unshifted dry with zero click.
        mRingMixBypass.Target(c.ring[3] > 0. || ring[3] > 1.e-5);
        mRingMixBypass.Tick();
        const double dry = x[i], depth = ring[1] * .01, mix = c.ring[3] <= 0. && ring[3] <= 1.e-5 ? 0. : ring[3] * .01;
        const double dt = std::clamp(carrierHz / osRate, 0., .49);
        const auto modulate = [&](double sample) {
          mPhase += dt;
          if (mPhase >= 1.) mPhase -= 1.;
          double wave = 0.;
          if (mCarrierWeights[0] > 0.)
            wave += mCarrierWeights[0] * std::sin(2. * grid_fx::pi * mPhase);
          if (mCarrierWeights[1] > 0.)
          {
            const double p = mPhase;
            const double triNaive = p < .25 ? 4. * p : p < .75 ? 2. - 4. * p : 4. * p - 4.;
            const double p1 = p >= .25 ? p - .25 : p + .75;
            const double p3 = p >= .75 ? p - .75 : p + .25;
            wave += mCarrierWeights[1] * (triNaive - 8. * polyBlamp(p1, dt) + 8. * polyBlamp(p3, dt));
          }
          if (mCarrierWeights[2] > 0.)
          {
            const double p = mPhase, pHalf = p >= .5 ? p - .5 : p + .5;
            wave += mCarrierWeights[2] * ((p < .5 ? 1. : -1.) + polyBlep(p, dt) - polyBlep(pHalf, dt));
          }
          return sample * (1. - depth + depth * wave);
        };
        if (mRingMixBypass.IsDry() && mix == 0.)
        {
          mPhase = std::fmod(mPhase + carrierHz / mRate, 1.);
          x[i] = mRingOut == 1. ? dry : dry * mRingOut;
        }
        else if (mRingFactor > 1 && mRingOS && !mRingMixBypass.IsDry())
        {
          // Oversample the ring multiplication (4x at <=48 kHz, 2x at <=96 kHz) with a
          // matched causal IIR dry reference so partial Mix stays phase-aligned with no comb notch.
          double modOut = 0., alignedDry = dry;
          if (mRingFactor == 4)
          {
            modOut = mRingOS->wet4.Tick(dry, modulate);
            alignedDry = mRingOS->dry4.Tick(dry, [](double s) { return s; });
          }
          else
          {
            modOut = mRingOS->wet2.Tick(dry, modulate);
            alignedDry = mRingOS->dry2.Tick(dry, [](double s) { return s; });
          }
          const double wet = Low(modOut, mLow, Pole(mTone, ring[2], mRate));
          const double osBlend = alignedDry + mix * (wet - alignedDry);
          x[i] = mRingMixBypass.Apply(dry, osBlend) * mRingOut;
        }
        else
        {
          const double wet = Low(modulate(dry), mLow, Pole(mTone, ring[2], mRate));
          const double blended = mix == 0. ? dry : dry + mix * (wet - dry);
          x[i] = mRingOut == 1. ? blended : blended * mRingOut;
        }
      }
    }
  }
private:
  struct RingOversampler
  {
    grid_oversampling::IIR<2> wet2, dry2;
    grid_oversampling::IIR<4> wet4, dry4;
    void Reset() { wet2.Reset(); dry2.Reset(); wet4.Reset(); dry4.Reset(); }
  };
  grid_fx::SmoothControls<1> mCrushDrive, mCrushMode;
  std::array<grid_filter::StateVariable, 2> mReconstruct;
  grid_fx::Memo mCrushGain, mReconstructG;
  double mCrushPrevious = 0.;
  grid_fx::SmoothControls<5> mCrush;
  grid_fx::SmoothControls<4> mRing;
  std::array<double, 3> mCarrierWeights{1., 0., 0.};
  bool mFirstCarrier = true, mFirstLfo = true;
  double mLfoPhase = 0., mSweep = 0., mLfoRate = 1., mRingOut = 1., mSmooth = 0.;
  grid_fx::Memo mTone, mGain;
  double mRate = 48000., mPhase = 0., mHeld = 0., mLow = 0.;
  grid_oversampling::MixBypass mRingMixBypass;
  std::unique_ptr<RingOversampler> mRingOS;
  int mRingFactor = 1;
};
} // namespace grid_roadmap
