#pragma once
#include <array>
#include <cstddef>

namespace ir_alignment
{
inline constexpr double kMaxDelayMs = 5.;

struct Taps
{
  size_t firstLag;
  std::array<double, 4> weights;
};

// Use the same causal four-point Lagrange kernel for audio and its frequency plot.
inline Taps FractionalTaps(size_t whole, double frac)
{
  if (whole == 0)
    return {0, {-(frac - 1.) * (frac - 2.) * (frac - 3.) / 6.,
                frac * (frac - 2.) * (frac - 3.) * .5,
                -frac * (frac - 1.) * (frac - 3.) * .5,
                frac * (frac - 1.) * (frac - 2.) / 6.}};

  return {whole - 1, {-frac * (frac - 1.) * (frac - 2.) / 6.,
                      (frac + 1.) * (frac - 1.) * (frac - 2.) * .5,
                      -(frac + 1.) * frac * (frac - 2.) * .5,
                      (frac + 1.) * frac * (frac - 1.) / 6.}};
}
}
