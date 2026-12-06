#pragma once
#include <complex>

// Parameter previews over a labeled time window; these deliberately do not
// invent a running audio LFO phase while the transport/processor is stopped.
namespace grid_ui
{
template<class Value>
bool DrawModulationSetup(IGraphics& g, SlotEffect effect, const IRECT& plot, IColor color,
                         Value value, double tempo, double sampleRate)
{
  const bool classic = IsModulation(effect), juno = effect == SlotEffect::JunoChorus;
  const bool vibe = effect == SlotEffect::UniVibe, rotary = effect == SlotEffect::Rotary;
  const bool ring = effect == SlotEffect::RingMod;
  if (!classic && !juno && !vibe && !rotary && !ring) return false;
  double rate = value(uModRate);
  if ((classic || vibe) && value(uTempoSync) >= .5)
    rate = 1. / grid_tempo::Seconds(tempo, static_cast<int>(value(uTempoDivision)));
  const double depth = value(uModDepth) * .01, character = value(uModCharacter) * .01;
  const auto caption = [&](const char* text) { PlotTitle(g,plot,color,text); };
  const auto curve = [&](auto function, double low, double high, IColor ink, float width = 1.5f) {
    PlotCurve(g,plot,function,low,high,ink,width);
  };
  const auto grid = [&] {
    for (int i = 0; i <= 2; ++i)
      g.DrawLine(border.WithOpacity(.4f), plot.L, plot.T + plot.H() * i / 2.f, plot.R, plot.T + plot.H() * i / 2.f);
  };
  const auto timeLabel = [&](double seconds, const char* scale = "Modulation over time") {
    WDL_String text; text.SetFormatted(32, seconds < .1 ? "%.1f ms" : "%.1f s", seconds < .1 ? seconds * 1000. : seconds);
    const int marks = PlotTimeMarks(g, plot, [&](double t) { return plot.L + plot.W() * static_cast<float>(t / seconds); });
    PlotFooter(g,plot,scale,marks ? "" : text.Get());
  };
  WDL_String text;
  grid();
  if (juno)
  {
    const int mode = static_cast<int>(value(uJunoMode));
    if (mode == 3)
    {
      caption("Vintage sweep | 3.3-3.7 ms");
      PlotDetail(g,plot,"9.75 Hz sine-like sweep; both wet channels move together.");
      curve([](double t) { return 3.5 + .2 * std::sin(2. * grid_fx::pi * 9.75 * t * .5); },
            3.2, 3.8, color);
      timeLabel(.5, "Centered wet sweep | dry stereo retained");
      return true;
    }
    caption("Stereo delay sweep | 1.7-5.4 ms");
    PlotDetail(g,plot,"Left/right delay times for each active chorus voice. Cyan: left; amber: right. Faint traces show the second voice.");
    for (int voice = 0; voice < 2; ++voice)
      if ((voice == 0 && mode != 2) || (voice == 1 && mode != 0))
        for (bool right : {true, false})
          curve([&](double t) {
            const double phase = t * 2. * (voice ? .863 : .513);
            const double triangle = grid_hq::Tri(phase - std::floor(phase));
            return 1.66 + 3.69 * (right ? 1. - triangle : triangle);
          }, 1., 6., (right ? ampColor : color).WithOpacity(voice ? .65f : 1.f));
    timeLabel(2., value(uJunoWidth) == 0. ? "Wet centered | physical head sweeps" : "Physical head sweeps | Width mixes wet stereo");
  }
  else if (rotary)
  {
    const bool fast = value(uRotarySpeed) >= .5;
    const double slow = value(uRotarySlow), quick = value(uRotaryFast), speed = fast ? quick : slow;
    const double spread = value(uRotarySpread) * .01, ramp = std::max(.01, value(uRotaryAccel));
    const double balance = std::clamp(value(uRotaryBalance) * .01, -1., 1.);
    const double hornMix = std::clamp(1. + balance, 0., 2.), drumMix = std::clamp(1. - balance, 0., 2.);
    const double wetGain = std::pow(10., value(uRotaryWetOutput) * .05);
    const double mix = std::clamp(value(uRotaryMix) * .01, 0., 1.);
    // Horn Doppler matches RoadmapEffects::Rotary (0.5 ms excursion).
    text.SetFormatted(64, "Rotary | Doppler +/-%.0f ct | wet %+.1f dB",
                      effect_preview::SweepCents(.0005, speed), value(uRotaryWetOutput));
    caption(text.Get());
    PlotDetail(g, plot, "Left: horn (bright) and slower drum (faint) speed ramps. Right: settled stereo AM weighted by Balance, Wet output and Mix.");
    const IRECT rampPlot(plot.L, plot.T, plot.L + plot.W() * .36f, plot.B), am(rampPlot.R + 12.f, plot.T, plot.R, plot.B);
    const double from = fast ? slow : quick, top = std::max(slow, quick) * 1.15;
    for (double hz : {slow, quick})
    {
      const float y = rampPlot.B - rampPlot.H() * static_cast<float>(hz / top);
      for (float x = rampPlot.L; x < rampPlot.R; x += 8.f) g.DrawLine(border, x, y, std::min(x + 4.f, rampPlot.R), y);
    }
    PlotTimeMarks(g, rampPlot, [&](double t) { return rampPlot.L + rampPlot.W() * static_cast<float>(t / (5. * ramp)); });
    PlotTimeMarks(g, am, [&](double t) { return am.L + am.W() * static_cast<float>(t / 2.); });
    // Drum accelerates slower than horn (2x time constant).
    PlotCurve(g, rampPlot, [&](double x) { return speed * .73 + (from - speed) * .73 * std::exp(-x * 2.5); }, 0., top, color.WithOpacity(.4f), 1.f);
    PlotCurve(g, rampPlot, [&](double x) { return speed + (from - speed) * std::exp(-x * 5.); }, 0., top, color);
    g.DrawText(Text(11.f, muted), "speed", IRECT(rampPlot.L + 2.f, rampPlot.T, rampPlot.R, rampPlot.T + 12.f));
    const double amScale = std::max(1.2, (1. - mix) + mix * wetGain * std::max(hornMix, drumMix));
    for (bool right : {true, false})
    {
      const double phaseOff = right ? .25 * spread : 0.;
      PlotCurve(g, am, [&](double t) {
        const double horn = (.66 + .34 * std::cos(2. * grid_fx::pi * (t * 2. * speed + phaseOff))) * hornMix * wetGain;
        return 1. - mix + mix * horn;
      }, 0., amScale, right ? ampColor : color);
      PlotCurve(g, am, [&](double t) {
        const double drum = (.78 + .22 * std::cos(2. * grid_fx::pi * (t * 2. * speed * .73 + phaseOff))) * drumMix * wetGain;
        return 1. - mix + mix * drum;
      }, 0., amScale, (right ? ampColor : color).WithOpacity(.4f), 1.f);
    }
    text.SetFormatted(64, "Ramp %.1f s | gain 2 s", 5. * ramp);
    PlotFooter(g, plot, text.Get());
  }
  else if (ring)
  {
    const double frequency = value(uRingFrequency);
    const double sweep = value(uRingSweep) * .01;
    const double lfoHz = value(uTempoSync) >= .5
      ? 1. / grid_tempo::Seconds(tempo, static_cast<int>(value(uTempoDivision)))
      : value(uRingLfoRate);
    if (sweep > .005)
      text.SetFormatted(64, "Ring mod | 220 Hz | sweep +/-%.1f oct @ %.2f Hz", 2. * sweep, lfoHz);
    else
      text.Set("Ring modulation | 220 Hz input");
    caption(text.Get());
    const double depth = value(uRingFrequency + 1) * .01, mix = value(uRingFrequency + 3) * .01;
    const double tone = std::min(.45 * sampleRate, value(uRingFrequency + 2));
    const double outputGain = std::pow(10., value(uRingOutput) * .05);
    const int carrierShape = static_cast<int>(value(uRingShape));
    const double maxCarrier = frequency * std::exp2(2. * sweep);
    const double upper = std::max(1200., 880. + maxCarrier * (carrierShape ? 5. : 1.)) * 1.05;
    PlotFrequency(g, plot, 0., upper, false);
    PlotDetail(g, plot, sweep > .005
      ? "Gray: retained partials; colour: carrier sidebands; shaded bands: LFO sweep range. High cut shapes all components."
      : "A 220 Hz reference and its harmonics. Gray: retained partials; colour: carrier sidebands. High cut shapes all components.");
    const auto bar = [&](double hz, double level, IColor ink, float width) {
      if (hz <= 0. || hz > upper || level < .005) return;
      const float x = plot.L + plot.W() * static_cast<float>(hz / upper);
      g.DrawLine(ink, x, plot.B, x, plot.B - plot.H() * static_cast<float>(std::min(1., level)), nullptr, width);
    };
    const double scale = .75 * std::clamp(outputGain, .25, 1.5);
    for (int partial = 1; partial <= 4; ++partial)
    {
      const double hz = 220. * partial;
      bar(hz, std::abs(1. - mix + mix * (1. - depth) * effect_preview::PoleResponse(hz, tone, sampleRate)) * scale, muted, 3.f);
      for (int harmonic = 1; harmonic <= (carrierShape ? 5 : 1); harmonic += 2)
        for (int sign : {-1, 1})
      {
        const double weight = carrierShape == 1 ? 8. / (grid_fx::pi * grid_fx::pi * harmonic * harmonic) : carrierShape == 2 ? 4. / (grid_fx::pi * harmonic) : 1.;
        const double side = std::abs(hz + sign * frequency * harmonic);
        const double level = weight * mix * depth * .5 * std::abs(effect_preview::PoleResponse(side, tone, sampleRate)) * scale;
        const IColor ink = sign > 0 ? color : ampColor;
        if (sweep > .005 && harmonic == 1 && partial <= 2 && level >= .01)
        {
          const double lo = std::abs(hz + sign * frequency * std::exp2(-2. * sweep));
          const double hi = std::abs(hz + sign * frequency * std::exp2(2. * sweep));
          const float x1 = plot.L + plot.W() * static_cast<float>(std::clamp(std::min(lo, hi) / upper, 0., 1.));
          const float x2 = plot.L + plot.W() * static_cast<float>(std::clamp(std::max(lo, hi) / upper, 0., 1.));
          const float top = plot.B - plot.H() * static_cast<float>(std::min(1., level));
          g.FillRect(ink.WithOpacity(.14f), IRECT(x1, top, x2, plot.B));
        }
        bar(side, level, ink, 2.f);
      }
    }
    text.SetFormatted(32, "0 - %.1fk Hz", upper / 1000.);
    PlotFooter(g, plot, "Gray: kept partial | colour: sidebands", text.Get());
  }
  else if (vibe)
  {
    const bool vibrato = value(uVibeMode) >= .5;
    const bool shinEi = static_cast<int>(value(uVibeVoicing)) == 1;
    const double spread = value(uVibeSpread) * .01;
    if (vibrato)
    {
      caption(shinEi ? "Uni-Vibe Vibrato | Shin-ei 68 lamp" : "Uni-Vibe Vibrato | Classic sweep");
      PlotDetail(g, plot, shinEi
        ? "Flat magnitude: asymmetric bulb / photocell slew (18 ms rise, 55 ms fall) moves pitch. Cyan: left; amber: right."
        : "Flat magnitude: skewed lamp sweep moves pitch through four allpass stages. Cyan: left; amber: right.");
      for (bool right : {true, false})
      {
        if (right && spread <= .01) continue;
        const double phaseOff = right ? .5 * spread : 0.;
        if (shinEi)
        {
          // Simulate 2 s of bulb + photocell asymmetric slew (18 ms rise, 55 ms fall).
          constexpr int n = 200;
          std::array<float, n> samples{};
          double cell = .5;
          const double dt = 2. / (n - 1);
          const double rise = 1. - std::exp(-dt / .018), fall = 1. - std::exp(-dt / .055);
          for (int warm = 0; warm < n; ++warm)
          {
            const double ph = warm * dt * rate + phaseOff;
            const double raw = .5 + .5 * std::sin(2. * grid_fx::pi * ph);
            const double target = std::pow(raw, 1. + 1.5 * character);
            cell += (target > cell ? rise : fall) * (target - cell);
          }
          for (int i = 0; i < n; ++i)
          {
            const double ph = (n + i) * dt * rate + phaseOff;
            const double raw = .5 + .5 * std::sin(2. * grid_fx::pi * ph);
            const double target = std::pow(raw, 1. + 1.5 * character);
            cell += (target > cell ? rise : fall) * (target - cell);
            const double swept = .5 + (cell - .5) * depth;
            samples[i] = plot.B - plot.H() * static_cast<float>(std::clamp(swept, 0., 1.));
          }
          PlotSamples(g, plot, n, [&](int i) { return samples[i]; }, right ? ampColor : color, 1.5f);
        }
        else
        {
          curve([&](double t) {
            const double ph = 2. * grid_fx::pi * (t * 2. * rate + phaseOff);
            const double lfo = std::sin(ph + character * .6 * std::sin(ph));
            return .5 + .45 * depth * lfo;
          }, 0., 1., right ? ampColor : color);
        }
      }
      timeLabel(2., "Lamp / photocell pitch sweep");
      return true;
    }
    caption(shinEi ? "Moving notch | Shin-ei 68" : "Moving notch response");
    PlotDetail(g, plot, shinEi ? "Frozen photocell low / centre / high; audio has bulb slew" : "Notches at lamp low / centre / high");
    UtilityControls controls;
    for (int i = 0; i < 5; ++i) controls.modulation[i] = value(uModRate + i);
    controls.vibeMode = value(uVibeMode);
    controls.vibeVoicing = static_cast<int>(value(uVibeVoicing));
    const double upper = std::min(20000., .45 * sampleRate);
    PlotFrequencyAxis(g, plot, upper, "-30 / +6 dB");
    std::array<float, 129> centerDb{};
    for (double lamp : shinEi ? std::array<double, 3>{0., .5, 1.} : std::array<double, 3>{-1.28 * depth, 0., 1.28 * depth})
    {
      const bool center = lamp == (shinEi ? .5 : 0.);
      curve([&](double t) {
        const double hz = 20. * std::pow(upper / 20., t);
        return 20. * std::log10(std::max(1.e-9, effect_preview::VibeMagnitude(hz, lamp, controls, sampleRate)));
      }, -30., 6., color.WithOpacity(center ? 1.f : .35f), center ? 1.8f : 1.f);
      if (center)
        for (int i = 0; i < 129; ++i)
        {
          const double hz = 20. * std::pow(upper / 20., i / 128.);
          centerDb[i] = static_cast<float>(20. * std::log10(std::max(1.e-9, effect_preview::VibeMagnitude(hz, lamp, controls, sampleRate))));
        }
    }
    PlotFrequencyCurve(g, centerDb.data(), 129);
  }
  else if (effect == SlotEffect::Phaser || effect == SlotEffect::Flanger)
  {
    const bool flange = effect == SlotEffect::Flanger;
    const int flangerMode = static_cast<int>(value(uFlangerMode));
    if (flange)
      text.Set(flangerMode == 1 ? "Comb sweep | Jet +" : flangerMode == 2 ? "Comb sweep | Jet -" : "Comb sweep");
    else
      text.SetFormatted(64, "%d-stage sweep", std::array<int,4>{4,6,8,12}[std::clamp(static_cast<int>(value(uPhaserStages)),0,3)]);
    caption(text.Get());
    UtilityControls controls;
    for (int i=0;i<5;++i) controls.modulation[i]=value(uModRate+i);
    controls.extra.flangerDelay=value(uFlangerDelay); controls.extra.phaserStages=value(uPhaserStages);
    controls.flangerMode = flangerMode;
    if (flange) PlotDetail(g,plot,controls.flangerMode > 0
      ? (controls.flangerMode == 1 ? "Jet + | positive feedback | exponential sweep to 0.15 ms" : "Jet - | negative feedback | exponential sweep to 0.15 ms")
      : character > .5 ? "Negative feedback also darkens (12k > 3k)" : "Frozen sweep phases | small-signal response");
    else
    {
      const double low = std::min(.35 * sampleRate, 650. * std::exp2(-depth * 2.2 + character));
      const double high = std::min(.35 * sampleRate, 650. * std::exp2(depth * 2.2 + character));
      text.SetFormatted(80, "Allpass sweep %.0f - %.0f Hz | 4 phases", low, high); PlotDetail(g,plot,text.Get());
    }
    const double upper=std::min(20000.,.45*sampleRate);
    PlotFrequencyAxis(g,plot,upper,"-30 / +12 dB");
    std::array<float, 129> activeDb{};
    for (double phase : {0.,.5,.75,.25})
    {
      curve([&](double t) {
        const double hz=20.*std::pow(upper/20.,t);
        return 20.*std::log10(std::max(1.e-9,effect_preview::ModulationMagnitude(effect,hz,phase,controls,sampleRate)));
      },-30.,12.,color.WithOpacity(phase==.25 ? 1.f : .25f),phase==.25 ? 1.8f : 1.f);
      if (phase == .25)
        for (int i = 0; i < 129; ++i)
        {
          const double hz = 20. * std::pow(upper / 20., i / 128.);
          activeDb[i] = static_cast<float>(20. * std::log10(std::max(1.e-9, effect_preview::ModulationMagnitude(effect, hz, phase, controls, sampleRate))));
        }
    }
    PlotFrequencyCurve(g, activeDb.data(), 129);
  }
  else if (effect == SlotEffect::HarmonicTremolo)
  {
    const bool brownface = static_cast<int>(value(uHarmonicTremMode)) == 1;
    const double spread = value(uModSpread) * .01;
    caption(brownface ? "Brownface 6G9 | phase-notch tremolo" : "Bass and treble in turn");
    text.SetFormatted(96, brownface
      ? "Bright: treble | faint: bass | 2-pole RC phase notch around %.0f Hz"
      : "Bright: treble | faint: bass | split %.0f Hz", value(uHarmonicCrossover));
    PlotDetail(g,plot,text.Get());
    const double mix = value(uModMix) * .01, shape = 1. + 5. * character;
    const auto band = [&](double sign, double phaseOff) {
      return [=](double t) {
        const double swing = std::tanh(shape * std::sin(2. * grid_fx::pi * (t * 2. * rate + phaseOff))) / std::tanh(shape);
        return 1. - mix * depth * .5 * (1. + sign * swing);
      };
    };
    if (spread > .01)
      curve(band(-1., .5 * spread), 0., 1.1, ampColor.WithOpacity(.6f), 1.1f);
    curve(band(1., 0.), 0., 1.1, color.WithOpacity(.35f));
    curve(band(-1., 0.), 0., 1.1, color);
    timeLabel(2., spread > .01 ? "Band gain 0 - 100% | amber: right" : "Band gain 0 - 100%");
  }
  else if (effect == SlotEffect::Tremolo)
  {
    UtilityControls controls;
    for (int i = 0; i < 5; ++i) controls.modulation[i] = value(uModRate + i);
    controls.tremoloMode = static_cast<int>(value(uTremoloMode));
    const bool optical = controls.tremoloMode == 1;
    const bool envelope = controls.tremoloMode == 0 && value(uTempoSync) < .5 && character > 0.;
    const double spread = value(uModSpread) * .01;
    caption(optical ? "Optical photocell gain" : envelope ? "Gain + envelope modulation" : "Gain modulation");
    const auto gain = [&](double t, double speed, double phaseOff = 0.) {
      return effect_preview::TremoloTargetGain(t * 2. * speed + phaseOff, controls, speed);
    };
    PlotDetail(g,plot,optical ? "Optical photocell response (12 ms rise / 32 ms fall); faint: raw target."
      : envelope ? "0 - 100% gain | faint: loud-note rate" : "0 - 100% gain | includes dry/wet mix");
    if (optical)
    {
      // Show raw target faintly and slewed photocell gain (12 ms rise / 32 ms fall) brightly.
      curve([&](double t) { return gain(t, rate); }, 0., 1.1, color.WithOpacity(.25f), 1.f);
      for (bool right : {true, false})
      {
        if (right && spread <= .01) continue;
        const double phaseOff = right ? .5 * spread : 0.;
        constexpr int n = 200;
        std::array<float, n> samples{};
        const double dt = 2. / (n - 1);
        const double rise = 1. - std::exp(-dt / .012), fall = 1. - std::exp(-dt / .032);
        double cell = gain(0., rate, phaseOff);
        for (int warm = 0; warm < n; ++warm)
        {
          const double target = gain(warm / static_cast<double>(n - 1), rate, phaseOff);
          cell += (target > cell ? rise : fall) * (target - cell);
        }
        for (int i = 0; i < n; ++i)
        {
          const double target = gain(i / static_cast<double>(n - 1), rate, phaseOff);
          cell += (target > cell ? rise : fall) * (target - cell);
          samples[i] = plot.B - plot.H() * static_cast<float>(std::clamp(cell / 1.1, 0., 1.));
        }
        PlotSamples(g, plot, n, [&](int i) { return samples[i]; }, right ? ampColor : color, 1.5f);
      }
    }
    else
    {
      if (envelope) curve([&](double t) { return gain(t, rate*(1.+character*3.)); },0.,1.1,color.WithOpacity(.25f));
      if (spread > .01) curve([&](double t) { return gain(t, rate, .5 * spread); }, 0., 1.1, ampColor.WithOpacity(.75f), 1.2f);
      curve([&](double t) { return gain(t, rate); }, 0., 1.1, color);
    }
    timeLabel(2., spread > .01 ? "Gain 0 - 100% | amber: right" : optical ? "Photocell gain 0 - 100%" : "Gain 0 - 100%");
  }
  else
  {
    const bool vibrato = effect == SlotEffect::Vibrato;
    const bool threeVoice = !vibrato && value(uChorusVoices) >= .5;
    const double center = vibrato ? 8. : value(uChorusDelay);
    const double excursion = 6.;
    const double riseSec = vibrato ? value(uVibratoRise) * .001 : 0.;
    const bool onset = vibrato && value(uVibratoRetrigger) >= .5;
    // Rate x Depth sets the detune: pitch ratio = 1 - d(delay)/dt.
    const double cents = effect_preview::SweepCents(excursion * .001 * depth, rate, 1. + .25 * character);
    if (vibrato && onset)
      text.SetFormatted(80, "Vibrato (Onset) | pitch +/-%.1f ct", cents);
    else if (threeVoice)
      text.SetFormatted(80, "3-voice chorus | pitch +/-%.1f ct", cents);
    else
      text.SetFormatted(80, "Delay modulation | pitch +/-%.1f ct", cents);
    caption(text.Get());
    if (vibrato) text.SetFormatted(96, "0 - 16 ms | pitch +/-%.1f ct%s", cents, riseSec > .005 ? " | Rise fades depth in" : "");
    else text.SetFormatted(96, "Base %.1f ms | pitch +/-%.1f ct%s", center, cents, threeVoice ? " | 3 voices offset by 120 deg" : "");
    PlotDetail(g,plot,text.Get());
    const auto wobble = [&](double phase) {
      return (1. - .25 * character) * std::sin(2. * grid_fx::pi * phase)
             + .25 * character * std::sin(4. * grid_fx::pi * phase + .7);
    };
    if (threeVoice)
    {
      // Additional voices match SlotTimeEffects::SlotChorus (+1/3 & +2/3 phase, 0.85/0.7 depth, +2.3/+1.1 ms).
      curve([&](double t) { return center + 2.3 + excursion * depth * .85 * wobble(t * 2. * rate + 1. / 3.); },
            0., 42., color.WithOpacity(.4f), 1.f);
      curve([&](double t) { return center + 1.1 + excursion * depth * .70 * wobble(t * 2. * rate + 2. / 3.); },
            0., 42., ampColor.WithOpacity(.4f), 1.f);
    }
    for (bool right : {true, false})
    {
      if (right && effect != SlotEffect::Chorus) continue;
      const double spread = right ? .005 * value(uChorusSpread) : 0.;
      curve([&](double t) {
        const double env = riseSec > .001 ? std::min(1., (t * 2.) / riseSec) : 1.;
        return center + excursion * depth * env * wobble(t * 2. * rate + spread);
      }, 0., vibrato ? 16. : 42.,
      right ? ampColor : color);
    }
    timeLabel(2., vibrato ? "Delay 0 - 16 ms" : "Delay 0 - 42 ms");
  }
  return true;
}
} // namespace grid_ui
