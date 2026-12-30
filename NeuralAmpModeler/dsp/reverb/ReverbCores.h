#pragma once
#include "ReverbPrimitives.h"

// Rate-scaled double-precision adaptations of the Signalsmith Basics FDN,
// Emilie Gillet's Clouds plate topology, and Julian Parker's stereo diffusers.
// See README.md and LICENSE.txt in this directory for revisions and notices.
namespace grid_reverb
{
// Five multichannel diffusion banks around an eight-line Householder FDN.
// The structure follows Signalsmith; stereo mapping, normalized matrices,
// band-decay calibration and smooth delay lifecycle are adapted for nam-grid.
class DiffusionFDN
{
public:
  // Decay multipliers below 200 Hz and above the Damping frequency. Shared with
  // the editor's per-band decay guide.
  static constexpr double kLowDecayRatio = .65, kHallLowDecayRatio = .90, kHighDecayRatio = .35;
  void Reset(double rate, bool hall)
  {
    mRate = rate; mHall = hall; mLoopSeconds = hall ? .11 : .055;
    const std::array<double, 5> bankScale = hall ? std::array<double, 5>{.08, .65, .5, .25, .25}
                                                 : std::array<double, 5>{.125, 1., .5, .25, .25};
    uint32_t seed = 0x6dd09ee5u;
    for (int bank = 0; bank < 5; ++bank)
      for (int ch = 0; ch < 8; ++ch)
      {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        const double jitter = double(seed & 65535) / 65536.;
        mDiffusionTime[bank][ch] = mLoopSeconds * bankScale[bank] * (.5 + ch + jitter) / 8.;
        mDiffusion[bank][ch].Reset(static_cast<int>(std::ceil(rate * (mDiffusionTime[bank][ch] * 2. + .005))));
      }
    mFade = 1.;
    mFadeStep = 1. / std::max(1., .04 * rate);
    mSize = 1.;
    mMotion = 0.;
    mTapSize = -1.;
    mClipped = false;
    mTicks = 0;
    constexpr Field rates{.19, .23, .29, .31, .37, .41, .43, .47};
    for (int ch = 0; ch < 8; ++ch)
    {
      const double step = rates[ch] * 2. * grid_fx::pi / rate;
      mCosStep[ch] = std::cos(step);
      mSinStep[ch] = std::sin(step);
      mCos[ch] = std::cos(ch * grid_fx::pi / 4.);
      mSin[ch] = std::sin(ch * grid_fx::pi / 4.);
      mLoopTime[ch] = mLoopSeconds * std::exp2((ch % 2 ? -1. : 1.) * (.0625 + .125 * (ch / 2)));
      mLoop[ch].Reset(rate, mLoopTime[ch] * 2. + .004);
    }
    mBass = {}; mTreble = {};
  }
  void Configure(double size, double decay, double tone, double motion, double bassRatio = -1.)
  {
    mSize = size; mMotion = motion * .0007 * mRate;
    mLowCoefficient = Coefficient(200., mRate); mHighCoefficient = Coefficient(tone, mRate);
    const double lowDecay = bassRatio < 0. ? (mHall ? kHallLowDecayRatio : kLowDecayRatio)
                                           : std::clamp(bassRatio, .2, 1.);
    for (int ch = 0; ch < 8; ++ch)
    {
      // Each scattering output feeds a permuted line. Apply loss for the
      // time it will spend in that destination, including both shelves.
      mGain[ch] = std::pow(.001, mLoopTime[Destination(ch)] * size / decay);
      mLowRatio[ch] = std::pow(mGain[ch], 1. / lowDecay - 1.);
      mHighRatio[ch] = std::pow(mGain[ch], 1. / kHighDecayRatio - 1.);
    }
  }
  void Clear()
  {
    for (auto& bank : mDiffusion) for (auto& line : bank) line.Clear();
    for (auto& line : mLoop) line.Clear();
    mBass = {}; mTreble = {}; mFade = 1.;
  }
  Stereo Tick(Stereo in, double live = 1.)
  {
    // A Size change moves all 40 diffuser taps together. Coalesce changes
    // during the 40 ms crossfade and keep settled reads free of fade setup.
    if (mFade >= 1. && mTapSize != mSize)
    {
      // After Reset the old positions may exceed the new ring capacities.
      // Latch the final startup size on the first tick, without a fade.
      if (mTapSize >= 0.)
      {
        mFrom = mTo;
        mFade = 0.;
      }
      SetTaps(mSize);
    }
    Field x{};
    for (int ch = 0; ch < 8; ++ch) x[ch] = in[ch % 2] * (ch & 2 ? -.5 : .5);
    x = Diffuse(x, 0); x = Diffuse(x, 1);
    Field feedback{}; double sum = 0.;
    const bool normalize = (++mTicks & 4095u) == 0;
    for (int ch = 0; ch < 8; ++ch)
    {
      const double motion = mMotion * (.5 + .5 * mSin[ch]);
      feedback[ch] = mLoop[ch].Read<MovingDelay::Interpolation::Cubic>(mRate * mLoopTime[ch] * mSize, motion);
      sum += feedback[ch];
      // Advance the original eight rates even at zero depth. Correct roundoff
      // occasionally so long sessions cannot change the modulation depth.
      const double re = mCos[ch], im = mSin[ch];
      mCos[ch] = re * mCosStep[ch] - im * mSinStep[ch];
      mSin[ch] = re * mSinStep[ch] + im * mCosStep[ch];
      if (normalize)
      {
        const double scale = 1.5 - .5 * (mCos[ch] * mCos[ch] + mSin[ch] * mSin[ch]);
        mCos[ch] *= scale;
        mSin[ch] *= scale;
      }
    }
    // Orthogonal Householder, followed by contractive low/high shelves.
    for (int ch = 0; ch < 8; ++ch)
    {
      double y = feedback[ch] - .25 * sum;
      y += (mLowRatio[ch] - 1.) * LowPass(y, mBass[ch], mLowCoefficient);
      y = mHighRatio[ch] * y + (1. - mHighRatio[ch]) * LowPass(y, mTreble[ch], mHighCoefficient);
      feedback[ch] = y;
      mLoop[Destination(ch)].Push(.35 * x[ch] + y * mGain[ch] * live);
    }
    const auto early = Diffuse(x, 4);
    for (int ch = 0; ch < 8; ++ch) x[ch] = feedback[ch] + early[ch] * (mHall ? .12 : .35);
    x = Diffuse(x, 2); x = Diffuse(x, 3);
    mFade = std::min(1., mFade + mFadeStep);
    Stereo out{};
    for (int ch = 0; ch < 8; ++ch) out[ch % 2] += x[ch] * (ch & 2 ? -1. : 1.);
    return out;
  }
  bool Clipped() const
  {
    for (const auto& line : mLoop) if (line.Clipped()) return true;
    return mClipped;
  }
private:
  static constexpr int Destination(int ch) { return (ch + 3) % 8; }
  void SetTaps(double size)
  {
    mTapSize = size;
    for (int bank = 0; bank < 5; ++bank)
      for (int ch = 0; ch < 8; ++ch)
      {
        const double samples = mRate * mDiffusionTime[bank][ch] * size;
        const double maximum = mDiffusion[bank][ch].MaxDelay();
        mClipped |= !(samples >= 1.) || samples > maximum;
        mTo[bank][ch] = Tap(std::min(maximum, std::max(1., samples)));
      }
  }
  Field Diffuse(Field x, int bank)
  {
    for (int ch = 0; ch < 8; ++ch)
    {
      auto& line = mDiffusion[bank][ch];
      double delayed = line.ReadInRange(mTo[bank][ch]);
      if (mFade < 1.)
      {
        const double from = line.ReadInRange(mFrom[bank][ch]);
        delayed = from + mFade * (delayed - from);
      }
      line.Push(x[ch]); x[ch] = delayed;
    }
    Hadamard(x); return x;
  }
  std::array<std::array<grid_fx::DelayLine, 8>, 5> mDiffusion;
  using Tap = grid_fx::DelayLine::FractionalTap;
  std::array<std::array<Tap, 8>, 5> mFrom{}, mTo{};
  Field mSin{}, mCos{}, mSinStep{}, mCosStep{};
  unsigned mTicks = 0;
  bool mClipped = false;
  double mFade = 1., mFadeStep = 1., mTapSize = -1.;
  std::array<std::array<double, 8>, 5> mDiffusionTime{};
  std::array<MovingDelay, 8> mLoop;
  Field mLoopTime{}, mGain{}, mLowRatio{}, mHighRatio{}, mBass{}, mTreble{};
  double mRate = 48000., mLoopSeconds = .055, mSize = 1., mMotion = 0.;
  double mLowCoefficient = 0., mHighCoefficient = 0.;
  bool mHall = false;
};

// Griesinger/Dattorro two-branch tank, informed by the MIT Clouds implementation.
// Floating delay storage replaces Clouds' 12-bit, 32 kHz effects engine.
// Granulator's reverb keeps its original fractional reads.
// Dense Plate uses whole-sample static tank reads and cubic interpolation for its moving taps.
template <bool densePlate>
class BasicPlateTank
{
public:
  // Nominal travel time through one branch, used for the damping display guide.
  static constexpr double PassSeconds(double size)
  { return (kLong[0] + kLong[1] + kTank[0] + kTank[1] + kTank[2] + kTank[3]) * size * .5; }
  void Reset(double rate)
  {
    mRate = rate; mPhase = 0.; mSize = std::numeric_limits<double>::quiet_NaN(); mLow = {}; mLoss = -1.;
    mTaps = {};
    for (int i = 0; i < 4; ++i) mInput[i].Reset(rate, kInput[i] * 2. + .002);
    for (int i = 0; i < 4; ++i) mTank[i].Reset(rate, kTank[i] * 2. + .002);
    for (int ch = 0; ch < 2; ++ch) mLong[ch].Reset(static_cast<int>(rate * (kLong[ch] * 2. + .004)));
  }
  void Configure(double size, double decay, double tone, double motion)
  {
    mCoefficient = Coefficient(tone, mRate); mMotion = motion;
    const double branchGain = std::pow(.001, PassSeconds(size) / std::max(.001, decay));
    mHighRatio = std::clamp(std::pow(branchGain, 1. / kHighDecayRatio - 1.), 0., 1.);
    // A loop-only gain leaves the long tank allpasses ringing beyond Decay.
    // Distribute the same exponential loss over every stored delay instead:
    // a path lasting t seconds loses 60*t/decay dB, even inside an allpass.
    for (int i = 0; i < 4; ++i)
    {
      mInputSamples[i] = mRate * kInput[i] * size;
      mTankSamples[i] = DelaySamples(kTank[i], size);
    }
    if (size != mSize)
    {
      mSize = size;
      const double samples = mRate * size;
      for (int ch = 0; ch < 2; ++ch)
      {
        auto& taps = mTaps[ch];
        taps.tail = mLong[ch].ClampedTap(DelaySamples(kLong[ch], size));
        for (size_t t = 0; t < kOwnLong.size(); ++t)
          taps.own[t] = mLong[ch].ClampedTap(samples * kLong[ch] * kOwnLong[t]);
        for (size_t t = 0; t < kOtherLong.size(); ++t)
          taps.other[t] = mLong[ch].ClampedTap(samples * kLong[ch] * kOtherLong[t]);
        const int first = ch * 2, second = first + 1;
        const double inner = samples * kTank[second] * kInner[1];
        taps.first = mTank[first].ClampedTap(samples * kTank[first] * kInner[0]);
        taps.second = mTank[second].ClampedTap(inner);
        taps.cross = mTank[second].ClampedTap(inner * .7);
      }
    }
    const double loss = size / decay;
    if (loss != mLoss)
    {
      mLoss = loss;
      for (int i = 0; i < 4; ++i)
      {
        mInputGain[i] = std::pow(.001, kInput[i] * loss);
        mTankGain[i] = std::pow(.001, kTank[i] * loss);
      }
      for (int ch = 0; ch < 2; ++ch)
      {
        mLongGain[ch] = std::pow(.001, kLong[ch] * loss);
        for (size_t t = 0; t < kOwnLong.size(); ++t) mOwnGain[ch][t] = std::pow(.001, kLong[ch] * loss * kOwnLong[t]);
        for (size_t t = 0; t < kOtherLong.size(); ++t) mOtherGain[ch][t] = std::pow(.001, kLong[ch] * loss * kOtherLong[t]);
      }
      for (int i = 0; i < 4; ++i) mInnerGain[i] = std::pow(.001, kTank[i] * loss * kInner[i % 2]);
    }
  }
  Stereo Tick(Stereo in, double live = 1.)
  {
    double input = .5 * (in[0] + in[1]);
    for (int i = 0; i < 4; ++i)
      input = mInput[i].Tick(input, mInputSamples[i], i < 2 ? .75 : .625, mInputGain[i]);
    Stereo out{};
    // Read both old tank tails before writing either side.
    const Stereo old{mLongGain[0] * mLong[0].ReadInRange(mTaps[0].tail),
                     mLongGain[1] * mLong[1].ReadInRange(mTaps[1].tail)};
    for (int ch = 0; ch < 2; ++ch)
    {
      const double lp = LowPass(old[1 - ch], mLow[ch], mCoefficient);
      double x = input + live * (mHighRatio * old[1 - ch] + (1. - mHighRatio) * lp);
      const double wobble = densePlate && mMotion == 0. ? 0. : mMotion * .0005 * mRate * std::sin(mPhase + ch * 1.5707963267948966);
      constexpr auto interpolation = densePlate ? MovingDelay::Interpolation::Cubic : MovingDelay::Interpolation::Linear;
      x = mTank[ch*2].template Tick<interpolation>(x, mTankSamples[ch*2], wobble, -.7, mTankGain[ch*2]);
      x = mTank[ch*2+1].Tick(x, mTankSamples[ch*2+1], .5, mTankGain[ch*2+1]);
      // Dattorro-style output: taps spread over both branches' long delays and second
      // allpasses, so the plate is dense within a few tens of milliseconds instead of
      // a few sparse reflections for the first 100 ms. Each tap loses the decay of the
      // time its audio has spent in the tank.
      const int other = 1 - ch;
      double y = .15 * x;
      for (size_t t = 0; t < kOwnLong.size(); ++t)
        y += kOwnWeight[t] * mOwnGain[ch][t] * mLong[ch].ReadInRange(mTaps[ch].own[t]);
      for (size_t t = 0; t < kOtherLong.size(); ++t)
        y += kOtherWeight[t] * mOtherGain[other][t] * mLong[other].ReadInRange(mTaps[other].other[t]);
      y += .5 * mInnerGain[ch * 2 + 1] * mTank[ch * 2 + 1].Tap(mTaps[ch].second);
      y -= .5 * mInnerGain[other * 2 + 1] * mTank[other * 2 + 1].Tap(mTaps[other].cross);
      y -= .5 * mInnerGain[other * 2] * mTank[other * 2].Tap(mTaps[other].first);
      out[ch] = kOutput * y;
      mLong[ch].Push(x);
    }
    mPhase += 2. * grid_fx::pi * .3 / mRate;
    if (mPhase >= 2. * grid_fx::pi) mPhase -= 2. * grid_fx::pi;
    return out;
  }
  bool Clipped() const
  { for (const auto& a : mInput) if (a.Clipped()) return true; for (const auto& a : mTank) if (a.Clipped()) return true; return false; }
  void Clear()
  {
    for (auto& stage : mInput) stage.Clear();
    for (auto& stage : mTank) stage.Clear();
    for (auto& line : mLong) line.Clear();
    mLow = {}; mPhase = 0.;
  }
private:
  double DelaySamples(double seconds, double size) const
  {
    const double samples = mRate * seconds * size;
    if constexpr (densePlate) return std::max(1., std::round(samples));
    return samples;
  }
  inline static constexpr std::array<double, 4> kInput{113./32000., 162./32000., 241./32000., 399./32000.};
  inline static constexpr std::array<double, 4> kTank{1653./32000., 2038./32000., 1913./32000., 1663./32000.};
  inline static constexpr Stereo kLong{3411./32000., 4782./32000.};
  // Output taps as fractions of each delay, with their weights. The original two
  // long-delay taps (.31 own at .65, .71 other at -.4) remain.
  inline static constexpr std::array<double, 3> kOwnLong{.08, .31, .56}, kOwnWeight{.5, .65, -.5};
  inline static constexpr std::array<double, 2> kOtherLong{.21, .71}, kOtherWeight{-.5, -.4};
  inline static constexpr std::array<double, 2> kInner{.37, .62};
  // Scales the denser output back to the wet level of the two-tap version.
  static constexpr double kOutput = .53, kHighDecayRatio = .35;
  std::array<Allpass, 4> mInput, mTank;
  std::array<grid_fx::DelayLine, 2> mLong;
  Stereo mLow{};
  std::array<double, 4> mTankSamples{}, mInputSamples{}, mTankGain{}, mInputGain{}, mInnerGain{};
  struct BranchTaps
  {
    using Tap = grid_fx::DelayLine::FractionalTap;
    Tap tail, first, second, cross;
    std::array<Tap, kOwnLong.size()> own;
    std::array<Tap, kOtherLong.size()> other;
  };
  std::array<BranchTaps, 2> mTaps{};
  Stereo mLongGain{};
  std::array<std::array<double, 3>, 2> mOwnGain{};
  std::array<std::array<double, 2>, 2> mOtherGain{};
  double mRate = 48000., mSize = std::numeric_limits<double>::quiet_NaN(), mCoefficient = 0., mMotion = 0., mPhase = 0., mLoss = -1., mHighRatio = 0.;
};

using PlateTank = BasicPlateTank<false>;
using DensePlateTank = BasicPlateTank<true>;

// Lush stereo allpass-loop reverb. The early/late arrangement is adapted from
// JPverb; bounds, rates, decay calibration and filtering are NAM Grid specific.
class CloudTank
{
public:
  // Nominal loop travel time, used for the damping display guide.
  static constexpr double PassSeconds(double size) { return .14 * size; }
  void Reset(double rate)
  {
    mRate = rate; mPhase = 0.; mFeedback = {}; mLow = {}; mConfigured = {-1., -1.};
    constexpr std::array<Stereo, 4> early{{{.0059,.0343},{.0301,.0100},{.0144,.0262},{.0236,.0189}}};
    for (int i = 0; i < 4; ++i) mEarly[i].Reset(rate, early[i][0], early[i][1]);
    constexpr std::array<Stereo, 10> late{{
      {.00173, .01613}, {.00271, .01471}, {.00409, .01307}, {.00563, .01153}, {.00733, .00977},
      {.00919, .00823}, {.01103, .00677}, {.01289, .00521}, {.01493, .00367}, {.01721, .00229}
    }};
    for (int i = 0; i < 10; ++i)
      mLate[i].Reset(rate, late[i][0], late[i][1], (i % 2 ? -1. : 1.) * .7853981633974483);
    for (int ch = 0; ch < 2; ++ch) mLong[ch].Reset(rate, .16);
  }
  void Configure(double size, double decay, double tone, double motion)
  {
    mCoefficient = Coefficient(tone, mRate); mMotion = motion;
    const double loopGain = std::pow(.001, PassSeconds(size) / std::max(.001, decay));
    mHighRatio = std::clamp(std::pow(loopGain, 1. / kHighDecayRatio - 1.), 0., 1.);
    // A loop-only gain let the late allpasses ring past short Decay settings, while
    // interpolated reads low-passed every pass and cut long tails short. Every delay
    // instead loses 60 dB per Decay for the time a sample spends in it, so the whole
    // tank decays at the set rate however energy circulates.
    if (size == mConfigured[0] && decay == mConfigured[1]) return;
    mConfigured = {size, decay};
    const auto loss = [&](double samples) { return std::pow(.001, samples / (mRate * decay)); };
    const auto prepare = [&](const StereoAllpass& stage, Stereo& samples, Stereo& gain) {
      samples = stage.Samples(size);
      gain = {loss(samples[0]), loss(samples[1])};
    };
    for (int i = 0; i < 4; ++i) prepare(mEarly[i], mEarlySamples[i], mEarlyGain[i]);
    for (int i = 0; i < 10; ++i) prepare(mLate[i], mLateSamples[i], mLateGain[i]);
    for (int ch = 0; ch < 2; ++ch)
    {
      const double samples = mRate * LongSeconds(ch, size);
      mLongSamples[ch] = std::round(samples);
      mLongGain[ch] = loss(samples);
    }
  }
  Stereo Tick(Stereo input, double live = 1.)
  {
    Stereo wet = input;
    for (int i = 0; i < 4; ++i) wet = mEarly[i].Tick(wet, mEarlySamples[i], mEarlyGain[i], .65);
    const Stereo early = wet;
    for (int ch = 0; ch < 2; ++ch) wet[ch] = .3 * wet[ch] + live * mFeedback[ch];
    for (int i = 0; i < 10; ++i) wet = mLate[i].Tick(wet, mLateSamples[i], mLateGain[i], .65);
    for (int ch = 0; ch < 2; ++ch)
    {
      // A cubic moving read avoids adding as much high-frequency loss on each pass.
      const double offset = mMotion > 0. ? .0012 * mMotion * mRate * std::sin(mPhase + ch * 1.5707963267948966) : 0.;
      const double sample = mMotion > 0.
        ? mLong[ch].Read<MovingDelay::Interpolation::Cubic>(mLongSamples[ch], offset)
        : mLong[ch].Read(mLongSamples[ch]);
      const double delayed = mLongGain[ch] * sample;
      mLong[ch].Push(wet[ch]);
      const double lp = LowPass(delayed, mLow[ch], mCoefficient);
      mFeedback[ch] = mHighRatio * delayed + (1. - mHighRatio) * lp;
      // Output scaled so the wash sits with Plate and Hall (+5.6 dB from 0.7.x).
      wet[ch] = kOutput * (.65 * mFeedback[ch] + .15 * early[ch]);
    }
    mPhase += 2. * grid_fx::pi * .19 / mRate;
    if (mPhase >= 2. * grid_fx::pi) mPhase -= 2. * grid_fx::pi;
    return wet;
  }
  bool Clipped() const
  {
    for (const auto& a : mEarly) if (a.Clipped()) return true;
    for (const auto& a : mLate) if (a.Clipped()) return true;
    return mLong[0].Clipped() || mLong[1].Clipped();
  }
  void Clear()
  {
    for (auto& stage : mEarly) stage.Clear();
    for (auto& stage : mLate) stage.Clear();
    for (auto& line : mLong) line.Clear();
    mFeedback = {}; mLow = {}; mPhase = 0.;
  }
private:
  static constexpr double kOutput = 1.9, kHighDecayRatio = .35;
  double mHighRatio = 0.;
  std::array<StereoAllpass, 4> mEarly;
  std::array<StereoAllpass, 10> mLate;
  static constexpr double LongSeconds(int ch, double size) { return (.037 + ch * .013) * size; }
  std::array<MovingDelay, 2> mLong;
  std::array<Stereo, 4> mEarlySamples{}, mEarlyGain{};
  std::array<Stereo, 10> mLateSamples{}, mLateGain{};
  Stereo mFeedback{}, mLow{}, mLongSamples{}, mLongGain{}, mConfigured{-1., -1.};
  double mRate = 48000., mCoefficient = 0., mMotion = 0., mPhase = 0.;
};
} // namespace grid_reverb
