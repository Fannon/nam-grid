#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace grid_midi
{
// VST3 delivers MIDI CC changes only by updating the single Position parameter
// returned by getMidiControllerAssignment (the lowest-index real Volume Pedal or
// Wah slot listening to that CC). This relay mirrors genuine moves on that primary
// slot's Position to any sibling real Volume Pedal or Wah on the same CC without:
//  1) letting hidden/inactive controls in non-pedal/non-Wah slots claim a CC;
//  2) synthesizing a controller move on activation, reset, state/scene recall,
//     or primary-slot reassignment when no live MIDI/host move occurred.
template <size_t Slots = 16>
class Vst3PedalRelay
{
public:
  struct SlotInput
  {
    bool isVolumePedal = false;
    bool isWah = false;
    int volumeCC = 0;
    double volumePos = 100.;
    int wahCC = 0;
    double wahPos = 50.;
  };

  void Reset()
  {
    mPrimaryId.fill(-1);
    mPrimaryPos.fill(0.);
    mRelayValue.fill(-1.);
    mRelayMoved.fill(false);
  }

  void ProcessBlock(const std::array<SlotInput, Slots>& slots,
                    std::array<double, Slots>& volLastKnob, std::array<int, Slots>& volActiveCC,
                    std::array<double, Slots>& volMidiOut,
                    std::array<double, Slots>& wahLastKnob, std::array<int, Slots>& wahActiveCC,
                    std::array<double, Slots>& wahMidiOut,
                    const std::array<int, 128>& directCCValue, const std::array<bool, 128>& directCCChanged)
  {
    std::array<int, 128> currentPrimary;
    currentPrimary.fill(-1);
    std::array<double, 128> currentPos{};
    mRelayMoved.fill(false);

    // Match _PedalParamForCC's exact eligibility and priority order: lowest slot index,
    // checking real VolumePedal then real Wah.
    for (size_t s = 0; s < Slots; ++s)
    {
      if (slots[s].isVolumePedal)
      {
        const int cc = slots[s].volumeCC;
        if (cc >= 1 && cc < 128 && currentPrimary[cc] < 0)
        {
          currentPrimary[cc] = static_cast<int>(s * 2);
          currentPos[cc] = slots[s].volumePos;
        }
      }
      else if (slots[s].isWah)
      {
        const int cc = slots[s].wahCC;
        if (cc >= 1 && cc < 128 && currentPrimary[cc] < 0)
        {
          currentPrimary[cc] = static_cast<int>(s * 2 + 1);
          currentPos[cc] = slots[s].wahPos;
        }
      }
    }

    for (int cc = 1; cc < 128; ++cc)
    {
      if (directCCChanged[cc])
        mRelayValue[cc] = -1.;
      if (currentPrimary[cc] < 0)
      {
        mPrimaryId[cc] = -1;
        continue;
      }
      if (currentPrimary[cc] != mPrimaryId[cc])
      {
        // First block after activation/reset/recall or primary slot change:
        // record baseline without broadcasting a synthetic controller move.
        mPrimaryId[cc] = currentPrimary[cc];
        mPrimaryPos[cc] = currentPos[cc];
      }
      else if (currentPos[cc] != mPrimaryPos[cc])
      {
        mPrimaryPos[cc] = currentPos[cc];
        mRelayValue[cc] = std::clamp(currentPos[cc] * .01, 0., 1.);
        mRelayMoved[cc] = true;
      }
    }

    for (size_t s = 0; s < Slots; ++s)
    {
      const auto apply = [&](bool eligible, int slotId, int cc,
                             double& lastKnob, int& activeCC, double& midiOut) {
        if (!eligible)
        {
          activeCC = 0;
          lastKnob = -1.;
          midiOut = -1.;
          return;
        }
        if (cc < 1 || cc >= 128)
          return;
        if (directCCChanged[cc])
        {
          activeCC = cc;
          midiOut = directCCValue[cc] / 127.;
          return;
        }
        // Only sibling slots follow the VST3 primary-slot relay; the primary slot already
        // receives host CC updates directly on its own Position parameter.
        if (currentPrimary[cc] == slotId)
          return;
        if (mRelayMoved[cc])
          activeCC = cc;
        if (activeCC == cc && mRelayValue[cc] >= 0.)
          midiOut = mRelayValue[cc];
      };
      apply(slots[s].isVolumePedal, static_cast<int>(s * 2), slots[s].volumeCC,
            volLastKnob[s], volActiveCC[s], volMidiOut[s]);
      apply(slots[s].isWah, static_cast<int>(s * 2 + 1), slots[s].wahCC,
            wahLastKnob[s], wahActiveCC[s], wahMidiOut[s]);
    }
  }

private:
  std::array<int, 128> mPrimaryId = [] { std::array<int, 128> v; v.fill(-1); return v; }();
  std::array<double, 128> mPrimaryPos{};
  std::array<double, 128> mRelayValue = [] { std::array<double, 128> v; v.fill(-1.); return v; }();
  std::array<bool, 128> mRelayMoved{};
};
} // namespace grid_midi
