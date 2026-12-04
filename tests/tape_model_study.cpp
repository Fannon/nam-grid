#include "MagneticTapePrototype.h"
#include "SpectralAnalysis.h"
#include <fstream>
#include <iomanip>
#include <iostream>

namespace
{
constexpr int analysisFrames = 8192;
constexpr double referencePeak = .1780389391375445; // -18 dBFS RMS sine.

struct Tone
{
  std::vector<double> samples;
  int bin;
};

Tone MakeTone(double rate, double frequency, double amplitude)
{
  const int bin = static_cast<int>(std::round(analysisFrames * frequency / rate)) | 1;
  const int frames = (static_cast<int>(std::ceil(.5 * rate / analysisFrames)) + 1) * analysisFrames;
  Tone result{std::vector<double>(frames), bin};
  for (int i = 0; i < frames; ++i)
    result.samples[i] = amplitude * std::sin(2. * spectral_test::pi * bin * i / analysisFrames);
  return result;
}

double Amplitude(const Tone& tone)
{
  return spectral_test::ToneAmplitude(std::span<const double>(tone.samples).last(analysisFrames), tone.bin);
}

double FoldedDB(const Tone& tone)
{
  return spectral_test::Measure(std::span<const double>(tone.samples).last(analysisFrames), tone.bin).FoldedDB();
}

void RenderAirwindows(std::vector<double>& audio, double rate, double db)
{
  SlotTape tape;
  tape.Reset(rate);
  UtilityControls c;
  c.tape = {db, 25., 100., 0.};
  for (size_t i = 0; i < audio.size(); i += 64)
    tape.Process(audio.data() + i, static_cast<int>(std::min<size_t>(64, audio.size() - i)), c);
}

void RenderCore(std::vector<double>& audio, double rate, double drive, const tape_study::Profile& profile)
{
  constexpr int factor = 4;
  grid_oversampling::FIR<factor, 32> filter;
  filter.Reset();
  tape_study::RecordPlayback tape;
  tape.Reset(factor * rate, drive, profile);
  for (double& value : audio)
    value = filter.Tick(value, [&](double x) { return tape.Tick(x); });
}

double RMS(std::span<const double> audio)
{
  double energy = 0.;
  for (double value : audio) energy += value * value;
  return std::sqrt(energy / audio.size());
}

std::vector<double> CalibrationReference(double rate)
{
  // A fixed guitar-shaped signal, shared by every take. Staggered low notes
  // with decaying harmonics give the reference attacks and quieter intervals.
  constexpr std::array<double, 4> notes{82.407, 123.471, 164.814, 246.942};
  std::vector<double> reference(static_cast<size_t>(.9 * rate), 0.);
  for (size_t sample = 0; sample < reference.size(); ++sample)
    for (size_t note = 0; note < notes.size(); ++note)
    {
      const double age = sample / rate - .02 - .019 * note;
      if (age < 0.) continue;
      const double attack = std::min(1., age / .001);
      for (int harmonic = 1; harmonic <= 6; ++harmonic)
      {
        const double phase = 2. * spectral_test::pi * notes[note] * harmonic * age + .7 * note;
        reference[sample] += attack * std::sin(phase) * std::exp(-(1.8 + .5 * harmonic) * age) / harmonic;
      }
    }
  const double normalize = .2 / RMS(reference);
  for (double& value : reference) value *= normalize;
  return reference;
}

double CalibrationGain(double rate, double drive, const tape_study::Profile& profile,
                       const std::vector<double>& reference)
{
  // One fixed trim per profile and drive. The guitar under audition never
  // feeds the gain calibration, and the trim never follows its envelope.
  auto calibration = reference;
  RenderCore(calibration, rate, drive, profile);
  const double measured = RMS(calibration);
  if (!std::isfinite(measured) || measured < .001)
    throw std::runtime_error("Tape gain calibration failed");
  return RMS(reference) / measured;
}

void RenderTape(std::vector<double>& audio, double rate, double drive, double gain, const tape_study::Profile& profile)
{
  RenderCore(audio, rate, drive, profile);
  tape_study::PlaybackTransport transport;
  transport.Reset(rate, profile.transport);
  for (double& value : audio)
    value = transport.Tick(value * gain);
}

void RenderLoFiDrive(std::vector<double>& audio, double rate, double db, bool magnetic)
{
  grid_oversampling::FIR<4> filter;
  filter.Reset();
  tape_study::Magnetics tape;
  tape.Reset(4. * rate, .7);
  const double drive = std::pow(10., db / 20.);
  const double makeup = 1. / std::sqrt(drive);
  for (double& value : audio)
    value = filter.Tick(value, [&](double x) {
      if (magnetic)
        return tape.Tick(x * drive) * makeup;
      constexpr double spiralPeak = 1.0796115888910367;
      return AirwindowsTape::Spiral(std::clamp(x * drive, -spiralPeak, spiralPeak)) * makeup;
    });
}

void Check(bool condition, const char* message)
{
  if (!condition)
    throw std::runtime_error(message);
}

void MeasureProfiles()
{
  // Evaluate the record/playback core in isolation. Wow, hiss and dropouts
  // are intentionally inharmonic and would contaminate a foldback measurement.
  constexpr double drive = 3.9810717055349722; // +12 dB
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    const auto guitarReference = CalibrationReference(rate);
    auto air = MakeTone(rate, 10000., .8);
    RenderAirwindows(air.samples, rate, 12.);
    std::cout << rate << " Hz Airwindows Tape hot 10 kHz folded " << FoldedDB(air) << " dBc\n";
    double firstTreble = 0., firstRange = 0.;
    for (size_t i = 0; i < tape_study::profiles.size(); ++i)
    {
      const auto& profile = tape_study::profiles[i];
      const double gain = CalibrationGain(rate, drive, profile, guitarReference);
      auto reference = MakeTone(rate, 1000., referencePeak);
      auto loud = MakeTone(rate, 1000., referencePeak * drive);
      auto quiet = MakeTone(rate, 1000., .02);
      auto high = MakeTone(rate, 8000., .02);
      auto hot = MakeTone(rate, 10000., .8);
      for (auto* tone : {&reference, &loud, &quiet, &high, &hot})
        RenderCore(tone->samples, rate, drive, profile);
      auto voiceCheck = guitarReference;
      auto clean = profile;
      clean.transport = {};
      RenderTape(voiceCheck, rate, drive, gain, clean);
      Check(std::abs(spectral_test::DB(RMS(voiceCheck) / RMS(guitarReference))) < .01,
            "The recorded reference missed its calibrated level");
      const double treble = spectral_test::DB(Amplitude(high) / Amplitude(quiet));
      const double range = spectral_test::DB(Amplitude(loud) / Amplitude(reference));
      const double folded = FoldedDB(hot);
      if (i == 0 && rate <= 48000.)
        Check(folded < -53., "Worn Cassette core has excessive foldback on the driven stress tone");
      if (i == 0) { firstTreble = treble; firstRange = range; }
      if (i + 1 == tape_study::profiles.size())
      {
        Check(treble > firstTreble + 4., "Studio Reel should retain more high end than Worn Cassette");
        Check(range > firstRange + 2., "Studio Reel should keep more peak headroom than Worn Cassette");
      }
      std::cout << rate << " Hz " << profile.name << " trim " << spectral_test::DB(gain)
                << " dB, low-level 8 kHz/1 kHz " << treble << " dB, 12 dB hotter input yields "
                << range << " dB output rise, hot 10 kHz folded " << folded << " dBc\n";
    }
  }

  tape_study::Magnetics ascending, descending;
  ascending.Reset(192000., 1.);
  descending.Reset(192000., 1.);
  for (int i = 0; i <= 1024; ++i)
  {
    ascending.Tick(-.8 + .8 * i / 1024.);
    descending.Tick(.8 - .8 * i / 1024.);
  }
  const double up = ascending.Tick(0.), down = descending.Tick(0.);
  Check(up < -.01 && down > .01 && std::abs(up + down) < 1.e-12,
        "Tape model did not retain symmetric magnetic memory");
  std::cout << "Same input after opposite sweeps: " << up << " and " << down << '\n';

  tape_study::PlaybackTransport worn, again, studio;
  worn.Reset(48000., tape_study::profiles.front().transport);
  again.Reset(48000., tape_study::profiles.front().transport);
  studio.Reset(48000., tape_study::profiles.back().transport);
  double minimum = 1., hissPower = 0.;
  constexpr int frames = 48000 * 4;
  for (int i = 0; i < frames; ++i)
  {
    const double input = i < 96000 ? 0. : .2;
    const double sample = worn.Tick(input);
    Check(sample == again.Tick(input), "The cassette transport did not reset deterministically");
    Check(studio.Tick(input) == input, "The studio transport altered the reference");
    if (i < 96000) hissPower += sample * sample;
    if (i > 100800) minimum = std::min(minimum, sample);
  }
  const double hiss = std::sqrt(hissPower / 96000.);
  Check(hiss > .001 && hiss < .02 && minimum < .12, "Worn Cassette needs audible hiss and dropouts");
  std::cout << "Worn transport: hiss " << spectral_test::DB(hiss)
            << " dBFS RMS, dropout minimum " << spectral_test::DB(minimum / .2) << " dB\n";
}

void WriteMatch(const std::string& path, const std::vector<double>& audio, double targetRms)
{
  double energy = 0., peak = 0.;
  for (double value : audio)
  {
    energy += value * value;
    peak = std::max(peak, std::abs(value));
  }
  Check(energy > 0. && std::isfinite(energy), "Invalid render");
  const double rms = std::sqrt(energy / audio.size());
  const double gain = targetRms / rms;
  std::cout << path << " raw RMS " << spectral_test::DB(rms) << " dBFS, matched by "
            << spectral_test::DB(gain) << " dB, peak " << spectral_test::DB(peak * gain) << " dBFS\n";
  std::ofstream out(path + ".f32", std::ios::binary);
  for (double value : audio)
  {
    const auto sample = static_cast<float>(gain * value);
    out.write(reinterpret_cast<const char*>(&sample), sizeof(sample));
  }
  Check(static_cast<bool>(out), "Unable to write audition");
}

void Audition(const char* inputPath, const std::string& outputPrefix)
{
  std::ifstream input(inputPath, std::ios::binary);
  Check(static_cast<bool>(input), "Unable to open the guitar input");
  std::vector<double> source;
  float sample = 0.f;
  while (input.read(reinterpret_cast<char*>(&sample), sizeof(sample)))
    source.push_back(sample);
  Check(!source.empty() && input.eof() && input.gcount() == 0, "Invalid mono float32 input");
  double energy = 0., peak = 0.;
  for (double value : source)
  {
    energy += value * value;
    peak = std::max(peak, std::abs(value));
  }
  Check(energy > 0. && std::isfinite(energy), "Input must contain finite, non-silent audio");
  const double sourceGain = std::min(.2 / std::sqrt(energy / source.size()), .9 / peak);
  for (double& value : source) value *= sourceGain;
  std::cout << "Input RMS " << spectral_test::DB(std::sqrt(energy / source.size()) * sourceGain) << " dBFS\n";

  const auto audition = [&](const std::string& name, const auto& render) {
    auto audio = source;
    render(audio);
    WriteMatch(outputPrefix + name, audio, .1);
  };
  audition("dry", [](auto&) {});
  const auto guitarReference = CalibrationReference(48000.);
  for (int db : {6, 12})
  {
    const std::string suffix = "-" + std::to_string(db) + "dB";
    audition("airwindows-tape" + suffix, [&](auto& audio) { RenderAirwindows(audio, 48000., db); });
    const double drive = std::pow(10., db / 20.);
    for (const auto& profile : tape_study::profiles)
    {
      const double gain = CalibrationGain(48000., drive, profile, guitarReference);
      audition(std::string(profile.name) + suffix, [&](auto& audio) {
        RenderTape(audio, 48000., drive, gain, profile);
      });
    }
    audition("lofi-spiral" + suffix, [&](auto& audio) { RenderLoFiDrive(audio, 48000., db, false); });
    audition("lofi-magnetic" + suffix, [&](auto& audio) { RenderLoFiDrive(audio, 48000., db, true); });
  }
}
} // namespace

int main(int argc, char** argv)
try
{
  std::cout << std::fixed << std::setprecision(2);
  if (argc == 2 && std::string_view(argv[1]) == "--self-test")
  {
    MeasureProfiles();
    return 0;
  }
  if (argc == 3)
  {
    Audition(argv[1], argv[2]);
    return 0;
  }
  std::cerr << "Usage: nam-tape-study guitar-48k-mono.f32 output-prefix\n"
            << "       nam-tape-study --self-test\n";
  return 2;
}
catch (const std::exception& e)
{
  std::cerr << e.what() << '\n';
  return 1;
}
