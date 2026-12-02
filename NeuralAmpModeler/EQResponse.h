#pragma once
#include "SlotUtility.h"
#include <complex>

// Control-thread response model using the processors' actual coefficient classes.
// Shows settled settings, including the DSP frequency clamps and cut bypasses.
namespace grid_eq_response
{
template <class Filter>
class Biquad : public Filter
{
public:
  std::complex<double> At(double hz, double rate) const
  {
    const auto z = std::polar(1., -2. * MATH_PI * hz / rate);
    return (this->mInputCoefficients[0] + z * this->mInputCoefficients[1] + z * z * this->mInputCoefficients[2])
           / (1. - z * this->mOutputCoefficients[1] - z * z * this->mOutputCoefficients[2]);
  }
};

class Boost
{
public:
  Boost(double rate, double gain, double tilt, double lowCut, double midGain = 0., int voicing = 0)
  : mRate(rate), mGain(std::pow(10., gain * .05)), mCut(lowCut > 0.), mVoicing(std::clamp(voicing, 0, 2))
  {
    using Params = recursive_linear_filter::BiquadParams;
    mLow.SetParams(Params(rate, std::min(800., .4 * rate), .707, -tilt));
    mHigh.SetParams(Params(rate, std::min(800., .4 * rate), .707, tilt));
    mHP.SetParams(Params(rate, std::max(1., lowCut), .7071067811865476, 0.));
    mMid.SetParams(Params(rate, std::min(800., .4 * rate), .7, midGain));
    mJfetLow.SetParams(Params(rate, std::min(180., .4 * rate), .707, 1.5));
    mJfetHigh.SetParams(Params(rate, std::min(3200., .4 * rate), .707, 1.2));
    mRangeHP.SetParams(Params(rate, std::min(420., .4 * rate), .7071067811865476, 0.));
    mRangeBell.SetParams(Params(rate, std::min(2400., .4 * rate), .65, 4.));
    mRangeLP.SetParams(Params(rate, std::min(8500., .45 * rate), .7071067811865476, 0.));
    mDC = std::exp(-2. * 3.14159265358979323846 * 5. / rate);
  }
  std::complex<double> At(double frequency) const
  {
    auto h = mGain * mLow.At(frequency, mRate) * mHigh.At(frequency, mRate) * mMid.At(frequency, mRate)
             * (mCut ? mHP.At(frequency, mRate) : std::complex<double>(1., 0.));
    if (mVoicing != 0)
    {
      if (mVoicing == 1) h *= mJfetLow.At(frequency, mRate) * mJfetHigh.At(frequency, mRate);
      else h *= mRangeHP.At(frequency, mRate) * mRangeBell.At(frequency, mRate) * mRangeLP.At(frequency, mRate);
      const auto z = std::polar(1., -2. * 3.14159265358979323846 * frequency / mRate);
      const auto dc = mDC * (1. - z) / (1. - mDC * z);
      h *= dc * SlotBoost::AntialiasResponse(frequency, mRate);
    }
    return h;
  }
private:
  double mRate, mGain, mDC = 0.;
  Biquad<recursive_linear_filter::Peaking> mMid, mRangeBell;
  bool mCut;
  int mVoicing = 0;
  Biquad<recursive_linear_filter::LowShelf> mLow, mJfetLow;
  Biquad<recursive_linear_filter::HighShelf> mHigh, mJfetHigh;
  Biquad<CutCoefficients<true>> mHP;
  Biquad<OnePoleCutCoefficients<true>> mRangeHP;
  Biquad<OnePoleCutCoefficients<false>> mRangeLP;
};

class Response
{
public:
  Response(double rate, SlotEffect effect, const EQControls& eq, const UtilityControls& utility)
  : mRate(std::max(1., rate)), mEffect(effect), mHPOn(eq.highPass > 0.), mLPOn(eq.lowPass < 20000.)
  {
    mOutput = std::pow(10., utility.extra.eqOutput * .05);
    mToneVoicing = effect == SlotEffect::ToneEQ ? std::clamp(utility.toneVoicing, 0, 3) : 0;
    mCutSlope = effect == SlotEffect::CutEQ ? std::clamp(utility.cutSlope, 0, 3) : 1;
    using Params = recursive_linear_filter::BiquadParams;
    const auto frequency = [&](double hz) { return std::min(hz, .4 * mRate); };
    mBass.SetParams(Params(mRate, frequency(150.), .707, std::clamp(eq.bass, -12., 12.)));
    mMid.SetParams(Params(mRate, frequency(eq.midFrequency), .7, std::clamp(eq.mid, -12., 12.)));
    mTreble.SetParams(Params(mRate, frequency(effect == SlotEffect::ToneEQ ? 3000. : 3500.), .707,
                            effect == SlotEffect::ToneEQ ? std::clamp(eq.treble, -12., 12.)
                            : effect == SlotEffect::CutEQ ? std::clamp(eq.presence, -6., 6.) : 0.));
    if (mToneVoicing != 0)
      mToneStack.Configure(mRate, mToneVoicing, eq.bass, eq.mid, eq.treble, eq.midFrequency);
    const auto filterHz = std::max(.001, std::min(utility.cutoff, .4 * mRate));
    const auto filterQ = std::clamp(utility.resonance, .5, 4.);
    const bool parametric = effect == SlotEffect::ParametricEQ;
    const double lowQ = parametric ? std::clamp(utility.paramLowQ, .1, 4.)
                      : mCutSlope == 2 ? 1. : mCutSlope == 3 ? SlotEQ::kQ24A : SlotEQ::kQ12;
    const double highQ = parametric ? std::clamp(utility.paramHighQ, .1, 4.)
                       : mCutSlope == 2 ? 1. : mCutSlope == 3 ? SlotEQ::kQ24A : SlotEQ::kQ12;
    const double hpHz = std::max(1., std::clamp(eq.highPass, 0., 300.));
    const double lpHz = std::min(.49 * mRate, std::clamp(eq.lowPass, 2000., 20000.));
    mLowShelfOn = parametric && utility.paramLowMode == 1;
    mLowShelf.SetParams(Params(mRate, std::min(hpHz, .4 * mRate),
                             lowQ, std::clamp(utility.paramShelfGain, -12., 12.)));
    mHP1.SetParams(Params(mRate, hpHz, SlotEQ::kQ12, 0.));
    mLP1.SetParams(Params(mRate, lpHz, SlotEQ::kQ12, 0.));
    mHP.SetParams(effect == SlotEffect::SynthFilter ? Params(mRate, filterHz, filterQ, 0.)
                   : Params(mRate, hpHz, lowQ, 0.));
    mLP.SetParams(effect == SlotEffect::SynthFilter
                   ? Params(mRate, filterHz, filterQ, 0.)
                   : Params(mRate, lpHz, highQ, 0.));
    mHP2.SetParams(Params(mRate, hpHz, SlotEQ::kQ24B, 0.));
    mLP2.SetParams(Params(mRate, lpHz, SlotEQ::kQ24B, 0.));
    const auto center = frequency(std::clamp(utility.frequency, 20., 20000.));
    const auto q = std::clamp(utility.q, .1, 20.);
    mBell.SetParams(Params(mRate, center, q, std::clamp(utility.gain, -12., 12.)));
    mNotch.SetParams(Params(mRate, center, q, 0.));
    mNotchOn = utility.eqMode >= .5;
    mBandPass.SetParams(Params(mRate, filterHz, filterQ, 0.));
    mFilterMode = std::clamp(utility.filterMode, 0, 5);
    mFilterOutput = std::pow(10., std::clamp(utility.extra.filterOutput, -24., 24.) / 20.);
    mFilterMix = std::clamp(utility.extra.filterMix, 0., 100.) * .01;
    mBandGain = std::max(1., filterQ);
    mFilterHz = filterHz; mFilterQ = filterQ;
    for (int i = 0; i < 2; ++i)
      mFormant[i].SetParams(Params(mRate, std::min(.4 * mRate, filterHz * (i ? 1.5 : .6)), filterQ, 0.));
  }
  double Magnitude(double hz) const
  {
    if (mEffect == SlotEffect::SynthFilter)
    {
      auto wet = mFilterMode == 1 ? mHP.At(hz, mRate) : mFilterMode == 2 ? mBandGain * mBandPass.At(hz, mRate) : mLP.At(hz, mRate);
      if (mFilterMode == 3)
      {
        const int factor = SlotEnvelopeFilter::LadderFactorForRate(mRate);
        const double highRate = factor * mRate;
        const auto z = std::polar(1., -2. * grid_fx::pi * hz / highRate);
        const double g = std::tan(grid_fx::pi * mFilterHz / highRate);
        const auto pole = g * (1. + z) / ((1. + g) + (g - 1.) * z);
        const auto fourth = pole * pole * pole * pole;
        const double feedback = 3.8 * (mFilterQ - .5) / 3.5;
        wet = (factor == 4 ? grid_oversampling::IIR<4>::Linear(hz, highRate)
                           : grid_oversampling::IIR<2>::Linear(hz, highRate))
              * (1. + feedback) * fourth / (1. + feedback * fourth);
      }
      if (mFilterMode == 4) wet = mHP.At(hz, mRate) + mLP.At(hz, mRate);
      if (mFilterMode == 5) wet = .5 * mFilterQ * (mFormant[0].At(hz, mRate) + mFormant[1].At(hz, mRate));
      return mFilterOutput * std::abs(1. - mFilterMix + mFilterMix * wet);
    }
    if (mEffect == SlotEffect::ToneEQ)
      return mOutput * std::abs(mToneVoicing != 0 ? mToneStack.At(hz, mRate)
                                                  : mBass.At(hz, mRate) * mMid.At(hz, mRate) * mTreble.At(hz, mRate));
    auto result = mTreble.At(hz, mRate);
    if (mHPOn)
    {
      if (mLowShelfOn) result *= mLowShelf.At(hz, mRate);
      else if (mEffect == SlotEffect::CutEQ)
      {
        if (mCutSlope == 0) result *= mHP1.At(hz, mRate);
        else if (mCutSlope == 1) result *= mHP.At(hz, mRate);
        else if (mCutSlope == 2) result *= mHP1.At(hz, mRate) * mHP.At(hz, mRate);
        else result *= mHP.At(hz, mRate) * mHP2.At(hz, mRate);
      }
      else result *= mHP.At(hz, mRate);
    }
    if (mLPOn)
    {
      if (mEffect == SlotEffect::CutEQ)
      {
        if (mCutSlope == 0) result *= mLP1.At(hz, mRate);
        else if (mCutSlope == 1) result *= mLP.At(hz, mRate);
        else if (mCutSlope == 2) result *= mLP1.At(hz, mRate) * mLP.At(hz, mRate);
        else result *= mLP.At(hz, mRate) * mLP2.At(hz, mRate);
      }
      else result *= mLP.At(hz, mRate);
    }
    if (mEffect == SlotEffect::ParametricEQ)
      result *= mNotchOn ? mNotch.At(hz, mRate) : mBell.At(hz, mRate);
    return (mEffect == SlotEffect::CutEQ || mEffect == SlotEffect::ParametricEQ ? mOutput : 1.) * std::abs(result);
  }
private:
  double mRate, mOutput = 1.;
  SlotEffect mEffect;
  bool mHPOn, mLPOn, mNotchOn, mLowShelfOn = false;
  int mFilterMode = 0, mToneVoicing = 0, mCutSlope = 1;
  PassiveToneStack mToneStack;
  std::array<Biquad<BandPassCoefficients>, 2> mFormant;
  double mFilterHz = 2500., mFilterQ = .7;
  double mFilterOutput = 1., mFilterMix = 1., mBandGain = 1.;
  Biquad<recursive_linear_filter::LowShelf> mBass, mLowShelf;
  Biquad<recursive_linear_filter::Peaking> mMid, mBell;
  Biquad<recursive_linear_filter::HighShelf> mTreble;
  Biquad<CutCoefficients<true>> mHP, mHP2;
  Biquad<CutCoefficients<false>> mLP, mLP2;
  Biquad<OnePoleCutCoefficients<true>> mHP1;
  Biquad<OnePoleCutCoefficients<false>> mLP1;
  Biquad<NotchCoefficients> mNotch;
  Biquad<BandPassCoefficients> mBandPass;
};
}
