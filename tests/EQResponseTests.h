#pragma once
#include "EQResponse.h"

void TestEQResponse()
{
  // Compare the visualized magnitude with actual settled audio processing.
  for (double rate : {44100., 48000., 96000., 192000.})
    for (auto effect : {SlotEffect::ToneEQ, SlotEffect::CutEQ, SlotEffect::ParametricEQ, SlotEffect::SynthFilter})
      for (int variant = 0; variant < 6; ++variant)
        for (double hz : {50., 180., 250., 1000., 4200., 6000.})
        {
          if (variant > (effect == SlotEffect::SynthFilter ? 5 : effect == SlotEffect::ParametricEQ ? 3 : 0)) continue;
          EQControls eq; eq.bass = 6.; eq.mid = -5.; eq.treble = 8.;
          eq.highPass = 180.; eq.lowPass = 4000.; eq.presence = 3.;
          UtilityControls utility; utility.frequency = 1000.; utility.gain = 9.; utility.q = 2.; utility.eqMode = variant == 1;
          if (effect == SlotEffect::ParametricEQ && variant > 0)
          {
            utility.paramLowQ = 1.8; utility.paramHighQ = 3.2;
            utility.paramLowMode = variant >= 2 ? 1 : 0;
            utility.paramShelfGain = variant == 2 ? 9. : -9.;
          }
          utility.cutoff = 1000.; utility.resonance = 2.; utility.envelope = 0.;
          utility.filterMode = variant;
          grid_eq_response::Response response(rate, effect, eq, utility);
          SlotEQ tone; tone.Reset(rate);
          SlotParametricEQ parametric; parametric.Reset(rate);
          SlotEnvelopeFilter filter; filter.Reset(rate);
          double inputPower = 0., outputPower = 0.;
          const int warmup = static_cast<int>(rate * .2), total = 2 * warmup;
          std::array<double, 512> audio{}, dry{};
          for (int pos = 0; pos < total;)
          {
            const int frames = std::min(512, total - pos);
            for (int i = 0; i < frames; ++i)
              dry[i] = audio[i] = (effect == SlotEffect::SynthFilter && variant == 3 ? 1.e-4 : .1)
                                      * std::sin(2. * MATH_PI * hz * (pos + i) / rate);
            if (effect == SlotEffect::SynthFilter) filter.Process(audio.data(), frames, utility);
            else if (effect == SlotEffect::ParametricEQ) parametric.Process(audio.data(), frames, utility, eq);
            else tone.Process(audio.data(), frames, effect == SlotEffect::CutEQ, eq);
            for (int i = 0; i < frames; ++i)
              if (pos + i >= warmup) { inputPower += dry[i] * dry[i]; outputPower += audio[i] * audio[i]; }
            pos += frames;
          }
          assert(std::abs(std::sqrt(outputPower / inputPower) - response.Magnitude(hz)) < 2.e-5);
        }
  // New defaults preserve the original cut processing, including its startup ramps.
  for (double rate : {44100., 48000., 96000.})
  {
    SlotParametricEQ current; current.Reset(rate);
    SlotEQ legacy; legacy.Reset(rate); legacy.Process(nullptr, 0, true, {});
    EQControls cuts; cuts.highPass = 180.; cuts.lowPass = 4200.;
    std::array<double, 512> now{}, previous{};
    for (int block = 0; block < 40; ++block)
    {
      for (int i = 0; i < 512; ++i) now[i] = previous[i] = .2 * std::sin((block * 512 + i) * .031);
      current.Process(now.data(), 512, {}, cuts);
      legacy.Process(previous.data(), 512, true, cuts);
      for (int i = 0; i < 512; ++i) assert(std::abs(now[i] - previous[i]) < 1.e-11);
    }
    // Rapid Q, cutoff, gain and mode changes remain allocation-free and independent of block boundaries.
    SlotParametricEQ whole, single; whole.Reset(rate); single.Reset(rate);
    allocations = deletions = 0;
    for (int block = 0; block < 120; ++block)
    {
      UtilityControls c; c.paramLowMode = block / 10 % 2;
      c.paramLowQ = block % 3 == 0 ? .1 : 4.; c.paramHighQ = block % 3 == 1 ? .1 : 4.;
      c.paramShelfGain = block % 2 ? -12. : 12.;
      cuts.highPass = block % 2 ? 0. : 300.; cuts.lowPass = block % 2 ? 20000. : 2000.;
      for (int i = 0; i < 512; ++i) now[i] = previous[i] = .1 * std::sin((block * 512 + i) * .031);
      tracking = true;
      whole.Process(now.data(), 512, c, cuts);
      for (int i = 0; i < 512; ++i) single.Process(&previous[i], 1, c, cuts);
      tracking = false;
      assert(now == previous && allocations == 0 && deletions == 0);
      for (double sample : now) assert(std::isfinite(sample) && std::abs(sample) < 100.);
    }
    // Rapid Q=20 sweeps across 20 Hz <-> 20 kHz stay finite, bounded, and block-invariant under TPT SVF.
    SlotParametricEQ sweepWhole, sweepSingle; sweepWhole.Reset(rate); sweepSingle.Reset(rate);
    allocations = deletions = 0;
    for (int block = 0; block < 120; ++block)
    {
      UtilityControls c; c.frequency = block % 2 ? 20000. : 20.; c.gain = 12.; c.q = 20.; c.eqMode = (block / 15) % 2;
      EQControls eq;
      for (int i = 0; i < 512; ++i) now[i] = previous[i] = .1 * std::sin((block * 512 + i) * .031);
      tracking = true;
      sweepWhole.Process(now.data(), 512, c, eq);
      for (int i = 0; i < 512; ++i) sweepSingle.Process(&previous[i], 1, c, eq);
      tracking = false;
      assert(now == previous && allocations == 0 && deletions == 0);
      for (double sample : now) assert(std::isfinite(sample) && std::abs(sample) < 100.);
    }
  }
  // Boost/Tilt/Low cut preview uses the same filters as the audio path.
  for (double rate : {44100., 48000., 96000., 192000.})
    for (double tilt : {-6., 0., 6.})
      for (double hz : {250., 1000., 6000.})
      {
        UtilityControls c; c.boost = 6.; c.tilt = tilt;
        EQControls eq; eq.highPass = tilt == 0. ? 0. : 180.;
        grid_eq_response::Boost response(rate, c.boost, tilt, eq.highPass);
        SlotBoost processor; processor.Reset(rate);
        double inPower = 0., outPower = 0.;
        for (int n = 0; n < static_cast<int>(rate * .8); ++n)
        {
          const double input = .1 * std::sin(2. * MATH_PI * hz * n / rate);
          double output = input; processor.Process(&output, 1, c, eq);
          if (n >= static_cast<int>(rate * .3)) { inPower += input * input; outPower += output * output; }
        }
        assert(std::abs(std::sqrt(outPower / inPower) - std::abs(response.At(hz))) < 2.e-5);
      }
  EQControls flat; UtilityControls utility;
  for (auto effect : {SlotEffect::ToneEQ, SlotEffect::CutEQ, SlotEffect::ParametricEQ})
  {
    grid_eq_response::Response response(48000., effect, flat, utility);
    for (double hz : {20., 800., 20000.}) assert(std::abs(response.Magnitude(hz) - 1.) < 1.e-9);
  }
  // Display telemetry comes from both channels' applied coefficients, only while enabled.
  NAMStage stage;
  auto prepared = std::make_unique<NAMStage::Prepared>(); prepared->effect = SlotEffect::SynthFilter;
  stage.Publish(std::move(prepared)); stage.ResetStopped(48000., 512);
  utility.cutoff = 300.; utility.resonance = 1.6; utility.envelope = 3.;
  std::array<double, 512> left{}, right{};
  allocations = deletions = 0;
  for (int block = 0; block < 100; ++block)
  {
    left.fill(.25); right.fill(.001);
    tracking = true;
    stage.Process(left.data(), 512, true, 0., 0., {}, {}, utility, right.data());
    tracking = false;
  }
  const auto meter = stage.TakeMeter();
  assert(meter.filterCutoff[0] == meter.filterCutoff[1] && meter.filterCutoff[0] > 600.f);
  assert(std::abs(meter.filterQ[0] - 1.6f) < 1.e-4f && std::abs(meter.filterQ[1] - 1.6f) < 1.e-4f);
  stage.Process(left.data(), 512, false, 0., 0., {}, {}, utility, right.data());
  assert((stage.TakeMeter().filterCutoff == std::array<float, 2>{}));
  assert(allocations == 0 && deletions == 0);
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    SlotEnvelopeFilter whole, split; whole.Reset(rate); split.Reset(rate);
    allocations = deletions = 0;
    for (int block = 0; block < 120; ++block)
    {
      utility.filterMode = block / 20 % 3;
      utility.cutoff = block < 60 ? 300. : 6000.; utility.resonance = 4.;
      for (int i = 0; i < left.size(); ++i) left[i] = right[i] = .2 * std::sin((block * 512 + i) * .031);
      tracking = true;
      whole.Process(left.data(), 512, utility);
      for (int i = 0; i < right.size(); ++i) split.Process(&right[i], 1, utility);
      tracking = false;
      assert(left == right && allocations == 0 && deletions == 0);
      for (double sample : left) assert(std::isfinite(sample) && std::abs(sample) < 4.);
    }
  }
}
