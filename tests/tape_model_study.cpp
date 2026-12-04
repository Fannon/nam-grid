#include "MagneticTapePrototype.h"
#include "SpectralAnalysis.h"
#include <array>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <string_view>

namespace
{
constexpr int analysisFrames = 8192;
constexpr double auditionRate = 48000.;
using Audio = std::array<std::vector<double>, 2>;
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

double CalibrationGain(double rate, double drive, const tape_study::Profile& profile)
{
  // Use one nominal level for any source. A fixed trim at a coherent tone
  // near 1 kHz leaves the actual take's level and dynamics out of calibration.
  auto calibration = MakeTone(rate, 1000., referencePeak);
  RenderCore(calibration.samples, rate, drive, profile);
  const double measured = Amplitude(calibration);
  if (!std::isfinite(measured) || measured < .001)
    throw std::runtime_error("Tape gain calibration failed");
  return referencePeak / measured;
}

void RenderTape(std::vector<double>& audio, double rate, double drive, double gain,
                const tape_study::Profile& profile, int channel)
{
  RenderCore(audio, rate, drive, profile);
  tape_study::PlaybackTransport transport;
  transport.Reset(rate, profile.transport, channel);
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
    auto air = MakeTone(rate, 10000., .8);
    RenderAirwindows(air.samples, rate, 12.);
    std::cout << rate << " Hz Airwindows Tape hot 10 kHz folded " << FoldedDB(air) << " dBc\n";
    double firstTreble = 0., firstRange = 0.;
    for (size_t i = 0; i < tape_study::profiles.size(); ++i)
    {
      const auto& profile = tape_study::profiles[i];
      const double gain = CalibrationGain(rate, drive, profile);
      auto reference = MakeTone(rate, 1000., referencePeak);
      auto loud = MakeTone(rate, 1000., referencePeak * drive);
      auto quiet = MakeTone(rate, 1000., .02);
      auto high = MakeTone(rate, 8000., .02);
      auto hot = MakeTone(rate, 10000., .8);
      for (auto* tone : {&reference, &loud, &quiet, &high, &hot})
        RenderCore(tone->samples, rate, drive, profile);
      auto voiceCheck = MakeTone(rate, 1000., referencePeak);
      auto clean = profile;
      clean.transport = {};
      RenderTape(voiceCheck.samples, rate, drive, gain, clean, 0);
      Check(std::abs(spectral_test::DB(Amplitude(voiceCheck) / referencePeak)) < .01,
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

struct Levels
{
  double rms;
  double peak;
};

Levels MeasureLevels(const Audio& audio)
{
  double energy = 0., peak = 0.;
  size_t count = 0;
  for (const auto& channel : audio)
  {
    for (double value : channel)
    {
      energy += value * value;
      peak = std::max(peak, std::abs(value));
    }
    count += channel.size();
  }
  Check(count > 0 && std::isfinite(energy), "Expected finite audio samples");
  return {std::sqrt(energy / count), peak};
}

int Channels(const Audio& audio)
{
  return audio[1].empty() ? 1 : 2;
}

void MeasureStereo()
{
  constexpr double rate = auditionRate;
  constexpr double drive = 3.9810717055349722;
  const auto& worn = tape_study::profiles.front();
  auto linked = worn;
  linked.transport.hiss = 0.;
  const double gain = CalibrationGain(rate, drive, linked);
  const int frames = static_cast<int>(2. * rate);
  Audio stereo{std::vector<double>(frames), std::vector<double>(frames)};
  for (int i = 0; i < frames; ++i)
  {
    const double t = i / rate;
    const double signal = .34 * std::sin(2. * spectral_test::pi * 32.7 * t)
                        + .16 * std::sin(2. * spectral_test::pi * 347. * t);
    stereo[0][i] = signal;
    stereo[1][i] = -signal;
  }
  for (int channel = 0; channel < 2; ++channel)
    RenderTape(stereo[channel], rate, drive, gain, linked, channel);
  for (int i = 0; i < frames; ++i)
    Check(std::abs(stereo[0][i] + stereo[1][i]) < 1.e-12, "Cassette motion or dropouts displaced the stereo image");
  Check(MeasureLevels(stereo).rms > .03, "Stereo bass probe lost its signal");

  std::vector<double> silence(frames, 0.);
  auto leftHiss = silence, rightHiss = silence;
  RenderTape(leftHiss, rate, drive, gain, worn, 0);
  RenderTape(rightHiss, rate, drive, gain, worn, 1);
  Check(leftHiss != rightHiss, "Cassette hiss must be independent in each channel");
  const auto& studio = tape_study::profiles.back();
  const double studioGain = CalibrationGain(rate, drive, studio);
  RenderTape(silence, rate, drive, studioGain, studio, 1);
  Check(std::all_of(silence.begin(), silence.end(), [](double sample) { return sample == 0.; }),
        "Studio Reel wrote to a silent channel");
  std::cout << "Stereo sub-bass, linked motion and dropouts, independent hiss and silent-channel checks passed\n";
}

void WriteAudio(const std::string& path, const Audio& audio, bool match)
{
  const auto levels = MeasureLevels(audio);
  const double gain = match && levels.rms > 0. ? .1 / levels.rms : 1.;
  std::cout << path << " raw RMS " << spectral_test::DB(levels.rms) << " dBFS, output gain "
            << spectral_test::DB(gain) << " dB, sample peak " << spectral_test::DB(levels.peak * gain) << " dBFS\n";
  const int channels = Channels(audio);
  std::ofstream out(path + ".f32", std::ios::binary);
  for (size_t frame = 0; frame < audio[0].size(); ++frame)
    for (int channel = 0; channel < channels; ++channel)
    {
      const auto sample = static_cast<float>(gain * audio[channel][frame]);
      out.write(reinterpret_cast<const char*>(&sample), sizeof(sample));
    }
  Check(static_cast<bool>(out), "Unable to write audition");
}

Audio ReadAudio(const char* inputPath, bool stereo)
{
  std::ifstream input(inputPath, std::ios::binary);
  Check(static_cast<bool>(input), "Unable to open the input audio");
  Audio source;
  const int channels = stereo ? 2 : 1;
  std::array<float, 2> frame{};
  while (input.read(reinterpret_cast<char*>(frame.data()), channels * sizeof(float)))
    for (int channel = 0; channel < channels; ++channel)
      source[channel].push_back(frame[channel]);
  Check(!source[0].empty() && input.eof() && input.gcount() == 0, "Invalid 48 kHz float32 input");
  return source;
}

void Audition(const char* inputPath, const std::string& outputPrefix, bool stereo, bool match)
{
  const auto source = ReadAudio(inputPath, stereo);
  const auto levels = MeasureLevels(source);
  std::cout << "Input RMS " << spectral_test::DB(levels.rms) << " dBFS, peak "
            << spectral_test::DB(levels.peak) << " dBFS\n";

  const auto audition = [&](const std::string& name, const auto& render) {
    auto audio = source;
    for (int channel = 0; channel < Channels(audio); ++channel)
      render(audio[channel], channel);
    WriteAudio(outputPrefix + name, audio, match);
  };
  audition("dry", [](auto&, int) {});
  for (int db : {6, 12})
  {
    const std::string suffix = "-" + std::to_string(db) + "dB";
    audition("airwindows-tape" + suffix, [&](auto& audio, int) { RenderAirwindows(audio, auditionRate, db); });
    const double drive = std::pow(10., db / 20.);
    for (const auto& profile : tape_study::profiles)
    {
      const double gain = CalibrationGain(auditionRate, drive, profile);
      audition(std::string(profile.name) + suffix, [&](auto& audio, int channel) {
        RenderTape(audio, auditionRate, drive, gain, profile, channel);
      });
    }
    audition("lofi-spiral" + suffix, [&](auto& audio, int) { RenderLoFiDrive(audio, auditionRate, db, false); });
    audition("lofi-magnetic" + suffix, [&](auto& audio, int) { RenderLoFiDrive(audio, auditionRate, db, true); });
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
    MeasureStereo();
    return 0;
  }
  bool stereo = false, match = true;
  int i = 1;
  while (i < argc)
  {
    const std::string_view flag(argv[i]);
    if (flag == "--stereo") stereo = true;
    else if (flag == "--raw") match = false;
    else break;
    ++i;
  }
  if (argc - i == 2 && !std::string_view(argv[i]).starts_with("--"))
  {
    Audition(argv[i], argv[i + 1], stereo, match);
    return 0;
  }
  std::cerr << "Usage: nam-tape-study [--stereo] [--raw] input-48k.f32 output-prefix\n"
            << "       nam-tape-study --self-test\n";
  return 2;
}
catch (const std::exception& e)
{
  std::cerr << e.what() << '\n';
  return 1;
}
