#include "MagneticTapePrototype.h"
#include "SlotTimeEffects.h"
#include "SpectralAnalysis.h"
#include <chrono>
#include <fstream>
#include <iostream>
#include <string_view>

enum class Engine { Airwindows, TapePrototype, Spiral, LoFiPrototype };
constexpr std::array engines{Engine::Airwindows, Engine::TapePrototype, Engine::Spiral, Engine::LoFiPrototype};
constexpr std::array<std::string_view, 4> names{"airwindows-tape", "magnetic-tape", "lofi-spiral", "lofi-magnetic"};

static std::vector<double> Render(std::vector<double> audio, double rate, double db, Engine engine)
{
  const double drive = std::pow(10., db / 20.);
  if (engine == Engine::Airwindows)
  {
    SlotTape tape;
    tape.Reset(rate);
    UtilityControls c;
    c.tape = {db, 25., 100., 0.};
    for (size_t i = 0; i < audio.size(); i += 64)
      tape.Process(audio.data() + i, static_cast<int>(std::min<size_t>(64, audio.size() - i)), c);
  }
  else if (engine == Engine::TapePrototype)
  {
    grid_oversampling::FIR<4, 32> fir;
    fir.Reset();
    tape_study::RecordPlayback tape;
    tape.Reset(4. * rate);
    for (double& value : audio)
      value = fir.Tick(value, [&](double x) { return tape.Tick(x, drive, .25); });
  }
  else
  {
    grid_oversampling::FIR<4> fir;
    fir.Reset();
    tape_study::Magnetics magnetics;
    magnetics.Reset(4. * rate, .7);
    const double makeup = 1. / std::sqrt(drive);
    for (double& value : audio)
      value = fir.Tick(value, [&](double x) {
        if (engine == Engine::Spiral)
          return AirwindowsTape::Spiral(std::clamp(x * drive, -1.0796115888910367, 1.0796115888910367)) * makeup;
        return magnetics.Tick(x * drive) * makeup;
      });
  }
  return audio;
}

int main(int argc, char** argv)
{
  if (argc != 3)
  {
    std::cerr << "Usage: nam-tape-study guitar-48k-mono.f32 output-prefix\n";
    return 2;
  }
  std::ifstream input(argv[1], std::ios::binary);
  std::vector<double> source;
  float sample = 0.f;
  while (input.read(reinterpret_cast<char*>(&sample), sizeof(sample))) source.push_back(sample);
  if (source.empty() || !input.eof()) return 2;
  double squared = 0., peak = 0.;
  for (const double x : source) { squared += x * x; peak = std::max(peak, std::abs(x)); }
  if (!(squared > 0.) || !std::isfinite(squared)) return 2;
  const double sourceGain = std::min(.2 / std::sqrt(squared / source.size()), .9 / peak);
  for (double& x : source) x *= sourceGain;
  std::cout << "Input RMS " << spectral_test::DB(std::sqrt(squared / source.size()) * sourceGain) << " dBFS\n";
  const auto write = [&](const std::string& tag, const std::vector<double>& audio) {
    double power = 0., maximum = 0.;
    for (const double x : audio) { power += x * x; maximum = std::max(maximum, std::abs(x)); }
    if (!(power > 0.) || !std::isfinite(power)) throw std::runtime_error("Invalid render");
    const double gain = .1 / std::sqrt(power / audio.size());
    std::cout << tag << " match " << spectral_test::DB(gain) << " dB, peak " << spectral_test::DB(maximum * gain) << " dBFS\n";
    std::ofstream out(std::string(argv[2]) + tag + ".f32", std::ios::binary);
    for (const double x : audio)
    {
      const auto y = static_cast<float>(gain * x);
      out.write(reinterpret_cast<const char*>(&y), sizeof(y));
    }
    if (!out) throw std::runtime_error("Unable to write audition");
  };
  write("dry", source);
  for (int engine = 0; engine < static_cast<int>(engines.size()); ++engine)
  {
    for (const int drive : {6, 12})
      write(std::string(names[engine]) + "-" + std::to_string(drive) + "dB",
            Render(source, 48000., drive, engines[engine]));

    for (const double rate : {48000., 96000.})
      for (const int frequency : {1500, 10000})
      {
        constexpr int count = 8192;
        const int bin = static_cast<int>(std::round(frequency * count / rate)) | 1;
        std::vector<double> tone(count * 10);
        for (size_t i = 0; i < tone.size(); ++i)
          tone[i] = .8 * std::sin(2. * spectral_test::pi * bin * i / count);
        const auto start = std::chrono::steady_clock::now();
        const auto out = Render(std::move(tone), rate, 12., engines[engine]);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        const auto m = spectral_test::Measure(std::span<const double>(out).last(count), bin);
        std::cout << names[engine] << ' ' << rate << " Hz " << frequency << " Hz: folded "
                  << m.FoldedDB() << " dBc, CPU " << 100. * seconds * rate / out.size() << "%\n";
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
  if (!(up < -.01 && down > .01) || std::abs(up + down) > 1.e-12)
    throw std::runtime_error("Tape model did not retain symmetric magnetic memory");
  std::cout << "Same input after opposite sweeps: " << up << " and " << down << '\n';
}
