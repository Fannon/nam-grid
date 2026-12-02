#pragma once
#include "StageTestHarness.h"
#include "SlotDefaults.h"
#include "SlotOperations.h"
#include "ModulationMatrix.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <iostream>
#include <vector>

namespace dsp_invariants
{
inline FixedNAMGrid::Controls DefaultControls(SlotEffect effect)
{
  FixedNAMGrid::Controls c;
  const auto values = SlotDefaultValues(effect);
  grid_modulation::VisitSlotControls(c, [&](int index, auto& value) {
    value = grid_modulation::FieldValue<std::remove_reference_t<decltype(value)>>(values[index]);
  });
  return c;
}

inline double RMS(const std::vector<double>& buf, size_t start, size_t count)
{
  double sum = 0.;
  for (size_t i = start; i < start + count; ++i) sum += buf[i] * buf[i];
  return std::sqrt(sum / std::max<size_t>(1, count));
}

// Invariant 1: Cross-rate (44.1-192 kHz) ReadsFit() and delay-line capacity verification
// across all modulated delays, reverbs, and springs.
inline void TestCrossRateDelayCapacity()
{
  constexpr double kRates[] = {44100., 48000., 88200., 96000., 176400., 192000.};
  constexpr int kBlock = 128;

  // 1a. Explicit ReadsFit() check on SlotReverb (Room, Plate, Cloud, Hall) at max size/predelay/motion.
  for (SlotEffect effect : {SlotEffect::RoomReverb, SlotEffect::PlateReverb, SlotEffect::CloudReverb, SlotEffect::HallReverb})
  {
    for (double rate : kRates)
    {
      SlotReverb rev;
      rev.Reset(rate, effect);
      auto c = DefaultControls(effect).utility;
      c.reverb = {20., 200., 12000., 200., 100.};
      c.reverbMotion = 100.;
      c.stereoReverb = true;
      std::array<double, kBlock> l{}, r{};
      for (int b = 0; b < 24; ++b)
      {
        for (int i = 0; i < kBlock; ++i)
        {
          const double t = (b * kBlock + i) / rate;
          l[i] = .25 * std::sin(2. * 3.14159265358979323846 * 220. * t);
          r[i] = .25 * std::cos(2. * 3.14159265358979323846 * 330. * t);
        }
        allocations = deletions = 0; tracking = true;
        rev.Process(l.data(), r.data(), kBlock, c, false);
        tracking = false;
        assert(allocations == 0 && deletions == 0);
        for (int i = 0; i < kBlock; ++i)
          assert(std::isfinite(l[i]) && std::isfinite(r[i]) && std::abs(l[i]) < 16. && std::abs(r[i]) < 16.);
      }
      assert(rev.ReadsFit());
    }
  }

  // 1b. Explicit ReadsFit() check on SlotSpring across every tank model at 44.1-192 kHz.
  for (double rate : kRates)
  {
    for (int tank = 0; tank < static_cast<int>(effect_modes::springTankNames.size()); ++tank)
    {
      SlotSpring spring;
      spring.Reset(rate);
      auto c = DefaultControls(SlotEffect::SpringReverb).utility;
      c.spring = {10., 12., 100., 100., 0.};
      c.extra.springTank = tank;
      std::array<double, kBlock> l{}, r{};
      for (int b = 0; b < 24; ++b)
      {
        for (int i = 0; i < kBlock; ++i)
        {
          const double t = (b * kBlock + i) / rate;
          l[i] = .25 * std::sin(2. * 3.14159265358979323846 * 196. * t);
          r[i] = .2 * std::cos(2. * 3.14159265358979323846 * 293. * t);
        }
        allocations = deletions = 0; tracking = true;
        spring.Process(l.data(), r.data(), kBlock, c, false);
        tracking = false;
        assert(allocations == 0 && deletions == 0);
        for (int i = 0; i < kBlock; ++i)
          assert(std::isfinite(l[i]) && std::isfinite(r[i]) && std::abs(l[i]) < 16. && std::abs(r[i]) < 16.);
      }
      assert(spring.ReadsFit());
    }
  }

  // 1c. Cross-rate capacity sweep across all modulated delays, reverbs, and delay-line mod effects.
  constexpr SlotEffect kEffects[] = {
    SlotEffect::DigitalDelay, SlotEffect::AnalogDelay, SlotEffect::TapeDelay,
    SlotEffect::MultiHeadDelay, SlotEffect::DiffusedDelay, SlotEffect::DualDelay,
    SlotEffect::SpaceTapeEcho, SlotEffect::BucketBrigade, SlotEffect::PitchDelay,
    SlotEffect::FeedbackFXDelay, SlotEffect::PatternDelay, SlotEffect::GranularDelay,
    SlotEffect::AirPlate, SlotEffect::AirHall, SlotEffect::GalacticSpace,
    SlotEffect::CosmicEcho, SlotEffect::ShimmerReverb, SlotEffect::Granulator,
    SlotEffect::Chorus, SlotEffect::JunoChorus, SlotEffect::Flanger,
    SlotEffect::Vibrato, SlotEffect::Doubler,
  };
  for (SlotEffect effect : kEffects)
  {
    for (double rate : {44100., 48000., 96000., 192000.})
    {
      SlotConfig cfg;
      cfg.effect = effect;
      auto prep = PrepareSlot(cfg, rate, kBlock);
      NAMStage stage;
      stage.Publish(std::move(prep.dsp));
      stage.ResetStopped(rate, kBlock);
      auto c = DefaultControls(effect);
      c.utility.delay = {2000., 70., 12000., 100., 50.};
      c.utility.delayMotion = 100.;
      c.utility.dual = {2., 70.};
      c.utility.reverb = {12., 200., 12000., 200., 50.};
      c.utility.reverbMotion = 100.;
      c.utility.modulation = {5., 100., 60., 100., 50.};
      c.utility.juno = {3., 100., 100.};
      c.utility.doubler = {40., 100., 100., 50., 0.};
      c.utility.cosmic = {kEffectParameters[uCosmicTime].maximum, 100., 80., 100., 12000., 50., 50.};
      c.utility.shimmer = {100., 10., 12000., 12., 100., 50., 0.};
      std::array<double, kBlock> l{}, r{};
      for (int b = 0; b < 8; ++b)
      {
        for (int i = 0; i < kBlock; ++i)
        {
          l[i] = .25 * std::sin((b * kBlock + i) * .04);
          r[i] = .25 * std::cos((b * kBlock + i) * .03);
        }
        allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
        stage.Process(l.data(), kBlock, true, 0., 0., c.dynamics, c.eq, c.utility, r.data());
        Eigen::internal::set_is_malloc_allowed(true); tracking = false;
        assert(allocations == 0 && deletions == 0);
        for (int i = 0; i < kBlock; ++i)
          assert(std::isfinite(l[i]) && std::isfinite(r[i]) && std::abs(l[i]) < 32. && std::abs(r[i]) < 32.);
      }
    }
  }
  std::cout << "Cross-rate (44.1-192 kHz) ReadsFit and delay-line capacity sweep passed\n";
}

// Invariant 2: Max tempo-synced window (30 BPM, 1/1 = 8.0 s) timing & capacity check
// across all 14 tempo-synced delays, stutter, and reverse effects.
// Uses a localized burst + silence with 0% feedback so any truncated or ignored sync
// window fails either the early-silence guard or the 8.0 s arrival window.
inline void TestMaxTempoWindow()
{
  constexpr double kRate = 48000.;
  constexpr int kBlock = 512;
  constexpr SlotEffect kTempoEffects[] = {
    SlotEffect::DigitalDelay, SlotEffect::AnalogDelay, SlotEffect::TapeDelay,
    SlotEffect::DualDelay, SlotEffect::MultiHeadDelay, SlotEffect::DiffusedDelay,
    SlotEffect::ReverseDelay, SlotEffect::Stutter,
    SlotEffect::SpaceTapeEcho, SlotEffect::BucketBrigade, SlotEffect::PitchDelay,
    SlotEffect::FeedbackFXDelay, SlotEffect::PatternDelay, SlotEffect::GranularDelay,
  };
  for (SlotEffect effect : kTempoEffects)
  {
    SlotConfig cfg;
    cfg.effect = effect;
    auto prep = PrepareSlot(cfg, kRate, kBlock);
    NAMStage stage;
    stage.Publish(std::move(prep.dsp));
    stage.ResetStopped(kRate, kBlock);

    auto c = DefaultControls(effect);
    c.utility.sync = true;
    c.utility.tempo = 30.;
    c.utility.division = 9; // 1/1 = 4 beats = 8.0 s at 30 BPM.
    c.utility.delay[1] = 0.;   // 0% feedback so shortened delays cannot linger into the 8.0 s window.
    c.utility.delay[4] = 100.; // 100% wet to measure the delayed/captured window directly.
    c.utility.delayMotion = 0.;
    c.utility.dual[0] = 1.;
    c.utility.dual[1] = 0.;
    c.utility.stutter[1] = 100.; // 100% duty
    c.utility.stutter[3] = 100.; // 100% wet
    c.utility.extra.reverseFeedback = 0.;
    if (effect == SlotEffect::SpaceTapeEcho)
      c.utility.expandedDelay[uEchoSpring - uSpaceHeads] = 0.; // Disable spring reverb tail during delay timing check.
    if (effect == SlotEffect::GranularDelay)
      c.utility.expandedDelay[uGrainDensity - uSpaceHeads] = 100.;

    const bool isReverse = effect == SlotEffect::ReverseDelay;
    const bool isStutter = effect == SlotEffect::Stutter;
    const bool isMultiTap = effect == SlotEffect::MultiHeadDelay
                            || effect == SlotEffect::SpaceTapeEcho
                            || effect == SlotEffect::PatternDelay;

    // ReverseDelay captures [0, 8.0 s] and plays it backwards over [8.0, 16.0 s], so a burst
    // at t=1.00..1.15 s (clear of window edge fades) arrives reversed around t=14.85..15.00 s.
    // All other effects arrive near 8.0 s.
    const double totalSec = isReverse ? 15.6 : 8.8;
    const int totalFrames = static_cast<int>(kRate * totalSec);
    const int burstStart = static_cast<int>(kRate * (isReverse ? 1.00 : 0.05));
    const int burstEnd = static_cast<int>(kRate * (isReverse ? 1.15 : 0.20));

    // Arrival and quiet-guard windows per effect family.
    const int quietStart = static_cast<int>(kRate * (isReverse ? 0.50 : 1.20));
    const int quietEnd = static_cast<int>(kRate * (isReverse ? 14.30 : 7.20));
    const int arrivalStart = static_cast<int>(kRate * (isReverse ? 14.60 : 7.50));
    const int arrivalEnd = static_cast<int>(kRate * (isReverse ? 15.30 : 8.60));

    std::array<double, kBlock> l{}, r{};
    double quietPeak = 0.;
    double arrivalPeak = 0.;
    int pos = 0;
    while (pos < totalFrames)
    {
      const int n = std::min(kBlock, totalFrames - pos);
      for (int i = 0; i < n; ++i)
      {
        const int sample = pos + i;
        if (sample >= burstStart && sample < burstEnd)
        {
          const double env = std::sin(3.14159265358979323846 * (sample - burstStart) / (burstEnd - burstStart));
          const double phase = 2. * 3.14159265358979323846 * 330. * sample / kRate;
          l[i] = 0.5 * env * std::sin(phase);
          r[i] = 0.5 * env * std::cos(phase);
        }
        else
        {
          l[i] = r[i] = 0.;
        }
      }
      allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
      stage.Process(l.data(), n, true, 0., 0., c.dynamics, c.eq, c.utility, r.data());
      Eigen::internal::set_is_malloc_allowed(true); tracking = false;
      assert(allocations == 0 && deletions == 0);
      for (int i = 0; i < n; ++i)
      {
        assert(std::isfinite(l[i]) && std::isfinite(r[i]));
        assert(std::abs(l[i]) < 16. && std::abs(r[i]) < 16.);
        const int sample = pos + i;
        const double mag = std::max(std::abs(l[i]), std::abs(r[i]));
        if (sample >= quietStart && sample < quietEnd)
          quietPeak = std::max(quietPeak, mag);
        if (sample >= arrivalStart && sample < arrivalEnd)
          arrivalPeak = std::max(arrivalPeak, mag);
      }
      pos += n;
    }

    if (!(arrivalPeak > 0.01))
    {
      std::cerr << "Max tempo window (8.0 s) missed arrival in " << SlotEffectName(effect)
                << ": arrivalPeak=" << arrivalPeak << " quietPeak=" << quietPeak << '\n';
      assert(false && "Tempo-synced effect did not deliver expected 8.0 s delayed/captured burst");
    }
    if (!isMultiTap && !(quietPeak < std::max(1.e-3, arrivalPeak * 0.1)))
    {
      std::cerr << "Max tempo window (8.0 s) leaked early energy in " << SlotEffectName(effect)
                << ": quietPeak=" << quietPeak << " arrivalPeak=" << arrivalPeak << '\n';
      assert(false && "Tempo-synced effect produced unexpected early output before 8.0 s window");
    }
    (void)isStutter;
  }
  std::cout << "Max tempo-synced window (30 BPM, 1/1 = 8.0 s) timing sweep passed across 14 modules\n";
}

// Invariant 3: Direct double-precision DSP silence-decay denormal timing probe.
// (Real CLAP float32 data32 conversion is tested separately in clap-denormal-probe.)
inline void TestDenormalTimingRegression()
{
  constexpr double kRate = 48000.;
  constexpr int kBlock = 128;
  constexpr int kMeasureBlocks = 80;
  constexpr SlotEffect kModules[] = {
    SlotEffect::NoiseGate, SlotEffect::DigitalBlack, SlotEffect::SmoothComp,
    SlotEffect::NoisePrint, SlotEffect::AIGate, SlotEffect::PedalComp,
    SlotEffect::ButterComp, SlotEffect::OutboardChannel, SlotEffect::ConsoleColour,
    SlotEffect::ConsoleEQ, SlotEffect::DynamicEQ, SlotEffect::GraphicEQ,
    SlotEffect::Multiband, SlotEffect::TransientShaper,
    SlotEffect::Distortion, SlotEffect::PedalDrive, SlotEffect::PedalDistortion,
    SlotEffect::TubeBoost, SlotEffect::Tape, SlotEffect::LoFiTape,
    SlotEffect::DigitalDelay, SlotEffect::AnalogDelay, SlotEffect::TapeDelay,
    SlotEffect::MultiHeadDelay, SlotEffect::DiffusedDelay, SlotEffect::SpaceTapeEcho,
    SlotEffect::RoomReverb, SlotEffect::PlateReverb, SlotEffect::CloudReverb,
    SlotEffect::HallReverb, SlotEffect::SpringReverb, SlotEffect::AirPlate,
    SlotEffect::AirHall, SlotEffect::GalacticSpace, SlotEffect::ShimmerReverb,
    SlotEffect::CosmicEcho, SlotEffect::Granulator,
    SlotEffect::Chorus, SlotEffect::JunoChorus, SlotEffect::Flanger,
    SlotEffect::Phaser, SlotEffect::Wah, SlotEffect::Rotary,
    SlotEffect::PitchShift, SlotEffect::FrequencyShifter,
  };

  volatile double sink = 0.;
  for (SlotEffect effect : kModules)
  {
    SlotConfig cfg;
    cfg.effect = effect;
    auto prep = PrepareSlot(cfg, kRate, kBlock);
    if (effect == SlotEffect::NoisePrint)
    {
      noise_print::Profile profile;
      profile.valid = true;
      profile.power.fill(1.e-6);
      prep.dsp->EnsureNoise().Restore(profile);
    }
    NAMStage stage;
    stage.Publish(std::move(prep.dsp));
    stage.ResetStopped(kRate, kBlock);
    auto c = DefaultControls(effect);

    const auto measure = [&]() -> std::pair<double, double> {
      std::array<double, kBlock> l{}, r{};
      // Warm up with active signal.
      for (int b = 0; b < 16; ++b)
      {
        for (int i = 0; i < kBlock; ++i)
        {
          l[i] = .35 * std::sin((b * kBlock + i) * .05);
          r[i] = .35 * std::cos((b * kBlock + i) * .04);
        }
        stage.Process(l.data(), kBlock, true, 0., 0., c.dynamics, c.eq, c.utility, r.data());
      }
      // Time active processing.
      const auto t0 = std::chrono::steady_clock::now();
      for (int b = 0; b < kMeasureBlocks; ++b)
      {
        for (int i = 0; i < kBlock; ++i)
        {
          l[i] = .35 * std::sin((b * kBlock + i) * .05);
          r[i] = .35 * std::cos((b * kBlock + i) * .04);
        }
        stage.Process(l.data(), kBlock, true, 0., 0., c.dynamics, c.eq, c.utility, r.data());
        sink += l[0] + r[0];
      }
      const double activeSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

      // Feed float32 subnormals + decaying silence to trigger denormals in any unflushed IIR/envelope.
      const float subnormalF32 = FLT_MIN * 0.25f;
      const auto t1 = std::chrono::steady_clock::now();
      for (int b = 0; b < kMeasureBlocks; ++b)
      {
        const double tiny = (b % 2 == 0) ? static_cast<double>(subnormalF32) : 0.;
        l.fill(tiny);
        r.fill(-tiny);
        allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
        stage.Process(l.data(), kBlock, true, 0., 0., c.dynamics, c.eq, c.utility, r.data());
        Eigen::internal::set_is_malloc_allowed(true); tracking = false;
        assert(allocations == 0 && deletions == 0);
        for (int i = 0; i < kBlock; ++i)
          assert(std::isfinite(l[i]) && std::isfinite(r[i]));
        sink += l[0] + r[0];
      }
      const double denormalSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
      return {activeSec, denormalSec};
    };

    // Retry once if OS scheduler jitter inflates a single run; true denormal stalls persist every time.
    bool ok = false;
    double lastRatio = 0.;
    for (int attempt = 0; attempt < 3 && !ok; ++attempt)
    {
      const auto [activeSec, denormalSec] = measure();
      // Very fast modules (< 0.15 ms total) are dominated by timer noise; allow a tiny 0.2 ms floor.
      const double floorSec = std::max(activeSec, 2.e-4);
      lastRatio = denormalSec / floorSec;
      if (lastRatio <= 2.0) ok = true;
    }
    if (!ok)
    {
      std::cerr << "Denormal slowdown in " << SlotEffectName(effect) << ": ratio=" << lastRatio << "x\n";
      assert(false && "Float32 denormal timing regression (>2x slowdown)");
    }
  }
  (void)sink;
  std::cout << "Headless float32 denormal timing probe passed across 45 modules\n";
}

// Invariant 4: Sustained low-E (82.4 Hz) near-threshold gate stability sweep
// across NoiseGate, DigitalBlack, NoisePrint, and AIGate.
inline void TestGateLowEStability()
{
  constexpr double kRate = 48000.;
  constexpr int kBlock = 128;
  constexpr double kFreq = 82.4; // Guitar low E2 (period ~12.14 ms).
  constexpr double kThresholdDB = -40.;
  constexpr int kSustainedFrames = static_cast<int>(kRate * 0.65);
  constexpr int kSettleFrames = static_cast<int>(kRate * 0.15);
  constexpr int kWindowFrames = static_cast<int>(kRate * 0.025); // ~2 full low-E cycles per window.

  const auto runGate = [&](SlotEffect effect, double inputRMSDB) -> std::pair<std::vector<double>, double> {
    SlotConfig cfg;
    cfg.effect = effect;
    auto prep = PrepareSlot(cfg, kRate, kBlock);
    if (effect == SlotEffect::NoisePrint)
    {
      noise_print::Profile profile;
      profile.valid = true;
      profile.power.fill(1.e-7); // Learned quiet broadband noise floor (~-70 dBFS).
      prep.dsp->EnsureNoise().Restore(profile);
    }
    NAMStage stage;
    stage.Publish(std::move(prep.dsp));
    stage.ResetStopped(kRate, kBlock);

    auto c = DefaultControls(effect);
    if (effect == SlotEffect::NoiseGate)
    {
      c.dynamics.gateThreshold = kThresholdDB;
      c.dynamics.gateRelease = 100.;
      c.dynamics.gateRange = 60.;
    }
    else if (effect == SlotEffect::DigitalBlack)
    {
      c.utility.black = {kThresholdDB, 100., 0.};
      c.utility.blackHold = 0.;
    }
    else if (effect == SlotEffect::NoisePrint)
    {
      c.utility.noise.gateThreshold = kThresholdDB;
      c.utility.noise.gateRelease = 100.;
      c.utility.noise.reduction = 24.;
      c.utility.noise.mix = 100.;
    }
    else if (effect == SlotEffect::AIGate)
    {
      // Isolate AIGate's final gate on a pure 82.4 Hz sine (the neural denoiser intentionally
      // treats a pure single-frequency sub-100 Hz tone without harmonics as mains hum).
      c.utility.noise.gateThreshold = kThresholdDB;
      c.utility.noise.gateRelease = 100.;
      c.utility.aiGate.reduction = 0.;
      c.utility.aiGate.sensitivity = 50.;
      c.utility.aiGate.mix = 100.;
    }

    const double amp = std::pow(10., inputRMSDB / 20.) * std::sqrt(2.);
    std::vector<double> out(kSustainedFrames);
    std::array<double, kBlock> l{}, r{};
    for (int pos = 0; pos < kSustainedFrames; pos += kBlock)
    {
      const int n = std::min(kBlock, kSustainedFrames - pos);
      for (int i = 0; i < n; ++i)
      {
        const double s = amp * std::sin(2. * 3.14159265358979323846 * kFreq * (pos + i) / kRate);
        l[i] = r[i] = s;
      }
      stage.Process(l.data(), n, true, 0., 0., c.dynamics, c.eq, c.utility, r.data());
      for (int i = 0; i < n; ++i)
      {
        assert(std::isfinite(l[i]) && std::isfinite(r[i]));
        out[pos + i] = l[i];
      }
    }
    return {out, amp / std::sqrt(2.)};
  };

  for (SlotEffect effect : {SlotEffect::NoiseGate, SlotEffect::DigitalBlack, SlotEffect::NoisePrint, SlotEffect::AIGate})
  {
    // Above-threshold sustained low-E must stay smoothly open without zero-crossing chatter.
    for (double marginDB : {4., 8., 14.})
    {
      const auto [out, inRMS] = runGate(effect, kThresholdDB + marginDB);
      double minWin = 1.e9, maxWin = 0.;
      for (int start = kSettleFrames; start + kWindowFrames <= kSustainedFrames; start += kWindowFrames)
      {
        const double w = RMS(out, static_cast<size_t>(start), static_cast<size_t>(kWindowFrames));
        minWin = std::min(minWin, w);
        maxWin = std::max(maxWin, w);
      }
      if (!(maxWin > inRMS * 0.45 && minWin > maxWin * 0.75))
      {
        std::cerr << "Gate low-E instability in " << SlotEffectName(effect)
                  << " at +" << marginDB << " dB: minWin=" << minWin << " maxWin=" << maxWin
                  << " inRMS=" << inRMS << '\n';
        assert(false && "Sustained low-E gate chattered or falsely closed near threshold");
      }
    }
    // Well-below-threshold signal (-76 dBFS) must actually attenuate.
    const auto [quietOut, quietInRMS] = runGate(effect, -76.);
    const double tailRMS = RMS(quietOut, static_cast<size_t>(kSustainedFrames - kWindowFrames * 4),
                               static_cast<size_t>(kWindowFrames * 4));
    if (!(tailRMS < quietInRMS * 0.5))
    {
      std::cerr << "Gate failed to close on quiet low-E in " << SlotEffectName(effect)
                << ": tailRMS=" << tailRMS << " inRMS=" << quietInRMS << '\n';
      assert(false && "Gate failed to attenuate below threshold");
    }
  }
  std::cout << "Sustained low-E (82.4 Hz) near-threshold gate stability sweep passed across all 4 gates\n";
}

// Invariant 5: Hot-input (+18 dB / peak > 2.0) monotonicity / no-wavefold check
// across all saturators and outboard cores.
inline void TestHotInputMonotonicity()
{
  constexpr double kRate = 48000.;
  constexpr int kBlock = 128;
  constexpr int kFrames = 4096;
  constexpr double kFreq = 220.;
  constexpr double kPeaks[] = {0.5, 1.0, 2.0, 4.0, 8.0}; // Up to +18 dB (8.0 peak).

  const auto checkProcessor = [&](SlotEffect effect, const FixedNAMGrid::Controls& c, const char* variantLabel) {
    double prevRMS = 0.;
    double rmsAt2 = 0.;
    for (double peak : kPeaks)
    {
      SlotConfig cfg;
      cfg.effect = effect;
      auto prep = PrepareSlot(cfg, kRate, kBlock);
      NAMStage stage;
      stage.Publish(std::move(prep.dsp));
      stage.ResetStopped(kRate, kBlock);

      std::vector<double> out(kFrames);
      std::array<double, kBlock> l{}, r{};
      double corrSin = 0., corrCos = 0., refPow = 0.;
      for (int pos = 0; pos < kFrames; pos += kBlock)
      {
        const int n = std::min(kBlock, kFrames - pos);
        for (int i = 0; i < n; ++i)
        {
          const double phase = 2. * 3.14159265358979323846 * kFreq * (pos + i) / kRate;
          l[i] = r[i] = peak * std::sin(phase);
        }
        stage.Process(l.data(), n, true, 0., 0., c.dynamics, c.eq, c.utility, r.data());
        for (int i = 0; i < n; ++i)
        {
          assert(std::isfinite(l[i]) && std::isfinite(r[i]));
          assert(std::abs(l[i]) < 128. && std::abs(r[i]) < 128.);
          out[pos + i] = l[i];
          if (pos + i >= kFrames / 2)
          {
            const double phase = 2. * 3.14159265358979323846 * kFreq * (pos + i) / kRate;
            const double s = std::sin(phase), co = std::cos(phase);
            corrSin += l[i] * s;
            corrCos += l[i] * co;
            refPow += s * s;
          }
        }
      }
      const double rms = RMS(out, kFrames / 2, kFrames / 2);
      const double fundMag = std::hypot(corrSin, corrCos) / std::max(1., refPow);
      assert(rms > 1.e-4 && fundMag > 1.e-4);
      if (peak == 2.0) rmsAt2 = rms;
      // Non-wavefolding saturator: output RMS must not collapse (< 50% of previous or peak=2.0 level)
      // as input rises into +18 dB overdrive.
      if (peak > 2.0)
      {
        if (rms < rmsAt2 * 0.5 || rms < prevRMS * 0.65)
        {
          std::cerr << "Hot-input wavefold/collapse in " << SlotEffectName(effect) << " (" << variantLabel
                    << ") at peak=" << peak << ": rms=" << rms << " prev=" << prevRMS << " rmsAt2=" << rmsAt2 << '\n';
          assert(false && "Hot-input (+18 dB) wavefold or output collapse detected");
        }
      }
      prevRMS = rms;
    }
  };

  // Every non-wavefolding Distortion style at hot drive ("Foldback" intentionally wavefolds).
  for (int style = 0; style < effect_modes::distortionCount; ++style)
  {
    if (std::string_view(effect_modes::distortionNames[style]) == "Foldback") continue;
    auto c = DefaultControls(SlotEffect::Distortion);
    c.utility.distortion = {static_cast<double>(style), 24., 8000., 0., 100., -6.};
    checkProcessor(SlotEffect::Distortion, c, effect_modes::distortionNames[style]);
  }
  // Every PedalDrive style at hot drive.
  for (int style = 0; style < effect_modes::pedalCount; ++style)
  {
    auto c = DefaultControls(SlotEffect::PedalDrive);
    c.utility.pedal[0] = static_cast<double>(style);
    c.utility.pedal[1] = 24.;
    c.utility.pedal[7] = 100.;
    checkProcessor(SlotEffect::PedalDrive, c, effect_modes::pedalNames[style]);
  }
  // Every PedalDistortion style at hot gain.
  for (int style = 0; style < effect_modes::pedalDistortionCount; ++style)
  {
    auto c = DefaultControls(SlotEffect::PedalDistortion);
    c.utility.pedalDistortion[0] = static_cast<double>(style);
    c.utility.pedalDistortion[1] = 80.;
    c.utility.pedalDistortion[8] = 100.;
    checkProcessor(SlotEffect::PedalDistortion, c, effect_modes::pedalDistortionNames[style]);
  }
  // TubeBoost, Boost, Tape, LoFiTape.
  {
    auto c = DefaultControls(SlotEffect::TubeBoost);
    c.utility.tube = {18., 35., 100., 0.};
    checkProcessor(SlotEffect::TubeBoost, c, "driven");
  }
  {
    auto c = DefaultControls(SlotEffect::Boost);
    c.utility.boost = 12.;
    checkProcessor(SlotEffect::Boost, c, "boost");
  }
  {
    auto c = DefaultControls(SlotEffect::Tape);
    c.utility.tape = {9., 50., 100., 0.};
    checkProcessor(SlotEffect::Tape, c, "driven");
  }
  {
    auto c = DefaultControls(SlotEffect::LoFiTape);
    c.utility.extra.lofiDrive = 12.;
    c.utility.lofi[5] = 100.;
    checkProcessor(SlotEffect::LoFiTape, c, "driven");
  }
  // Outboard cores: ConsoleColour (every desk), OutboardChannel, ConsoleEQ, ButterComp (every style), Limiter.
  for (int desk = 0; desk < static_cast<int>(effect_modes::deskNames.size()); ++desk)
  {
    auto c = DefaultControls(SlotEffect::ConsoleColour);
    c.utility.colour = {12., 0., 100.};
    c.utility.colourDesk = desk;
    checkProcessor(SlotEffect::ConsoleColour, c, effect_modes::deskNames[desk]);
  }
  {
    auto c = DefaultControls(SlotEffect::OutboardChannel);
    c.utility.strip[4] = 80.;
    checkProcessor(SlotEffect::OutboardChannel, c, "strip");
  }
  {
    auto c = DefaultControls(SlotEffect::ConsoleEQ);
    c.utility.consoleEQ[0] = 6.;
    c.utility.consoleEQ[1] = 3.;
    c.utility.consoleEQ[2] = 6.;
    checkProcessor(SlotEffect::ConsoleEQ, c, "boosted");
  }
  for (int style = 0; style < static_cast<int>(std::size(kButterStyles)); ++style)
  {
    auto c = DefaultControls(SlotEffect::ButterComp);
    c.utility.butter = {70., 0., 100.};
    c.utility.butterStyle = style;
    checkProcessor(SlotEffect::ButterComp, c, kButterStyles[style]);
  }
  {
    auto c = DefaultControls(SlotEffect::Limiter);
    c.utility.extra.limiterInput = 12.;
    c.utility.limiterClip = 100.;
    checkProcessor(SlotEffect::Limiter, c, "clip");
  }
  std::cout << "Hot-input (+18 dB / peak > 2.0) monotonicity / no-wavefold sweep passed across all saturators & outboard cores\n";
}
} // namespace dsp_invariants
