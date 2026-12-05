#pragma once
#include "SlotOperations.h"
#include "SpectralAnalysis.h"
#include <cstring>

void TestDistortionAndMonoMeters()
{
  for (int style = 0; style < effect_modes::distortionCount; ++style)
  {
    assert(SlotDistortion::Transfer(0., style, 10., .4) == 0.);
    for (double x : {-.1, .1})
      assert(std::abs(SlotDistortion::Transfer(x, style, 10., 0.) - SlotDistortion::Transfer(x * 10., style, 1., 0.)) < 1.e-12);
  }
  // Numerical interval averaging is independent of the analytic primitives.
  // Exercise intervals crossing corners and multiple foldback periods, with bias.
  for (int style = 0; style < effect_modes::distortionCount; ++style)
    for (const auto interval : {std::pair{-1.2, 1.7}, std::pair{.12, .13}, std::pair{-.4, .8}})
    {
      constexpr int steps = 65536;
      double integral = 0.;
      for (int i = 0; i < steps; ++i)
        integral += SlotDistortion::Transfer(interval.first + (interval.second - interval.first) * (i + .5) / steps,
                                             style, 10., .4);
      const double actual = SlotDistortion::Antialiased(interval.second, interval.first, style, 10., .4);
      assert(std::abs(actual - integral / steps) < 2.e-7);
      for (double x : {0., 1.e-12, -.2, 1.e5})
      {
        const double settled = SlotDistortion::Antialiased(x, x, style, 63., .4);
        assert(std::isfinite(settled));
        assert(std::abs(settled - SlotDistortion::Transfer(x, style, 63., .4)) < 1.e-12);
      }
    }
  // Compare the complete processors against the uncached analytic path while
  // curve coefficients and active styles move, including tiny/odd callbacks.
  // This protects the cache invalidation rules independently of spectral ratios.
  for (double rate : {44100., 48000., 88200., 96000., 176400., 192000.})
  {
    SlotDistortion cached, reference; cached.Reset(rate); reference.Reset(rate);
    std::vector<double> actual(8192), expected(actual.size());
    for (int i = 0; i < actual.size(); ++i)
      actual[i] = expected[i] = .7 * std::sin(i * .071) + .1 * std::cos(i * .037);
    UtilityControls c;
    for (int position = 0, block = 0; position < actual.size();)
    {
      const int segment = position / 256;
      c.distortion = {double(segment % effect_modes::distortionCount), double((segment % 4) * 12),
                      segment % 2 ? 200. : 12000., double((segment % 3 - 1) * 100),
                      double((segment % 3) * 50), segment % 2 ? -6. : 6.};
      c.distortionLowPreserve = segment % 2 ? 1000. : 0.;
      const int n = std::min({static_cast<int>(actual.size()) - position, 256 - position % 256,
                             std::array<int, 4>{1, 3, 37, 128}[block++ % 4]});
      allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
      cached.Process(actual.data() + position, n, c);
      reference.Process<false>(expected.data() + position, n, c);
      Eigen::internal::set_is_malloc_allowed(true); tracking = false;
      assert(allocations == 0 && deletions == 0);
      position += n;
    }
    assert(std::memcmp(actual.data(), expected.data(), actual.size() * sizeof(double)) == 0);
  }
  {
    constexpr double rate = 96000.;
    constexpr int count = 8192, bin = 853;
    const auto render = [&](int factor) {
      SlotDistortion effect;
      effect.Reset(rate, factor);
      UtilityControls c;
      c.distortion = {double(effect_modes::DistortionStyle::SineFold), 36., 12000., 0., 100., -6.};
      std::vector<double> audio(count * 8);
      for (size_t i = 0; i < audio.size(); ++i)
        audio[i] = .8 * std::sin(2. * spectral_test::pi * bin * i / count);
      effect.Process(audio.data(), static_cast<int>(audio.size()), c);
      return spectral_test::Measure(std::span<const double>(audio).last(count), bin).residualRMS;
    };
    assert(spectral_test::DB(render(2)) - spectral_test::DB(render(0)) > 8.);
  }
  assert(SlotDistortion::Transfer(.2, 1, 10., 0.) == 1.);
  assert(SlotDistortion::Transfer(.2, 1, 1., 0.) == .2);
  for (double rate : {44100., 48000., 88200., 96000., 176400., 192000.})
  {
    assert(SlotDistortion::FactorForRate(rate) == (rate < 176400. ? 4 : 2));
    SlotDistortion selected; selected.Reset(rate);
    assert(selected.OversamplingFactor() == SlotDistortion::FactorForRate(rate));
    constexpr int count = effect_modes::distortionCount * 1024;
    std::array<std::vector<double>, effect_modes::distortionCount> styles;
    for (int style = 0; style < effect_modes::distortionCount; ++style)
    {
      SlotDistortion effect; effect.Reset(rate);
      auto& audio = styles[style]; audio.resize(count);
      UtilityControls c; c.distortion[0] = style;
      for (int i = 0; i < count; ++i) audio[i] = .7 * std::sin(i * .073);
      effect.Process(audio.data(), count, c);
      for (double x : audio) assert(std::isfinite(x) && std::abs(x) < 4.);
      for (int other = 0; other < style; ++other)
      {
        double difference = 0.;
        for (int i = 0; i < count; ++i) difference += std::abs(audio[i] - styles[other][i]);
        assert(difference > 1.); // Each style produces a distinct output.
      }
      effect.Reset(rate); c.distortion[1] = 36.; c.distortion[3] = 100.;
      std::vector<double> constant(static_cast<int>(rate), .5);
      effect.Process(constant.data(), static_cast<int>(constant.size()), c);
      assert(std::abs(constant.back()) < 1.e-10); // Bias must not leave steady DC.
    }
    const auto render = [&](bool tinyBlocks) {
      SlotDistortion effect; effect.Reset(rate);
      std::vector<double> audio(count);
      for (int i = 0; i < count; ++i) audio[i] = .8 * std::sin(i * .071) + .2 * std::cos(i * .031);
      UtilityControls c;
      for (int segment = 0; segment < effect_modes::distortionCount; ++segment)
      {
        c.distortion = {double(segment), segment % 2 ? 36. : 0., segment % 2 ? 200. : 12000.,
                        segment % 2 ? 100. : -100., 100., 6.};
        c.distortionLowPreserve = segment % 2 ? 1000. : 0.;
        for (int pos = segment * 1024, block = 0; pos < (segment + 1) * 1024;)
        {
          const int n = std::min((segment + 1) * 1024 - pos,
                                tinyBlocks ? std::array<int, 4>{1, 3, 64, 127}[block++ % 4] : 512);
          allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
          effect.Process(audio.data() + pos, n, c);
          Eigen::internal::set_is_malloc_allowed(true); tracking = false;
          assert(allocations == 0 && deletions == 0);
          pos += n;
        }
      }
      return audio;
    };
    const auto large = render(false), tiny = render(true);
    for (int i = 0; i < count; ++i)
    {
      assert(std::isfinite(tiny[i]) && std::abs(tiny[i]) < 8.);
      assert(std::abs(tiny[i] - large[i]) < 1.e-12);
    }
    SlotDistortion dry; dry.Reset(rate);
    UtilityControls c; c.distortion[4] = c.distortion[5] = 0.;
    c.distortionLowPreserve = 1000.;
    std::array<double, 4> samples{.5, -.75, .125, 0.}, expected = samples;
    dry.Process(samples.data(), 4, c);
    assert(samples == expected);

    // Preservation must actually reduce low-note harmonics, not merely add
    // bass underneath the same full-band distortion. Use a coherent 40 Hz tone.
    const int size = static_cast<int>(rate);
    const auto bass = [&](double preserve) {
      SlotDistortion effect; effect.Reset(rate);
      UtilityControls controls; controls.distortion = {0., 12., 12000., 0., 100., 0.};
      controls.distortionLowPreserve = preserve;
      std::vector<double> audio(size * 2);
      for (int i = 0; i < audio.size(); ++i) audio[i] = .5 * std::sin(2. * grid_fx::pi * 40. * i / rate);
      effect.Process(audio.data(), static_cast<int>(audio.size()), controls);
      audio.erase(audio.begin(), audio.begin() + size);
      return audio;
    };
    const auto full = bass(0.), preserved = bass(400.);
    const double fullThird = spectral_test::ToneAmplitude(full, 120);
    const double keptThird = spectral_test::ToneAmplitude(preserved, 120);
    assert(keptThird < fullThird * .05); // At least 26 dB less third harmonic.
    assert(spectral_test::ToneAmplitude(preserved, 40) > .45); // Clean body remains.

    // Measure the signal's mono sum, rather than taking the louder channel.
    SlotConfig config; config.effect = SlotEffect::Utility;
    NAMStage meter; meter.Publish(PrepareSlot(config, rate, 64).dsp); meter.ResetStopped(rate, 64);
    std::array<double, 64> l{}, r{};
    for (const auto& levels : std::array<std::pair<double, double>, 3>{{{.5, .5}, {.5, -.5}, {.5, 0.}}})
    {
      l.fill(levels.first); r.fill(levels.second);
      meter.Process(l.data(), 64, true, 0., 0., {}, {}, {}, r.data());
      const auto reading = meter.TakeMeter();
      const double mono = std::abs(.5 * (levels.first + levels.second));
      assert(std::abs(reading.input - mono) < 1.e-6 && std::abs(reading.output - mono) < 1.e-6);
    }
  }

  // PR 5: Linear 20 ms style crossfade settles exactly, and silence cache matches <false> bit-for-bit.
  for (double rate : {44100., 48000., 96000.})
  {
    SlotDistortion cached, reference;
    cached.Reset(rate);
    reference.Reset(rate);
    const int fadeSamples = static_cast<int>(std::ceil(.02 * rate)) + 64;
    std::vector<double> a(fadeSamples * 3, 0.), b(fadeSamples * 3, 0.);
    for (int i = 0; i < 256; ++i) a[i] = b[i] = .4 * std::sin(i * .09);
    UtilityControls uc;
    uc.distortion = {0., 18., 8000., 50., 100., 0.};
    cached.Process(a.data(), fadeSamples, uc);
    reference.Process<false>(b.data(), fadeSamples, uc);
    // Switch style and run through fade + long constant silence tail (exercises silence cache).
    uc.distortion[0] = 3.;
    cached.Process(a.data() + fadeSamples, fadeSamples * 2, uc);
    reference.Process<false>(b.data() + fadeSamples, fadeSamples * 2, uc);
    assert(std::memcmp(a.data(), b.data(), a.size() * sizeof(double)) == 0);
  }

  // Interrupted three-style fade (Soft -> Hard -> Overdrive, 10 ms apart) must preserve
  // unity wet weight sum without dipping level, and match the uncached oracle bit-for-bit.
  {
    constexpr double rate = 48000.;
    constexpr int settle = 960; // 20 ms settled on Soft
    constexpr int gap = 480;    // 10 ms before interrupting mid-fade
    constexpr int tail = 1920;  // 40 ms to settle on Overdrive
    constexpr int total = settle + gap + tail;
    std::vector<double> actual(total), expected(total);
    for (int i = 0; i < total; ++i)
      actual[i] = expected[i] = .01 * std::sin(2. * grid_fx::pi * 1000. * i / rate);
    SlotDistortion cached, reference;
    cached.Reset(rate);
    reference.Reset(rate);
    UtilityControls uc;
    uc.distortion = {0., 0., 20000., 0., 100., 0.}; // Soft, 0 dB drive, 100% wet, 0 dB out
    cached.Process(actual.data(), settle, uc);
    reference.Process<false>(expected.data(), settle, uc);
    uc.distortion[0] = static_cast<double>(effect_modes::DistortionStyle::Hard);
    cached.Process(actual.data() + settle, gap, uc);
    reference.Process<false>(expected.data() + settle, gap, uc);
    uc.distortion[0] = static_cast<double>(effect_modes::DistortionStyle::Overdrive);
    cached.Process(actual.data() + settle + gap, tail, uc);
    reference.Process<false>(expected.data() + settle + gap, tail, uc);
    assert(std::memcmp(actual.data(), expected.data(), total * sizeof(double)) == 0);
    // Reference RMS over one settled 1 ms cycle (48 samples = 1 exact cycle of 1 kHz).
    const auto cycleRms = [&](int start) {
      double sum = 0.;
      for (int i = 0; i < 48; ++i) sum += actual[start + i] * actual[start + i];
      return std::sqrt(sum / 48.);
    };
    const double settledRms = cycleRms(settle - 48);
    double maxDipDB = 0.;
    for (int pos = settle; pos + 48 <= total; pos += 48)
    {
      const double dipDB = 20. * std::log10(settledRms / std::max(1.e-12, cycleRms(pos)));
      maxDipDB = std::max(maxDipDB, dipDB);
    }
    assert(maxDipDB < 0.05);
  }
}
