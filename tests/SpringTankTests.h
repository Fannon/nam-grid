#pragma once
#include "SlotGuitarEffects.h"

// Spring Tank: Dispersive. Every echo is a chirp (higher bands arrive later), Drip sets its
// strength, the 1 kHz band decays as set, and the wet level matches Classic.
namespace spring_tank_test
{
inline std::vector<double> Band(const std::vector<double>& x, double rate, double hz, double q)
{
  const double w = 2. * grid_fx::pi * hz / rate, alpha = std::sin(w) / (2. * q), a0 = 1. + alpha;
  double x1 = 0., x2 = 0., y1 = 0., y2 = 0.;
  std::vector<double> y(x.size());
  for (size_t i = 0; i < x.size(); ++i)
  {
    const double v = (alpha * x[i] - alpha * x2 + 2. * std::cos(w) * y1 - (1. - alpha) * y2) / a0;
    x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = v;
  }
  return y;
}
// Time of the strongest band-passed response within the first echo, in milliseconds.
inline double Arrival(const std::vector<double>& ir, double rate, double hz)
{
  const auto y = Band(ir, rate, hz, 4.);
  int best = 0; double peak = 0.;
  for (int i = 0; i < static_cast<int>(.12 * rate); ++i)
    if (std::abs(y[i]) > peak) { peak = std::abs(y[i]); best = i; }
  return 1000. * best / rate;
}
inline double DecayT20(const std::vector<double>& ir, double rate)
{
  const auto y = Band(ir, rate, 1000., .7);
  std::vector<double> energy(y.size() + 1);
  for (size_t i = y.size(); i-- > 0;) energy[i] = energy[i + 1] + y[i] * y[i];
  size_t first = 0, last = 0;
  for (size_t i = 0; i < y.size(); ++i)
  {
    if (!first && energy[i] <= energy[0] * std::pow(10., -.5)) first = i;
    if (energy[i] <= energy[0] * std::pow(10., -2.5)) { last = i; break; }
  }
  assert(last > first);
  return 3. * (last - first) / rate;
}
inline UtilityControls Controls(double tank, double decay, double drip)
{
  UtilityControls c; c.spring = {decay, 3., drip, 100., 0.}; c.reverb[2] = 12000.;
  c.extra.springTank = tank; c.extra.springPredelay = 0.;
  return c;
}
inline std::vector<double> Impulse(double rate, double tank, double decay, double drip, double seconds)
{
  SlotSpring spring; spring.Reset(rate);
  const auto c = Controls(tank, decay, drip);
  std::vector<double> l(static_cast<size_t>(rate * seconds)), r(l.size());
  l[0] = r[0] = .5;
  spring.Process(l.data(), r.data(), static_cast<int>(l.size()), c);
  return l;
}
// The first short-loop return lands before the low-frequency chirp delay.
inline double EarlySplashEnergy(double rate, double frequency)
{
  SpringChirp tank;
  tank.Reset(rate);
  tank.Configure(1.8, .6, std::exp(-2. * grid_fx::pi * 5000. / rate));
  const int burst = static_cast<int>(.0025 * rate);
  const int end = static_cast<int>(SpringChirp::kEcho[0] * rate);
  double energy = 0.;
  for (int i = 0; i < end; ++i)
  {
    const double input = i < burst ? .05 * std::sin(2. * grid_fx::pi * frequency * i / rate)
      * (1. - std::cos(2. * grid_fx::pi * i / burst)) : 0.;
    const double wet = tank.Tick({input, 0.})[0];
    energy += wet * wet;
  }
  return energy / rate;
}
} // namespace spring_tank_test

inline void TestSpringTank()
{
  using namespace spring_tank_test;
  // Switching back to a cleared dispersive tank must not feed its old damping history back in.
  {
    SpringChirp tank;
    tank.Reset(48000.);
    tank.Configure(3., .7, .85);
    for (int i = 0; i < 6000; ++i) tank.Tick({.1, .1}, 1.);
    tank.Clear();
    for (int i = 0; i < 6000; ++i)
    {
      const auto wet = tank.Tick({}, 1.);
      assert(wet[0] == 0. && wet[1] == 0.);
    }
  }
  for (double rate : {44100., 48000., 96000.})
  {
    // Drip 100%: 4 kHz arrives well after 1.5 kHz, and 3.5 kHz after 700 Hz (measured 21.5 and 9.3 ms
    // at 48 kHz). Drip 0% turns the stages into plain delays: every band arrives together.
    const auto dripping = Impulse(rate, 1., 1.8, 100., .2), flat = Impulse(rate, 1., 1.8, 0., .2);
    assert(Arrival(dripping, rate, 4000.) - Arrival(dripping, rate, 1500.) > 10.);
    assert(Arrival(dripping, rate, 3500.) - Arrival(dripping, rate, 700.) > 4.);
    for (double hz : {700., 1500., 3500.}) assert(std::abs(Arrival(flat, rate, hz) - Arrival(flat, rate, 300.)) < 1.);
    // The short splash should carry bright pick energy without a separate midrange slap.
    const double splash = EarlySplashEnergy(rate, 8000.);
    assert(splash > 1.e-8);
    assert(EarlySplashEnergy(rate, 1200.) / splash < .025); // At least 16 dB separation.
    // Decay: the 1 kHz band reaches -60 dB at the set time (measured within 10%).
    for (double decay : {.5, 1.8, 4.})
    {
      const double measured = DecayT20(Impulse(rate, 1., decay, 60., 2. * decay + 1.), rate);
      assert(measured > .8 * decay && measured < 1.2 * decay);
    }
    // Wet level of guitar-band playing (noise low-passed at 3 kHz, so every rate gets the same
    // material) matches Classic, so switching keeps loudness.
    std::array<double, 2> rms{};
    for (int tank : {0, 1})
    {
      SlotSpring spring; spring.Reset(rate);
      const auto c = Controls(tank, 1.8, 60.);
      std::vector<double> l(static_cast<size_t>(rate * 4.)), r(l.size());
      uint32_t seed = 1u;
      const double pole = std::exp(-2. * grid_fx::pi * 3000. / rate);
      double s1 = 0., s2 = 0.;
      for (size_t i = 0; i < l.size() / 2; ++i)
      {
        seed = seed * 1664525u + 1013904223u;
        s1 = .2 * (seed * (2. / 4294967295.) - 1.) + pole * (s1 - .2 * (seed * (2. / 4294967295.) - 1.));
        s2 = s1 + pole * (s2 - s1);
        l[i] = r[i] = s2;
      }
      spring.Process(l.data(), r.data(), static_cast<int>(l.size()), c);
      double sum = 0.; for (double v : l) sum += v * v;
      rms[tank] = std::sqrt(sum / l.size());
    }
    assert(std::abs(20. * std::log10(rms[1] / rms[0])) < 1.); // measured -0.04 to +0.03 dB
    // Host blocks do not change the result, and processing never allocates.
    SlotSpring whole, split; whole.Reset(rate); split.Reset(rate);
    const auto c = Controls(1., 1.8, 70.);
    std::vector<double> a(8192), b(8192), ar(8192), br(8192);
    for (int i = 0; i < 8192; ++i) a[i] = b[i] = .2 * std::sin(i * .031), ar[i] = br[i] = .15 * std::sin(i * .017);
    whole.Process(a.data(), ar.data(), 8192, c);
    for (int at = 0, k = 0; at < 8192; ++k)
    {
      const int n = std::min(8192 - at, std::array<int, 5>{1, 37, 64, 255, 512}[k % 5]);
      allocations = deletions = 0; tracking = true;
      split.Process(b.data() + at, br.data() + at, n, c);
      tracking = false; assert(allocations == 0 && deletions == 0);
      at += n;
    }
    assert(a == b && ar == br);
  }
  // Predelay crossing 0 -> 1 sample must interpolate smoothly instead of stepping by 1 sample.
  // Run past the Classic tank's 47.3 ms (~2270-sample) first reflection so the input step reaches wet output.
  {
    constexpr double rate = 48000.;
    SlotSpring a, b; a.Reset(rate); b.Reset(rate);
    auto c = Controls(0., 1.5, 50.); c.extra.springPredelay = 0.;
    const int settle = 4800, check = 4800;
    std::vector<double> la(settle + check), ra(settle + check), lb(settle + check), rb(settle + check);
    for (int i = 0; i < settle + check; ++i)
      la[i] = ra[i] = lb[i] = rb[i] = .25 * std::sin(2. * grid_fx::pi * 1500. * i / rate);
    a.Process(la.data(), ra.data(), settle, c);
    b.Process(lb.data(), rb.data(), settle, c);
    a.Process(la.data() + settle, ra.data() + settle, check, c);
    c.extra.springPredelay = .002; // ~0.096 samples at 48 kHz
    b.Process(lb.data() + settle, rb.data() + settle, check, c);
    double maxDiffStep = 0., maxDiff = 0.;
    for (int i = settle + 1; i < settle + check; ++i)
    {
      maxDiff = std::max(maxDiff, std::abs(lb[i] - la[i]));
      maxDiffStep = std::max(maxDiffStep, std::abs((lb[i] - la[i]) - (lb[i - 1] - la[i - 1])));
    }
    assert(maxDiff > 1.e-4 && maxDiffStep < .002); // Uninterpolated 1-sample snap spiked >0.015 past 47.3 ms.
  }
  // Cross-rate chirp alignment: 48 kHz and 44.1 kHz nested Thiran allpasses agree closely at 2.5 kHz.
  {
    const auto ir44 = Impulse(44100., 1., 1.8, 100., .2);
    const auto ir48 = Impulse(48000., 1., 1.8, 100., .2);
    const double t44 = Arrival(ir44, 44100., 2500.), t48 = Arrival(ir48, 48000., 2500.);
    assert(std::abs(t48 - t44) < 3.);
  }
  // Stereo cross-coupling: exciting only the left channel spreads into the right spring tail.
  {
    SlotSpring spring; spring.Reset(48000.);
    const auto c = Controls(1., 1.8, 70.);
    std::vector<double> l(48000), r(48000);
    l[0] = .5;
    spring.Process(l.data(), r.data(), static_cast<int>(l.size()), c);
    double rLate = 0.;
    for (int i = 4800; i < 24000; ++i) rLate = std::max(rLate, std::abs(r[i]));
    assert(rLate > 1.e-4);
  }
  // Sample-rate-scaled tank modulation stays inside cubic interpolation capacity across 44.1-192 kHz.
  for (double rate : {44100., 48000., 88200., 96000., 192000.})
  {
    SlotSpring spring; spring.Reset(rate);
    assert(spring.ReadsFit());
    if (rate >= 88200.)
    {
      const auto c = Controls(1., 3.5, 70.);
      std::vector<double> l(static_cast<size_t>(3. * rate)), r(static_cast<size_t>(3. * rate));
      const int burst = static_cast<int>(.01 * rate);
      for (int i = 0; i < burst; ++i)
        l[i] = r[i] = .5 * std::sin(2. * grid_fx::pi * 1000. * i / rate);
      spring.Process(l.data(), r.data(), static_cast<int>(l.size()), c);
      double maxAbs = 0., tailPeak = 0.;
      for (size_t i = 0; i < l.size(); ++i)
      {
        assert(std::isfinite(l[i]) && std::isfinite(r[i]));
        maxAbs = std::max({maxAbs, std::abs(l[i]), std::abs(r[i])});
        if (i >= l.size() / 2)
          tailPeak = std::max({tailPeak, std::abs(l[i]), std::abs(r[i])});
      }
      assert(maxAbs < 2. && tailPeak > 1.e-4);
    }
  }
  // Classic tank preserves upper harmonics through its 16 dispersion stages instead of
  // attenuating them through linear fractional reads.
  {
    constexpr double rate = 48000.;
    const auto bandTail = [&](double hz) {
      SlotSpring spring; spring.Reset(rate);
      auto c = Controls(0., 2.2, 60.);
      std::vector<double> l(static_cast<size_t>(rate * 1.2)), r(l.size());
      for (int i = 0; i < static_cast<int>(.04 * rate); ++i)
        l[i] = r[i] = .2 * std::sin(2. * grid_fx::pi * hz * i / rate);
      spring.Process(l.data(), r.data(), static_cast<int>(l.size()), c);
      double early = 0., late = 0.;
      for (int i = static_cast<int>(.05 * rate); i < static_cast<int>(.9 * rate); ++i)
      {
        const double p = l[i] * l[i] + r[i] * r[i];
        if (i < static_cast<int>(.20 * rate)) early += p;
        if (i >= static_cast<int>(.45 * rate)) late += p;
      }
      return late / early;
    };
    const double bodyRatio = bandTail(500.), brightRatio = bandTail(3500.);
    assert(brightRatio > .45 * bodyRatio);
  }
  // Dispersive tank: warm Damping keeps natural upper-mid sustain via high-shelf damping
  // instead of choking above the cutoff, and four coupled springs build dense reflections.
  {
    constexpr double rate = 48000.;
    SlotSpring spring; spring.Reset(rate);
    auto c = Controls(1., 3.5, 70.);
    c.reverb[2] = 2000.;
    std::vector<double> l(static_cast<size_t>(rate * 2.)), r(l.size());
    l[0] = r[0] = .5;
    spring.Process(l.data(), r.data(), static_cast<int>(l.size()), c);
    const auto upperBand = Band(l, rate, 4000., 1.);
    double early4k = 0., mid4k = 0.;
    for (int i = static_cast<int>(.04 * rate); i < static_cast<int>(.55 * rate); ++i)
    {
      if (i < static_cast<int>(.18 * rate)) early4k += upperBand[i] * upperBand[i];
      if (i >= static_cast<int>(.30 * rate)) mid4k += upperBand[i] * upperBand[i];
    }
    assert(early4k > 1.e-6 && mid4k > .03 * early4k);

    const auto ir = Impulse(rate, 1., 2.0, 70., .25);
    const int first = static_cast<int>(.045 * rate), last = static_cast<int>(.18 * rate);
    double energy = 0.;
    for (int i = first; i < last; ++i) energy += ir[i] * ir[i];
    const double rms = std::sqrt(energy / (last - first));
    int above = 0;
    for (int i = first; i < last; ++i) above += std::abs(ir[i]) > .45 * rms;
    assert(above > .40 * (last - first));
  }
  std::cout << "Spring tank: dispersive chirps follow Drip, 1 kHz decay, Classic-matched level, cross-coupling, blocks and allocation at 44.1-96 kHz passed\n";
}
