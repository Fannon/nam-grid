#pragma once
#include "SlotPedalDrive.h"
#include "SpectralAnalysis.h"

namespace pedal_test
{
// Deliberately direct, zero-stuffed FIR reference. This checks phase, ring wraps
// and roundoff independently of the production polyphase/vectorized loop layout.
class ReferenceOversampler
{
public:
  // Deliberately direct, zero-stuffed convolution with the production coefficients:
  // it checks phase, ring wraps, polyphase index mapping and roundoff, not the design.
  explicit ReferenceOversampler(const std::array<double, 257>& designed)
  {
    double sum = 0.;
    for (int i = 0; i < 257; ++i)
    {
      kernel[i] = designed[i];
      sum += kernel[i];
    }
    for (double& x : kernel)
      x /= sum;
  }
  double Tick(double input)
  {
    double result = 0.;
    for (int phase = 0; phase < 4; ++phase)
    {
      std::move_backward(up.begin(), up.end() - 1, up.end());
      up[0] = phase == 0 ? 4. * input : 0.;
      double value = 0.;
      for (int tap = 0; tap < 257; ++tap)
        value += kernel[tap] * up[tap];
      std::move_backward(down.begin(), down.end() - 1, down.end());
      down[0] = grid_pedal::Flush(std::tanh(8. * value));
      if (phase == 0)
        for (int tap = 0; tap < 257; ++tap)
          result += kernel[tap] * down[tap];
    }
    return grid_pedal::Flush(result);
  }

private:
  std::array<double, 257> kernel{}, up{}, down{};
};

inline double Harmonic(const std::vector<double>& x, int start, int count, int bin)
{
  return spectral_test::ToneAmplitude(std::span<const double>(x).subspan(start, count), bin);
}
inline std::vector<double> Render(double rate, UtilityControls controls, bool tiny, bool automate = false)
{
  SlotPedalDrive drive;
  drive.Reset(rate);
  const int count = automate ? 16384 : 4096;
  std::vector<double> audio(count);
  for (int i = 0; i < count; ++i)
    audio[i] = .3 * std::sin(.071 * i) + .1 * std::cos(.027 * i);
  for (int position = 0, block = 0; position < count;)
  {
    if (automate)
    {
      const int section = position / 512;
      controls.pedal = {double(section < 12 ? section % effect_modes::pedalCount : 2),
                        section % 2 ? 36. : 0.,
                        section % 2 ? 200. : 12000.,
                        section % 2 ? -6. : 6.,
                        section % 2 ? 50. : 500.,
                        section % 2 ? 100. : 0.,
                        -3.,
                        75.,
                        section % 2 ? -100. : 100.};
    }
    const int n =
      std::min({count - position, 512 - position % 512, tiny ? std::array<int, 4>{1, 3, 64, 127}[block++ % 4] : 512});
    allocations = deletions = 0;
    tracking = true;
    Eigen::internal::set_is_malloc_allowed(false);
    drive.Process(audio.data() + position, n, controls);
    Eigen::internal::set_is_malloc_allowed(true);
    tracking = false;
    assert(allocations == 0 && deletions == 0);
    position += n;
  }
  return audio;
}
} // namespace pedal_test

void TestPedalDrive()
{
  // The minimum-phase FIR that Pedal Drive introduced still serves other modules. Its
  // filters must be causal (no lookahead), peak promptly and keep unity DC gain.
  grid_oversampling::FIR<4> oversampler;
  oversampler.Reset();
  // Independently reconstruct the released linear-phase design. The direct
  // convolution oracle below shares production taps, so it cannot catch a
  // regression in the minimum-phase conversion's bandwidth or alias rejection.
  {
    std::array<double, 257> linear{};
    double dc = 0.;
    for (int i = 0; i < 257; ++i)
    {
      const double x = i - 128.;
      const double sinc = x == 0. ? .225 : std::sin(.225 * grid_pedal::pi * x) / (grid_pedal::pi * x);
      linear[i] = sinc * (.42 - .5 * std::cos(2. * grid_pedal::pi * i / 256.)
                              + .08 * std::cos(4. * grid_pedal::pi * i / 256.));
      dc += linear[i];
    }
    for (double& x : linear) x /= dc;
    for (int bin = 0; bin <= 2048; ++bin)
    {
      const double frequency = .5 * bin / 2048.; // Fraction of the oversampled rate.
      std::complex<double> before{}, after{};
      for (int tap = 0; tap < 257; ++tap)
      {
        const auto phase = std::polar(1., -2. * grid_pedal::pi * frequency * tap);
        before += linear[tap] * phase;
        after += oversampler.Kernel()[tap] * phase;
      }
      assert(std::abs(std::abs(before) - std::abs(after)) < 1.e-6);
      if (frequency <= .1) assert(std::abs(20. * std::log10(std::abs(after) / std::abs(before))) < 1.e-4);
      if (frequency >= .125) assert(std::abs(after) < 2.e-4); // At least 74 dB rejection.
    }
  }
  std::array<double, 256> impulse{};
  for (int i = 0; i < impulse.size(); ++i)
    impulse[i] = oversampler.Tick(i == 0 ? 1. : 0., [](double x) { return x; });
  // Minimum phase: the response starts at the first sample, so nothing is looked ahead.
  assert(SlotPedalDrive::latency == 0);
  assert(impulse[0] != 0.);
  assert(std::max_element(impulse.begin(), impulse.end()) - impulse.begin() <= 8);
  double sum = 0.;
  for (double x : impulse)
    sum += x;
  assert(std::abs(sum - 1.) < 1.e-5);

  // Compare the optimized FIRs with a direct high-rate reference, including
  // nonlinear clipping. The allowed difference is double-precision roundoff.
  oversampler.Reset();
  pedal_test::ReferenceOversampler reference(oversampler.Kernel());
  unsigned seed = 1337;
  for (int i = 0; i < 2048; ++i)
  {
    seed = 1664525u * seed + 1013904223u;
    const double input = .7 * (double(seed) / 4294967296. - .5) + .2 * std::sin(.093 * i);
    const double actual = oversampler.Tick(input, [](double x) { return std::tanh(8. * x); });
    assert(std::abs(actual - reference.Tick(input)) < 1.e-12);
  }

  // Measure a fifth-harmonic alias independently using a coherent high sine, through
  // the oversampler the pedal runs.
  constexpr int n = 8192, fundamental = 1093, alias = n - 5 * fundamental;
  std::vector<double> native(n), filtered(2 * n);
  grid_pedal::Oversampler4x pedalOversampler;
  pedalOversampler.Reset();
  for (int i = 0; i < 2 * n; ++i)
  {
    const double x = 4. * std::sin(2. * grid_fx::pi * fundamental * i / n);
    if (i >= n)
      native[i - n] = std::tanh(x);
    filtered[i] = pedalOversampler.Tick(x, [](double value) { return std::tanh(value); });
  }
  const double nativeAlias = pedal_test::Harmonic(native, 0, n, alias);
  const double filteredAlias = pedal_test::Harmonic(filtered, n, n, alias);
  assert(nativeAlias > .03 && filteredAlias < nativeAlias * .01);
  assert(spectral_test::SuppressionDB(native, std::span<const double>(filtered).subspan(n, n), alias) > 40.);

  // Warm replaces tanh in the released voices, so it must stay close to it: unity
  // slope at zero, saturation at exactly one and a small worst-case distance. Its
  // antiderivative and slope must match the curve, or the averaging and the biased
  // stages' normalization would change the sound.
  {
    double worst = 0.;
    for (double x = -12.; x <= 12.; x += .001)
    {
      worst = std::max(worst, std::abs(grid_pedal::Warm(x) - std::tanh(x)));
      constexpr double h = 1.e-5;
      assert(std::abs((grid_pedal::WarmIntegral(x + h) - grid_pedal::WarmIntegral(x - h)) / (2. * h) - grid_pedal::Warm(x)) < 1.e-8);
      assert(std::abs((grid_pedal::Warm(x + h) - grid_pedal::Warm(x - h)) / (2. * h) - grid_pedal::WarmSlope(x)) < 1.e-6);
    }
    assert(worst < .013);
    assert(grid_pedal::WarmIntegral(0.) == 0. && grid_pedal::WarmSlope(0.) == 1.);
    assert(std::abs(grid_pedal::Warm(1.e6) - 1.) < 1.e-6 && std::abs(grid_pedal::Warm(-1.e6) + 1.) < 1.e-6);
  }

  // Level match changes the amplitude of the nonlinear path without changing its shape.
  // At zero Mix it leaves the exact dry stream, including when a voice is loud.
  {
    UtilityControls c;
    c.pedal[0] = static_cast<int>(effect_modes::PedalStyle::SustainFuzz);
    c.pedal[1] = 18.;
    c.pedal[6] = 0.;
    const auto unmatched = pedal_test::Render(48000., c, false);
    c.pedalLevelMatch = 1.;
    const auto matched = pedal_test::Render(48000., c, true);
    const double gain = grid_pedal::LevelMatchGain(static_cast<int>(c.pedal[0]), c.pedal[1]);
    assert(gain < .25);
    assert(unmatched != matched);
    for (size_t i = 0; i < unmatched.size(); ++i)
      assert(std::abs(matched[i] - unmatched[i] * gain) < 1.e-10);

    c.pedal[7] = 0.;
    const auto dry = pedal_test::Render(48000., c, false);
    c.pedalLevelMatch = 0.;
    assert(dry == pedal_test::Render(48000., c, true));
  }

  for (double rate : {44100., 48000., 96000., 192000.})
  {
    std::array<std::vector<double>, effect_modes::pedalCount> voices;
    for (int style = 0; style < effect_modes::pedalCount; ++style)
    {
      UtilityControls c;
      c.pedal[0] = style;
      c.pedal[6] = 0.;
      voices[style] = pedal_test::Render(rate, c, false);
      for (double x : voices[style])
        assert(std::isfinite(x) && std::abs(x) < 8.);
      for (int other = 0; other < style; ++other)
      {
        double difference = 0.;
        for (int i = 1024; i < voices[style].size(); ++i)
          difference += std::abs(voices[style][i] - voices[other][i]);
        assert(difference > 1.);
      }
      // Each style's character changes its sound in both directions, while
      // the center is the default. Exercise extremes at every supported rate.
      for (double character : {-100., 100.})
      {
        c.pedal[8] = character;
        const auto changed = pedal_test::Render(rate, c, false);
        double difference = 0.;
        for (int i = 0; i < changed.size(); ++i)
        {
          assert(std::isfinite(changed[i]) && std::abs(changed[i]) < 8.);
          if (i >= 1024)
            difference += std::abs(changed[i] - voices[style][i]);
        }
        assert(difference > .1);
      }
      SlotPedalDrive dry;
      dry.Reset(rate);
      c.pedal[7] = 0.;
      std::array<double, 256> x{}, original{};
      for (int i = 0; i < x.size(); ++i)
        x[i] = original[i] = .1 * std::sin(i * .1);
      dry.Process(x.data(), static_cast<int>(x.size()), c);
      for (int i = 0; i < x.size(); ++i)
        assert(x[i] == original[i]); // zero latency: dry passes through unshifted
    }
    const auto large = pedal_test::Render(rate, {}, false, true);
    const auto tiny = pedal_test::Render(rate, {}, true, true);
    UtilityControls matched;
    matched.pedalLevelMatch = 1.;
    assert(pedal_test::Render(rate, matched, false, true) == pedal_test::Render(rate, matched, true, true));
    for (int i = 0; i < large.size(); ++i)
      assert(std::isfinite(tiny[i]) && std::abs(large[i] - tiny[i]) < 1.e-12);
    UtilityControls noSplit;
    noSplit.pedal[4] = 50.;
    const auto lowSplit = pedal_test::Render(rate, noSplit, false);
    noSplit.pedal[4] = 500.;
    assert(lowSplit == pedal_test::Render(rate, noSplit, false)); // Low keep zero disables local splitting.
  }
  // Strong drive at low B: Low keep retains a near-unity clean fundamental.
  constexpr int lowCount = 16384, lowBin = 11;
  std::array<double, 2> amplitude{};
  for (int keep = 0; keep < 2; ++keep)
  {
    SlotPedalDrive drive;
    drive.Reset(48000.);
    UtilityControls c;
    c.pedal = {0., 24., 200., 0., 500., keep ? 100. : 0., 0., 100.};
    std::vector<double> audio(2 * lowCount);
    for (int i = 0; i < audio.size(); ++i)
      audio[i] = .1 * std::sin(2. * grid_fx::pi * lowBin * i / lowCount);
    drive.Process(audio.data(), static_cast<int>(audio.size()), c);
    amplitude[keep] = pedal_test::Harmonic(audio, lowCount, lowCount, lowBin);
  }
  assert(amplitude[1] > .08 && amplitude[1] < .14);
  assert(std::abs(amplitude[1] - .1) < std::abs(amplitude[0] - .1) * .25);

  for (int style = 0; style < effect_modes::pedalCount; ++style)
  {
    SlotPedalDrive drive;
    drive.Reset(48000.);
    UtilityControls c;
    c.pedal[0] = style;
    c.pedal[1] = 36.;
    c.pedal[6] = 0.;
    std::vector<double> dc(48000, .5);
    drive.Process(dc.data(), static_cast<int>(dc.size()), c);
    assert(std::abs(dc.back()) < 1.e-8);
    drive.Reset(48000.);
    dc.assign(1024, 0.);
    drive.Process(dc.data(), static_cast<int>(dc.size()), c);
    for (double x : dc)
      assert(std::abs(x) < 1.e-15);
  }
  // Positive Vintage Fuzz Bias intentionally gates quiet decays; the centered
  // voice retains them. This is independent of the module's outer Mix.
  std::array<double, 2> quietEnergy{};
  for (int pinched = 0; pinched < 2; ++pinched)
  {
    SlotPedalDrive drive;
    drive.Reset(48000.);
    UtilityControls c;
    c.pedal[0] = static_cast<int>(effect_modes::PedalStyle::VintageFuzz);
    c.pedal[1] = 18.;
    c.pedal[6] = 0.;
    c.pedal[8] = pinched ? 100. : 0.;
    std::array<double, 4096> quiet{};
    for (int i = 0; i < quiet.size(); ++i)
      quiet[i] = .001 * std::sin(.07 * i);
    drive.Process(quiet.data(), static_cast<int>(quiet.size()), c);
    for (double value : quiet)
      quietEnergy[pinched] += value * value;
  }
  assert(quietEnergy[0] > .001 && quietEnergy[1] < quietEnergy[0] * .001);

  // A steady tone through one style: the settled second half and the bin of its fundamental.
  constexpr int toneCount = 16384, toneBin = 76; // 223 Hz at 48 kHz
  const auto tone = [&](effect_modes::PedalStyle style, double driveDb, double character, double level) {
    SlotPedalDrive drive;
    drive.Reset(48000.);
    UtilityControls c;
    c.pedal[0] = static_cast<int>(style);
    c.pedal[1] = driveDb;
    c.pedal[6] = 0.;
    c.pedal[8] = character;
    std::vector<double> audio(2 * toneCount);
    for (int i = 0; i < audio.size(); ++i)
      audio[i] = level * std::sin(2. * grid_fx::pi * toneBin * i / toneCount);
    drive.Process(audio.data(), static_cast<int>(audio.size()), c);
    return std::vector<double>(audio.begin() + toneCount, audio.end());
  };
  const auto peak = [](const std::vector<double>& x) {
    double value = 0.;
    for (double v : x) value = std::max(value, std::abs(v));
    return value;
  };
  // Gated Fuzz is a full fuzz on a loud note and silent, not amplified, below its
  // threshold. More Drive or a lower Gate lets the same quiet note through.
  using effect_modes::PedalStyle;
  assert(pedal_test::Harmonic(tone(PedalStyle::GatedFuzz, 9., 0., .2), 0, toneCount, toneBin) > .5);
  assert(peak(tone(PedalStyle::GatedFuzz, 9., 0., .003)) < 1.e-9);
  assert(peak(tone(PedalStyle::GatedFuzz, 9., 100., .03)) < 1.e-9);
  assert(peak(tone(PedalStyle::GatedFuzz, 9., 0., .06)) > .3);
  assert(peak(tone(PedalStyle::GatedFuzz, 36., -100., .003)) > .3);
  // Moving Gate reshapes the averaged curve. Its output is the mean of a curve bounded
  // by one, so it stays bounded while the control moves, including where the input
  // barely changes between samples (a waveform peak).
  {
    grid_pedal::Averaged stage;
    const auto starved = [&](double x, double open) {
      constexpr double steep = 24.;
      return stage.Tick(x, open,
        [=](double v) { return v > open ? grid_pedal::Soft(steep * (v - open)) : 0.; },
        [=](double v) { return v > open ? grid_pedal::SoftIntegral(steep * (v - open)) / steep : 0.; });
    };
    starved(.8, .3);
    assert(std::abs(starved(.80002, .301)) <= 1.);
    // BiasedStage must invalidate its ADAA antiderivative when Character moves the bias,
    // so silence stays exactly silent instead of emitting a DC step across the bias jump.
    {
      grid_pedal::Averaged stage;
      grid_pedal::BiasedStage low(.03), high(.53);
      assert(std::abs(low.Tick(stage, 0.)) < 1.e-12);
      assert(std::abs(high.Tick(stage, 0.)) < 1.e-12);
      grid_pedal::Averaged followStage;
      grid_pedal::BiasedStage followLow(.03, .03), followHigh(.53, .53);
      double lift = 0.;
      assert(std::abs(followLow.Tick(followStage, 0., lift, .99)) < 1.e-12);
      assert(std::abs(followHigh.Tick(followStage, 0., lift, .99)) < 1.e-12);
      for (auto style : {PedalStyle::CascadedPreamp, PedalStyle::TransparentOD, PedalStyle::VintageFuzz, PedalStyle::BenderFuzz})
      {
        SlotPedalDrive drive;
        drive.Reset(48000.);
        UtilityControls c;
        c.pedal = {double(static_cast<int>(style)), 18., 12000., 0., 180., 0., 0., 100., -100.};
        std::array<double, 64> silence{};
        drive.Process(silence.data(), 64, c);
        c.pedal[8] = 100.;
        double maxSilence = 0.;
        for (int block = 0; block < 40; ++block)
        {
          silence.fill(0.);
          drive.Process(silence.data(), 64, c);
          for (double s : silence) maxSilence = std::max(maxSilence, std::abs(s));
        }
        assert(maxSilence < 1.e-12);
      }
    }
    for (double hz : {82., 220., 440.})
      for (double level : {.03, .2})
      {
        SlotPedalDrive drive;
        drive.Reset(48000.);
        UtilityControls c;
        c.pedal = {double(static_cast<int>(PedalStyle::GatedFuzz)), 9., 12000., 0., 180., 0., 0., 100., -100.};
        std::vector<double> audio(48000);
        for (int i = 0; i < audio.size(); ++i)
          audio[i] = level * std::sin(2. * grid_fx::pi * hz * i / 48000.);
        double worst = 0.;
        for (int position = 0; position < audio.size(); position += 64)
        {
          // Sweep Gate up, down and up again after the voice has settled.
          if (position >= 12032) c.pedal[8] = (position / 9600) % 2 ? 100. : -100.;
          drive.Process(audio.data() + position, 64, c);
          for (int i = position; i < position + 64; ++i) worst = std::max(worst, std::abs(audio[i]));
        }
        assert(worst < 1.2);
      }
  }
  // Sub Fuzz divides a single note: with Sub at maximum the octave below dominates.
  {
    const auto sub = tone(PedalStyle::SubFuzz, 12., 100., .1);
    const double octaveDown = pedal_test::Harmonic(sub, 0, toneCount, toneBin / 2);
    assert(octaveDown > .5 && octaveDown > 10. * pedal_test::Harmonic(sub, 0, toneCount, toneBin));
    // With Sub at minimum the played pitch stays in front.
    const auto fuzz = tone(PedalStyle::SubFuzz, 12., -100., .1);
    assert(pedal_test::Harmonic(fuzz, 0, toneCount, toneBin) > 2. * pedal_test::Harmonic(fuzz, 0, toneCount, toneBin / 2));
  }
  // Treble Drive and Vintage Fuzz keep their even harmonics on a loud note: the bias
  // follows the overdrive, so the clipped wave does not settle into a symmetric square
  // (fixed bias: -44 and -56 dB here). Vintage Fuzz's lowest Bias stays near symmetric.
  {
    const auto second = [&](PedalStyle style, double character) {
      const auto loud = tone(style, 36., character, .5);
      return 20. * std::log10(pedal_test::Harmonic(loud, 0, toneCount, 2 * toneBin) / pedal_test::Harmonic(loud, 0, toneCount, toneBin));
    };
    assert(second(PedalStyle::TrebleDrive, 0.) > -30. && second(PedalStyle::VintageFuzz, 0.) > -30.);
    assert(second(PedalStyle::VintageFuzz, -100.) < second(PedalStyle::VintageFuzz, 0.) - 10.);
  }
  // Every voice antialiases its clipping: a hard-driven 5 kHz tone leaves little
  // energy away from its harmonics (Vintage Fuzz measured -31 dB before its stages
  // were averaged, -59 dB after). Octave and Sub Fuzz are excluded: an octave above
  // 5 kHz and a divided pitch are not harmonics of the input.
  {
    constexpr int highBin = 1707; // 5001 Hz, odd and coprime with the window
    const auto folded = [&](PedalStyle style) {
      SlotPedalDrive drive;
      drive.Reset(48000.);
      UtilityControls c;
      c.pedal = {double(static_cast<int>(style)), 36., 12000., 0., 180., 0., 0., 100., 0.};
      std::vector<double> audio(2 * toneCount);
      for (int i = 0; i < audio.size(); ++i)
        audio[i] = .2 * std::sin(2. * grid_fx::pi * highBin * i / toneCount);
      drive.Process(audio.data(), static_cast<int>(audio.size()), c);
      // Harmonics below Nyquist are legitimate; everything else folded.
      double harmonic = 0., other = 0.;
      for (int bin = 1; bin < toneCount / 2; ++bin)
      {
        const double a = pedal_test::Harmonic(audio, toneCount, toneCount, bin);
        (bin % highBin == 0 ? harmonic : other) += a * a;
      }
      return 10. * std::log10(other / harmonic);
    };
    for (int style = 0; style < effect_modes::pedalCount; ++style)
    {
      const auto voice = static_cast<PedalStyle>(style);
      // Rodent has its own slew-clip checks; Gated Fuzz's steep dead zone folds more.
      if (voice == PedalStyle::Rodent || voice == PedalStyle::OctaveFuzz || voice == PedalStyle::SubFuzz) continue;
      assert(folded(voice) < (voice == PedalStyle::GatedFuzz ? -36. : -44.));
    }
  }

  // Dry drive in B must reconstruct the input with the clean low A lane,
  // including when bypassed, without shifting either path.
  for (double rate : {44100., 48000., 96000.})
    for (bool enabled : {true, false})
    {
      FixedNAMGrid grid;
      SlotConfig config;
      config.effect = SlotEffect::PedalDrive;
      grid.stages[8].Publish(PrepareSlot(config, rate, 512).dsp);
      grid.ResetStopped(rate, 512);
      assert(grid.stages[8].Latency() == SlotPedalDrive::latency);
      std::array<FixedNAMGrid::Controls, 16> controls{};
      controls[8].enabled = enabled;
      controls[8].utility.pedal[6] = controls[8].utility.pedal[7] = 0.;
      grid_performance::Routing routing;
      routing.crossover = true;
      routing.frequency = 180.;
      std::array<double, 512> block{};
      std::vector<double> source(4096);
      for (int i = 0; i < source.size(); ++i)
        source[i] = .1 * std::sin(i * .03) + .05 * std::cos(i * .17);
      for (int offset = 0; offset < source.size(); offset += 512)
      {
        std::copy_n(source.data() + offset, 512, block.data());
        grid.Process(block.data(), 512, controls, .5, nullptr, routing);
        for (int i = 0; i < 512; ++i)
        {
          const int previous = offset + i - SlotPedalDrive::latency;
          assert(std::abs(block[i] - (previous < 0 ? 0. : source[previous])) < 1.e-12);
        }
      }
    }
  std::cout << "Pedal Drive: fourteen voices and centered character, alias reduction, low retention, blocks, allocation, "
               "dry/bypass and split "
               "alignment passed\n";
}
