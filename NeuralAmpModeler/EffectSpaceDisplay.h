#pragma once
#include "EffectPreview.h"
#include "ImpulseProbe.h"
#include "dsp/reverb/PedalReverb.h"
#include "dsp/reverb/SpaceReverb.h"

namespace grid_ui
{
// Cosmic Echo's measured wet response to one impulse (ImpulseProbe), on a dB scale
// over a 2, 4 or 10 second window, above the base delay-line sketch. Separate spikes are
// distinct echoes; Warp spreads them, Density and Feedback blur them into a smooth
// wash. Until the current measurement arrives, the previous one is shown dimmed.
template<class Value>
void DrawCosmicSetup(IGraphics& g, const IRECT& plot, Value value, const ImpulseProbe::Result& measured, bool current, double rate)
{
  const int style=std::clamp(static_cast<int>(value(uCosmicStyle)),0,effect_modes::cosmicCount-1);
  const auto plan=effect_preview::Cosmic(value(uCosmicTime),value(uCosmicWarp),style,rate);
  // No subtitles: the hover help explains both views and their scales. The gap between the
  // charts holds the upper chart's time labels.
  const double longest=*std::max_element(plan.seconds.begin(),plan.seconds.begin()+plan.count);
  const double horizon=effect_preview::TimeHorizon(longest*1.03);
  const auto split=[&](float bottom, IRECT& top, IRECT& below) {
    const float middle=plot.T+std::round((bottom-plot.T)*.58f);
    top=IRECT(plot.L,plot.T,plot.R,middle);
    below=IRECT(plot.L,middle+18.f,plot.R,bottom);
  };
  const auto lineX=[&](const IRECT& r) { return [&r,horizon](double t) { return r.L+r.W()*static_cast<float>(t/horizon); }; };
  IRECT response, lines;
  split(plot.B,response,lines);
  WDL_String text;
  PlotTitle(g,plot,delayColor,"Measured echo response / delay lines");
  PlotDetail(g,plot,"Measured response above; delay-line network below. Hover each view for details.");
  PlotRegionDetail(g,IRECT(plot.L,plot.T,plot.R,response.B+7.f),
    "Measured wet impulse, relative to its strongest peak (0 to -48 dB). Warp spreads echoes; Density fills the tail.");
  const bool modern=style>=static_cast<int>(effect_modes::CosmicStyle::AuroraHall);
  if (style==static_cast<int>(effect_modes::CosmicStyle::PhotonPlate)) text.Set("Eight input-diffuser lines (blue) feed two cross-coupled tank halves (orange). Each half contains two allpasses and two main delays. Seven output taps per channel observe the tank; markers show full line lengths.");
  else if (style==static_cast<int>(effect_modes::CosmicStyle::Pulsar)) text.Set("Four stereo echo stages (blue) and their short diffusers (orange). The full pattern passes through all stages; feedback crosses stereo channels at the end. Markers show individual line lengths.");
  else if (style==static_cast<int>(effect_modes::CosmicStyle::Nebula)) text.Set("Eight long-tank lines (blue) and eight short-tank lines (orange). Density scatters energy and couples the tanks. Markers show line lengths, not a measured decay time.");
  else if (grid_cosmic::IsReflectionSpace(style)) text.Set("Blue marks the stereo reflection pair and six input diffusers. Orange marks the eight recirculating tail delays. The first reflections are tapped partway along the blue pair.");
  else if (modern) text.Set("Eight main delays and eight short diffusers at their base times. Blue marks main loops; orange marks diffusers. Density adds scattering and diffusion; halos show Modulation.");
  else text.SetFormatted(320,"%d delay lines at their base times. Connections show Density; halos show Modulation. Colours identify network groups; coincident lines share a mark.",plan.count);
  PlotRegionDetail(g,IRECT(plot.L,response.B+7.f,plot.R,grid_layout::plotFooterBottom),text.Get());
  PlotGrid(g,response);
  if(measured.valid) PlotTimeMarks(g,response,[&](double t) { return response.L+response.W()*static_cast<float>(t/measured.seconds); });
  g.DrawLine(border,response.L,response.B,response.R,response.B);
  if(measured.valid)
  {
    float loudest=0.f;
    for(const float peak : measured.peak) loudest=std::max(loudest,peak);
    const auto y=[&](float peak) {
      const double db=20.*std::log10(std::max(1.e-9,static_cast<double>(peak/std::max(loudest,1.e-9f))));
      return response.B-response.H()*static_cast<float>(std::clamp(1.-db/ImpulseProbe::floorDb,0.,1.));
    };
    const float width=response.W()/ImpulseProbe::bins, opacity=current ? 1.f : .35f;
    g.PathClear();
    for(int i=0;i<ImpulseProbe::bins;++i)
    {
      const float x=response.L+width*i, top=y(measured.peak[i]);
      g.PathRect(IRECT(x,top,x+width,response.B));
    }
    g.PathFill(IPattern(delayColor.WithOpacity(.25f*opacity)));
    g.PathClear();
    for(int i=0;i<ImpulseProbe::bins;++i)
    {
      const float cx=response.L+width*(i+.5f), top=y(measured.peak[i]);
      if(i==0) g.PathMoveTo(cx,top);
      else g.PathLineTo(cx,top);
    }
    g.PathStroke(IPattern(delayColor.WithOpacity(opacity)),1.5f);
  }
  if(!current)
    g.DrawText(Text(13.f,muted,EAlign::Center),"Measuring...",IRECT(response.L,response.T,response.R,response.T+20));
  if(measured.valid)
  {
    text.SetFormatted(16,"%.0f s",measured.seconds);
    const float top=response.B+grid_layout::timeLabelGap;
    DrawTimeLabel(g,IRECT(response.R-kTimeLabelWidth,top,response.R,top+grid_layout::timeLabelHeight),text.Get());
  }

  // Restore the original network sketch underneath the measured response. Its
  // shorter time axis shows base line lengths, not every repeat in the wet tail.
  const double density=value(uCosmicDensity)*.01;
  const double motion=(500./48000.)*std::pow(value(uCosmicMotion)*.01,2.);
  const int lineMarks=PlotTimeMarks(g,lines,lineX(lines));
  g.DrawLine(border,lines.L,lines.B,lines.R,lines.B);
  for(int i=0;i<plan.count;++i)
  {
    const float x=lines.L+lines.W()*static_cast<float>(plan.seconds[i]/horizon);
    const float height=lines.H()*static_cast<float>(.3+.5*density);
    const int group=modern ? i/8 : style==static_cast<int>(effect_modes::CosmicStyle::Centaurus) || style==static_cast<int>(effect_modes::CosmicStyle::GreatAnnihilator) ? (i/4)%2 : i%2;
    const auto ink=group ? ampColor : delayColor;
    const double lineMotion=modern ? std::min(motion,.01*std::max(0.,plan.seconds[i]-1./rate)) : motion;
    const float spread=std::clamp(static_cast<float>(lines.W()*lineMotion/horizon),0.f,12.f);
    if(spread>0. && !(grid_cosmic::IsReflectionSpace(style) && i<2)) g.FillRect(ink.WithOpacity(.12f),IRECT(std::max(lines.L,x-spread),lines.B-height,std::min(lines.R,x+spread),lines.B));
    g.DrawLine(ink,x,lines.B,x,lines.B-height,nullptr,2.f);
    if(i && density>.01)
    {
      const float previous=lines.L+lines.W()*static_cast<float>(plan.seconds[i-1]/horizon);
      g.DrawLine(delayColor.WithOpacity(static_cast<float>(density*.3)),previous,lines.B-height,x,lines.B-height*.55f);
    }
  }
  // Colours identify network groups; they are not direct left/right output taps. Without
  // marks the chart keeps the footer row for its span.
  text.SetFormatted(32,"%.0f ms",horizon*1000.);
  if(!lineMarks) PlotFooter(g,plot,"",text.Get());
}

template<class Value>
void DrawSpaceSetup(IGraphics& g, SlotEffect effect, const IRECT& plot, IColor color, Value value, double rate = 48000.)
{
  const bool spring=effect==SlotEffect::SpringReverb, shimmer=effect==SlotEffect::ShimmerReverb;
  const bool plate=effect==SlotEffect::AirPlate, hall=effect==SlotEffect::AirHall, space=effect==SlotEffect::GalacticSpace;
  const bool pedal=plate || hall || space;
  const bool frozen=shimmer && value(uShimmerFreeze)>=.5;
  const bool dispersiveSpring=spring && value(uSpringTank)>=.5;
  const double resScale=plate ? 1.+.55*(1.-value(uAirPlateResolution)*.01)
                      : hall ? 1.+.55*(1.-value(uAirHallResolution)*.01)
                      : space ? grid_reverb::SpaceReverb::ResolutionScale(value(uSpaceResolution)) : 1.;
  const double size=spring || shimmer ? 1.
                  : space ? grid_reverb::SpaceReverb::SizeScale(value(uSpaceSize))*resScale
                  : pedal ? resScale : value(uReverbSize)*.01;
  const double decay=spring ? value(uSpringDecay)
                   : shimmer ? value(uShimmerDecay)
                   : plate ? .42*std::exp2(.048*value(uAirPlateSustain))
                   : hall ? .72*std::exp2(.044*value(uAirHallSustain))
                   : space ? grid_reverb::SpaceReverb::DecaySeconds(value(uSpaceReplace))
                   : value(uReverbDecay);
  const double pre=spring ? value(uSpringPredelay)*.001
                 : shimmer || hall || space ? 0.
                 : value(plate ? uAirPlatePredelay : uReverbPredelay)*.001;
  const double motion=space ? value(uSpaceDetune)*.01
                    : spring ? value(uSpringDrip)*.01
                    : pedal ? (plate ? .08 : .14)
                    : value(shimmer ? uShimmerMod : uReverbMotion)*.01;
  using HallReflections = grid_reverb::HallReflections;
  const double hallPosition=hall ? value(uAirHallPosition)*.01 : 0.;
  const double early=hall ? value(uAirHallEarly)*.01 : (plate || space) ? 0.
                   : effect==SlotEffect::RoomReverb ? .8 : spring ? .45+.45*value(uSpringDwell)*.01 : .4;
  WDL_String text;
  if(plate) text.SetFormatted(64,"Pedal Plate | %.1f s decay",decay);
  else if(hall) text.SetFormatted(64,"Guitar Hall | %.1f s decay",decay);
  else if(space) text.SetFormatted(64,"Space Reverb | %.1f s target decay",decay);
  else if(frozen) text.Set("Shimmer | frozen tail");
  else if(shimmer) text.Set("Decay / pitch layers");
  else if(spring) text.Set(dispersiveSpring ? "Spring | Dispersive chirp" : "Spring | Classic tank");
  else text.Set("Decay by frequency");
  PlotTitle(g,plot,color,text.Get());
  if(shimmer) text.Set("Bloom fades each note into the reverb: the fill rises over the swell. The fill sketches the wet envelope over time; the bars at right show pitch intervals in semitones. Freeze holds the tail.");
  else if(spring) text.Set(dispersiveSpring
    ? "Dispersive allpass chirp: Drip stretches treble splash behind bass; Dwell drives the excitation."
    : "Classic spring tank: Dwell excites initial reflections; Drip adds metallic splash.");
  if(spring || shimmer) PlotDetail(g,plot,text.Get());
  const IRECT field=plot;
  const double horizon=effect_preview::TimeHorizon(std::max(.25,decay+pre));
  const double onset=pre;
  const auto timeX=[&](double t) {
    return field.L+field.W()*static_cast<float>(std::log1p(std::max(0.,t)/.025)/std::log1p(horizon/.025));
  };
  const int marks=PlotTimeMarks(g,field,timeX);
  // Bloom's swell after a pick from silence (grid_hq::Shimmer::SwellGain), in dB.
  const double bloom=shimmer && !frozen ? value(uShimmerBloom) : 0.;
  const double spaceBloom=space ? grid_reverb::SpaceReverb::BloomSpanSeconds(value(uSpaceSize),value(uSpaceResolution)) : 0.;
  const auto bloomDB=[&](double t) {
    if(bloom>0.) return 20.*std::log10(std::max(1.e-3,grid_hq::Shimmer::SwellGain(bloom,t-onset)));
    if(spaceBloom>0.)
    {
      const double u=std::clamp(t/spaceBloom,0.,1.);
      return 20.*std::log10(std::max(.08,u*u*(3.-2.*u)));
    }
    return 0.;
  };
  const double earlySpan=shimmer ? .0338 * grid_hq::Shimmer::DiffusionScale(value(uShimmerBloom))
                                 : hall ? HallReflections::ArrivalSeconds(HallReflections::kTaps.back(),hallPosition)
                                 : plate ? .012*resScale
                                 : space ? .012*size
                                 : .055*size*(effect==SlotEffect::HallReverb ? 2. : 1.);
  const double tailOnset=hall ? grid_reverb::PedalReverb::kHallFirstTankDelay*resScale : earlySpan*.7;
  const double lateStart=space ? 0. : std::min(horizon*.45,onset+tailOnset);
  // Algorithmic & Jot FDN reverbs: nominal decay guides per band.
  const bool banded=!spring && !shimmer;
  const bool fdn=effect==SlotEffect::RoomReverb || effect==SlotEffect::HallReverb || pedal;
  const double damping=plate ? 6900. : hall ? 1350.*std::exp2(.028*value(uAirHallTone))
                     : space ? grid_reverb::SpaceReverb::BrightnessHz(value(uSpaceBrightness),
                                 grid_reverb::SpaceReverb::ClockHz(rate, value(uSpaceResolution)))
                     : value(uReverbTone);
  const double highHz=fdn ? damping*1.01 : 5000.;
  const double bassRatio=effect==SlotEffect::HallReverb ? .01*value(uHallBassDecay)
                        : effect==SlotEffect::RoomReverb ? .01*value(uRoomBassDecay) : 1.;
  const double lowDecay=space ? decay*grid_reverb::SpaceReverb::kLowDecayRatio
                      : pedal ? decay/(plate ? 1.70 : 1.35)
                      : banded ? effect_preview::ReverbDecay(effect,100.,decay,size,damping,rate,bassRatio) : decay;
  const double highDecay=space ? decay*grid_reverb::SpaceReverb::kHighDecayRatio
                       : pedal ? decay/2.20
                       : banded ? effect_preview::ReverbDecay(effect,highHz,decay,size,damping,rate,bassRatio) : decay;
  if(banded)
  {
    if(space) text.SetFormatted(112,"Bloom %.0f ms | Amber <%.0f Hz %.1f s | gray >%.1fk %.1f s",
                                spaceBloom*1000.,grid_reverb::SpaceReverb::kBassHz,lowDecay,damping/1000.,highDecay);
    else if(fdn) text.SetFormatted(96,"Amber <200 Hz %.1f s | gray >%.1fk %.1f s%s",lowDecay,damping/1000.,highDecay,hall ? " | amber bars: early" : "");
    else text.SetFormatted(80,"Fill: mid | gray: 5 kHz decays in %.1f s",highDecay);
    PlotDetail(g,plot,text.Get());
  }
  constexpr int points=65;
  const IRECT late(timeX(lateStart),field.T,field.R,field.B);
  std::array<float,points> top{},low{},high{};
  const auto tailX=[&](int i) { return late.L+late.W()*i/(points-1); };
  for(int i=0;i<points;++i)
  {
    const float x=tailX(i);
    const double t=.025*std::expm1(std::log1p(horizon/.025)*(x-field.L)/field.W());
    const double swell=bloomDB(t);
    const double envelope=frozen ? 1.
        : std::clamp((60.+effect_preview::TailDB(t-lateStart,decay)+swell)/60.,0.,1.);
    const float y=top[i]=field.B-field.H()*static_cast<float>((frozen ? .8 : .9)*envelope);
    if(motion>.01 && i%4==0)
      g.FillCircle(color.WithOpacity(.2f),std::clamp(x+static_cast<float>(motion*3.*std::sin(i)),field.L,field.R),y,2.f);
    if(banded)
    {
      const auto band=[&](double seconds) {
        return field.B-field.H()*static_cast<float>(.9*std::clamp((60.+effect_preview::TailDB(t-lateStart,seconds)+swell)/60.,0.,1.));
      };
      low[i]=band(lowDecay);
      high[i]=band(highDecay);
      continue;
    }
    const double toneRatio=spring ? std::clamp(value(uReverbTone)/12000.,.15,1.) : .35;
    const double darkEnv=frozen ? 1. : std::clamp((60.+effect_preview::TailDB(t-lateStart,decay*toneRatio)+swell)/60.,0.,1.);
    const float dark=field.B-field.H()*static_cast<float>((frozen ? .8 : .9)*darkEnv);
    if(i%3==0) g.FillCircle(muted,x,dark,.8f);
  }
  g.PathClear();
  g.PathMoveTo(late.L,field.B);
  for(int i=0;i<points;++i) g.PathLineTo(tailX(i),top[i]);
  g.PathLineTo(late.R,field.B); g.PathClose(); g.PathFill(IPattern(color.WithOpacity(.16f)));
  PlotSamples(g,late,points,[&](int i){ return top[i]; },color.WithOpacity(.75f),1.2f);
  if(fdn) PlotSamples(g,late,points,[&](int i){ return low[i]; },ampColor.WithOpacity(.8f),1.2f);
  if(banded) PlotSamples(g,late,points,[&](int i){ return high[i]; },muted,1.2f);
  if(hall && early>.005)
  {
    const double level=1.6*early*HallReflections::DistanceGain(hallPosition);
    for(const auto& tap : HallReflections::kTaps)
    {
      const double t=std::min(horizon,HallReflections::ArrivalSeconds(tap,hallPosition));
      const float x=timeX(t), h=field.H()*static_cast<float>(level*std::hypot(tap.gain[0],tap.gain[1]));
      const auto ink=std::abs(tap.gain[0]) > std::abs(tap.gain[1]) ? ampColor : color;
      g.DrawLine(ink.WithOpacity(.85f),x,field.B,x,field.B-h,nullptr,1.5f);
    }
  }
  else if(early>.005 && !frozen)
  {
    for(int i=0;i<9;++i)
    {
      const double t=std::min(horizon,onset+earlySpan*(.15+i*.1));
      const double swell=std::clamp(1.+bloomDB(t)/60.,0.,1.);
      const float x=timeX(t), height=field.H()*static_cast<float>(early*(.8-.055*i)*swell);
      g.DrawLine(ampColor.WithOpacity(.85f),x,field.B,x,field.B-height,nullptr,1.5f);
      // Dispersive spring chirps treble behind bass on each reflection, stretched by Drip.
      if(dispersiveSpring && motion>.02)
      {
        const float chirpX=timeX(std::min(horizon,t+.004+.018*motion));
        g.DrawLine(delayColor.WithOpacity(.55f),x,field.B-height*.7f,chirpX,field.B-height*.45f,nullptr,1.2f);
      }
    }
  }
  g.DrawLine(border,field.L,field.B,field.R,field.B);
  if(shimmer && !frozen && value(uShimmerAmount)>0. && std::abs(value(uShimmerPitch))>.1)
  {
    const double pitch=value(uShimmerPitch),gain=std::min(1.,1.5*value(uShimmerAmount)*.01);
    const float left=field.R-58.f,right=field.R-30.f,center=field.MH();
    const auto semitoneY=[&](double semitones) { return center-field.H()*.48f*static_cast<float>(std::clamp(semitones/48.,-1.,1.)); };
    g.DrawLine(muted,left,center,right,center,nullptr,1.5f);
    double level=1.;
    for(int layer=1;layer<=4 && std::abs(layer*pitch)<=48.;++layer)
    {
      level*=gain;
      const float y=semitoneY(layer*pitch);
      g.DrawLine(color.WithOpacity(static_cast<float>(std::clamp(.2+3.*level,.2,1.))),left,y,right,y,nullptr,2.f);
      text.SetFormatted(16,"%+.0f",layer*pitch);
      g.DrawText(Text(11.f,muted),text.Get(),IRECT(right+3.f,y-6.f,field.R,y+6.f));
    }
  }
  if(spring) text.Set(dispersiveSpring ? "Dispersive chirp + decay | log time" : "Reflections + decay | log time");
  else if(shimmer && bloom>0.) text.SetFormatted(80,"Swell %.1f s | decay + pitch layers",3.9*grid_hq::Shimmer::SwellSeconds(bloom));
  else if(shimmer) text.Set("Decay + pitch layers | log time");
  else if(space) text.SetFormatted(80,"Bloom %.0f ms | low %.1f s | high %.1f s",spaceBloom*1000.,lowDecay,highDecay);
  else if(fdn) text.SetFormatted(80,"Low %.1f s | high %.1f s",lowDecay,highDecay);
  else text.SetFormatted(80,"Mid %.1f s | 5 kHz %.1f s",decay,highDecay);
  WDL_String end;
  if(marks) end.Set("log time"); else end.SetFormatted(32,"%.1f s (log)",horizon);
  PlotFooter(g,plot,text.Get(),end.Get());
}
} // namespace grid_ui
