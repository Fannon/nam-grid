#pragma once
#include "SlotOperations.h"

void TestIRControls()
{
  for (double rate : {44100., 48000., 96000.})
  {
    // Delta IR: independent stereo dry paths and wet-only trims,
    // blending and exact fractional pre-delay have a closed-form reference.
    for (bool stereoIR : {false, true})
    for (bool monoInput : {false, true})
    for (double mix : {0., 25., 100.})
      for (double predelay : {0., 37.5})
      {
        auto prepared = std::make_unique<NAMStage::Prepared>();
        prepared->effect = SlotEffect::CabinetIR;
        AdaptiveIR::IRData data{{1.f}, rate};
        prepared->ir = std::make_unique<AdaptiveIR>(data, rate, 512);
        if (stereoIR)
          prepared->rightIRData = std::make_unique<AdaptiveIR::IRData>(AdaptiveIR::IRData{{-.5f}, rate});
        NAMStage stage;
        stage.Publish(std::move(prepared));
        stage.ResetStopped(rate, 512);
        UtilityControls controls;
        controls.irInput = 6.; controls.irMix = mix;
        controls.irPredelay = predelay * 1000. / rate;
        EQControls eq; eq.irLevel = -3.;
        const double gain = std::pow(10., 3. * .05) * 48000. / rate;
        std::array<double, 512> l{}, r{};
        int position = 0;
        for (int block = 0; block < 20; ++block)
        {
          const int count = std::array<int, 5>{1, 3, 127, 512, 64}[block % 5];
          l.fill(0.); r.fill(0.);
          if (!position) { l[0] = .25; r[0] = -.5; }
          allocations = deletions = 0; tracking = true;
          Eigen::internal::set_is_malloc_allowed(false);
          stage.Process(l.data(), count, true, 30., -30., {}, eq, controls, monoInput ? nullptr : r.data());
          Eigen::internal::set_is_malloc_allowed(true);
          tracking = false;
          assert(stage.Latency() == 0 && allocations == 0 && deletions == 0);
          for (int i = 0; i < count; ++i)
          {
            const int n = position + i;
            const double wet = predelay == 0. ? (n == 0 ? 1. : 0.) : (n == 37 || n == 38 ? .5 : 0.);
            const double dry = n == 0 ? 1. - mix * .01 : 0.;
            const double wetGain = wet * gain * mix * .01;
            const double leftExpected = dry + wetGain * (stereoIR && monoInput ? .25 : 1.);
            const double rightExpected = dry + wetGain * (stereoIR ? -.5 : 1.);
            assert(std::abs(l[i] - .25 * leftExpected) < 2.e-7);
            if (!monoInput) assert(std::abs(r[i] + .5 * rightExpected) < 2.e-7);
          }
          position += count;
        }
        // Automation remains allocation-free, and bypass restores both dry channels.
        controls.irInput = -36.; controls.irMix = 100. - mix;
        controls.irPredelay = 500.; controls.irLowCut = 2000.; controls.irHighCut = 200.;
        for (int b = 0; b < 4; ++b)
        {
          l.fill(.1); r.fill(-.2);
          allocations = deletions = 0; tracking = true;
          stage.Process(l.data(), 512, false, 0., 0., {}, eq, controls, r.data());
          tracking = false;
          assert(allocations == 0 && deletions == 0);
          if (b > 0)
            for (int i = 0; i < 512; ++i) assert(l[i] == .1 && r[i] == -.2);
        }
      }
    const auto magnitude = [&](double hz, double low, double high) {
      SlotIR processor;
      processor.Reset(rate);
      UtilityControls c; c.irLowCut = low; c.irHighCut = high;
      double energy = 0.;
      for (int i = 0; i < static_cast<int>(rate); ++i)
      {
        double x = std::sin(6.283185307179586 * hz * i / rate);
        processor.Process(&x, 1, c);
        if (i >= rate / 2) energy += x * x;
      }
      return std::sqrt(energy / (static_cast<int>(rate) - static_cast<int>(rate / 2)) * 2.);
    };
    assert(magnitude(20., 200., 20000.) < .011);
    assert(std::abs(magnitude(200., 200., 20000.) - std::sqrt(.5)) < .002);
    assert(magnitude(10000., 0., 2000.) < .05);
    assert(std::abs(magnitude(2000., 0., 2000.) - std::sqrt(.5)) < .002);
  }
  {
    // A smoothed cut that finishes between 16-sample update ticks must still update coefficients.
    SlotIR processor;
    processor.Reset(100.);
    UtilityControls c; c.irLowCut = 0.; c.irHighCut = 20000.;
    double x = 0.;
    processor.Process(&x, 1, c); // mFirst updates at 1 Hz; mCounter advances to 1.
    c.irLowCut = 40.;
    std::array<double, 200> settle{};
    processor.Process(settle.data(), static_cast<int>(settle.size()), c);
    double energy = 0.;
    for (int i = 0; i < 200; ++i)
    {
      double s = std::sin(6.283185307179586 * 10. * i / 100.);
      processor.Process(&s, 1, c);
      if (i >= 100) energy += s * s;
    }
    const double mag = std::sqrt(energy / 100. * 2.);
    assert(mag < .15); // 40 Hz 12 dB/oct HPF strongly attenuates 10 Hz; a stuck 1 Hz HPF passes ~1.0.
  }
  // Different channel taps survive repeated preparation in both length modes.
  for (auto mode : {AdaptiveIR::Mode::Cabinet, AdaptiveIR::Mode::Long})
    for (bool mono : {false, true})
    {
      auto p = std::make_unique<NAMStage::Prepared>(); p->effect = SlotEffect::CabinetIR;
      AdaptiveIR::IRData l{{.5f}, 48000.}, r{{}, 48000.};
      const int offset = mode == AdaptiveIR::Mode::Long ? 19001 : 1001;
      r.mRawAudio.assign(offset + 1, 0.f); r.mRawAudio.back() = -.25f;
      p->ir = std::make_unique<AdaptiveIR>(l, 48000., 512, mode);
      p->rightIRData = std::make_unique<AdaptiveIR::IRData>(r);
      NAMStage stage; stage.Publish(std::move(p));
      for (int reset = 0; reset < 2; ++reset)
      {
        stage.ResetStopped(48000., 512);
        std::array<double, 512> left{}, right{};
        UtilityControls controls; EQControls eq; eq.irLevel = 0.;
        for (int start = 0; start < offset + 1024; start += 512)
        {
          left.fill(0.); right.fill(0.);
          if (!start) { left[0] = 1.; right[0] = 2.; }
          allocations = deletions = 0; tracking = true;
          stage.Process(left.data(), 512, true, 0., 0., {}, eq, controls, mono ? nullptr : right.data());
          tracking = false;
          assert(allocations == 0 && deletions == 0 && stage.Latency() == 0);
          for (int i = 0; i < 512; ++i)
          {
            const int n = start + i;
            const double expectedLeft = mono ? (n == 0 ? .25 : n == offset ? -.125 : 0.) : (n == 0 ? .5 : 0.);
            assert(std::abs(left[i] - expectedLeft) < 1.e-6);
            if (!mono) assert(std::abs(right[i] - (n == offset ? -.5 : 0.)) < 1.e-6);
          }
        }
      }
    }
  // Pre-delay and long FIR histories clear on reset and drain completely while bypassed.
  auto prepared = std::make_unique<NAMStage::Prepared>();
  prepared->effect = SlotEffect::CabinetIR;
  AdaptiveIR::IRData data{{}, 48000.};
  data.mRawAudio.assign(48001, 0.f); data.mRawAudio.back() = 1.f;
  prepared->ir = std::make_unique<AdaptiveIR>(data, 48000., 512, AdaptiveIR::Mode::Long);
  NAMStage stage; stage.Publish(std::move(prepared)); stage.ResetStopped(48000., 512);
  UtilityControls c; c.irPredelay = 500.;
  EQControls eq; eq.irLevel = 0.;
  std::array<double, 512> samples{};
  samples[0] = 1.; stage.Process(samples.data(), 512, true, 0., 0., {}, eq, c);
  for (int b = 0; b < 250; ++b)
  {
    samples.fill(0.); stage.Process(samples.data(), 512, false, 0., 0., {}, eq, c);
  }
  for (int b = 0; b < 160; ++b)
  {
    samples.fill(0.); stage.Process(samples.data(), 512, true, 0., 0., {}, eq, c);
    for (double x : samples) assert(std::abs(x) < 1.e-7);
  }
  samples.fill(0.); samples[0] = 1.; stage.Process(samples.data(), 512, true, 0., 0., {}, eq, c);
  stage.ResetStopped(48000., 512);
  for (int b = 0; b < 160; ++b)
  {
    samples.fill(0.); stage.Process(samples.data(), 512, true, 0., 0., {}, eq, c);
    for (double x : samples) assert(x == 0.);
  }

  // Dual-IR blending regression suite ---------------------------------------
  // 1. Single-IR bit-identity and zero extra allocations/resources regardless of dual controls.
  {
    const auto makeSingle = [](double rate, bool secondary) {
      auto p = std::make_unique<NAMStage::Prepared>();
      p->effect = SlotEffect::CabinetIR;
      AdaptiveIR::IRData l{{.8f, -.25f, .1f, 0.f, .05f}, rate};
      AdaptiveIR::IRData r{{.6f, .3f, -.15f, .04f}, rate};
      (secondary ? p->irB : p->ir) = std::make_unique<AdaptiveIR>(l, rate, 256);
      (secondary ? p->rightIRBData : p->rightIRData) = std::make_unique<AdaptiveIR::IRData>(r);
      return p;
    };
    const uint64_t beforeSingle = AdaptiveIR::ConstructionCount();
    auto p1 = makeSingle(48000., false), p2 = makeSingle(48000., true);
    const auto* secondary = p2.get();
    NAMStage s1, s2;
    s1.Publish(std::move(p1)); s1.ResetStopped(48000., 256);
    s2.Publish(std::move(p2)); s2.ResetStopped(48000., 256);
    // Each stage has only the left/right convolver pair for its one available IR.
    assert(AdaptiveIR::ConstructionCount() - beforeSingle == 4);
    assert(!secondary->irCombiner && secondary->wetB.empty());
    assert(!secondary->right->irCombiner && secondary->right->wetB.empty());
    UtilityControls c1, c2;
    c2.irBalance = 100.; c2.irPhaseInvert = true; c2.irAlign = -3.75;
    EQControls eqDual; eqDual.irLevel = -6.;
    for (int block = 0; block < 8; ++block)
    {
      std::array<double, 256> l1{}, r1{}, l2{}, r2{};
      for (int i = 0; i < 256; ++i)
      {
        const double t = static_cast<double>(block * 256 + i) / 48000.;
        l1[i] = l2[i] = .4 * std::sin(6.283185307179586 * 220. * t) + .1 * std::cos(6.283185307179586 * 1320. * t);
        r1[i] = r2[i] = .3 * std::cos(6.283185307179586 * 330. * t);
      }
      if (block == 4) { c2.irBalance = 0.; c2.irPhaseInvert = false; c2.irAlign = 4.25; }
      s1.Process(l1.data(), 256, true, 0., 0., {}, eqDual, c1, r1.data());
      s2.Process(l2.data(), 256, true, 0., 0., {}, eqDual, c2, r2.data());
      assert(l1 == l2 && r1 == r2);
    }
  }

  // 2. Dual-IR Balance (0/50/100%), stereo/mono, and zero allocations across sample rates.
  for (double rate : {44100., 48000., 96000.})
  {
    for (bool monoInput : {false, true})
      for (double balance : {0., 50., 100.})
        for (bool invertB : {false, true})
        {
          auto p = std::make_unique<NAMStage::Prepared>();
          p->effect = SlotEffect::CabinetIR;
          AdaptiveIR::IRData aL{{1.f}, rate}, aR{{.5f}, rate}, bL{{.4f}, rate}, bR{{-.8f}, rate};
          p->ir = std::make_unique<AdaptiveIR>(aL, rate, 128);
          p->rightIRData = std::make_unique<AdaptiveIR::IRData>(aR);
          p->irB = std::make_unique<AdaptiveIR>(bL, rate, 128);
          p->rightIRBData = std::make_unique<AdaptiveIR::IRData>(bR);
          NAMStage dualStage;
          dualStage.Publish(std::move(p));
          dualStage.ResetStopped(rate, 128);
          UtilityControls uc;
          uc.irBalance = balance; uc.irPhaseInvert = invertB; uc.irAlign = 0.;
          EQControls eqDual; eqDual.irLevel = 0.;
          const double gain = 48000. / rate;
          const double gA = 1. - balance * .01, gB = (invertB ? -1. : 1.) * balance * .01;
          std::array<double, 128> l{}, r{};
          l[0] = .5; r[0] = -.25;
          allocations = deletions = 0; tracking = true;
          Eigen::internal::set_is_malloc_allowed(false);
          dualStage.Process(l.data(), 128, true, 0., 0., {}, eqDual, uc, monoInput ? nullptr : r.data());
          Eigen::internal::set_is_malloc_allowed(true);
          tracking = false;
          assert(dualStage.Latency() == 0 && allocations == 0 && deletions == 0);
          const double combL = (gA * 1. + gB * .4) * gain;
          const double combR = (gA * .5 + gB * -.8) * gain;
          const double expL = .5 * (monoInput ? .5 * (combL + combR) : combL);
          const double expR = -.25 * combR;
          assert(std::abs(l[0] - expL) < 2.e-7);
          if (!monoInput) assert(std::abs(r[0] - expR) < 2.e-7);
        }
  }

  // 3. Phase invert cancellation: identical IRs (both Direct and UniformFFT backends) at 50% + inverted = silence.
  for (size_t taps : {size_t{16}, size_t{256}})
  {
    std::vector<float> impulse(taps, 0.f);
    impulse[0] = .7f; impulse[taps / 4] = -.35f; impulse[taps / 2] = .18f; impulse[taps - 1] = -.07f;
    AdaptiveIR::IRData irData{impulse, 48000.};
    auto makePair = [&] {
      auto p = std::make_unique<NAMStage::Prepared>();
      p->effect = SlotEffect::CabinetIR;
      p->ir = std::make_unique<AdaptiveIR>(irData, 48000., 128);
      p->irB = std::make_unique<AdaptiveIR>(irData, 48000., 128);
      return p;
    };
    NAMStage cancelled, inPhase, singleRef;
    cancelled.Publish(makePair()); cancelled.ResetStopped(48000., 128);
    inPhase.Publish(makePair()); inPhase.ResetStopped(48000., 128);
    {
      auto ps = std::make_unique<NAMStage::Prepared>();
      ps->effect = SlotEffect::CabinetIR;
      ps->ir = std::make_unique<AdaptiveIR>(irData, 48000., 128);
      singleRef.Publish(std::move(ps)); singleRef.ResetStopped(48000., 128);
    }
    UtilityControls ucCancel, ucNormal;
    ucCancel.irBalance = 50.; ucCancel.irPhaseInvert = true;
    ucNormal.irBalance = 50.; ucNormal.irPhaseInvert = false;
    EQControls eqDual; eqDual.irLevel = 0.;
    for (int block = 0; block < 6; ++block)
    {
      std::array<double, 128> lC{}, rC{}, lN{}, rN{}, lS{}, rS{};
      for (int i = 0; i < 128; ++i)
      {
        const double x = .35 * std::sin(6.283185307179586 * 330. * (block * 128 + i) / 48000.);
        lC[i] = rC[i] = lN[i] = rN[i] = lS[i] = rS[i] = x;
      }
      cancelled.Process(lC.data(), 128, true, 0., 0., {}, eqDual, ucCancel, rC.data());
      inPhase.Process(lN.data(), 128, true, 0., 0., {}, eqDual, ucNormal, rN.data());
      singleRef.Process(lS.data(), 128, true, 0., 0., {}, eqDual, ucNormal, rS.data());
      for (int i = 0; i < 128; ++i)
      {
        assert(std::abs(lC[i]) < 1.e-12 && std::abs(rC[i]) < 1.e-12);
        assert(std::abs(lN[i] - lS[i]) < 1.e-12 && std::abs(rN[i] - rS[i]) < 1.e-12);
      }
    }
  }

  // 4. Sub-millisecond fractional Time alignment: impulse timing (positive & negative),
  //    4-point Lagrange fractional accuracy, comb-filter notches, and zero latency.
  {
    constexpr double rate = 48000.;
    const auto runImpulse = [&](double alignMs, double balance, bool invertB, float tapA, float tapB) {
      auto p = std::make_unique<NAMStage::Prepared>();
      p->effect = SlotEffect::CabinetIR;
      p->ir = std::make_unique<AdaptiveIR>(AdaptiveIR::IRData{{tapA}, rate}, rate, 256);
      p->irB = std::make_unique<AdaptiveIR>(AdaptiveIR::IRData{{tapB}, rate}, rate, 256);
      NAMStage st; st.Publish(std::move(p)); st.ResetStopped(rate, 256);
      assert(st.Latency() == 0);
      UtilityControls uc; uc.irBalance = balance; uc.irPhaseInvert = invertB; uc.irAlign = alignMs;
      EQControls eqDual; eqDual.irLevel = 0.;
      std::array<double, 256> l{}, r{};
      l[0] = 1.; r[0] = 1.;
      allocations = deletions = 0; tracking = true;
      st.Process(l.data(), 256, true, 0., 0., {}, eqDual, uc, r.data());
      tracking = false;
      assert(allocations == 0 && deletions == 0 && st.Latency() == 0);
      return l;
    };
    // +0.5 ms = +24 samples: IR A at sample 0, IR B delayed to sample 24.
    const auto posInt = runImpulse(.5, 50., false, 1.f, .6f);
    assert(std::abs(posInt[0] - .5) < 1.e-6 && std::abs(posInt[24] - .3) < 1.e-6);
    assert(std::abs(posInt[1]) < 1.e-12 && std::abs(posInt[23]) < 1.e-12);
    // -0.5 ms = -24 samples: IR B at sample 0, IR A delayed to sample 24.
    const auto negInt = runImpulse(-.5, 50., false, 1.f, .6f);
    assert(std::abs(negInt[0] - .3) < 1.e-6 && std::abs(negInt[24] - .5) < 1.e-6);
    // +1.5 samples (1.5 / 48 ms): centered 4-point Lagrange weights {-1/16, 9/16, 9/16, -1/16} on B.
    const auto fracCentered = runImpulse(1.5 / 48., 100., false, 1.f, 1.f);
    assert(std::abs(fracCentered[0] - (-1. / 16.)) < 1.e-6);
    assert(std::abs(fracCentered[1] - (9. / 16.)) < 1.e-6);
    assert(std::abs(fracCentered[2] - (9. / 16.)) < 1.e-6);
    assert(std::abs(fracCentered[3] - (-1. / 16.)) < 1.e-6);
    // +0.5 samples (0.5 / 48 ms): causal 4-point Lagrange weights {5/16, 15/16, -5/16, 1/16}.
    const auto fracCausal = runImpulse(.5 / 48., 100., false, 1.f, 1.f);
    assert(std::abs(fracCausal[0] - .3125) < 1.e-6);
    assert(std::abs(fracCausal[1] - .9375) < 1.e-6);
    assert(std::abs(fracCausal[2] - -.3125) < 1.e-6);
    assert(std::abs(fracCausal[3] - .0625) < 1.e-6);

    // Comb-filter response at +0.5 ms: 1000 Hz cancels in-phase / peaks inverted; 2000 Hz peaks in-phase / cancels inverted.
    const auto measureSine = [&](double hz, double alignMs, double balance, bool invertB) {
      auto p = std::make_unique<NAMStage::Prepared>();
      p->effect = SlotEffect::CabinetIR;
      p->ir = std::make_unique<AdaptiveIR>(AdaptiveIR::IRData{{1.f}, rate}, rate, 240);
      p->irB = std::make_unique<AdaptiveIR>(AdaptiveIR::IRData{{1.f}, rate}, rate, 240);
      NAMStage st; st.Publish(std::move(p)); st.ResetStopped(rate, 240);
      UtilityControls uc; uc.irBalance = balance; uc.irPhaseInvert = invertB; uc.irAlign = alignMs;
      EQControls eqDual; eqDual.irLevel = 0.;
      double energy = 0.; int counted = 0;
      for (int block = 0; block < 30; ++block)
      {
        std::array<double, 240> l{}, r{};
        for (int i = 0; i < 240; ++i)
          l[i] = r[i] = std::sin(6.283185307179586 * hz * (block * 240 + i) / rate);
        st.Process(l.data(), 240, true, 0., 0., {}, eqDual, uc, r.data());
        // 20 * 240 = 4800 samples = exact integer periods for 1000, 2000 and 8000 Hz at 48 kHz.
        if (block >= 10) for (double x : l) { energy += x * x; ++counted; }
      }
      return std::sqrt(energy / counted * 2.);
    };
    assert(measureSine(1000., .5, 50., false) < 1.e-3);
    assert(std::abs(measureSine(2000., .5, 50., false) - 1.) < 1.e-3);
    assert(std::abs(measureSine(1000., .5, 50., true) - 1.) < 1.e-3);
    assert(measureSine(2000., .5, 50., true) < 1.e-3);
    // Negative align gives the symmetric comb-filter notch at 1000 Hz.
    assert(measureSine(1000., -.5, 50., false) < 1.e-3);
    // 0.5-sample fractional delay at 8 kHz preserves high end (Lagrange > 0.95 vs linear 0.866).
    const double hfMag = measureSine(8000., .5 / 48., 100., false);
    assert(hfMag > .95 && hfMag < 1.05);
  }

  // 5. Dual-IR click-free automation of Balance, Phase Invert, and Time Align at 48 & 96 kHz.
  {
    const auto hpReference = [](double rate) {
      ScalarFilter<CutCoefficients<true>> a, b;
      a.SetParams(recursive_linear_filter::BiquadParams(rate, 6000., .5411961, 0.));
      b.SetParams(recursive_linear_filter::BiquadParams(rate, 6000., 1.3065630, 0.));
      const int fade = static_cast<int>(.005 * rate), peakAt = static_cast<int>(rate / (4. * 110.));
      double peak = 0.;
      for (int i = 0; i < static_cast<int>(rate * .05); ++i)
      {
        const double gain = std::clamp(1. - static_cast<double>(i - peakAt) / fade, 0., 1.);
        peak = std::max(peak, std::abs(b.Tick(a.Tick(gain * .1 * std::sin(6.283185307179586 * 110. * i / rate)))));
      }
      return peak;
    };
    const double clickLimit = 2. * hpReference(48000.);
    for (double rate : {48000., 96000.})
    {
      auto p = std::make_unique<NAMStage::Prepared>();
      p->effect = SlotEffect::CabinetIR;
      p->ir = std::make_unique<AdaptiveIR>(AdaptiveIR::IRData{{.8f, .15f, -.05f}, rate}, rate, 37);
      p->irB = std::make_unique<AdaptiveIR>(AdaptiveIR::IRData{{.6f, -.2f, .08f}, rate}, rate, 37);
      NAMStage st; st.Publish(std::move(p)); st.ResetStopped(rate, 37);
      ScalarFilter<CutCoefficients<true>> hpA, hpB;
      hpA.SetParams(recursive_linear_filter::BiquadParams(rate, 6000., .5411961, 0.));
      hpB.SetParams(recursive_linear_filter::BiquadParams(rate, 6000., 1.3065630, 0.));
      UtilityControls uc; EQControls eqDual; eqDual.irLevel = 0.;
      int64_t pos = 0;
      const auto render = [&](double seconds) {
        const auto total = static_cast<size_t>(seconds * rate);
        double peak = 0.;
        for (size_t done = 0; done < total;)
        {
          const int n = static_cast<int>(std::min<size_t>(37, total - done));
          std::array<double, 37> l{}, r{};
          for (int i = 0; i < n; ++i)
          {
            const double ph = 6.283185307179586 * 110. * static_cast<double>(pos + i) / rate;
            l[i] = .1 * std::sin(ph); r[i] = .1 * std::sin(ph + .3);
          }
          allocations = deletions = 0; tracking = true;
          st.Process(l.data(), n, true, 0., 0., {}, eqDual, uc, r.data());
          tracking = false;
          assert(allocations == 0 && deletions == 0);
          for (int i = 0; i < n; ++i) peak = std::max(peak, std::abs(hpB.Tick(hpA.Tick(l[i]))));
          pos += n; done += n;
        }
        return peak;
      };
      render(.2); // settle
      const auto checkJump = [&](auto&& change) {
        change();
        const double spike = render(.1);
        assert(spike <= clickLimit);
        render(.15);
      };
      checkJump([&] { uc.irBalance = 0.; });
      checkJump([&] { uc.irBalance = 100.; });
      checkJump([&] { uc.irBalance = 50.; });
      checkJump([&] { uc.irPhaseInvert = true; });
      checkJump([&] { uc.irPhaseInvert = false; });
      checkJump([&] { uc.irAlign = 5.; });
      checkJump([&] { uc.irAlign = -5.; });
      checkJump([&] { uc.irAlign = 0.; });
    }
  }
  std::cout << "IR wet controls, dual-IR blend/invert/align, stereo, fractional pre-delay, cuts, bypass/drain/reset and click-free realtime safety passed\n";
}
