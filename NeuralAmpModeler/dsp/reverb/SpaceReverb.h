#pragma once
#include "ReverbPrimitives.h"

namespace grid_reverb
{
// Original ambient space reverb: a six-stage rotating stereo allpass bloom
// network feeding an eight-line modulated Hadamard FDN with decay-calibrated
// nested in-loop allpass diffusers and three-band Jot RT60 sculpting. Purely
// linear and zero-latency.
class SpaceReverb
{
public:
  static constexpr double kLowDecayRatio = .92;
  static constexpr double kHighDecayRatio = .38;

  static double SizeScale(double sizePercent) { return .32 + sizePercent * .0108; }
  static double ResolutionScale(double resolutionPercent)
  { return 1. + .55 * (1. - resolutionPercent * .01); }
  static double DecaySeconds(double replacePercent)
  {
    const double retain = 1. - replacePercent * .01;
    return 1.4 + 42. * retain * retain * (.45 + .55 * retain);
  }
  static double BrightnessHz(double brightnessPercent)
  { return 700. * std::exp2(.041 * brightnessPercent); }
  static double BloomSpanSeconds(double sizePercent, double resolutionPercent)
  {
    const double spacing = SizeScale(sizePercent) * ResolutionScale(resolutionPercent);
    return .175 * spacing;
  }

  void Reset(double rate)
  {
    mRate = std::max(1., rate);
    mBaseClock = std::min(mRate, 48000.);
    for (int s = 0; s < kBloomStages; ++s)
      mBloom[s].Reset(mBaseClock, kBloomTime[s][0], kBloomTime[s][1],
                      (s % 2 ? -1. : 1.) * .7853981633974483, 1.50);
    for (int i = 0; i < 8; ++i)
    {
      mLines[i].Reset(mBaseClock, 1.50 * kTankTime[i] + .012);
      mLoopDiff[i].Reset(mBaseClock, 1.50 * kLoopDiffTime[i] + .008);
    }
    mCut = mInputTone = mInput = mOutput = mPrevious = {};
    mLow = mHigh = {};
    for (int k = 0; k < kLfoCount; ++k)
    {
      const double phase = k * .6283185307179586;
      mLfoRe[k] = std::cos(phase);
      mLfoIm[k] = std::sin(phase);
      mLfoStepCos[k] = 1.;
      mLfoStepSin[k] = 0.;
    }
    mPhase = 0.;
    mRenorm = 0;
    mStarted = false;
  }

  void Configure(double replacePercent, double brightnessPercent, double detunePercent,
                 double sizePercent, double resolutionPercent)
  {
    const double replace = std::clamp(replacePercent * .01, .05, 1.);
    const double resolution = std::clamp(resolutionPercent * .01, .25, 1.);
    const double clock = mBaseClock * resolution;
    mStep = clock / mRate;
    const double spacing = SizeScale(std::clamp(sizePercent, 5., 100.)) * ResolutionScale(resolutionPercent);
    const double decay = DecaySeconds(std::clamp(replacePercent, 5., 100.));
    const double brightnessHz = BrightnessHz(std::clamp(brightnessPercent, 5., 100.));

    mInputPole = Coefficient(.33 * clock, mRate);
    mCutPole = Coefficient(58., clock);
    // Gentle input air/warmth filter: darkens pick transients smoothly at low Brightness
    // and opens transparently at high Brightness; capped by clock for low Resolution.
    const double inputBrightHz = std::min(2200. * std::exp2(.032 * std::clamp(brightnessPercent, 5., 100.)),
                                          .30 * clock);
    mInputTonePole = Coefficient(inputBrightHz, clock);
    mBassPole = Coefficient(190., clock);
    mTonePole = Coefficient(std::min(brightnessHz, .26 * clock), clock);

    // Smooth choral detune excursion: unmistakable lush ensemble halo at 35..55%,
    // liquid cosmic drift at 80..100%, and completely still at 0%.
    const double d = std::clamp(detunePercent * .01, 0., 1.);
    const double modSeconds = .0013 * d + .0042 * d * d;
    mTankMod = modSeconds * clock;
    mBloomMod = (.00075 * d + .0024 * d * d) * clock;

    for (int k = 0; k < kLfoCount; ++k)
    {
      const double w = 2. * grid_fx::pi * kLfoRates[k] / clock;
      mLfoStepCos[k] = std::cos(w);
      mLfoStepSin[k] = std::sin(w);
    }

    // Energy-balanced send & early bloom bridge across the 1.4 s..38.5 s decay span.
    mSend = .32 + .28 * replace;
    mBridge = .14 * (.30 + .70 * replace);
    mReturn = 1.08;

    for (int s = 0; s < kBloomStages; ++s)
    {
      for (int ch = 0; ch < 2; ++ch)
      {
        const double raw = kBloomTime[s][ch] * spacing * clock;
        mBloomDelay[s][ch] = s < 3 ? std::max(1., std::round(raw)) : std::max(2., raw);
      }
    }

    for (int i = 0; i < 8; ++i)
    {
      const double lineSec = kTankTime[i] * spacing;
      const double diffSec = kLoopDiffTime[i] * spacing;
      mDelay[i] = std::max(2., lineSec * clock);
      mLineMod[i] = std::min(mTankMod, .32 * mDelay[i]);
      mLoopDiffDelay[i] = std::max(1., std::round(diffSec * clock));
      mLoopDiffGain[i] = std::pow(.001, diffSec / decay);

      // Contractive per-line Jot RT60 gain + bass/treble shelves (always <= mGain[i] < 1).
      const double totalSec = lineSec + diffSec;
      mGain[i] = std::pow(.001, lineSec / decay);
      const double shelfBase = std::pow(.001, totalSec / decay);
      mLowRatio[i] = std::pow(shelfBase, 1. / kLowDecayRatio - 1.);
      mHighRatio[i] = std::pow(shelfBase, 1. / kHighDecayRatio - 1.);
    }
  }

  Stereo Tick(Stereo in, double live)
  {
    if (!mStarted)
    {
      mPhase = 1. - mStep;
      mStarted = true;
    }
    for (int ch = 0; ch < 2; ++ch) LowPass(in[ch], mInput[ch], mInputPole);
    const double glide = mStep == 1. && mPhase > 0. ? std::min(.005, 1. - mPhase) : 0.;
    mPhase += mStep + glide;
    if (mPhase >= 1.)
    {
      mPhase -= 1.;
      mPrevious = mOutput;
      mOutput = ProcessTank(mInput, live);
    }
    if (mStep == 1. && mPhase == 0.) return mOutput;
    const Stereo sample{mPrevious[0] + mPhase * (mOutput[0] - mPrevious[0]),
                        mPrevious[1] + mPhase * (mOutput[1] - mPrevious[1])};
    if (mStep == 1. && mPhase >= 1. - 1.e-9) mPhase = 0.;
    return sample;
  }

  bool Clipped() const
  {
    for (const auto& s : mBloom) if (s.Clipped()) return true;
    for (const auto& l : mLines) if (l.Clipped()) return true;
    for (const auto& d : mLoopDiff) if (d.Clipped()) return true;
    return false;
  }

private:
  class BloomStage
  {
  public:
    void Reset(double rate, double secondsL, double secondsR, double angle, double maxScale)
    {
      mCos = std::cos(angle);
      mSin = std::sin(angle);
      mDelay[0].Reset(rate, secondsL * maxScale + .010);
      mDelay[1].Reset(rate, secondsR * maxScale + .010);
    }
    Stereo Tick(Stereo input, double delayL, double delayR, double gain, double live)
    {
      const double a = live * mDelay[0].Read(delayL);
      const double b = live * mDelay[1].Read(delayR);
      return Scatter(input, a, b, gain);
    }
    Stereo TickModulated(Stereo input, double delayL, double delayR, double modL, double modR, double gain, double live)
    {
      const double a = live * mDelay[0].Read(delayL, modL);
      const double b = live * mDelay[1].Read(delayR, modR);
      return Scatter(input, a, b, gain);
    }
    bool Clipped() const { return mDelay[0].Clipped() || mDelay[1].Clipped(); }
  private:
    Stereo Scatter(Stereo input, double a, double b, double gain)
    {
      const Stereo rotated{mCos * a - mSin * b, mSin * a + mCos * b};
      for (int ch = 0; ch < 2; ++ch)
      {
        const double out = rotated[ch] - gain * input[ch];
        mDelay[ch].Push(input[ch] + gain * out);
        input[ch] = out;
      }
      return input;
    }
    std::array<MovingDelay, 2> mDelay;
    double mCos = 0., mSin = 0.;
  };

  void StepLfos()
  {
    for (int k = 0; k < kLfoCount; ++k)
    {
      const double re = mLfoRe[k], im = mLfoIm[k];
      mLfoRe[k] = re * mLfoStepCos[k] - im * mLfoStepSin[k];
      mLfoIm[k] = re * mLfoStepSin[k] + im * mLfoStepCos[k];
    }
    if (++mRenorm >= 64)
    {
      mRenorm = 0;
      for (int k = 0; k < kLfoCount; ++k)
      {
        const double inv = 1.5 - .5 * (mLfoRe[k] * mLfoRe[k] + mLfoIm[k] * mLfoIm[k]);
        mLfoRe[k] *= inv;
        mLfoIm[k] *= inv;
      }
    }
  }

  Stereo ProcessTank(Stereo input, double live)
  {
    StepLfos();
    for (int ch = 0; ch < 2; ++ch)
    {
      input[ch] -= LowPass(input[ch], mCut[ch], mCutPole);
      input[ch] = LowPass(input[ch], mInputTone[ch], mInputTonePole);
    }

    // Six-stage rotating stereo allpass bloom network: smears transients into a
    // wide, velvety swell before feeding the recirculating Hadamard tank.
    Stereo bloomed = input;
    for (int s = 0; s < 3; ++s)
      bloomed = mBloom[s].Tick(bloomed, mBloomDelay[s][0], mBloomDelay[s][1], kBloomGain[s], live);
    for (int s = 3; s < kBloomStages; ++s)
    {
      const int lfo = 8 + (s - 3);
      const double capL = std::min(mBloomMod, .28 * mBloomDelay[s][0]);
      const double capR = std::min(mBloomMod, .28 * mBloomDelay[s][1]);
      bloomed = mBloom[s].TickModulated(bloomed, mBloomDelay[s][0], mBloomDelay[s][1],
                                        capL * mLfoIm[lfo], capR * mLfoRe[lfo], kBloomGain[s], live);
    }

    // Read the eight modulated FDN lines and accumulate wide stereo output.
    Field feedback{};
    Stereo out{mBridge * bloomed[0], mBridge * bloomed[1]};
    for (int i = 0; i < 8; ++i)
    {
      const double delayed = mLines[i].Read(mDelay[i], mLineMod[i] * mLfoIm[i]);
      feedback[i] = delayed;
      const double sign = (i == 2 || i == 3 || i == 5 || i == 6) ? -1. : 1.;
      out[i & 1] += mReturn * .44 * sign * delayed;
    }

    // Normalized Hadamard 8x8 scattering spreads energy equally across all eight lines
    // on every pass, followed by contractive bass/treble shelves and nested allpass diffusion.
    Hadamard(feedback);
    for (int i = 0; i < 8; ++i)
    {
      double y = feedback[i];
      y += (mLowRatio[i] - 1.) * LowPass(y, mLow[i], mBassPole);
      y = mHighRatio[i] * y + (1. - mHighRatio[i]) * LowPass(y, mHigh[i], mTonePole);
      y = mLoopDiff[i].Tick(y, mLoopDiffDelay[i], i % 2 ? .50 : -.50, live * mLoopDiffGain[i]);

      const double src = bloomed[i < 4 ? 0 : 1];
      const double sendSign = (i == 1 || i == 3 || i == 5 || i == 6) ? -1. : 1.;
      mLines[i].Push(mSend * sendSign * src + live * mGain[i] * y);
    }
    return out;
  }

  static constexpr int kBloomStages = 6;
  static constexpr int kLfoCount = 11;
  inline static constexpr std::array<Stereo, kBloomStages> kBloomTime{{
    {.0047, .0113}, {.0137, .0079}, {.0191, .0293},
    {.0317, .0211}, {.0419, .0521}, {.0593, .0467},
  }};
  inline static constexpr std::array<double, kBloomStages> kBloomGain{.58, .60, .62, .64, .65, .65};
  inline static constexpr Field kTankTime{.0673, .0811, .0977, .1153, .1361, .1597, .1871, .2183};
  inline static constexpr Field kLoopDiffTime{.0061, .0079, .0103, .0127, .0151, .0179, .0211, .0247};
  inline static constexpr std::array<double, kLfoCount> kLfoRates{
    .19, .27, .37, .47, .59, .73, .89, 1.07, .13, .21, .31
  };

  std::array<BloomStage, kBloomStages> mBloom;
  std::array<Stereo, kBloomStages> mBloomDelay{};
  std::array<MovingDelay, 8> mLines;
  std::array<Allpass, 8> mLoopDiff;
  Field mDelay{}, mLineMod{}, mGain{}, mLowRatio{}, mHighRatio{}, mLow{}, mHigh{};
  Field mLoopDiffDelay{}, mLoopDiffGain{};
  std::array<double, kLfoCount> mLfoRe{}, mLfoIm{}, mLfoStepCos{}, mLfoStepSin{};
  Stereo mCut{}, mInputTone{}, mInput{}, mOutput{}, mPrevious{};
  double mRate = 48000., mBaseClock = 48000., mStep = 1., mPhase = 0.;
  double mInputPole = 0., mCutPole = 0., mInputTonePole = 0., mBassPole = 0., mTonePole = 0.;
  double mTankMod = 0., mBloomMod = 0., mSend = 0., mBridge = 0., mReturn = 0.;
  int mRenorm = 0;
  bool mStarted = false;
};
} // namespace grid_reverb
