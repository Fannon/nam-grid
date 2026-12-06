#pragma once
#include "EffectPreview.h"
#include "EQResponse.h"
#include "SlotDistortion.h"
#include "dsp/ConsoleColour.h"

namespace grid_ui
{
inline void DrawTapePitch(IGraphics& g, const IRECT& panel, IColor color, double wow, double flutter)
{
  PlotTitle(g, panel, color, "Tape pitch (cents)");
  const IRECT chart(panel.L, panel.T + 7.f, panel.R - 26.f, panel.B);
  for (const auto& [y, label] : {std::pair{chart.T, "+12"}, std::pair{chart.MH(), "0"}, std::pair{chart.B, "-12"}})
  {
    g.DrawLine(border, chart.L, y, chart.R, y);
    g.DrawText(Text(11.f, muted, EAlign::Far), label, IRECT(chart.R + 3.f, y - 7.f, panel.R, y + 7.f));
  }
  PlotTimeMarks(g, chart, [&](double t) { return chart.L + chart.W() * static_cast<float>(t / 2.); });
  PlotCurve(g, chart, [&](double x) { return effect_preview::TapePitchCents(2. * x, wow, flutter); },
            -12., 12., color, 1.5f, 160);
  PlotRegionDetail(g, panel, "Preview of the wet signal's pitch change from Wow and Flutter at the current settings.");
}

// The transfer curve is a stage preview; the second panel shows linear shaping
// or the stateful tape controls. Reuse each sampled endpoint on the next segment.
template <class Value>
bool DrawDriveSetup(IGraphics& g, SlotEffect effect, const IRECT& plot, IColor color,
                   Value value, double lowCut, double rate, double inputLevel)
{
  if (effect != SlotEffect::Distortion && effect != SlotEffect::Boost
      && effect != SlotEffect::TubeBoost && effect != SlotEffect::Tape
      && effect != SlotEffect::ConsoleColour) return false;
  const bool clean = effect == SlotEffect::Boost, tube = effect == SlotEffect::TubeBoost;
  const bool tape = effect == SlotEffect::Tape, colour = effect == SlotEffect::ConsoleColour;
  const int boostVoicing = clean ? std::clamp(static_cast<int>(value(uBoostVoicing)), 0, 2) : 0;
  const int style = static_cast<int>(value(uDistStyle));
  const int desk = colour ? std::clamp(static_cast<int>(value(uColourDesk)), 0, static_cast<int>(effect_modes::deskNames.size()) - 1) : 0;
  const double drive = std::pow(10., value(uDistDrive) / 20.), bias = value(uDistBias) * .004;
  const IRECT shape(plot.L, plot.T, plot.MW() - 8, plot.B), tonePlot(plot.MW() + 8, plot.T, plot.R, plot.B);
  const double tubeDrive = std::pow(10., value(uTubeDrive) * .05);
  const double boostGain = std::pow(10., value(uBoostGain) * .05);
  const double tapeDrive = std::pow(10., value(uTapeDrive) * .05);
  const double tapeHeadroom = tape && value(uTapeHeadroom) >= .5 ? 3.9810717055349722 : 1.;
  const double tapeMakeup = std::pow(10., 1.26 / 20.);
  const double tapeMix = tape ? std::clamp(value(uTapeMix) * .01, 0., 1.) : 1.;
  const double tapeOutput = tape ? std::pow(10., value(uTapeOutput) * .05) : 1.;
  const double colourInput = colour ? std::pow(10., value(uColourInput) * .05) : 1.;
  const double colourTrim = colour ? std::pow(10., value(uColourOutput) * .05) : 1.;
  const double colourHeadroom = colour && value(uColourHeadroom) >= .5 ? 3.9810717055349722 : 1.;
  const double colourMix = colour ? std::clamp(value(uColourMix) * .01, 0., 1.) : 1.;
  const double tubeBias = value(uTubeBias) * .0035;
  const auto transfer = [&](double x) {
    if (clean) return SlotBoost::Transfer(x, boostVoicing, boostGain);
    if (tube) return SlotTubeBoost::Transfer(x, tubeDrive, tubeBias);
    if (tape)
    {
      // Matches SlotTape::Process: headroom wraps the nonlinear record/playback stage;
      // Drive is not divided back out, and Mix/Output shape the final curve.
      const double field = tapeDrive * tapeHeadroom * grid_tape::moduleProfile.recordGain * x;
      const double wet = (field / std::sqrt(1. + field * field)) * tapeMakeup / tapeHeadroom;
      return tapeOutput * (x + tapeMix * (wet - x));
    }
    if (colour)
    {
      const double in = x * colourInput * colourHeadroom;
      const double wet = grid_colour::ConsoleColour::StaticTransfer(desk, in) * colourTrim / colourHeadroom;
      return x + colourMix * (wet - x);
    }
    return SlotDistortion::Transfer(x, style, drive, bias);
  };
  const double yScale = clean ? (boostVoicing == 0 ? 8. : 2.5) : 2.;
  const auto xPos = [&](double x) { return shape.MW() + shape.W() * .5f * static_cast<float>(x); };
  const auto yPos = [&](double y) { return shape.MH() - shape.H() * .5f * static_cast<float>(std::clamp(y / yScale, -1., 1.)); };
  const bool tapePitchActive = tape && (value(uTapeWow) > .01 || value(uTapeFlutter) > .01);
  WDL_String title;
  if (colour)
    title.SetFormatted(64, "%s desk | transfer / voicing", effect_modes::deskNames[desk]);
  else
    title.Set(clean ? (boostVoicing == 1 ? "JFET preamp / EQ" : boostVoicing == 2 ? "Rangemaster / EQ" : "Gain / EQ response")
                    : tube ? "Tube shape / EQ + mix"
                    : tape ? (tapePitchActive ? "Tape transfer" : "Tape transfer / head bump EQ")
                    : "Clip / tone + mix");
  PlotTitle(g, tapePitchActive ? shape : plot, color, title.Get());
  // Tube Boost's Tilt / High pass run before its saturator: they set how hard
  // each frequency hits the curve. Distortion's High cut runs after it.
  const grid_eq_response::Boost preEQ(rate, 0., value(uBoostTilt), lowCut, clean ? value(uBoostMidGain) : 0.);
  const bool voiced = tube && (std::abs(value(uBoostTilt)) > .05 || lowCut > 0.);
  PlotDetail(g, plot, clean ? (boostVoicing == 0 ? "Input +/-1 | gain +/-8 | EQ +/-36 dB" : "Input +/-1 | stage +/-2.5 | small-signal EQ")
                    : colour ? "Left: static desk saturation (with Input, Output, Headroom, Mix). Right: fixed bass/air voicing tilt (+/-12 dB)."
                    : tape ? (tapePitchActive ? "Left: record/playback transfer (with Drive, Headroom, Mix, Output). Right: Wow/Flutter pitch motion."
                                              : "Left: record/playback transfer. Right: 62 Hz head bump and playback head roll-off (+/-12 dB). Raise Wow or Flutter to view pitch motion.")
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
  if (tapePitchActive)
  {
    DrawTapePitch(g, tonePlot, color, value(uTapeWow), value(uTapeFlutter));
  }
  else
  {
    UtilityControls controls;
    for (int i = 0; i < 6; ++i) controls.distortion[i] = value(uDistStyle + i);
    controls.distortionLowPreserve = value(uDistLowPreserve);
    const grid_eq_response::Boost boostEQ(rate, clean ? value(uBoostGain) : 0., value(uBoostTilt), lowCut, clean ? value(uBoostMidGain) : 0., boostVoicing);
    const double tubeDC = std::exp(-2. * grid_fx::pi * 5. / rate);
    const double tubeMix = value(uTubeMix) * .01, tubeOutput = std::pow(10., value(uTubeOutput) * .05);
    const double bump = tape ? (value(uTapeBump) <= 25. ? value(uTapeBump) / 25. : 1. + (value(uTapeBump) - 25.) / 75.)
                               * grid_tape::moduleProfile.bump : 0.;
    const double upper = std::min(20000., .45 * rate);
    const double rangeDb = (colour || tape) ? 12. : 36.;
    const auto toneDb = [&](double hz) {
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
      else if (colour)
      {
        const double wetMag = grid_colour::ConsoleColour::VoicingMagnitude(desk, hz, rate) * colourInput * colourTrim;
        magnitude = 1. - colourMix + colourMix * wetMag;
      }
      else if (tape)
      {
        // Playback head bump (~62 Hz), head-loss roll-off (~18 kHz) and subsonic DC cut (~12 Hz).
        const double dcMag = hz / std::hypot(hz, 12.);
        const double headMag = 1. / std::hypot(1., hz / 18000.);
        const double r = hz / 62.;
        const double bumpMag = 1. + bump * 1.45 / std::hypot(1. - r * r, r / 1.15);
        const double wetMag = dcMag * headMag * bumpMag * tapeMakeup;
        magnitude = (1. - tapeMix + tapeMix * wetMag) * tapeOutput;
      }
      else magnitude = effect_preview::DistortionTone(hz, controls, rate);
      return 20. * std::log10(std::max(1.e-9, magnitude));
    };
    const float unity = tonePlot.B - tonePlot.H() * .5f;
    g.DrawLine(border, tonePlot.L, unity, tonePlot.R, unity);
    for (double hz : {100., 1000., 10000.})
      if (hz < upper)
      {
        const float gx = tonePlot.L + tonePlot.W() * static_cast<float>(std::log(hz / 20.) / std::log(upper / 20.));
        g.DrawLine(border.WithOpacity(.35f), gx, tonePlot.T, gx, tonePlot.B);
      }
    constexpr int eqPoints = 81;
    std::array<float, eqPoints> curveDb{};
    g.PathClear();
    for (int i = 0; i < eqPoints; ++i)
    {
      const double hz = 20. * std::pow(upper / 20., i / static_cast<double>(eqPoints - 1));
      const double db = toneDb(hz);
      curveDb[i] = static_cast<float>(db);
      const float x = tonePlot.L + tonePlot.W() * i / static_cast<float>(eqPoints - 1);
      const float y = tonePlot.B - tonePlot.H() * static_cast<float>((std::clamp(db, -rangeDb, rangeDb) + rangeDb) / (2. * rangeDb));
      if (i == 0) g.PathMoveTo(x, y);
      else g.PathLineTo(x, y);
    }
    g.PathStroke(IPattern(color), 1.3f);
    PlotFrequency(g, tonePlot, 20., upper, true);
    PlotFrequencyCurve(g, curveDb.data(), eqPoints);
    WDL_String rangeLabel;
    rangeLabel.SetFormatted(24, "20 Hz - 20k | +/-%.0f dB", rangeDb);
    PlotFooter(g, plot,
               colour ? "Transfer | desk voicing EQ"
               : tape ? "Transfer | head bump EQ"
               : tube ? "Shape | small-signal EQ"
               : clean ? (boostVoicing == 0 ? "Gain | full EQ" : "Shape | small-signal EQ")
                       : "Shape | tone / mix / output",
               rangeLabel.Get());
  }
  return true;
}
} // namespace grid_ui
