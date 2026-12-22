#pragma once
#include "SlotDynamics.h"

// A cached makeup factor must follow the smoothed dB value, not just the
// target knob. Verify the audio law independently using a zero-makeup wet
// reference, including mid-ramp retargeting, parallel mix and Reset reuse.
void TestCompressorMakeupGain()
{
  for (double rate : {44100., 48000., 96000., 192000.})
    for (auto effect : {SlotEffect::SmoothComp, SlotEffect::PunchComp, SlotEffect::OptoComp})
      for (double mix : {0., 35., 100.})
      {
        SlotDynamics processor, wet;
        processor.Reset(rate); wet.Reset(rate);
        DynamicsControls controls;
        controls.compThreshold = -30.;
        controls.compMakeup = 6.;
        controls.compMix = mix;
        controls.detectorCut = 120.;
        double smoothedDB = controls.compMakeup;
        const double smoothing = std::exp(-1. / (.005 * rate));
        for (int pass = 0; pass < 2; ++pass)
        {
          std::array<double, 512> input{}, actual{}, compressed{}, monitor{};
          for (int block = 0; block < 400; ++block)
          {
            const int frames = std::array<int, 6>{1, 3, 64, 127, 256, 512}[block % 6];
            // Closely spaced reversals must not replace the ongoing dB ramp
            // with a block-rate step or a linear-amplitude crossfade.
            if (block == 20 || block == 150) controls.compMakeup = 18.;
            if (block == 21 || block == 80 || block == 260) controls.compMakeup = 0.;
            if (block == 22 || block == 180) controls.compMakeup = 9.;
            auto reference = controls;
            reference.compMakeup = 0.; reference.compMix = 100.;
            for (int i = 0; i < frames; ++i)
              input[i] = actual[i] = compressed[i] = (block < 300 ? .6 : .001) * std::sin((block * 512 + i) * .071);
            allocations = deletions = 0;
            tracking = true;
            processor.Process(actual.data(), frames, effect, controls, monitor.data());
            wet.Process(compressed.data(), frames, effect, reference);
            tracking = false;
            assert(allocations == 0 && deletions == 0);
            double minimum = 1.;
            for (int i = 0; i < frames; ++i)
            {
              smoothedDB = controls.compMakeup + smoothing * (smoothedDB - controls.compMakeup);
              if (std::abs(smoothedDB) < 1.e-30) smoothedDB = 0.;
              const double makeup = std::pow(10., smoothedDB / 20.);
              const double expected = input[i] + mix * .01 * (makeup * compressed[i] - input[i]);
              const double expectedMonitor = input[i] + mix * .01 * (compressed[i] - input[i]);
              assert(std::abs(actual[i] - expected) < 2.e-13);
              assert(std::abs(monitor[i] - expectedMonitor) < 2.e-14);
              if (input[i] != 0.) minimum = std::min(minimum, expectedMonitor / input[i]);
              if (mix == 0.) assert(actual[i] == input[i] && monitor[i] == input[i]);
            }
            assert(std::abs(processor.PeakReduction() + 20. * std::log10(std::max(1.e-12, minimum))) < 2.e-12);
          }
          // Start the same instances with fresh makeup after Reset; a gain
          // cached in the previous pass must not survive it.
          controls.compMakeup = pass == 0 ? 0. : 6.;
          smoothedDB = controls.compMakeup;
          processor.Reset(rate); wet.Reset(rate);
        }
      }
}

// Optical leveling: slower onset than SmoothComp, a long program-memory
// release tail after loud material, and steady-state agreement with the
// wide-knee RMS law shown by the transfer display.
static void TestOptoCharacter()
{
  constexpr int rate = 48000;
  DynamicsControls c;
  c.compThreshold = -24.;
  c.smoothRatio = c.optoRatio = 4.;
  c.compAttack = 20.;
  c.compRelease = 120.;
  c.compMakeup = 0.;
  c.compMix = 100.;

  auto run = [&](SlotEffect effect, int loudMs, int quietMs, double& at10ms, double& tailAt500ms) {
    SlotDynamics cell;
    cell.Reset(rate);
    at10ms = tailAt500ms = 0.;
    const int loud = loudMs * rate / 1000, quiet = quietMs * rate / 1000;
    for (int i = 0; i < loud + quiet; ++i)
    {
      const double amp = i < loud ? .5 : .001;
      double x = amp * std::sin(2. * grid_fx::pi * 1000. * i / rate);
      cell.Process(&x, 1, effect, c);
      if (i == rate / 100) at10ms = cell.PeakReduction();
      if (i == loud + rate / 2) tailAt500ms = cell.PeakReduction();
    }
    return cell;
  };

  double opto10 = 0., optoTail = 0., smooth10 = 0., smoothTail = 0.;
  run(SlotEffect::SmoothComp, 300, 1000, smooth10, smoothTail);
  auto converged = run(SlotEffect::OptoComp, 3000, 0, opto10, optoTail);
  assert(opto10 < smooth10); // scaled slow attack plus slow memory drag

  run(SlotEffect::OptoComp, 300, 1000, opto10, optoTail);
  assert(optoTail > smoothTail); // dual-release slow tail remembers the loud passage

  const double steady = SlotDynamics::SteadyToneReductionDB(SlotEffect::OptoComp, 20. * std::log10(.5), -24., 4.);
  assert(std::abs(converged.PeakReduction() - steady) < .1);
}

// Gain reduction in the first half of a 20 ms attack, at note-off, and
// 350 ms later. A strong pick passes Punch and a held note charges Smooth.
static void TestCompressorCharacter()
{
  // At the fastest settings, even a hard transient must follow the
  // selected one-pole attack. Measure the first step before peak hold.
  for (double attack : {.5, 1.})
  {
    SlotDynamics cell;
    cell.Reset(48000.);
    DynamicsControls c;
    c.compThreshold = -24.;
    c.punchAttack = attack;
    double sample = 1.;
    cell.Process(&sample, 1, SlotEffect::PunchComp, c);
    const double target = SlotDynamics::SteadyToneReductionDB(SlotEffect::PunchComp, 0., -24., c.punchRatio);
    const double expected = target * (1. - std::exp(-1. / (48. * attack)));
    assert(std::abs(cell.PeakReduction() - expected) < 1.e-10);
  }

  for (int rate : {44100, 48000, 96000})
    for (auto effect : {SlotEffect::SmoothComp, SlotEffect::PunchComp})
    {
      SlotDynamics cell;
      cell.Reset(rate);
      DynamicsControls c;
      c.compThreshold = -24.;
      c.punchRatio = c.smoothRatio = 4.;
      c.compAttack = c.punchAttack = 20.;
      c.compRelease = 120.;
      double pick = 0., held = 0.;
      for (int i = 0; i <= 85 * rate / 100; ++i)
      {
        double x = (i < rate / 2 ? .5 : .001) * std::sin(2. * grid_fx::pi * 1000. * i / rate);
        cell.Process(&x, 1, effect, c);
        if (i == rate / 100) pick = cell.PeakReduction();
        if (i == rate / 2) held = cell.PeakReduction();
      }
      const double steady = SlotDynamics::SteadyToneReductionDB(effect, 20. * std::log10(.5), -24., 4.);
      assert(std::abs(held - steady) < .05);
      if (effect == SlotEffect::PunchComp) assert(pick > 3.5 && pick < 4.2);
      else assert(cell.PeakReduction() > 1.6 && cell.PeakReduction() < 1.9);
    }
}

void TestDynamics()
{
  TestOptoCharacter();
  TestCompressorCharacter();
  TestCompressorMakeupGain();
  // Stereo-linked detection: NoiseGate, SmoothComp, PunchComp and AutoSwell must share one
  // max(|L|, |R|) detector so asymmetric L/R levels preserve their exact stereo balance.
  for (auto effect : {SlotEffect::NoiseGate, SlotEffect::SmoothComp, SlotEffect::PunchComp, SlotEffect::OptoComp, SlotEffect::AutoSwell})
  {
    constexpr double rate = 48000.;
    constexpr int block = 128;
    auto prepared = std::make_unique<NAMStage::Prepared>();
    prepared->effect = effect;
    prepared->Reset(rate, block);
    NAMStage stage; stage.Publish(std::move(prepared)); stage.ResetStopped(rate, block);
    DynamicsControls dyn;
    dyn.gateThreshold = -20.; dyn.gateRange = 60.; dyn.gateMode = 1;
    dyn.compThreshold = -24.; dyn.compMakeup = 0.; dyn.compMix = 100.; dyn.detectorCut = 100.;
    UtilityControls util;
    util.threshold = -20.; util.rise = 30.; util.release = 100.; util.extra.swellMix = 100.;
    std::array<double, block> l{}, r{};
    double rightPeak = 0.;
    for (int pos = 0; pos < static_cast<int>(rate * .3); pos += block)
    {
      for (int i = 0; i < block; ++i)
      {
        l[i] = .5 * std::sin(2. * grid_fx::pi * 220. * (pos + i) / rate);
        r[i] = .1 * l[i]; // 20 dB quieter than Left (below gate/comp/swell thresholds)
      }
      stage.Process(l.data(), block, true, 0., 0., dyn, {}, util, r.data());
      for (int i = 0; i < block; ++i)
      {
        assert(std::abs(r[i] - .1 * l[i]) < 1.e-12);
        if (pos >= static_cast<int>(rate * .15)) rightPeak = std::max(rightPeak, std::abs(r[i]));
      }
    }
    assert(rightPeak > .01);
  }
  // Monitoring excludes makeup and follows the actual parallel mix, while the
  // processed output retains its configured compensation.
  for (auto effect : {SlotEffect::SmoothComp, SlotEffect::PunchComp})
    for (double mix : {0., 35., 100.})
    {
      SlotDynamics compensated, reference; compensated.Reset(48000.); reference.Reset(48000.);
      DynamicsControls c; c.compMakeup = 12.; c.compMix = mix;
      auto neutral = c; neutral.compMakeup = 0.;
      std::array<double, 128> audio{}, expected{}, monitor{};
      for (int block = 0; block < 300; ++block)
      {
        for (int i = 0; i < 128; ++i) audio[i] = expected[i] = .7 * std::sin((block * 128 + i) * .071);
        compensated.Process(audio.data(), 128, effect, c, monitor.data());
        reference.Process(expected.data(), 128, effect, neutral);
        for (int i = 0; i < 128; ++i) assert(std::abs(monitor[i] - expected[i]) < 1.e-12);
      }
      assert(std::abs(compensated.PeakReduction() - reference.PeakReduction()) < 1.e-12);
      if (mix == 0.) assert(compensated.PeakReduction() == 0.);
    }
  assert(SlotDynamics::CompressionDB(-30., -18., 4., 6.) == 0.);
  assert(std::abs(SlotDynamics::CompressionDB(-18., -18., 4., 6.) - .5625) < 1.e-12);
  assert(SlotDynamics::CompressionDB(-15., -18., 4., 6.) == 2.25);
  assert(SlotDynamics::CompressionDB(-6., -18., 4., 6.) == 9.);
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    // Gate Mode is the only Natural/Tight selector: Tight closes gaps to the full
    // reduction, Natural expands gradually. Mode changes never allocate.
    SlotDynamics natural, tight;
    natural.Reset(rate); tight.Reset(rate);
    DynamicsControls naturalMode, tightMode;
    tightMode.gateMode = 1;
    std::array<double, 512> naturalOut{}, tightOut{};
    double naturalGap = 0., tightGap = 0.;
    allocations = deletions = 0;
    for (int block = 0; block < 400; ++block)
    {
      for (int i = 0; i < naturalOut.size(); ++i)
        naturalOut[i] = tightOut[i] = (block % 80 < 20 ? .2 : .0001) * std::sin((block * 512 + i) * .031);
      tracking = true;
      natural.Process(naturalOut.data(), 512, SlotEffect::NoiseGate, naturalMode);
      tight.Process(tightOut.data(), 512, SlotEffect::NoiseGate, tightMode);
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      for (int i = 0; i < naturalOut.size(); ++i)
      {
        assert(std::isfinite(naturalOut[i]) && std::isfinite(tightOut[i]));
        if (block % 80 >= 40)
        {
          naturalGap += std::abs(naturalOut[i]);
          tightGap += std::abs(tightOut[i]);
        }
      }
    }
    assert(tightGap < naturalGap);
  }
  for (double rate : {44100., 48000., 96000.})
    for (int kind = 1; kind <= 4; ++kind)
    {
      // 1/2: Natural/Tight gate, 3: Smooth, 4: Punch compressor.
      const auto effect = kind <= 2 ? SlotEffect::NoiseGate : kind == 3 ? SlotEffect::SmoothComp : SlotEffect::PunchComp;
      DynamicsControls c;
      c.gateThreshold = -40.;
      c.gateMode = kind == 2 ? 1 : 0;
      SlotDynamics positive, negative;
      positive.Reset(rate);
      negative.Reset(rate);
      double last = 0., gateSettledPeak = 0.;
      allocations = deletions = 0;
      tracking = true;
      for (int i = 0; i < static_cast<int>(rate * 3.); ++i)
      {
        const double mag = kind <= 2 ? .001 * std::sin(2. * grid_fx::pi * 220. * i / rate) : .5;
        double a = mag, b = -a;
        positive.Process(&a, 1, effect, c);
        negative.Process(&b, 1, effect, c);
        assert(std::isfinite(a) && a == -b);
        last = a;
        if (i >= static_cast<int>(rate * 2.95)) gateSettledPeak = std::max(gateSettledPeak, std::abs(a));
      }
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      if (kind == 1)
        assert(std::abs(gateSettledPeak - .0001) < 1.5e-5);
      else if (kind == 2)
        assert(std::abs(gateSettledPeak - .000001) < 5.e-7);
      else
      {
        const double expected =
          .5 * std::pow(10., -SlotDynamics::CompressionDB(
                              20. * std::log10(.5), -18., kind == 3 ? 2.5 : 4., kind == 3 ? 9. : 3.)
                              * .05);
        assert(std::abs(last - expected) < 1.e-8);
      }
      // Constant settings must give identical samples across different block partitions.
      SlotDynamics single, blocked;
      single.Reset(rate);
      blocked.Reset(rate);
      std::array<double, 512> a{}, b{};
      for (int block = 0; block < 200; ++block)
      {
        const int frames = std::array<int, 6>{1, 3, 64, 127, 256, 512}[block % 6];
        c.gateThreshold = block < 60 ? -60. : -35.;
        c.compThreshold = block < 60 ? -24. : -12.;
        c.gateRelease = c.compRelease = block < 100 ? 40. : 400.;
        c.gateRange = block < 120 ? 80. : 0.;
        c.compMakeup = block < 120 ? 0. : 6.;
        for (int i = 0; i < frames; ++i)
          a[i] = b[i] = block < 80 ? .2 * std::sin((block * 512 + i) * .027) : 0.;
        tracking = true;
        blocked.Process(b.data(), frames, effect, c);
        for (int i = 0; i < frames; ++i)
          single.Process(&a[i], 1, effect, c);
        tracking = false;
        for (int i = 0; i < frames; ++i)
          assert(a[i] == b[i] && std::isfinite(b[i]));
      }
      assert(allocations == 0 && deletions == 0);
      if (kind <= 2)
      {
        SlotDynamics gate;
        gate.Reset(rate);
        c = {};
        c.gateThreshold = -40.;
        for (int i = 0; i < static_cast<int>(rate * .1); ++i)
        {
          double x = .1 * std::sin(2. * grid_fx::pi * 220. * i / rate);
          gate.Process(&x, 1, effect, c);
        }
        for (int i = 0; i < static_cast<int>(rate * .01); ++i)
        {
          double x = .0001;
          gate.Process(&x, 1, effect, c);
          assert(x > .000099); // Hold must protect a short gap.
        }
        c.gateRange = 0.;
        double peakZeroRange = 0.;
        for (int i = 0; i < static_cast<int>(rate); ++i)
        {
          double x = .0001 * std::sin(2. * grid_fx::pi * 220. * i / rate);
          gate.Process(&x, 1, effect, c);
          if (i >= static_cast<int>(rate * .95)) peakZeroRange = std::max(peakZeroRange, std::abs(x));
        }
        assert(std::abs(peakZeroRange - .0001) < 1.e-7);
      }
      NAMStage stage;
      for (int replacement = 0; replacement < 5; ++replacement)
      {
        auto prepared = std::make_unique<NAMStage::Prepared>();
        prepared->effect = effect;
        prepared->Reset(rate, 512);
        stage.Publish(std::move(prepared));
        if (replacement == 0)
          stage.ResetStopped(rate, 512);
        assert(stage.Latency() == 0);
        for (int block = 0; block < 60; ++block)
        {
          a.fill(.1);
          tracking = true;
          stage.Process(a.data(), 512, block < 30, 12., 12., c);
          tracking = false;
          for (auto value : a)
            assert(std::isfinite(value) && (block < 35 || value == .1));
        }
        stage.Collect();
      }
      assert(allocations == 0 && deletions == 0);
      stage.ResetStopped(rate, 1);
      double x = .1;
      tracking = true;
      stage.Process(&x, 1, true, 0., 0., c);
      tracking = false;
      assert(std::isfinite(x) && allocations == 0 && deletions == 0);
    }
  // Attack changes pick-transient retention; parallel mix leaves dry untouched
  // and reaches the arithmetic midpoint of dry and compressed signals.
  for (auto effect : {SlotEffect::SmoothComp, SlotEffect::PunchComp})
  {
    DynamicsControls fastControls, slowControls, dryControls, halfControls;
    fastControls.compThreshold = -30.;
    fastControls.compAttack = fastControls.punchAttack = .5;
    slowControls = fastControls;
    slowControls.compAttack = slowControls.punchAttack = 50.;
    dryControls = fastControls;
    dryControls.compMix = 0.;
    halfControls = fastControls;
    halfControls.compMix = 50.;
    SlotDynamics fast, slow, dry, half;
    for (auto* processor : {&fast, &slow, &dry, &half})
      processor->Reset(48000.);
    double a = 0., b = 0.;
    allocations = deletions = 0;
    tracking = true;
    for (int i = 0; i < 1000; ++i)
    {
      a = b = .5;
      double d = .5, h = .5;
      fast.Process(&a, 1, effect, fastControls);
      slow.Process(&b, 1, effect, slowControls);
      dry.Process(&d, 1, effect, dryControls);
      half.Process(&h, 1, effect, halfControls);
      assert(d == .5 && std::abs(h - .5 * (.5 + a)) < 1.e-12);
    }
    tracking = false;
    assert(allocations == 0 && deletions == 0);
    assert(b > a * 1.5);
  }
  // Mixed NAM/dynamics pipeline: gate -> x2 -> parallel(x3, dry) -> compressor.
  FixedNAMGrid mixed;
  const nlohmann::json linear{{"architecture", "Linear"},
                              {"config", {{"receptive_field", 1}, {"bias", true}}},
                              {"weights", {2., 0.}},
                              {"sample_rate", 48000.}};
  mixed.stages[1].Publish(prepare(linear, 48000.));
  auto triple = linear;
  triple["weights"] = {3., 0.};
  mixed.stages[4].Publish(prepare(triple, 48000.));
  for (const auto slot : {0, 12})
  {
    auto p = std::make_unique<NAMStage::Prepared>();
    p->effect = slot == 0 ? SlotEffect::NoiseGate : SlotEffect::SmoothComp;
    mixed.stages[slot].Publish(std::move(p));
  }
  mixed.ResetStopped(48000., 512);
  std::array<FixedNAMGrid::Controls, 16> controls{};
  std::array<double, 512> audio{};
  allocations = deletions = 0;
  tracking = true;
  for (int block = 0; block < 300; ++block)
  {
    for (int i = 0; i < 512; ++i)
      audio[i] = .1 * std::sin(2. * grid_fx::pi * 937.5 * (block * 512 + i) / 48000.);
    mixed.Process(audio.data(), 512, controls, .5);
  }
  tracking = false;
  double blockRms = 0.;
  for (double sample : audio) blockRms += sample * sample;
  blockRms = std::sqrt(blockRms / 512.);
  const double amp = .4 / std::sqrt(2.);
  const double expected = amp * std::pow(10., -.05 * SlotDynamics::CompressionDB(20. * std::log10(amp), -18., 2.5, 9.));
  assert(std::abs(blockRms - expected) < 5.e-4);
  assert(allocations == 0 && deletions == 0);

  // SmoothComp (RMS / dual-stage optical) vs PunchComp (peak-hold / fast release)
  // differentiation, 82 Hz low-E stability, and 12 dB/oct detectorCut rejection.
  {
    constexpr double rate = 48000.;
    SlotDynamics smooth, punch;
    smooth.Reset(rate); punch.Reset(rate);
    DynamicsControls dc;
    dc.compThreshold = -24.; dc.compAttack = dc.punchAttack = 5.; dc.compRelease = 120.;
    dc.smoothRatio = dc.punchRatio = 4.; dc.compMix = 100.;
    double smoothMinGR = 100., smoothMaxGR = 0., punchMinGR = 100., punchMaxGR = 0.;
    for (int i = 0; i < int(rate * .5); ++i)
    {
      double xs = .25 * std::sin(2. * grid_fx::pi * 82.4 * i / rate), xp = xs;
      smooth.Process(&xs, 1, SlotEffect::SmoothComp, dc);
      punch.Process(&xp, 1, SlotEffect::PunchComp, dc);
      if (i >= int(rate * .45))
      {
        smoothMinGR = std::min(smoothMinGR, smooth.PeakReduction());
        smoothMaxGR = std::max(smoothMaxGR, smooth.PeakReduction());
        punchMinGR = std::min(punchMinGR, punch.PeakReduction());
        punchMaxGR = std::max(punchMaxGR, punch.PeakReduction());
      }
    }
    assert(smoothMaxGR - smoothMinGR < .5 && punchMaxGR - punchMinGR < .8);
    // 350 ms into release, SmoothComp's slow optical branch still holds more GR than PunchComp.
    const double smoothSteady = smoothMaxGR, punchSteady = punchMaxGR;
    double smoothRel = 0., punchRel = 0.;
    for (int i = 0; i < int(rate * .35); ++i)
    {
      double xs = .001, xp = .001;
      smooth.Process(&xs, 1, SlotEffect::SmoothComp, dc);
      punch.Process(&xp, 1, SlotEffect::PunchComp, dc);
      smoothRel = smooth.PeakReduction(); punchRel = punch.PeakReduction();
    }
    assert(smoothRel > punchRel + .1 && (smoothRel / smoothSteady) > 1.5 * (punchRel / punchSteady));

    // 12 dB/oct detectorCut at 200 Hz strongly rejects a 50 Hz fundamental.
    SlotDynamics cut; cut.Reset(rate);
    DynamicsControls cutC;
    cutC.compThreshold = -30.; cutC.compAttack = 2.; cutC.detectorCut = 200.; cutC.smoothRatio = 8.;
    for (int i = 0; i < int(rate * .3); ++i)
    {
      double x = .25 * std::sin(2. * grid_fx::pi * 50. * i / rate);
      cut.Process(&x, 1, SlotEffect::SmoothComp, cutC);
    }
    assert(cut.PeakReduction() < 2.);
  }

  // NoiseGate: 0.3 ms linear Tight attack, 60 Hz hum rejection, and true 80 dB mute.
  {
    constexpr double rate = 48000.;
    SlotDynamics gate; gate.Reset(rate);
    DynamicsControls gc;
    gc.gateThreshold = -50.; gc.gateRange = 80.; gc.gateRelease = 40.; gc.gateMode = 1;
    // Closed on 60 Hz hum at -45 dBFS, true zero output.
    double humPeak = 0., lastClosed = 1.;
    for (int i = 0; i < int(rate * .2); ++i)
    {
      double x = .0056 * std::sin(2. * grid_fx::pi * 60. * i / rate);
      gate.Process(&x, 1, SlotEffect::NoiseGate, gc);
      if (i >= int(rate * .1)) { humPeak = std::max(humPeak, std::abs(x)); lastClosed = x; }
    }
    assert(humPeak == 0. && lastClosed == 0.);
    // 440 Hz above -50 dB opens > 90% within 0.5 ms (24 samples at 48 kHz).
    double maxAtHalfMs = 0.;
    for (int i = 0; i < 24; ++i)
    {
      double x = .1;
      // Alternating 440 Hz carrier to cross the 100 Hz HPF quickly, peak at sample 23.
      x = .1 * std::cos(2. * grid_fx::pi * 440. * (23 - i) / rate);
      gate.Process(&x, 1, SlotEffect::NoiseGate, gc);
      if (i == 23) maxAtHalfMs = std::abs(x);
    }
    assert(maxAtHalfMs > .09);
  }
  // SmoothComp and PunchComp steady-tone GR matches SteadyToneReductionDB used by the display.
  {
    constexpr double rate = 48000.;
    for (auto effect : {SlotEffect::SmoothComp, SlotEffect::PunchComp})
      for (double peakDB : {-18., -12.})
      {
        SlotDynamics comp; comp.Reset(rate);
        DynamicsControls dc;
        dc.compThreshold = -24.; dc.compAttack = dc.punchAttack = 5.; dc.compRelease = 120.;
        dc.smoothRatio = dc.punchRatio = 2.5; dc.compMakeup = 0.; dc.compMix = 100.;
        const double amp = std::pow(10., peakDB / 20.);
        const int total = int(.5 * rate), tail = int(.1 * rate);
        double inE = 0., outE = 0.;
        for (int i = 0; i < total; ++i)
        {
          const double dry = amp * std::sin(2. * grid_fx::pi * 440. * i / rate);
          double x = dry;
          comp.Process(&x, 1, effect, dc);
          if (i >= total - tail) { inE += dry * dry; outE += x * x; }
        }
        const double actualGR = 20. * std::log10(std::sqrt(inE / outE));
        const double displayGR = SlotDynamics::SteadyToneReductionDB(effect, peakDB, -24., 2.5);
        assert(std::abs(actualGR - displayGR) < .1);
      }
  }
  std::cout << "Dynamics curves, polarity, hold, automation, block invariance, bypass, mixed NAM grid and realtime "
               "ownership passed\n";
}
