#pragma once
#include <algorithm>
#include <cmath>

namespace grid_quantizer
{
// Continuous resolution keeps bit-depth automation continuous. Integer bit
// depths retain the original linear quantizer's step size.
inline double Quantize(double sample, double bits, double mode)
{
  const double levels = std::exp2(bits - 1.);
  sample = std::clamp(sample, -1., 1.);
  const double linear = std::round(sample * levels) / levels;
  if (mode <= 0.) return linear;
  const double encoded = std::copysign(std::log1p(255. * std::abs(sample)) / std::log(256.), sample);
  const double quantized = std::round(encoded * levels) / levels;
  const double companded = std::copysign(std::expm1(std::abs(quantized) * std::log(256.)) / 255., quantized);
  return linear + std::min(1., mode) * (companded - linear);
}
}
