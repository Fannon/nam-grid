#pragma once
#include "EffectPreview.h"
#include "EQResponse.h"
#include "SlotDistortion.h"
#include "dsp/airwindows/AirwindowsTape.h"
#include "dsp/MagneticTape.h"

namespace grid_ui
{
// The transfer curve is a stage preview; the second panel shows linear shaping
// or the stateful tape controls. Reuse each sampled endpoint on the next segment.
template <class Value>
bool DrawDriveSetup(IGraphics& g, SlotEffect effect, const IRECT& plot, IColor color,
                   Value value, double lowCut, double rate, double inputLevel)
{
  if (effect != SlotEffect::Distortion && effect != SlotEffect::Boost
      && effect != SlotEffect::TubeBoost && effect != SlotEffect::Tape) return false;
  const bool clean = effect == SlotEffect::Boost, tube = effect == SlotEffect::TubeBoost, tape = effect == SlotEffect::Tape;
  const int boostVoicing = clean ? std::clamp(static_cast<int>(value(uBoostVoicing)), 0, 2) : 0;
  const int style = static_cast<int>(value(uDistStyle));
  const double drive = std::pow(10., value(uDistDrive) / 20.), bias = value(uDistBias) * .004;
  const IRECT shape(plot.L, plot.T, plot.MW() - 8, plot.B), tonePlot(plot.MW() + 8, plot.T, plot.R, plot.B);
  const double tubeDrive = std::pow(10., value(uTubeDrive) * .05);
  const double boostGain = std::pow(10., value(uBoostGain) * .05);
  const double tapeDrive = std::pow(10., value(uTapeDrive) * .05);
  const double tapeHeadroom = tape && value(uTapeHeadroom) >= .5 ? 3.9810717055349722 : 1.;
  const double tubeBias = value(uTubeBias) * .0035;
  const auto transfer = [&](double x) {
    if (clean) return SlotBoost::Transfer(x, boostVoicing, boostGain);
    if (tube) return SlotTubeBoost::Transfer(x, tubeDrive, tubeBias);
    if (tape)
    {
      const double gain = tapeDrive * tapeHeadroom * grid_tape::moduleProfile.recordGain;
      const double field = gain * x;
      return field / (std::sqrt(1. + field * field) * gain);
    }
    return SlotDistortion::Transfer(x, style, drive, bias);
  };
  const double yScale = clean ? (boostVoicing == 0 ? 8. : 2.5) : 2.;
  const auto xPos = [&](double x) { return shape.MW() + shape.W() * .5f * static_cast<float>(x); };
  const auto yPos = [&](double y) { return shape.MH() - shape.H() * .5f * static_cast<float>(std::clamp(y / yScale, -1., 1.)); };
  const char* caption = clean ? (boostVoicing == 1 ? "JFET preamp / EQ" : boostVoicing == 2 ? "Rangemaster / EQ" : "Gain / EQ response")
                      : tube ? "Tube shape / EQ + mix" : tape ? "Record stage / tape setup" : "Clip / tone + mix";
  PlotTitle(g,plot,color,caption);
  // Tube Boost's Tilt / High pass run before its saturator: they set how hard
  // each frequency hits the curve. Distortion's High cut runs after it.
  const grid_eq_response::Boost preEQ(rate, 0., value(uBoostTilt), lowCut, clean ? value(uBoostMidGain) : 0.);
  const bool voiced = tube && (std::abs(value(uBoostTilt)) > .05 || lowCut > 0.);
  PlotDetail(g,plot,clean ? (boostVoicing == 0 ? "Input +/-1 | gain +/-8 | EQ +/-36 dB" : "Input +/-1 | stage +/-2.5 | small-signal EQ")
                    : tape ? "Input +/-1 | stage +/-2 | bump setup"
                    : voiced ? "Pre-clip tilt: amber 100 Hz | white 3 kHz" : tube ? "Input +/-1 | stage +/-2 | EQ +/-36 dB"
                    : "Low preserve + shaped highs > mix | EQ +/-36 dB");
  g.DrawLine(border, shape.L, shape.MH(), shape.R, shape.MH());
  g.DrawLine(border, shape.MW(), shape.T, shape.MW(), shape.B);
  g.DrawLine(border.WithOpacity(.5f), xPos(-1.), yPos(-1.), xPos(1.), yPos(1.));
  const double level = std::clamp(inputLevel, 0., 1.);
  const float activeLeft = xPos(-level), activeRight = xPos(level);
  g.FillRect(color.WithOpacity(.08f), IRECT(activeLeft, shape.T, activeRight, shape.B));
  // Sample densely enough to retain folds at maximum drive, batching contiguous
  // active/inactive spans into at most three stroked paths.
  constexpr int points = 512;
  bool spanActive = false, spanOpen = false;
  double previousValue = transfer(-1.);
  const auto flushSpan = [&]() {
    if (!spanOpen) return;
    g.PathStroke(IPattern(spanActive ? color : color.WithOpacity(.5f)), spanActive ? 2.5f : 1.5f);
    spanOpen = false;
  };
  for (int i = 1; i <= points; ++i)
  {
    const double a = -1. + 2. * (i - 1) / points, b = -1. + 2. * i / points;
    const bool active = level > 1.e-5 && b >= -level && a <= level;
    const double currentValue = transfer(b);
    if (!spanOpen || active != spanActive)
    {
      flushSpan();
      g.PathClear();
      g.PathMoveTo(xPos(a), yPos(previousValue));
      spanActive = active;
      spanOpen = true;
    }
    g.PathLineTo(xPos(b), yPos(currentValue));
    previousValue = currentValue;
  }
  flushSpan();
  if (voiced)
    for (const auto& [hz, ink] : {std::pair{100., ampColor}, std::pair{3000., text}})
    {
      const double weight = std::abs(preEQ.At(hz));
      g.PathClear();
      g.PathMoveTo(xPos(-1.), yPos(SlotTubeBoost::Transfer(-weight, tubeDrive, tubeBias)));
      for (int i = 1; i <= 128; ++i)
      {
        const double b = -1. + 2. * i / 128.;
        g.PathLineTo(xPos(b), yPos(SlotTubeBoost::Transfer(b * weight, tubeDrive, tubeBias)));
      }
      g.PathStroke(IPattern(ink.WithOpacity(.8f)), 1.f);
    }
  if (level > 1.e-5)
    for (double input : {-level, level})
    {
      g.DrawLine(muted.WithOpacity(.6f), xPos(input), shape.B, xPos(input), yPos(transfer(input)));
      g.FillCircle(text, xPos(input), yPos(transfer(input)), 2.5f);
    }
  if (tape)
  {
    g.DrawText(Text(13.f, muted), "Head bump", IRECT(tonePlot.L, tonePlot.T, tonePlot.R, tonePlot.T + 22));
    const IRECT amount(tonePlot.L, tonePlot.T + 34, tonePlot.R, tonePlot.T + 46);
    g.FillRect(border.WithOpacity(.35f), amount);
    g.FillRect(color, IRECT(amount.L, amount.T, amount.L + amount.W() * value(uTapeBump) * .01, amount.B));
    PlotFooter(g,plot,"Stage only; tape has memory");
  }
  else
  {
    UtilityControls controls;
    for (int i = 0; i < 6; ++i) controls.distortion[i] = value(uDistStyle + i);
    controls.distortionLowPreserve = value(uDistLowPreserve);
    const grid_eq_response::Boost boostEQ(rate, clean ? value(uBoostGain) : 0., value(uBoostTilt), lowCut, clean ? value(uBoostMidGain) : 0., boostVoicing);
    const double tubeDC = std::exp(-2. * grid_fx::pi * 5. / rate);
    const double tubeMix = value(uTubeMix) * .01, tubeOutput = std::pow(10., value(uTubeOutput) * .05);
    const double upper = std::min(20000., .45 * rate);
    const auto toneY = [&](double hz) {
      double magnitude;
      if (clean) magnitude = std::abs(boostEQ.At(hz));
      else if (tube)
      {
        const auto z = std::polar(1., -2. * grid_fx::pi * hz / rate);
        const auto dc = tubeDC * (1. - z) / (1. - tubeDC * z);
        const double cutoff = value(uTubeHighCut);
        const double pole = std::exp(-2. * grid_fx::pi * std::min(cutoff, .45 * rate) / rate);
        const auto post = cutoff < 20000. ? (1. - pole) / (1. - pole * z) : std::complex<double>(1., 0.);
        magnitude = (tubeMix == 0. ? 1. : std::abs(SlotTubeBoost::AntialiasResponse(hz, rate)
                    * (1. - tubeMix + tubeMix * tubeDrive * boostEQ.At(hz) * dc * post))) * tubeOutput;
      }
      else magnitude = effect_preview::DistortionTone(hz, controls, rate);
      const double db = 20. * std::log10(std::max(1.e-9, magnitude));
      return tonePlot.B - tonePlot.H() * static_cast<float>((std::clamp(db, -36., 36.) + 36.) / 72.);
    };
    const float unity = tonePlot.B - tonePlot.H() * .5f;
    g.DrawLine(border, tonePlot.L, unity, tonePlot.R, unity);
    g.PathClear();
    g.PathMoveTo(tonePlot.L, toneY(20.));
    for (int i = 1; i <= 80; ++i)
    {
      const double hz = 20. * std::pow(upper / 20., i / 80.);
      g.PathLineTo(tonePlot.L + tonePlot.W() * i / 80.f, toneY(hz));
    }
    g.PathStroke(IPattern(color), 1.f);
    PlotFooter(g,plot,tube ? "Shape | small-signal EQ" : clean ? (boostVoicing == 0 ? "Gain | full EQ" : "Shape | small-signal EQ") : "Shape | tone / mix / output","20 Hz - 20k");
  }
  return true;
}
} // namespace grid_ui
