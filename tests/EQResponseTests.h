#pragma once
#include "EQResponse.h"

void TestEQResponse()
{
  // Reusing a filter at a new rate must match fresh preparation even when the cutoff is unchanged.
  {
    SlotEnvelopeFilter reused, fresh;
    UtilityControls controls;
    controls.cutoff = 2500.; controls.resonance = .7; controls.envelope = 0.;
    reused.Reset(48000.);
    reused.Reset(96000.);
    fresh.Reset(96000.);
    double reusedSample = 1., freshSample = 1.;
    reused.Process(&reusedSample, 1, controls);
    fresh.Process(&freshSample, 1, controls);
    assert(reusedSample == freshSample);
  }
  // Compare the visualized magnitude with actual settled audio processing.
  for (double rate : {44100., 48000., 96000., 192000.})
    for (auto effect : {SlotEffect::ToneEQ, SlotEffect::CutEQ, SlotEffect::ParametricEQ, SlotEffect::SynthFilter})
      for (int variant = 0; variant < 6; ++variant)
        for (double hz : {50., 180., 250., 1000., 4200., 6000.})
        {
          if (variant > (effect == SlotEffect::SynthFilter ? 5 : 3)) continue;
          EQControls eq; eq.bass = 6.; eq.mid = -5.; eq.treble = 8.;
          eq.highPass = 180.; eq.lowPass = 4000.; eq.presence = 3.;
          UtilityControls utility; utility.frequency = 1000.; utility.gain = 9.; utility.q = 2.; utility.eqMode = variant == 1;
          if (effect == SlotEffect::ToneEQ) utility.toneVoicing = variant;
          if (effect == SlotEffect::CutEQ) utility.cutSlope = variant;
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
            else tone.Process(audio.data(), frames, effect == SlotEffect::CutEQ, eq, utility.toneVoicing, utility.cutSlope);
            for (int i = 0; i < frames; ++i)
              if (pos + i >= warmup) { inputPower += dry[i] * dry[i]; outputPower += audio[i] * audio[i]; }
            pos += frames;
          }
          assert(std::abs(std::sqrt(outputPower / inputPower) - response.Magnitude(hz)) < 5.e-5);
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
  // Cut EQ slopes (6/12/18/24 dB/oct): -3 dB corner accuracy and strictly steeper stopband ordering.
  {
    const double rate = 48000.;
    EQControls cuts; cuts.highPass = 200.; cuts.lowPass = 4000.; cuts.presence = 0.;
    double prevHPStop = 1., prevLPStop = 1.;
    for (int slope = 0; slope < 4; ++slope)
    {
      UtilityControls u; u.cutSlope = slope;
      grid_eq_response::Response resp(rate, SlotEffect::CutEQ, cuts, u);
      const double atHP = resp.Magnitude(200.), atLP = resp.Magnitude(4000.);
      assert(std::abs(20. * std::log10(atHP) - (-3.01)) < .15);
      assert(std::abs(20. * std::log10(atLP) - (-3.01)) < .15);
      const double stopHP = resp.Magnitude(50.), stopLP = resp.Magnitude(12000.);
      assert(stopHP < prevHPStop * .6 && stopLP < prevLPStop * .6);
      prevHPStop = stopHP; prevLPStop = stopLP;
    }
  }
  // Tone EQ passive amp tone stacks: distinct noon scoop/punch signatures and Mid freq register shift.
  {
    const double rate = 48000.;
    EQControls noon;
    UtilityControls uBF, uPlexi, uVox; uBF.toneVoicing = 1; uPlexi.toneVoicing = 2; uVox.toneVoicing = 3;
    const grid_eq_response::Response rBF(rate, SlotEffect::ToneEQ, noon, uBF);
    const grid_eq_response::Response rPlexi(rate, SlotEffect::ToneEQ, noon, uPlexi);
    const grid_eq_response::Response rVox(rate, SlotEffect::ToneEQ, noon, uVox);
    // Blackface has a deeper 450 Hz mid scoop than Plexi at noon; Top Boost has brighter 5 kHz chime than Plexi.
    assert(rBF.Magnitude(450.) < rPlexi.Magnitude(450.) * .7);
    assert(rVox.Magnitude(5000.) > rPlexi.Magnitude(5000.) * 1.25);
    // Moving Mid freq shifts passive stack register proportionally.
    EQControls shifted = noon; shifted.midFrequency = 1600.;
    const grid_eq_response::Response rShift(rate, SlotEffect::ToneEQ, shifted, uBF);
    assert(std::abs(rShift.Magnitude(900.) - rBF.Magnitude(450.)) < .05);
  }
  // Parametric EQ Output trim applies smoothed gain in NAMStage and matches EQResponse.
  {
    const double rate = 48000.;
    NAMStage paramStage;
    auto prep = std::make_unique<NAMStage::Prepared>(); prep->effect = SlotEffect::ParametricEQ;
    paramStage.Publish(std::move(prep)); paramStage.ResetStopped(rate, 512);
    UtilityControls u; u.extra.eqOutput = -6.;
    EQControls eq;
    grid_eq_response::Response resp(rate, SlotEffect::ParametricEQ, eq, u);
    assert(std::abs(resp.Magnitude(1000.) - std::pow(10., -6. / 20.)) < 1.e-6);
    std::array<double, 512> buf{};
    double outPeak = 0.;
    for (int block = 0; block < 20; ++block)
    {
      for (int i = 0; i < 512; ++i) buf[i] = .5 * std::sin(2. * MATH_PI * 1000. * (block * 512 + i) / rate);
      paramStage.Process(buf.data(), 512, true, 0., 0., {}, eq, u);
      if (block == 19) for (double v : buf) outPeak = std::max(outPeak, std::abs(v));
    }
    assert(std::abs(outPeak / .5 - resp.Magnitude(1000.)) < 1.e-3);
  }
  // Boost JFET and Rangemaster voicings: small-signal curve agreement, harmonic generation, and Rangemaster bass roll-off.
  for (int voicing : {1, 2})
  {
    const double rate = 48000.;
    UtilityControls c; c.boost = 6.; c.boostVoicing = voicing;
    EQControls eq;
    grid_eq_response::Boost resp(rate, c.boost, 0., 0., 0., voicing);
    for (double hz : {100., 1000., 2400.})
    {
      SlotBoost proc; proc.Reset(rate);
      double inP = 0., outP = 0.;
      for (int n = 0; n < static_cast<int>(rate * .4); ++n)
      {
        const double input = 1.e-4 * std::sin(2. * MATH_PI * hz * n / rate);
        double output = input; proc.Process(&output, 1, c, eq);
        if (n >= static_cast<int>(rate * .2)) { inP += input * input; outP += output * output; }
      }
      assert(std::abs(std::sqrt(outP / inP) - std::abs(resp.At(hz))) < 1.e-3);
    }
    // Rangemaster rolls off 100 Hz relative to 2.4 kHz by more than 10 dB.
    if (voicing == 2)
      assert(20. * std::log10(std::abs(resp.At(2400.)) / std::abs(resp.At(100.))) > 10.);
    // Loud signal at +12 dB produces genuine 2nd harmonic (asymmetric saturation), unlike Clean.
    c.boost = 12.;
    SlotBoost nonlinear, linear; nonlinear.Reset(rate); linear.Reset(rate);
    UtilityControls cleanC = c; cleanC.boostVoicing = 0;
    double re2N = 0., im2N = 0., re2C = 0., im2C = 0.;
    const int total = static_cast<int>(rate * .4), warm = total / 2;
    for (int n = 0; n < total; ++n)
    {
      const double in = .25 * std::sin(2. * MATH_PI * 300. * n / rate);
      double yn = in, yc = in;
      nonlinear.Process(&yn, 1, c, eq);
      linear.Process(&yc, 1, cleanC, eq);
      if (n >= warm)
      {
        const double p2 = 2. * MATH_PI * 600. * n / rate;
        re2N += yn * std::cos(p2); im2N += yn * std::sin(p2);
        re2C += yc * std::cos(p2); im2C += yc * std::sin(p2);
      }
    }
    assert(std::hypot(re2N, im2N) > 100. * std::max(1.e-6, std::hypot(re2C, im2C)));
  }
  // Regression (P1): Boost voicing switches with nonzero Gain (+18 dB) and Mid gain (+12 dB)
  // must keep mMid in a single gain domain without a loud transition burst.
  for (double rate : {48000., 96000.})
    for (int target : {1, 2})
    {
      SlotBoost proc; proc.Reset(rate);
      UtilityControls c; c.boost = 18.; c.extra.boostMidGain = 12.; c.boostVoicing = 0;
      EQControls eq;
      const int settle = static_cast<int>(rate * .2), span = static_cast<int>(rate * .1);
      auto run = [&](int voicing, int frames, int& idx) {
        c.boostVoicing = voicing;
        double peak = 0., tail = 0.;
        for (int i = 0; i < frames; ++i, ++idx)
        {
          double y = .1 * std::sin(2. * MATH_PI * 800. * idx / rate);
          proc.Process(&y, 1, c, eq);
          assert(std::isfinite(y));
          peak = std::max(peak, std::abs(y));
          if (i >= frames / 2) tail = std::max(tail, std::abs(y));
        }
        return std::pair{peak, tail};
      };
      int idx = 0;
      const auto [_, cleanTail] = run(0, settle, idx);
      const auto [toPeak, nextTail] = run(target, span, idx);
      const auto [backPeak, backTail] = run(0, span, idx);
      const double bound = 1.15 * std::max({cleanTail, nextTail, backTail});
      assert(toPeak <= bound && backPeak <= bound);
    }
  // Regression (P2): Passive tone-stack Mid freq sweeps must preserve state without large bursts.
  for (double rate : {48000., 192000.})
    for (int voicing : {1, 2, 3})
    {
      SlotEQ eqProc; eqProc.Reset(rate);
      EQControls eq; eq.midFrequency = 4000.;
      const int settle = static_cast<int>(rate * .2), span = static_cast<int>(rate * .15);
      auto run = [&](double midHz, int frames, int& idx) {
        eq.midFrequency = midHz;
        double peak = 0., tail = 0.;
        for (int i = 0; i < frames; ++i, ++idx)
        {
          double y = .1 * std::sin(2. * MATH_PI * 220. * idx / rate);
          eqProc.Process(&y, 1, false, eq, voicing, 1);
          assert(std::isfinite(y));
          peak = std::max(peak, std::abs(y));
          if (i >= frames * 2 / 3) tail = std::max(tail, std::abs(y));
        }
        return std::pair{peak, tail};
      };
      int idx = 0;
      const auto [_, highTail] = run(4000., settle, idx);
      const auto [downPeak, lowTail] = run(100., span, idx);
      const auto [upPeak, upTail] = run(4000., span, idx);
      const double bound = 1.25 * std::max({highTail, lowTail, upTail});
      assert(downPeak <= bound && upPeak <= bound);
    }
}
