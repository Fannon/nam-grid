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
  static Coefficients MakeNotch(double g, double k)
  {
    const double a = 1. / (1. + g * (g + k));
    return {a, g * a, g * g * a, -k};
  }
  static Coefficients Step(const Coefficients& from, const Coefficients& to, double scale)
  { return {(to.a1 - from.a1) * scale, (to.a2 - from.a2) * scale,
            (to.a3 - from.a3) * scale, (to.mix - from.mix) * scale}; }
  void Advance(const Coefficients& step)
  { a1 += step.a1; a2 += step.a2; a3 += step.a3; mix += step.mix; }
};

struct ShelfCoefficients
{
  double a1 = 1., a2 = 0., a3 = 0., k = 1., mBand = 0., mShelf = 0.;
  bool high = false;
  static ShelfCoefficients MakeLowShelf(double g, double k, double gain)
  {
    const double amplitude = std::sqrt(gain), gl = g / std::sqrt(amplitude);
    const double a = 1. / (1. + gl * (gl + k));
    return {a, gl * a, gl * gl * a, k, k * (amplitude - 1.), gain - 1., false};
  }
  static ShelfCoefficients MakeHighShelf(double g, double k, double gain)
  {
    const double amplitude = std::sqrt(gain), gh = g * std::sqrt(amplitude);
    const double a = 1. / (1. + gh * (gh + k));
    return {a, gh * a, gh * gh * a, k, k * (amplitude - 1.), gain - 1., true};
  }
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
  double TickShelf(double input, const ShelfCoefficients& c)
  {
    const double delta = input - second;
    const double band = c.a1 * first + c.a2 * delta;
    const double low = second + c.a2 * first + c.a3 * delta;
    if (!std::isfinite(band) || !std::isfinite(low)) { first = second = 0.; return input; }
    first = Flush(2. * band - first); second = Flush(2. * low - second);
    const double high = input - c.k * band - low;
    return input + c.mBand * band + c.mShelf * (c.high ? high : low);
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
inline std::complex<double> LowShelfResponse(double hz, double corner, double q, double gain, double rate)
{
  constexpr double pi = 3.14159265358979323846;
  const double amplitude = std::sqrt(gain), k = 1. / q;
  const double w = std::tan(pi * hz / rate) / (std::tan(pi * corner / rate) / std::sqrt(amplitude));
  return std::complex<double>(gain - w * w, amplitude * k * w) / std::complex<double>(1. - w * w, k * w);
}
inline std::complex<double> HighShelfResponse(double hz, double corner, double q, double gain, double rate)
{
  constexpr double pi = 3.14159265358979323846;
  const double amplitude = std::sqrt(gain), k = 1. / q;
  const double w = std::tan(pi * hz / rate) / (std::tan(pi * corner / rate) * std::sqrt(amplitude));
  return std::complex<double>(1. - gain * w * w, amplitude * k * w) / std::complex<double>(1. - w * w, k * w);
}
inline std::complex<double> DynamicResponse(double hz, double center, double q, double gain, double rate, int shape)
{
  if (shape == 1) return LowShelfResponse(hz, center, q, gain, rate);
  if (shape == 2) return HighShelfResponse(hz, center, q, gain, rate);
  return Response(hz, center, q, gain, rate);
}
}
