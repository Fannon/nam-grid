#pragma once
#include "SlotTimeEffects.h"
#include "dsp/reverb/PedalReverb.h"
#include "dsp/reverb/SpaceReverb.h"
#include <memory>

inline bool IsAirReverb(SlotEffect effect)
{ return effect == SlotEffect::AirPlate || effect == SlotEffect::AirHall || effect == SlotEffect::GalacticSpace; }

class SlotAirReverb
{
public:
  void Reset(double rate, SlotEffect effect)
  {
    using Voice = grid_reverb::PedalReverb::Voice;
    mRate = std::max(1., rate);
    mEffect = effect;
    mMixLaw.Reset(mRate);
    mControls.Reset(mRate);
    mDuck.Reset(mRate);
    mDucker.Reset(mRate);
    mDrain.Reset(mRate);
    if (effect == SlotEffect::GalacticSpace)
    {
      mTank.reset();
      mSpace = std::make_unique<grid_reverb::SpaceReverb>();
      mSpace->Reset(mRate);
    }
    else
    {
      mSpace.reset();
      mTank = std::make_unique<grid_reverb::PedalReverb>();
      mTank->Reset(mRate, effect == SlotEffect::AirPlate ? Voice::Plate : Voice::Hall);
    }
    if (effect == SlotEffect::AirPlate)
      for (auto& delay : mPredelay) delay.Reset(static_cast<int>(mRate * .201));
    mInputLow = {};
    mCounter = 0;
    mConfigured = false;
  }

  void Process(double* left, double* right, int frames, const UtilityControls& controls, bool draining = false)
  {
    const bool plate = mEffect == SlotEffect::AirPlate, hall = mEffect == SlotEffect::AirHall;
    mControls.Target(plate ? controls.airPlate : hall ? controls.airHall : controls.space,
                     plate ? uAirPlateInput : hall ? uAirHallSustain : uSpaceReplace);
    if (mSpace) mDuck.Target({controls.extra.reverbDuck}, uReverbDuck);
    for (int i = 0; i < frames; ++i)
    {
      mMixLaw.Tick(controls.constantDry);
      const auto& v = mControls.Tick();
      const std::array<double, 5> tankControls = plate ? std::array<double, 5>{v[1], v[2]}
                                             : std::array<double, 5>{v[0], v[1], v[2], v[3], v[4]};
      if (mCounter == 0 && (!mConfigured || tankControls != mLastSet))
      {
        Configure(tankControls);
        mLastSet = tankControls;
        mConfigured = true;
      }
      mCounter = (mCounter + 1) % 32;
      const double dryL = left[i], dryR = right ? right[i] : dryL;
      grid_reverb::Stereo wet{dryL, dryR};
      if (plate)
      {
        const double inputGain = mSendGain(v[0], [](double db) { return std::pow(10., db / 20.); });
        const double pole = mCut(v[5], [&](double hz) { return grid_reverb::Coefficient(std::max(1., hz), mRate); });
        const double delay = v[3] * .001 * mRate;
        for (int ch = 0; ch < 2; ++ch)
        {
          const double low = grid_reverb::LowPass(wet[ch], mInputLow[ch], pole);
          const double input = inputGain * (wet[ch] - std::clamp(v[5], 0., 1.) * low);
          const double delayed = mPredelay[ch].Read(std::max(1., delay));
          mPredelay[ch].Push(input);
          wet[ch] = delay < 1. ? input + delay * (delayed - input) : delayed;
        }
      }
      const double live = mDrain.Tick(draining);
      wet = mSpace ? mSpace->Tick(wet, live) : mTank->Tick(wet, live);
      if (mSpace)
      {
        const double duck = mDucker.Tick(dryL, dryR, mDuck.Tick()[0]);
        wet[0] *= duck;
        wet[1] *= duck;
      }
      const double mix = v[plate ? 4 : 5] * .01;
      const double output = mOutputGain(v[6], [](double db) { return std::pow(10., db / 20.); });
      if (!right) wet[0] = .5 * (wet[0] + wet[1]);
      left[i] = mMixLaw.Apply((mix == 0. ? dryL : dryL + mix * (wet[0] - dryL)) * output, dryL, mix, output);
      if (right)
        right[i] = mMixLaw.Apply((mix == 0. ? dryR : dryR + mix * (wet[1] - dryR)) * output, dryR, mix, output);
    }
  }

private:
  void Configure(const std::array<double, 5>& controls)
  {
    const auto [a, b, c, d, e] = controls;
    if (mEffect == SlotEffect::AirPlate)
      mTank->Configure(b * .01, 1., .42 * std::exp2(.048 * a), 6900., .00011);
    else if (mEffect == SlotEffect::AirHall)
      mTank->Configure(b * .01, 1., .72 * std::exp2(.044 * a), 1350. * std::exp2(.028 * c),
                       .00022, d * .01, e * .01);
    else
      mSpace->Configure(a, b, c, d, e);
  }

  grid_fx::MixLaw mMixLaw;
  std::unique_ptr<grid_reverb::PedalReverb> mTank;
  std::unique_ptr<grid_reverb::SpaceReverb> mSpace;
  std::array<grid_fx::DelayLine, 2> mPredelay;
  grid_fx::SmoothControls<7> mControls;
  grid_fx::SmoothControls<1> mDuck;
  grid_fx::WetDucker mDucker;
  grid_reverb::Stereo mInputLow{};
  SlotEffect mEffect = SlotEffect::AirPlate;
  double mRate = 48000.;
  grid_fx::Memo mOutputGain, mSendGain, mCut;
  grid_fx::DrainRamp mDrain;
  std::array<double, 5> mLastSet{};
  int mCounter = 0;
  bool mConfigured = false;
};
