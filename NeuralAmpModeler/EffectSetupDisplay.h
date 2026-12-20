#pragma once
#include "EffectPreview.h"
#include "SlotStereoModule.h"
#include "ExpandedDelayDisplay.h"
#include "dsp/Granulator.h"

namespace grid_ui
{
template<class Value>
bool DrawEffectSetup(IGraphics& g, SlotEffect effect, const IRECT& plot, IColor color,
                     Value value, double tempo, double rate, float livePedal = -1.f)
{
  const auto caption = [&](const char* text) { PlotTitle(g,plot,color,text); };
  const auto foot = [&](const char* text) { PlotFooter(g,plot,text); };
  const auto line = [&](double x1, double y1, double x2, double y2, IColor ink, float width = 1.5f) {
    g.DrawLine(ink, plot.L + plot.W() * static_cast<float>(std::clamp(x1, 0., 1.)),
                    plot.B - plot.H() * static_cast<float>(std::clamp(y1, 0., 1.)),
                    plot.L + plot.W() * static_cast<float>(std::clamp(x2, 0., 1.)),
                    plot.B - plot.H() * static_cast<float>(std::clamp(y2, 0., 1.)), nullptr, width);
  };
  const auto curve = [&](auto function, IColor ink) {
    const auto mapY = [&](double v) { return plot.B - plot.H() * static_cast<float>(std::clamp(v, 0., 1.)); };
    g.PathClear();
    g.PathMoveTo(plot.L, mapY(function(0.)));
    for (int i = 1; i <= 160; ++i)
    {
      const double x = i / 160.;
      g.PathLineTo(plot.L + plot.W() * static_cast<float>(x), mapY(function(x)));
    }
    g.PathStroke(IPattern(ink), 1.5f);
  };
  WDL_String text;
  if (effect == SlotEffect::Wah)
  {
    UtilityControls wah;
    for (int i=0;i<5;++i) wah.wah[i]=value(uWahPosition+i);
    if (livePedal >= 0.f) wah.wah[0] = std::clamp(static_cast<double>(livePedal) * 100., 0., 100.);
    wah.wahVoicing = std::clamp(static_cast<int>(value(uWahVoicing)), 0, 2);
    const char* voicings[]{"Classic", "Crybaby", "Vox"};
    const double center=effect_preview::WahCenter(wah,rate),upper=std::min(20000.,.45*rate);
    const int cc = static_cast<int>(std::lround(value(uWahCC)));
    if (cc > 0) text.SetFormatted(80,"Wah | %s | peak %.0f Hz | CC %d",voicings[wah.wahVoicing],center,cc);
    else text.SetFormatted(80,"Wah | %s | peak %.0f Hz",voicings[wah.wahVoicing],center);
    caption(text.Get());
    PlotDetail(g,plot,"Position / register move peak; Q narrows it; Voicing sets skirt and taper");
    PlotFrequencyAxis(g,plot,upper,"-24 / +24 dB");
    g.DrawText(Text(10.f, muted), "+24", IRECT(plot.L + 2.f, plot.T, plot.L + 28.f, plot.T + 11.f));
    g.DrawText(Text(10.f, muted), "-24", IRECT(plot.L + 2.f, plot.B - 11.f, plot.L + 28.f, plot.B));
    std::array<float, 161> curveDb{};
    curve([&](double x) {
      const double hz=20.*std::pow(upper/20.,x);
      return .5+20.*std::log10(std::max(1.e-9,effect_preview::WahMagnitude(hz,wah,rate)))/48.;
    },color);
    for (int i = 0; i <= 160; ++i)
    {
      const double hz = 20. * std::pow(upper / 20., i / 160.);
      curveDb[i] = static_cast<float>(20. * std::log10(std::max(1.e-9, effect_preview::WahMagnitude(hz, wah, rate))));
    }
    PlotFrequencyCurve(g, curveDb.data(), 161);
    const float peakX=plot.L+plot.W()*static_cast<float>(std::log(center/20.)/std::log(upper/20.));
    g.DrawLine(color.WithOpacity(.3f),peakX,plot.T,peakX,plot.B);
    return true;
  }
  if (effect == SlotEffect::Bitcrusher)
  {
    UtilityControls crush;
    for (int i=0;i<5;++i) crush.crusher[i]=value(uCrushBits+i);
    crush.crushDrive = value(uCrushDrive);
    crush.crushMode = static_cast<int>(value(uCrushMode));
    caption("Sample hold / quantization");
    PlotDetail(g,plot,"One 220 Hz cycle, 100% wet");
    // The classic crusher picture: the held, quantized staircase filled to zero over the dry sine.
    const auto cycle=effect_preview::CrusherReference(crush,rate);
    const size_t count=cycle.held.size();
    const auto x=[&](size_t i) { return plot.L+plot.W()*static_cast<float>(i)/static_cast<float>(count-1); };
    const auto y=[&](double v) { return plot.MH()-plot.H()*.5f*static_cast<float>(std::clamp(v,-1.,1.)); };
    g.DrawLine(muted.WithOpacity(.5f),plot.L,plot.MH(),plot.R,plot.MH());
    if (count > 1)
    {
      g.PathClear();
      for (size_t i=0;i+1<count;++i)
      {
        const float top=y(cycle.held[i]);
        g.PathRect(IRECT(x(i),std::min(top,plot.MH()),x(i+1),std::max(top,plot.MH())));
      }
      g.PathFill(IPattern(color.WithOpacity(.18f)));
      g.PathClear();
      g.PathMoveTo(x(0),y(cycle.dry[0]));
      for (size_t i=1;i<count;++i)
        g.PathLineTo(x(i),y(cycle.dry[i]));
      g.PathStroke(IPattern(muted.WithOpacity(.7f)),1.f);
      g.PathClear();
      g.PathMoveTo(x(0),y(cycle.held[0]));
      for (size_t i=0;i+1<count;++i)
      {
        g.PathLineTo(x(i+1),y(cycle.held[i]));
        if (cycle.held[i+1]!=cycle.held[i]) g.PathLineTo(x(i+1),y(cycle.held[i+1]));
      }
      g.PathStroke(IPattern(color),1.5f);
    }
    const bool cut=crush.crusher[2]<.45*rate-1.;
    if (cut && count > 1)
    {
      g.PathClear();
      g.PathMoveTo(x(0),y(cycle.wet[0]));
      for (size_t i=1;i<count;++i)
        g.PathLineTo(x(i),y(cycle.wet[i]));
      g.PathStroke(IPattern(grid_ui::text.WithOpacity(.8f)),1.2f);
    }
    PlotFooter(g,plot,"Gray: dry | fill: crushed",cut ? "Line: High cut" : "");
    return true;
  }
  UtilityControls c;
  c.sync = value(uTempoSync) >= .5; c.tempo = tempo; c.division = static_cast<int>(value(uTempoDivision));
  for (int i = 0; i < 5; ++i) c.delay[i] = value(uDelayTime + i);
  c.delayOutput = value(uDelayOutput); c.dual = {value(uDualRatio), value(uDualBalance)};
  c.pingPong = value(uDelayPingPong) >= .5;
  if (effect == SlotEffect::MultiHeadDelay || effect == SlotEffect::DiffusedDelay) c.pingPong = false;
  c.tapeHeads = static_cast<int>(value(uTapeHeads));
  c.expandedDelay[uDigitalDelayVoice - uSpaceHeads] = value(uDigitalDelayVoice);
  if (IsExpandedDelay(effect))
  {
    DrawExpandedDelaySetup(g, effect, plot, color, value, c, rate);
    return true;
  }
  if (IsDelay(effect) && effect != SlotEffect::ReverseDelay)
  {
    const auto echoes = effect_preview::Delay(effect, c, rate);
    const bool heads=effect==SlotEffect::MultiHeadDelay;
    const bool stereoHeads=heads && effect_modes::TapeHeads(c.tapeHeads).crossFeedback;
    const bool stereo=stereoHeads || c.pingPong || effect==SlotEffect::DualDelay;
    const int motion=static_cast<int>(value(uDelayMotion));
    // Delay modulation moves timing by well under a pixel at these horizons; what
    // you hear is pitch. Excursion and LFO rates follow each delay's DSP.
    const double cents=effect==SlotEffect::DiffusedDelay ? effect_preview::SweepCents(motion*.01*.0007,.31)
                      : effect==SlotEffect::AnalogDelay ? effect_preview::SweepCents(motion*.01*.0008,.67)
                      : effect==SlotEffect::TapeDelay ? effect_preview::SweepCents(motion*.01*.0015,.67,2.05)
                      : effect==SlotEffect::DigitalDelay ? effect_preview::SweepCents(motion*.01*.0017,.67)
                      : effect==SlotEffect::DualDelay ? effect_preview::SweepCents(motion*.01*.00075,.71)
                      : heads ? effect_preview::SweepCents(motion*.01*.001,.67,2.05) : 0.;
    // Digital Delay ducks only the wet output: 1 / (1 + 12 x Ducking x envelope).
    const double duck=effect==SlotEffect::DigitalDelay ? 1./(1.+12.*c.delay[3]*.01*.25) : 1.;
    const int voice=effect_preview::DigitalVoice(effect,c);
    text.Set(stereo ? "Stereo repeats" : "Wet repeats");
    if(voice>0) text.AppendFormatted(24," | %s voice",EffectChoices(uDigitalDelayVoice)[voice]);
    if(cents>.01) text.AppendFormatted(40," | modulation +/-%.1f ct",cents);
    caption(text.Get());
    PlotDetail(g,plot,"Cyan: left/shared repeats; amber: right. Thin lines show energy above 5 kHz; diffusion fills out the echoes. White ticks show ducked wet level at -12 dBFS input.");
    const IRECT chart=plot;
    const auto amplitudeY=[&](double amplitude) {
      return chart.B-chart.H()*static_cast<float>(std::clamp((20.*std::log10(std::max(1.e-9,amplitude))+60.)/72.,0.,1.));
    };
    PlotGrid(g,chart);
    const int marks=PlotTimeMarks(g,chart,[&](double t) { return chart.L+chart.W()*static_cast<float>(t/echoes.horizon); });
    const auto stem = [&](double x, double height, double treble, IColor ink, float offset) {
      const float px = std::clamp(chart.L+chart.W()*static_cast<float>(x)+offset,chart.L+2.f,chart.R-2.f);
      g.DrawLine(ink.WithOpacity(.5f),px,chart.B,px,amplitudeY(height),nullptr,4.f);
      g.DrawLine(ink,px,chart.B,px,amplitudeY(height*treble),nullptr,1.5f);
      // Ducked level while playing at -12 dBFS; the full stem returns when you stop.
      if(duck<.999) g.DrawLine(grid_ui::text,px-4.f,amplitudeY(height*duck),px+4.f,amplitudeY(height*duck),nullptr,1.5f);
    };
    // One marker per channel/tap. Shared L/R taps draw once. Diffusion clusters
    // and the M/S badges are explicitly setup cues.
    for (size_t i = 0; i < echoes.count; ++i)
    {
      const auto& tap = echoes.taps[i];
      const double x = tap.seconds / echoes.horizon;
      const bool shared=std::abs(tap.left-tap.right)<1.e-10;
      const double height=std::max(tap.left,tap.right);
      if (effect == SlotEffect::DiffusedDelay && height>0.)
      {
        const float smear=static_cast<float>(value(uDelayDiffusion)*.001);
        const float start=chart.L+chart.W()*static_cast<float>(x);
        for(int k=0;k<12;++k)
        {
          const float a=start+chart.W()*smear*k/12.f,b=std::min(chart.R,start+chart.W()*smear*(k+1)/12.f);
          if(a>=chart.R) break;
          g.FillRect(color.WithOpacity(.15f),IRECT(a,amplitudeY(height*std::exp(-k*.3)),b,chart.B));
        }
      }
      if(shared && tap.left>0.) stem(x,tap.left,tap.treble,delayColor,0.f);
      else
      {
        if(tap.left>0.) stem(x,tap.left,tap.treble,delayColor,-2.f);
        if(tap.right>0.) stem(x,tap.right,tap.treble,ampColor,2.f);
      }
    }
    g.DrawLine(border,chart.L,chart.B,chart.R,chart.B);
    if(echoes.horizon<1.) text.SetFormatted(32,"%.0f ms",echoes.horizon*1000.);
    else text.SetFormatted(32,"%.1f s",echoes.horizon);
    PlotFooter(g,plot,duck<.999 ? "Tick: ducked | -60 to +12 dB" : "Thin line: above 5 kHz | -60 to +12 dB",marks ? "" : text.Get());
    return true;
  }
  if (effect == SlotEffect::Granulator)
  {
    namespace gg = grid_granular;
    const int mode = std::clamp(static_cast<int>(value(uGranulatorMode)), 0, effect_modes::granulatorCount - 1);
    const gg::Settings settings{mode, value(uGranulatorPosition) * .01, value(uGranulatorSize), value(uGranulatorActivity) * .01,
                                value(uGranulatorShape) * .01, value(uGranulatorFilter) * .01, value(uGranulatorRepeats) * .01,
                                value(uGranulatorSpace) * .01, c.sync ? grid_tempo::Seconds(tempo, c.division) : 0.};
    const auto voicing = gg::Voice(mode);
    const bool frozen = value(uGranulatorFreeze) >= .5;
    const bool arp = voicing.sequence, burst = settings.IsBurst();
    if (burst)
      text.SetFormatted(96, "%sPick Burst | 3 grains per pick | %.0f ms apart", frozen ? "Frozen | " : "", settings.BurstPeriod() * 1000.);
    else if (c.sync)
      text.SetFormatted(96, "%s%s | one grain per %s", frozen ? "Frozen | " : "", effect_modes::granulatorNames[mode],
                        grid_tempo::names[std::clamp(c.division, 0, static_cast<int>(grid_tempo::names.size()) - 1)]);
    else
      text.SetFormatted(96, "%s%s | %s, about %.1f at once", frozen ? "Frozen | " : "", effect_modes::granulatorNames[mode],
                        voicing.regular ? "even" : "random", gg::Overlap(voicing, settings.activity));
    caption(text.Get());
    PlotDetail(g, plot, burst ? "The envelopes show the response to one example pick at the left edge. Pick again to restart the burst."
                         : arp ? "One eight-step cycle. Higher rows play higher intervals. Each envelope shows the grain length and shape."
                         : "Top: the four-second buffer, newest at right. Below: grain timing, with left pan up and right pan down. Cool colors mark unison and lower pitches, warmer colors mark higher intervals. A notch marks reverse playback.");
    // The buffer, newest audio at the right, and the span new grains read.
    const IRECT strip(plot.L, plot.T + 2.f, plot.R, plot.T + 16.f);
    g.FillRect(border.WithOpacity(.3f), strip);
    const auto span = gg::ReadSpan(settings);
    const auto ago = [&](double seconds) {
      return strip.R - strip.W() * static_cast<float>(std::clamp(seconds / gg::kBufferSeconds, 0., 1.));
    };
    g.FillRect(color.WithOpacity(.2f), IRECT(ago(span[2]), strip.T, ago(span[1]), strip.B));
    g.FillRect(color.WithOpacity(frozen ? .85f : .55f), IRECT(ago(span[1]), strip.T, std::max(ago(span[0]), ago(span[1]) + 2.f), strip.B));
    g.DrawRect(frozen ? color : muted.WithOpacity(.6f), strip);
    PlotRegionDetail(g, strip, "Buffer: the last four seconds, now at the right. The bar is the audio grains read at Position; "
                               "the faint part is how far back the mode scatters them.");
    // A sketch of the grains, from the processor's own scheduler and per-grain choices.
    const IRECT cloud(plot.L, strip.B + 6.f, plot.R, plot.B);
    PlotGrid(g, cloud);
    const bool phrase = arp || burst;
    double seconds = std::clamp(settings.size * voicing.sizeScale * .006, 1., 4.);
    const auto grains = phrase ? gg::PreviewPhrase(settings) : gg::PreviewCloud(settings, seconds);
    if (phrase) seconds = grains.back().start + std::max(grains.back().length, grains[1].start);
    const auto x = [&](double t) { return cloud.L + cloud.W() * static_cast<float>(t / seconds); };
    if (voicing.diffusion > 0.)
      g.FillRect(color.WithOpacity(static_cast<float>(.1 * voicing.diffusion)), cloud);
    const double peak = gg::Peak(settings.shape);
    const float height = cloud.H() * (arp ? .18f : .26f);
    for (size_t i = 0; i < grains.size() && i < 400; ++i)
    {
      const auto& grain = grains[i];
      // Warmth follows pitch. A notch at the right edge marks reverse playback.
      const IColor ink = grain.pitch >= 18. ? IColor(255, 250, 168, 107)
                       : grain.pitch >= 10. ? IColor(255, 238, 203, 115)
                       : grain.pitch >= 1. ? IColor(255, 157, 213, 150)
                       : grain.pitch <= -1. ? IColor(255, 164, 161, 229)
                       : IColor::LinearInterpolateBetween(IColor(255, 113, 156, 242), IColor(255, 106, 223, 173),
                                                         static_cast<float>(grain.pan));
      const double row = arp ? 1. - grain.pitch / 24. : grain.pan;
      const float centre = cloud.T + height * .5f + (cloud.H() - height) * static_cast<float>(row);
      // Reversed grains play their envelope from the far end of what they read.
      const auto shape = [&](double phase) { return .5f * height * static_cast<float>(gg::Window(std::min(phase, .999), peak)); };
      g.PathClear();
      g.PathMoveTo(x(grain.start), centre);
      for (int k = 1; k <= 24; ++k)
        g.PathLineTo(std::min(cloud.R, x(grain.start + grain.length * k / 24.)), centre - shape(k / 24.));
      for (int k = 24; k >= 0; --k)
        g.PathLineTo(std::min(cloud.R, x(grain.start + grain.length * k / 24.)), centre + shape(k / 24.));
      g.PathClose();
      g.PathFill(IPattern(ink.WithOpacity(std::abs(grain.pitch) >= 1. ? .42f : .30f)));
      g.PathStroke(IPattern(ink.WithOpacity(.75f)), 1.f);
      const float width = std::min(cloud.R, x(grain.start + grain.length)) - x(grain.start);
      if (grain.reverse && width >= 8.f)
        g.DrawLine(ink, x(grain.start) + width - 4.f, centre - 3.f, x(grain.start) + width - 7.f, centre);
      if (std::abs(grain.pitch) >= 1. && width >= 22.f)
      {
        text.SetFormatted(8, "%+.0f", grain.pitch);
        g.DrawText(Text(11.f, ink, EAlign::Center), text.Get(), IRECT(x(grain.start), centre - 7.f, x(grain.start) + width, centre + 7.f));
      }
    }
    const int marks = PlotTimeMarks(g, cloud, x);
    text.SetFormatted(32, "%.1f s", seconds);
    PlotFooter(g, plot, burst ? "One pick | three grains" : arp ? "Eight steps | higher pitch up" : "Grains over time | L up, R down",
               marks ? "" : text.Get());
    return true;
  }
  if (effect == SlotEffect::Freeze || effect == SlotEffect::Stutter || effect == SlotEffect::ReverseDelay)
  {
    const bool freeze = effect == SlotEffect::Freeze, reverse = effect == SlotEffect::ReverseDelay;
    const double window = freeze ? value(uFreezeWindow)
                          : c.sync ? 1000. * grid_tempo::Seconds(tempo, c.division)
                          : value(reverse ? uDelayTime : uStutterTime);
    const double fade = reverse ? 5. : value(freeze ? uFreezeFade : uStutterFade);
    const double duty = freeze || reverse ? 1. : value(uStutterDuty) * .01;
    const double period = effect_preview::CapturePeriod(effect, window, fade);
    if (freeze) text.SetFormatted(64, "%s | %.0f ms loop", value(uFreezeHold) >= .5 ? "Hold requested" : "Hold off", period * 1000.);
    else text.Set(reverse ? "Reverse windows" : "Slice pattern");
    caption(text.Get());
    const double overlap = std::min(.25, fade / std::max(1., window));
    const double wet = value(freeze ? uFreezeMix : reverse ? uDelayMix : uStutterMix) * .01;
    if (reverse)
    {
      // Two overlapping Hann-windowed reverse heads read captured audio backwards,
      // then recycle through Feedback and High cut.
      const double fb = std::clamp(value(uDelayFeedback) * .01, 0., .95);
      const double outputGain = std::pow(10., value(uDelayOutput) * .05);
      const double treble = std::abs(effect_preview::PoleResponse(5000., std::min(.45 * rate, value(uDelayTone)), rate));
      const double horizon = 4. * period;
      text.SetFormatted(64, "Reverse windows | %.0f ms | FB %.0f%%", window, 100. * fb);
      caption(text.Get());
      PlotDetail(g, plot, "Top: captured note. Below: two staggered Hann-windowed reverse heads (cyan & amber), repeating with Feedback and High cut.");
      const int marks = PlotTimeMarks(g, plot, [&](double t) { return plot.L + plot.W() * static_cast<float>(t / horizon); });
      const float top = plot.T + 4.f, splitY = plot.T + plot.H() * .28f, base = plot.B - 2.f;
      const auto xAt = [&](double t) { return plot.L + plot.W() * static_cast<float>(std::clamp(t / horizon, 0., 1.)); };
      // Reference input note over the first window.
      g.FillRect(muted.WithOpacity(.2f), IRECT(xAt(0.), top, xAt(period), splitY - 4.f));
      g.DrawRect(muted.WithOpacity(.65f), IRECT(xAt(0.), top, xAt(period), splitY - 4.f));
      g.DrawText(Text(11.f, muted, EAlign::Center), "input note", IRECT(xAt(0.), top, xAt(period), splitY - 4.f));
      g.DrawLine(border, plot.L, base, plot.R, base);
      const float envH = base - (splitY + 4.f);
      // Draw overlapping staggered reverse passes (head A at 0.5*period steps, head B offset by 0.5*period).
      double amp = std::clamp(wet * outputGain, 0., 1.2);
      double hf = 1.;
      for (int pass = 0; pass < 6 && amp > .02; ++pass)
      {
        const double start = (.5 + pass * .5) * period;
        if (start >= horizon) break;
        const double end = std::min(horizon, start + period);
        const bool headB = (pass % 2) == 1;
        const IColor ink = (headB ? ampColor : color).WithOpacity(static_cast<float>(std::clamp(.3 + .65 * amp, .25, .95)));
        const IRECT bump(xAt(start), base - envH * static_cast<float>(std::min(1., amp)), xAt(end), base);
        PlotCurve(g, bump, [](double p) { return .5 - .5 * std::cos(2. * grid_fx::pi * p); }, 0., 1., ink, 1.5f, 32);
        // Inner thin trace shows surviving treble above 5 kHz after High cut.
        const IRECT hfBump(xAt(start), base - envH * static_cast<float>(std::min(1., amp * hf)), xAt(end), base);
        PlotCurve(g, hfBump, [](double p) { return .5 - .5 * std::cos(2. * grid_fx::pi * p); }, 0., 1., ink.WithOpacity(.5f), .9f, 24);
        if (pass == 0)
        {
          const float arrowY = base - 8.f;
          g.DrawLine(ink, xAt(end) - 6.f, arrowY, xAt(start) + 6.f, arrowY);
          g.DrawLine(ink, xAt(start) + 6.f, arrowY, xAt(start) + 11.f, arrowY - 3.f);
          g.DrawLine(ink, xAt(start) + 6.f, arrowY, xAt(start) + 11.f, arrowY + 3.f);
        }
        if (headB) { amp *= fb; hf *= treble; }
      }
      text.SetFormatted(64, "%.0f ms", horizon * 1000.);
      PlotFooter(g, plot, "Overlapping Hann heads (cyan / amber) | thin: >5 kHz", marks ? "" : text.Get());
      return true;
    }
    // Stutter replays one slice for four windows before grabbing a new one.
    const int windows = freeze ? 3 : 4;
    PlotDetail(g,plot,freeze ? "Dry stays full; Fade in/out shape the held layer; traces show seam blend" : value(uStutterHold) >= .5 ? "Held slice | Gate + dry blend" : "Gate + dry blend | new slice every 4");
    PlotGrid(g,plot);
    const int marks=PlotTimeMarks(g,plot,[&](double t) { return plot.L+plot.W()*static_cast<float>(t/(windows*period)); });
    curve([&](double x) {
      const double phase = std::fmod(x * windows, 1.);
      const double edge = std::max(.001, std::min(overlap, .45 * duty));
      const double envelope = duty >= 1. ? 1. : .5 - .5 * std::cos(grid_fx::pi *
        std::clamp(std::min(phase / edge, (duty - phase) / edge), 0., 1.));
      if (freeze || reverse)
        return wet*(phase<1.-overlap ? 1. : (1.-phase)/overlap);
      return 1.-wet+wet*envelope;
    }, color);
    if (freeze)
      curve([&](double x) { return wet*std::max(0.,(std::fmod(x*3.,1.)-(1.-overlap))/overlap); },ampColor);
    for (int i = 0; i < windows; ++i)
    {
      const float left = plot.L + plot.W() * i / windows, right = left + plot.W() / windows;
      g.FillRect(color.WithOpacity(.08f), IRECT(right - plot.W() / windows * static_cast<float>(overlap), plot.T, right, plot.B));
    }
    if (!freeze && value(uStutterHold) < .5)
      for (float x : {plot.L + 1.f, plot.R - 1.f})
      {
        g.DrawLine(ampColor, x, plot.T, x, plot.B, nullptr, 2.f);
        g.DrawText(Text(11.f, ampColor, x < plot.MW() ? EAlign::Near : EAlign::Far), "new slice",
                   IRECT(x < plot.MW() ? x + 3.f : x - 60.f, plot.T, x < plot.MW() ? x + 60.f : x - 3.f, plot.T + 12.f));
      }
    text.SetFormatted(64,"%.0f ms",windows*period*1000.);
    WDL_String note;
    if(freeze) note.Set("Dry + held | seam blend");
    else note.Set("0 - 100% gain");
    PlotFooter(g,plot,note.Get(),marks ? "" : text.Get());
    return true;
  }
  if (effect == SlotEffect::Octaver)
  {
    caption("Octave waveforms");
    PlotDetail(g,plot,"110 Hz note: subs are flip-flop squares; Tone rounds them");
    // The tracker flips a square on each rising crossing (-1) and on every
    // second flip (-2); the subs follow the input envelope through Tone's low-pass.
    const char* labels[]{"Dry", "-1", "-2"};
    const double gain = std::pow(10., value(uOctOutput) / 20.);
    // 2-pole Butterworth SVF matches RoadmapEffects::Octaver.
    const double gSVF = std::tan(grid_fx::pi * std::min(value(uOctTone), .45 * rate) / rate);
    const double kSVF = 1.4142135623730951;
    const double a1 = 1. / (1. + gSVF * (gSVF + kSVF)), a2 = gSVF * a1, a3 = gSVF * a2;
    const int samples = static_cast<int>(rate * 4. / 110.);
    // Four cycles of a 110 Hz note, after the 22 px lane labels.
    const IRECT lanes(plot.L + 22.f, plot.T, plot.R, plot.B);
    const int marks = PlotTimeMarks(g, lanes, [&](double t) { return lanes.L + lanes.W() * static_cast<float>(t * 110. / 4.); });
    for (int layer = 0; layer < 3; ++layer)
    {
      const double level = value(uOctDry + layer) * .01 * gain;
      const float center = plot.T + plot.H() * (layer + .5f) / 3.f, height = plot.H() / 6.f - 2.f;
      g.DrawText(Text(11.f, muted), labels[layer], IRECT(plot.L, center - 7.f, plot.L + 20.f, center + 7.f));
      double ic1 = 0., ic2 = 0.;
      g.PathClear();
      for (int i = 0; i <= samples; ++i)
      {
        const double phase = 110. * i / rate;
        const double dry = std::sin(2. * grid_fx::pi * phase);
        const double square = layer == 1 ? (std::fmod(phase, 2.) < 1. ? 1. : -1.) : (std::fmod(phase, 4.) < 2. ? 1. : -1.);
        double out = dry;
        if (layer)
        {
          const double v3 = square - ic2;
          const double v1 = a1 * ic1 + a2 * v3;
          const double v2 = ic2 + a2 * ic1 + a3 * v3;
          ic1 = 2. * v1 - ic1; ic2 = 2. * v2 - ic2;
          out = v2;
        }
        const float px = plot.L + 22.f + (plot.W() - 22.f) * i / samples;
        const float py = static_cast<float>(center - height * std::clamp(level * .5 * out, -1., 1.));
        if (i == 0) g.PathMoveTo(px, py);
        else g.PathLineTo(px, py);
      }
      g.PathStroke(IPattern((layer ? color : muted).WithOpacity(level > 0. ? 1.f : .25f)), 1.f);
    }
    PlotFooter(g,plot,"Lane height = layer gain (0 - 2x)",marks ? "" : "36 ms");
    return true;
  }
  if (effect == SlotEffect::StereoModule)
  {
    const double upper = std::min(20000., .45 * rate);
    const double center = std::min(value(uStereoFrequency), .45 * rate);
    const double k = SlotStereoModule::Damping(value(uStereoBandwidth));
    const auto pole = [&](double hz) { return std::tan(grid_fx::pi * hz / rate); };
    const double cutoff = pole(value(uStereoProtect)), gCenter = pole(center);
    text.SetFormatted(96, "Stereo band | %.0f Hz | %.2f oct | %.0f%% depth", center, value(uStereoBandwidth), value(uStereoDepth));
    caption(text.Get());
    PlotDetail(g, plot, "The curve shows which frequencies feed the reflections. The center stays intact when folded to mono.");
    PlotFrequencyAxis(g, plot, upper, "Band");
    curve([&](double x) {
      const double f = pole(20. * std::pow(upper / 20., x));
      const double hp = cutoff / f, band = (f / gCenter - gCenter / f) / k;
      return .95 / std::sqrt((1. + hp * hp * hp * hp) * (1. + band * band));
    }, color);
    return true;
  }
  if (effect == SlotEffect::Doubler)
  {
    const double delay = value(uDoubleDelay), detune = value(uDoubleDetune);
    const double spread = value(uDoubleSpread) * .01, humanize = value(uDoubleHumanize) * .01;
    const double mix = value(uDoubleMix) * .01;
    text.SetFormatted(80, "Doubler | %.1f / %.1f ms | +/-%.0f ct", 4. + .5 * delay, 4. + delay, detune);
    caption(text.Get());
    PlotDetail(g, plot, "Horizontal: voice delay (0-50 ms). Vertical: detune (+/-30 ct). Shaded halo: Humanize drift; opacity: Mix; L/R tags: stereo spread.");
    const IRECT chart(plot.L + 28.f, plot.T + 4.f, plot.R - 6.f, plot.B - 4.f);
    for (const auto& [y, label] : {std::pair{chart.T, "+30"}, std::pair{chart.MH(), "0 ct"}, std::pair{chart.B, "-30"}})
    {
      g.DrawLine(border.WithOpacity(.4f), chart.L, y, chart.R, y);
      g.DrawText(Text(10.f, muted, EAlign::Far), label, IRECT(plot.L, y - 6.f, chart.L - 4.f, y + 6.f));
    }
    PlotTimeMarks(g, chart, [&](double t) { return chart.L + chart.W() * static_cast<float>(t / .05); });
    const auto xMs = [&](double ms) { return chart.L + chart.W() * static_cast<float>(std::clamp(ms / 50., 0., 1.)); };
    const auto yCt = [&](double ct) { return chart.MH() - chart.H() * .5f * static_cast<float>(std::clamp(ct / 30., -1., 1.)); };
    // Dry reference at 0 ms, 0 ct.
    g.FillCircle(muted, xMs(0.), yCt(0.), 3.5f);
    for (int voice : {0, 1})
    {
      const double ms = 4. + (voice ? delay : .5 * delay);
      const double ct = voice ? detune : -detune;
      const float vx = xMs(ms), vy = yCt(ct);
      const IColor ink = (voice ? ampColor : color).WithOpacity(static_cast<float>(.3 + .7 * mix));
      if (humanize > .01)
      {
        const float hx = chart.W() * static_cast<float>((humanize * 4.) / 50.);
        const float hy = chart.H() * static_cast<float>((humanize * 5.) / 60.);
        g.FillRoundRect(ink.WithOpacity(.18f), IRECT(std::max(chart.L, vx - hx), std::max(chart.T, vy - hy),
                                                     std::min(chart.R, vx + hx), std::min(chart.B, vy + hy)), 4.f);
      }
      g.DrawLine(ink.WithOpacity(.45f), xMs(0.), yCt(0.), vx, vy, nullptr, 1.2f);
      g.FillCircle(ink, vx, vy, 4.5f);
      WDL_String tag;
      tag.SetFormatted(16, "%s %.0f%%", voice ? "R" : "L", 50. + 50. * spread);
      g.DrawText(Text(10.f, ink), tag.Get(), IRECT(vx + 7.f, vy - 6.f, std::min(chart.R, vx + 48.f), vy + 6.f));
    }
    text.SetFormatted(64, "Mix %.0f%% | High cut %.1fk Hz", 100. * mix, value(uDoubleHighCut) / 1000.);
    PlotFooter(g, plot, text.Get(), "0 - 50 ms");
    return true;
  }
  if (effect == SlotEffect::FrequencyShifter)
  {
    caption("Successive frequency shifts");
    const int shiftMode = std::clamp(static_cast<int>(std::lround(value(uShiftMode))), 0, 3);
    const double shiftScale = (shiftMode == 1 || shiftMode == 3) ? .01 : 1.;
    const bool bipolar = shiftMode == 2 || shiftMode == 3;
    const double shift = value(uShiftFrequency) * shiftScale, side = value(uShiftSide) * .01;
    const double mix = value(uShiftMix) * .01, feedback = value(uShiftFeedback) * .01;
    // Each feedback pass shifts again by Shift, after Delay, through High cut.
    // Columns are passes; dot height is frequency, brightness is level.
    constexpr int passes = 8;
    const double cascadeUpper = std::max(1200., 880. + passes * std::abs(shift));
    PlotDetail(g,plot,bipolar
      ? "Opposite stereo shifts: colour left, amber right. Columns are feedback passes; brightness is level."
      : "Columns are successive feedback passes; height is frequency and brightness is level. Colour shifts up, amber shifts down; each pass follows Delay and High cut."); PlotGrid(g,plot);
    // Trace every pass first, then lay the columns out for the passes that are audible,
    // so low Feedback does not leave most of the chart empty.
    struct Step { int pass, sign, channel; double from, to, amplitude; };
    std::array<Step, 4 * 2 * 2 * passes> steps{};
    int count = 0, shown = 1;
    for (int partial = 1; partial <= 4; ++partial)
      for (int channel = 0; channel < (bipolar ? 2 : 1); ++channel)
      for (int sign : {1, -1})
      {
        const double weight = std::abs(shift) < 1.e-6 ? (sign > 0 ? 1. : 0.) : .5 * (1. + sign * side);
        double hz = 220. * partial, amplitude = mix;
        for (int pass = 1; pass <= passes && weight > 0.; ++pass)
        {
          const double next = std::abs(hz + sign * (channel ? -shift : shift));
          amplitude *= weight * effect_preview::LowPass(next, value(uShiftTone), rate, 1, .45) * (pass > 1 ? feedback : 1.);
          if (amplitude < .01 || next > cascadeUpper) break;
          steps[count++] = {pass, sign, channel, hz, next, amplitude};
          shown = std::max(shown, pass);
          hz = next;
        }
      }
    const auto columnX = [&](int pass) { return (pass + .5) / (shown + 1.); };
    for (int partial = 1; partial <= 4; ++partial)
    {
      const double dryHz = 220. * partial;
      line(columnX(0) - .03, dryHz / cascadeUpper, columnX(0) + .03, dryHz / cascadeUpper, muted.WithOpacity(static_cast<float>(.3 + .7 * (1. - mix))), 2.f);
    }
    for (int i = 0; i < count; ++i)
    {
      const auto& step = steps[i];
      line(columnX(step.pass - 1), step.from / cascadeUpper, columnX(step.pass), step.to / cascadeUpper,
           (bipolar ? (step.channel == 0 ? color : ampColor) : (step.sign > 0 ? color : ampColor))
             .WithOpacity(static_cast<float>(std::min(1., .15 + step.amplitude))), 1.f);
    }
    text.SetFormatted(32,"0 - %.1fk Hz",cascadeUpper/1000.);
    WDL_String legend; legend.SetFormatted(64,bipolar ? "Passes 0-%d | left colour, right amber" : "Passes 0-%d | up colour, down amber",shown);
    PlotFooter(g,plot,legend.Get(),text.Get()); return true;
  }
  return false;
}
} // namespace grid_ui
