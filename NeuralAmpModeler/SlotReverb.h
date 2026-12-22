#pragma once
#include "dsp/reverb/ReverbCores.h"

// Common musical controls around distinct stereo cores. Reset prepares only the
// selected algorithm. All clocks, coefficient quanta and fades are sample-based.
class SlotReverb
{
public:
  void Reset(double rate, SlotEffect effect = SlotEffect::RoomReverb)
  {
    mMixLaw.Reset(rate);
    mDrain.Reset(rate);
    mRate = std::max(1., rate); mEffect = effect; mCounter = 0;
    mLastBass = mLastHighPass = mLastSize = mLastDecay = mLastTone = mLastMotion = -1.;
    mControls.Reset(mRate); mExtras.Reset(mRate); mStereo.Reset(mRate);
    mInputLow = {}; mMusical.Reset(mRate); mDucker.Reset(mRate);
    for (auto& line : mPredelay) line.Reset(mRate, .201);
    if (effect == SlotEffect::PlateReverb) mPlate.Reset(mRate);
    else if (effect == SlotEffect::CloudReverb) mCloud.Reset(mRate);
    else mFDN.Reset(mRate, effect == SlotEffect::HallReverb);
  }
  void Process(double* left, double* right, int frames, const UtilityControls& controls, bool draining = false)
  {
    mControls.Target(controls.reverb, uReverbDecay);
    const bool hall = mEffect == SlotEffect::HallReverb;
    mMusical.Target({controls.extra.reverbDuck, hall ? controls.extra.hallBassDecay : controls.extra.roomBassDecay},
                    {uReverbDuck, hall ? uHallBassDecay : uRoomBassDecay});
    mExtras.Target({controls.reverbMotion, controls.reverbHighPass}, uReverbMotion);
    mStereo.Target({controls.stereoReverb ? 1. : 0.}, uReverbStereo);
    for (int i = 0; i < frames; ++i)
    {
      mMixLaw.Tick(controls.constantDry);
      const double live = mDrain.Tick(draining);
      const auto& v = mControls.Tick(); const auto& extra = mExtras.Tick();
      const double width = mStereo.Tick()[0];
      const auto& musical = mMusical.Tick();
      if (mCounter == 0)
      {
        if (extra[1] != mLastHighPass)
        {
          mLastHighPass = extra[1];
          mLowCoefficient = grid_reverb::Coefficient(extra[1], mRate);
        }
        const double size = v[1] * .01, motion = extra[0] * .01;
        if (size != mLastSize || v[0] != mLastDecay || v[2] != mLastTone || motion != mLastMotion
            || musical[1] != mLastBass)
        {
          mLastSize = size; mLastDecay = v[0]; mLastTone = v[2]; mLastMotion = motion; mLastBass = musical[1];
          if (mEffect == SlotEffect::PlateReverb) mPlate.Configure(size, v[0], v[2], motion);
          else if (mEffect == SlotEffect::CloudReverb) mCloud.Configure(size, v[0], v[2], motion);
          else mFDN.Configure(size, v[0], v[2], motion, musical[1] * .01);
        }
      }
      mCounter = (mCounter + 1) % 32;
      const grid_reverb::Stereo dry{left[i], right ? right[i] : left[i]};
      grid_reverb::Stereo input = dry;
      for (int ch = 0; ch < 2; ++ch)
      {
        const double low = grid_reverb::LowPass(input[ch], mInputLow[ch], mLowCoefficient);
        input[ch] -= std::clamp(extra[1], 0., 1.) * low;
        const double delaySamples = v[3] * .001 * mRate;
        const double delayed = mPredelay[ch].Read(std::max(1., delaySamples));
        mPredelay[ch].Push(input[ch]);
        if (delaySamples < 1.) input[ch] += delaySamples * (delayed - input[ch]);
        else input[ch] = delayed;
      }
      auto wet = mEffect == SlotEffect::PlateReverb ? mPlate.Tick(input, live)
                 : mEffect == SlotEffect::CloudReverb ? mCloud.Tick(input, live) : mFDN.Tick(input, live);
      const double duck = mDucker.Tick(dry[0], dry[1], mEffect == SlotEffect::RoomReverb ? 0. : musical[0]);
      const double mid = .5 * (wet[0] + wet[1]) * duck, side = .5 * (wet[0] - wet[1]) * width * duck;
      const double mix = v[4] * .01;
      left[i] = mMixLaw.Apply(dry[0] + mix * ((right ? mid + side : mid) - dry[0]), dry[0], mix, 1.);
      if (right) right[i] = mMixLaw.Apply(dry[1] + mix * (mid - side - dry[1]), dry[1], mix, 1.);
    }
  }
  bool ReadsFit() const
  {
    return !mPredelay[0].Clipped() && !mPredelay[1].Clipped()
      && !(mEffect == SlotEffect::PlateReverb ? mPlate.Clipped() : mEffect == SlotEffect::CloudReverb ? mCloud.Clipped() : mFDN.Clipped());
  }
  // Silence prepared histories without reallocating, used when a shared reverb changes type.
  void Clear()
  {
    if (mEffect == SlotEffect::PlateReverb) mPlate.Clear();
    else if (mEffect == SlotEffect::CloudReverb) mCloud.Clear();
    else mFDN.Clear();
    for (auto& line : mPredelay) line.Clear();
    mInputLow = {};
    mDucker.Reset(mRate);
    mDrain.Reset(mRate);
    mCounter = 0;
  }
private:
  grid_fx::MixLaw mMixLaw;
  grid_fx::DrainRamp mDrain;
  grid_reverb::DiffusionFDN mFDN;
  grid_reverb::DensePlateTank mPlate;
  grid_reverb::CloudTank mCloud;
  std::array<grid_reverb::MovingDelay, 2> mPredelay;
  grid_reverb::Stereo mInputLow{};
  grid_fx::SmoothControls<5> mControls;
  grid_fx::SmoothControls<2> mExtras;
  grid_fx::SmoothControls<1> mStereo;
  grid_fx::SmoothControls<2> mMusical;
  grid_fx::WetDucker mDucker;
  SlotEffect mEffect = SlotEffect::RoomReverb;
  double mRate = 48000., mLowCoefficient = 0.;
  double mLastBass = -1., mLastHighPass = -1., mLastSize = -1., mLastDecay = -1., mLastTone = -1., mLastMotion = -1.;
  int mCounter = 0;
};
