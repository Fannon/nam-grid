#pragma once
#include <algorithm>
#include <cmath>
#include <complex>

// Original MIT implementation of a symmetric peaking EQ using Andrew Simper's
// trapezoidal SVF equations. https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf
// For linear centre gain G and bandwidth k, denominator damping is k/sqrt(G).
// The numerator damping is k*sqrt(G), so opposite dB settings are exact inverses.
namespace grid_peaking
{
struct Coefficients
{
  double a1 = 1., a2 = 0., a3 = 0., mix = 0.;
  static Coefficients Make(double g, double k, double gain)
  {
    const double damping = k / std::sqrt(gain);
    const double a = 1. / (1. + g * (g + damping));
    return {a, g * a, g * g * a, (gain - 1.) * damping};
  }
  static Coefficients Step(const Coefficients& from, const Coefficients& to, double scale)
  { return {(to.a1 - from.a1) * scale, (to.a2 - from.a2) * scale,
            (to.a3 - from.a3) * scale, (to.mix - from.mix) * scale}; }
  void Advance(const Coefficients& step)
  { a1 += step.a1; a2 += step.a2; a3 += step.a3; mix += step.mix; }
};

struct State
{
  double first = 0., second = 0.;
  double Tick(double input, const Coefficients& c)
  {
    const double delta = input - second;
    const double band = c.a1 * first + c.a2 * delta;
    const double low = second + c.a2 * first + c.a3 * delta;
    if (!std::isfinite(band) || !std::isfinite(low)) { first = second = 0.; return input; }
    first = Flush(2. * band - first); second = Flush(2. * low - second);
    return input + c.mix * band; // exactly dry at gain 1, while histories keep ticking
  }
private:
  static double Flush(double x) { return std::abs(x) < 1.e-30 ? 0. : x; }
};

// Settled digital response, including the same bilinear warping as the audio path.
inline std::complex<double> Response(double hz, double center, double q, double gain, double rate)
{
  constexpr double pi = 3.14159265358979323846;
  const double w = std::tan(pi * hz / rate) / std::tan(pi * center / rate);
  const double damping = 1. / (q * std::sqrt(gain));
  const std::complex<double> denominator(1. - w * w, damping * w);
  return 1. + (gain - 1.) * std::complex<double>(0., damping * w) / denominator;
}
}
