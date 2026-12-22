#pragma once
#include "SlotGuitarEffects.h"
#include "SlotReverb.h"
#include "dsp/reverb/SpaceReverb.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

// Space Tape Echo's parallel reverb. Each choice uses an existing NAM Grid reverb
// engine with a fixed voicing chosen to sit behind the tape repeats; the public
// Reverb knob and pan stay shared. Switching types crossfades over 20 ms and
// clears the inactive engine, so returning to it starts from silence.
namespace space_echo_reverb
{
enum class Type
{
  Spring = 0,
  Plate = 1,
  Hall = 2,
  Space = 3,
  Count
};
inline constexpr int kTypes = static_cast<int>(Type::Count);
inline constexpr double kSpringDecay = 1.55, kPlateDecay = 2.4, kHallDecay = 3.2;
inline constexpr double kPlatePredelay = 20., kHallPredelay = 25., kLowCut = 120.;
inline constexpr double kSpaceReplace = 70., kSpaceBrightness = 55., kSpaceDetune = 35.;
inline constexpr double kSpaceSize = 60., kSpaceResolution = 100.;
inline constexpr double kTransitionSeconds = .02;

inline double DecaySeconds(int type)
{
  switch (static_cast<Type>(type))
  {
    case Type::Spring: return kSpringDecay;
    case Type::Plate: return kPlateDecay;
    case Type::Hall: return kHallDecay;
    case Type::Space: return grid_reverb::SpaceReverb::DecaySeconds(kSpaceReplace);
    default: return kSpringDecay;
  }
}

inline double DrainSeconds(int type)
{
  // Let each engine ring fully out before clearing and parking at Reverb 0%.
  switch (static_cast<Type>(type))
  {
    case Type::Spring: return 4.;
    case Type::Plate: return 5.;
    case Type::Hall: return 7.;
    case Type::Space: return 9.;
    default: return 4.;
  }
}
} // namespace space_echo_reverb

class TapeEchoReverb
{
public:
  void Reset(double rate, int block)
  {
    mRate = std::max(1., rate);
    mSpring.Reset(mRate);
    mPlate.Reset(mRate, SlotEffect::PlateReverb);
    mHall.Reset(mRate, SlotEffect::HallReverb);
    mSpace.Reset(mRate);
    mSpringControls = UtilityControls{};
    mSpringControls.spring = {space_echo_reverb::kSpringDecay, 0., 48., 100., 0.};
    mSpringControls.reverb[2] = 4700.;
    mPlateControls = UtilityControls{};
    mPlateControls.reverb = {space_echo_reverb::kPlateDecay, 100., 6500., space_echo_reverb::kPlatePredelay, 100.};
    mPlateControls.reverbMotion = 15.;
    mPlateControls.reverbHighPass = space_echo_reverb::kLowCut;
    mHallControls = UtilityControls{};
    mHallControls.reverb = {space_echo_reverb::kHallDecay, 120., 6000., space_echo_reverb::kHallPredelay, 100.};
    mHallControls.reverbMotion = 20.;
    mHallControls.reverbHighPass = space_echo_reverb::kLowCut;
    mSpace.Configure(space_echo_reverb::kSpaceReplace, space_echo_reverb::kSpaceBrightness,
                     space_echo_reverb::kSpaceDetune, space_echo_reverb::kSpaceSize,
                     space_echo_reverb::kSpaceResolution);
    const int capacity = std::max(1, block);
    for (int ch = 0; ch < 2; ++ch)
    {
      mSend[ch].assign(capacity, 0.);
      mWet[ch].assign(capacity, 0.);
      mFromWet[ch].assign(capacity, 0.);
    }
    mStarted = false;
    mParked = true;
    mActive = mFrom = 0;
    mFade = 1.;
    mIdle = DrainFrames(0);
  }

  void Process(const double* left, const double* right, int frames, int requestedType, double level)
  {
    if (frames <= 0) return;
    const bool stereo = right != nullptr;
    const int target = std::clamp(requestedType, 0, space_echo_reverb::kTypes - 1);
    const bool listening = level > 0.;
    const double fadeStep = 1. / (space_echo_reverb::kTransitionSeconds * mRate);
    bool sendReady = false;
    const auto prepareSend = [&] {
      if (sendReady) return;
      if (listening)
      {
        std::copy_n(left, frames, mSend[0].data());
        if (stereo) std::copy_n(right, frames, mSend[1].data());
        else std::fill_n(mSend[1].data(), frames, 0.);
      }
      else
      {
        std::fill_n(mSend[0].data(), frames, 0.);
        std::fill_n(mSend[1].data(), frames, 0.);
      }
      sendReady = true;
    };
    for (int offset = 0; offset < frames;)
    {
      if (!mStarted)
      {
        mStarted = true;
        mActive = mFrom = target;
        mFade = 1.;
        mIdle = listening ? 0 : DrainFrames(mActive);
      }
      else if (target != mActive && mFade >= 1.)
      {
        if (mParked)
        {
          // Already silent and cleared, so switch directly without processing a hidden fade.
          mActive = mFrom = target;
          mFade = 1.;
          Clear(mActive);
          mIdle = listening ? 0 : DrainFrames(mActive);
        }
        else
        {
          // Keep the outgoing tail alive through the fade even if Reverb is also ramping to 0%.
          mFrom = mActive;
          mActive = target;
          mFade = 0.;
          Clear(mActive);
          mParked = false;
        }
      }
      if (listening) mIdle = 0;
      const bool transitioning = mFade < 1.;
      const bool run = listening || transitioning || mIdle < DrainFrames(mActive);
      if (!run)
      {
        if (!mParked)
        {
          Clear(mActive);
          mFrom = mActive;
          mFade = 1.;
          mParked = true;
        }
        for (int ch = 0; ch < 2; ++ch)
          std::fill_n(mWet[ch].data() + offset, frames - offset, 0.);
        return;
      }
      mParked = false;
      prepareSend();
      int chunk = frames - offset;
      if (transitioning)
      {
        // Split at the end of the fade so a queued type change starts at the same sample
        // regardless of how the host partitions processing blocks.
        const double remaining = std::max(0., 1. - mFade) / fadeStep;
        const int untilEnd = std::max(1, static_cast<int>(std::ceil(remaining - 1.e-9)));
        chunk = std::min(chunk, untilEnd);
      }
      if (!listening) mIdle += chunk;
      if (transitioning)
      {
        Render(mFrom, stereo, offset, chunk, mFromWet);
        Render(mActive, stereo, offset, chunk, mWet);
        for (int i = 0; i < chunk; ++i)
        {
          mFade = std::min(1., mFade + fadeStep);
          const double weight = mFade * mFade * (3. - 2. * mFade);
          for (int ch = 0; ch < 2; ++ch)
            mWet[ch][offset + i] = mFromWet[ch][offset + i]
              + weight * (mWet[ch][offset + i] - mFromWet[ch][offset + i]);
        }
        if (mFade > 1. - 1.e-9) mFade = 1.;
        if (mFade >= 1.)
        {
          Clear(mFrom);
          mFrom = mActive;
        }
      }
      else
        Render(mActive, stereo, offset, chunk, mWet);
      offset += chunk;
    }
  }

  std::vector<double>& Wet(int channel) { return mWet[channel]; }
  const std::vector<double>& Wet(int channel) const { return mWet[channel]; }
  bool Running() const { return !mParked; }
  int ActiveType() const { return mActive; }

private:
  int64_t DrainFrames(int type) const
  { return static_cast<int64_t>(space_echo_reverb::DrainSeconds(type) * mRate); }

  void Clear(int type)
  {
    switch (static_cast<space_echo_reverb::Type>(type))
    {
      case space_echo_reverb::Type::Spring: mSpring.Clear(); break;
      case space_echo_reverb::Type::Plate: mPlate.Clear(); break;
      case space_echo_reverb::Type::Hall: mHall.Clear(); break;
      case space_echo_reverb::Type::Space: mSpace.Clear(); break;
      default: break;
    }
  }

  void Render(int type, bool stereo, int offset, int frames, std::array<std::vector<double>, 2>& out)
  {
    if (static_cast<space_echo_reverb::Type>(type) == space_echo_reverb::Type::Space)
    {
      for (int i = 0; i < frames; ++i)
      {
        const int index = offset + i;
        const grid_reverb::Stereo input{mSend[0][index], stereo ? mSend[1][index] : mSend[0][index]};
        const auto wet = mSpace.Tick(input, 1.);
        out[0][index] = stereo ? wet[0] : .5 * (wet[0] + wet[1]);
        if (stereo) out[1][index] = wet[1];
      }
      return;
    }
    double* outLeft = out[0].data() + offset;
    double* outRight = stereo ? out[1].data() + offset : nullptr;
    std::copy_n(mSend[0].data() + offset, frames, outLeft);
    if (stereo) std::copy_n(mSend[1].data() + offset, frames, outRight);
    switch (static_cast<space_echo_reverb::Type>(type))
    {
      case space_echo_reverb::Type::Spring: mSpring.Process(outLeft, outRight, frames, mSpringControls); break;
      case space_echo_reverb::Type::Plate: mPlate.Process(outLeft, outRight, frames, mPlateControls); break;
      case space_echo_reverb::Type::Hall: mHall.Process(outLeft, outRight, frames, mHallControls); break;
      default: break;
    }
  }

  SlotSpring mSpring;
  SlotReverb mPlate, mHall;
  grid_reverb::SpaceReverb mSpace;
  UtilityControls mSpringControls, mPlateControls, mHallControls;
  std::array<std::vector<double>, 2> mSend, mWet, mFromWet;
  double mRate = 48000., mFade = 1.;
  int mActive = 0, mFrom = 0;
  int64_t mIdle = 0;
  bool mStarted = false, mParked = true;
};
