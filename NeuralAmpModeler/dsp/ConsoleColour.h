#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace grid_colour
{
// Smooth unity-slope saturation. The scale sets the ceiling without changing
// the gain of quiet notes. Used inside the callers' oversampled paths.
inline double SoftLimit(double x, double ceiling)
{
  const double scaled = std::clamp(x / ceiling, -1.e100, 1.e100);
  return ceiling * scaled / std::sqrt(1. + scaled * scaled);
}

inline double Pole(double hz, double rate)
{
  return -std::expm1(-6.283185307179586 * std::min(hz, .45 * rate) / rate);
}

inline double LowPass(double x, double& state, double amount)
{
  state += amount * (x - state);
  if (std::abs(state) < 1.e-30) state = 0.;
  return state;
}

// Original console voicings. The fixed tilts and the level-dependent colour
// are separate so a guitar still gets the selected voicing at light drive.
class ConsoleColour
{
public:
  void Reset(double rate)
  {
    mBass = {}; mBody = {}; mDC = {};
    mBassStep = Pole(140., rate);
    mBodyStep = Pole(4000., rate);
    mDCStep = Pole(5., rate);
    Set(0);
  }
  void Set(int desk)
  {
    mVoice = voices[desk];
    const double b = mVoice.bias, scale = 1. + b * b;
    mBiasOutput = SoftLimit(b, 1.);
    mNormal = scale * std::sqrt(scale) / mVoice.drive;
  }
  void Tick(double& left, double& right)
  {
    TickMono(left);
    right = Channel(right, 1);
  }
  void TickMono(double& left) { left = Channel(left, 0); }

  // Exact static stage transfer and small-signal voicing response for the editor display.
  static double StaticTransfer(int desk, double x)
  {
    const auto& v = voices[std::clamp(desk, 0, 7)];
    const double b = v.bias, scale = 1. + b * b;
    const double biasOut = SoftLimit(b, 1.);
    const double normal = scale * std::sqrt(scale) / v.drive;
    const double residual = (SoftLimit(v.drive * x + b, 1.) - biasOut) * normal - x;
    return x + v.colour * residual;
  }
  static double VoicingMagnitude(int desk, double hz, double rate)
  {
    const auto& v = voices[std::clamp(desk, 0, 7)];
    const double w = 6.283185307179586 * hz / std::max(1., rate);
    const auto lp = [&](double cutoff) {
      const double a = Pole(cutoff, rate), p = 1. - a;
      const double c = std::cos(w), s = std::sin(w);
      const double dr = 1. - p * c, di = p * s, den = dr * dr + di * di;
      return std::pair{a * dr / den, -a * di / den};
    };
    const auto [br, bi] = lp(140.);
    const auto [ar, ai] = lp(4000.);
    const double rr = 1. + v.bass * br + v.air * (1. - ar);
    const double ri = v.bass * bi - v.air * ai;
    return std::hypot(rr, ri);
  }

private:
  struct Voice { double bass, air, drive, bias, colour; };
  inline static constexpr std::array<Voice, 8> voices{{
    { .10, -.21, 1.65,  .03, .48}, // Dark
    { .07,  .04, 2.40,  .11, .65}, // Rock
    { .15, -.06, 1.35,  .21, .53}, // Lush
    {-.13, -.09, 2.85, -.16, .69}, // Vibe
    {-.06,  .11, 1.20,  .02, .38}, // Holo
    { .16,  .07, 2.15, -.04, .54}, // Punch
    {-.11,  .20, 1.80,  .01, .64}, // Steel
    { .02, -.12, 1.95,  .36, .72}, // Tube
  }};

  double Channel(double x, int ch)
  {
    const double bass = LowPass(x, mBass[ch], mBassStep);
    const double body = LowPass(x, mBody[ch], mBodyStep);
    const double voiced = x + mVoice.bass * bass + mVoice.air * (x - body);
    const double b = mVoice.bias, d = mVoice.drive;
    const double residual = (SoftLimit(d * voiced + b, 1.) - mBiasOutput) * mNormal - voiced;
    return voiced + mVoice.colour * (residual - LowPass(residual, mDC[ch], mDCStep));
  }

  Voice mVoice = voices[0];
  std::array<double, 2> mBass{}, mBody{}, mDC{};
  double mBassStep = 0., mBodyStep = 0., mDCStep = 0., mNormal = 1., mBiasOutput = 0.;
};
} // namespace grid_colour
