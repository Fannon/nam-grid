#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Trapezoidal state-variable equations following Andrew Simper's SVF notes.
// https://cytomic.com/files/dsp/SvfLinearTrapOptimised2.pdf
// Original scalar implementation. Coefficients may move every sample.
namespace grid_filter
{
struct StateVariable
{
  struct Outputs { double low, band, high; };
  void Reset() { first = second = 0.; }
  Outputs Tick(double x, double g, double damping)
  {
    return Tick(x, Coefficients(g, damping));
  }
  // Share one set across channels when the controls move at a lower rate.
  struct Coefficients
  {
    explicit Coefficients(double pole = 0., double k = 0.)
      : g(pole), damping(k), a(1. / (1. + g * (g + damping))) {}
    double g, damping, a;
  };
  Outputs Tick(double x, const Coefficients& coefficients)
  {
    const auto& [g, damping, a] = coefficients;
    const double delta = x - second;
    const double band = a * (first + g * delta);
    const double low = second + g * band;
    const double high = x - damping * band - low;
    if (!std::isfinite(low) || !std::isfinite(band) || !std::isfinite(high))
    {
      Reset();
      return {};
    }
    first = Flush(2. * band - first);
    second = Flush(2. * low - second);
    return {low, band, high};
  }
private:
  static double Flush(double x) { return std::abs(x) < 1.e-30 ? 0. : x; }
  double first = 0., second = 0.;
};
}
