#pragma once
#include "HallReflections.h"
#include "../../SlotEQ.h"

namespace grid_reverb
{
// Original stereo reverb voicings. The normalized Householder scattering
// and per-line RT60 law follow Jot's feedback delay network design.
class PedalReverb
{
public:
  enum class Voice { Plate, Hall, Space };
  static constexpr double kHallFirstTankDelay = .0311;

  void Reset(double rate, Voice voice)
  {
    mRate = rate;
    mBaseClock = std::min(rate, 48000.);
    mVoice = voice;
    mTime = times[static_cast<int>(voice)];
    if (voice == Voice::Plate)
    {
      mPlateDiffusion[0].Reset(mBaseClock, .0013, .0017);
      mPlateDiffusion[1].Reset(mBaseClock, .0043, .0053, -grid_fx::pi * .25);
      for (int i = 0; i < 8; ++i)
        mPlateLoopDiff[i].Reset(mBaseClock, 1.65 * kPlateLoopDiff[i] + .004);
    }
    for (int i = 0; i < 8; ++i) mLines[i].Reset(mBaseClock, 1.65 * mTime[i] + .006);
    for (int ch = 0; ch < 2; ++ch)
    {
      mDiffusers[ch][0].Reset(mBaseClock, .017);
      mDiffusers[ch][1].Reset(mBaseClock, .025);
      if (voice == Voice::Space) mSpaceDiffusion[ch].Reset(mBaseClock, .042);
    }
    if (voice == Voice::Hall) mEarly.Reset(mBaseClock);
    mCut = mInput = mOutput = mPrevious = {};
    mAntiAlias = {};
    mStep = 1.;
    mAntiAliasMix = 0.;
    mLow = mHigh = {};
    mPhase = mSlow = mFast = 0.;
    mStarted = false;
  }

  void Configure(double resolution, double size, double decay, double brightness, double motion,
                 double early = 0., double position = .5, double replace = 1.)
  {
    const double clock = mBaseClock * resolution;
    const double step = clock / mRate;
    if (step != mStep)
    {
      mStep = step;
      // Suppress energy above the tank bandwidth before reducing the rate.
      // Fade back to the original send as the clock approaches the host rate.
      mAntiAliasMix = std::clamp(5. * (1. - mStep), 0., 1.);
      if (mAntiAliasMix > 0.)
        for (auto& channel : mAntiAlias)
        {
          channel[0].Configure(mRate, .36 * clock, SlotEQ::kQ24A, false);
          channel[1].Configure(mRate, .36 * clock, SlotEQ::kQ24B, false);
        }
      else
        mAntiAlias = {};
    }
    const double spacing = size * (1. + .55 * (1. - resolution));
    if (mVoice == Voice::Plate)
      for (int i = 0; i < 2; ++i)
        mPlateDiffusionTime[i] = mPlateDiffusion[i].Samples(resolution * spacing);
    const double tone = std::min(brightness, .29 * clock);
    mInputPole = Coefficient(.33 * clock, mRate);
    mTonePole = Coefficient(tone, clock);
    mBassPole = Coefficient(175., clock);
    mCutPole = Coefficient(mVoice == Voice::Space ? 92. : 58., clock);
    mMotion = motion * clock;
    mSpaceDiffusionSamples = clock * .016 * spacing;
    mSlowStep = 2. * grid_fx::pi * .23 / clock;
    mFastStep = 2. * grid_fx::pi * .37 / clock;
    if (mVoice == Voice::Hall) mEarly.Configure(clock, position, early);
    mSend = mVoice == Voice::Space ? .24 + .38 * replace : .46;
    mReturn = mVoice == Voice::Space ? .75 : 1.;
    for (int i = 0; i < 8; ++i)
    {
      const double seconds = mTime[i] * spacing;
      const double gain = std::pow(.001, seconds / decay);
      // Shorten the bass and treble independently of the mid-band tail.
      mBassLoss[i] = 1. - std::pow(gain, mVoice == Voice::Plate ? .70 : .35);
      mHighLoss[i] = 1. - std::pow(gain, mVoice == Voice::Space ? 1.60 : 1.20);
      if (mVoice == Voice::Plate)
      {
        const double diffDelay = std::max(1., std::round(kPlateLoopDiff[i] * spacing * clock));
        const double diffSeconds = diffDelay / clock;
        mPlateLoopDelay[i] = diffDelay;
        mPlateLoopGain[i] = std::pow(.001, diffSeconds / decay);
        const double lineSeconds = std::max(.002, seconds - diffSeconds);
        mDelay[i] = std::round(lineSeconds * clock);
        mGain[i] = std::pow(.001, lineSeconds / decay);
      }
      else
      {
        mDelay[i] = std::round(seconds * clock);
        mGain[i] = gain;
      }
    }
    for (int ch = 0; ch < 2; ++ch)
    {
      mDiffusionTime[ch][0] = std::round((.0029 + ch * .0016) * spacing * clock);
      mDiffusionTime[ch][1] = std::round((.0067 + ch * .0024) * spacing * clock);
    }
  }

  Stereo Tick(Stereo in, double live)
  {
    if (!mStarted)
    {
      mPhase = 1. - mStep;
      mStarted = true;
    }
    if (mAntiAliasMix > 0.)
      for (int ch = 0; ch < 2; ++ch)
      {
        auto& filter = mAntiAlias[ch];
        const double filtered = filter[1].Tick(filter[0].Tick(in[ch]));
        in[ch] += mAntiAliasMix * (filtered - in[ch]);
      }
    for (int ch = 0; ch < 2; ++ch) LowPass(in[ch], mInput[ch], mInputPole);
    // When automating Resolution back up to 100%, glide any fractional phase smoothly
    // to zero instead of jumping straight from mPrevious to mOutput.
    const double glide = mStep == 1. && mPhase > 0. ? std::min(.005, 1. - mPhase) : 0.;
    mPhase += mStep + glide;
    if (mPhase >= 1.)
    {
      mPhase -= 1.;
      mPrevious = mOutput;
      mOutput = ProcessTank(mInput, live);
    }
    // At full host rate with phase aligned there is no reconstruction or extra wet delay.
    if (mStep == 1. && mPhase == 0.) return mOutput;
    const Stereo sample{mPrevious[0] + mPhase * (mOutput[0] - mPrevious[0]),
                        mPrevious[1] + mPhase * (mOutput[1] - mPrevious[1])};
    if (mStep == 1. && mPhase >= 1. - 1.e-9) mPhase = 0.;
    return sample;
  }

private:
  Stereo ProcessTank(Stereo input, double live)
  {
    for (int ch = 0; ch < 2; ++ch) input[ch] -= LowPass(input[ch], mCut[ch], mCutPole);
    const Stereo early = mVoice == Voice::Hall ? mEarly.Tick(input) : Stereo{};

    for (int ch = 0; ch < 2; ++ch)
      for (int i = 0; i < 2; ++i)
        input[ch] = mDiffusers[ch][i].Tick(input[ch], mDiffusionTime[ch][i], i == 0 ? .68 : -.57);

    // Spread the plate's first reflections across time and both channels before the tank.
    if (mVoice == Voice::Plate)
    {
      input = mPlateDiffusion[0].Tick(input, mPlateDiffusionTime[0], {1., 1.}, .50);
      input = mPlateDiffusion[1].Tick(input, mPlateDiffusionTime[1], {1., 1.}, -.54);
    }

    const double a = mMotion * std::sin(mSlow), b = mMotion * std::sin(mFast);
    const Field wobble{a, b, -a, -b, .61 * b, -.73 * a, -.61 * b, .73 * a};
    Advance(mSlow, mSlowStep); Advance(mFast, mFastStep);
    Field feedback{};
    Stereo out = early;
    double sum = 0.;
    for (int i = 0; i < 8; ++i)
    {
      // Preserve high frequencies through repeated fractional reads as the tank moves.
      const double delayed = mLines[i].Read<MovingDelay::Interpolation::Cubic>(mDelay[i], wobble[i]);
      feedback[i] = delayed;
      sum += delayed;
      out[i % 2] += mReturn * (i & 2 ? -.43 : .43) * delayed;
    }
    // Balanced injection and readout signs keep the field wide. The
    // Householder transform is orthogonal before the two damping shelves.
    // Plate inserts a short whole-sample allpass inside each loop to multiply
    // late echo density while splitting the calibrated RT60 decay cleanly.
    static constexpr Field kPlateLoopCoeff{.58, -.54, .56, -.57, .55, -.59, .57, -.56};
    for (int i = 0; i < 8; ++i)
    {
      double x = feedback[i] - .25 * sum;
      x -= mBassLoss[i] * LowPass(x, mLow[i], mBassPole);
      x += mHighLoss[i] * (LowPass(x, mHigh[i], mTonePole) - x);
      const int source = (i >> 1) & 1;
      const double send = (i & 4 ? -mSend : mSend) * input[source];
      double lineIn = send + live * mGain[i] * x;
      if (mVoice == Voice::Plate)
        lineIn = mPlateLoopDiff[i].Tick(lineIn, mPlateLoopDelay[i], kPlateLoopCoeff[i], mPlateLoopGain[i]);
      mLines[i].Push(lineIn);
    }
    if (mVoice == Voice::Space)
      for (int ch = 0; ch < 2; ++ch)
        out[ch] = mSpaceDiffusion[ch].Tick(out[ch], mSpaceDiffusionSamples * (1. + .37 * ch), .52);
    return out;
  }

  static void Advance(double& phase, double step)
  {
    phase += step;
    if (phase >= 2. * grid_fx::pi) phase -= 2. * grid_fx::pi;
  }

  inline static constexpr Field kPlateLoopDiff{.0023, .0029, .0031, .0037, .0043, .0047, .0053, .0061};
  inline static constexpr std::array<Field, 3> times{{
    {.0137, .0173, .0221, .0259, .0301, .0329, .0371, .0419},
    {kHallFirstTankDelay, .0389, .0473, .0539, .0647, .0731, .0839, .0973},
    {.0863, .1031, .1217, .1429, .1643, .1891, .2197, .2519},
  }};
  Voice mVoice = Voice::Plate;
  Field mTime{}, mDelay{}, mGain{}, mPlateLoopDelay{}, mPlateLoopGain{}, mBassLoss{}, mHighLoss{}, mLow{}, mHigh{};
  std::array<MovingDelay, 8> mLines;
  std::array<Allpass, 8> mPlateLoopDiff;
  std::array<std::array<Allpass, 2>, 2> mDiffusers;
  std::array<StereoAllpass, 2> mPlateDiffusion;
  std::array<Stereo, 2> mPlateDiffusionTime{};
  std::array<Allpass, 2> mSpaceDiffusion;
  HallReflections mEarly;
  std::array<Stereo, 2> mDiffusionTime{};
  Stereo mCut{}, mInput{}, mOutput{}, mPrevious{};
  std::array<std::array<RawCutBiquad, 2>, 2> mAntiAlias{};
  double mAntiAliasMix = 0.;
  double mRate = 48000., mBaseClock = 48000., mStep = 1., mPhase = 0.;
  double mInputPole = 0., mTonePole = 0., mBassPole = 0., mCutPole = 0.;
  double mMotion = 0., mSlow = 0., mFast = 0., mSlowStep = 0., mFastStep = 0.;
  double mSend = 0., mReturn = 0., mSpaceDiffusionSamples = 0.;
  bool mStarted = false;
};
} // namespace grid_reverb
