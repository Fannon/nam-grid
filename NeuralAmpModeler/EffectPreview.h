#pragma once
#include "EffectPresentation.h"
#include "SlotDistortion.h"
#include "SlotGuitarEffects.h"
#include "dsp/BitQuantizer.h"
#include "dsp/MagneticTape.h"
#include "dsp/StateVariableFilter.h"
#include "TempoSync.h"
#include "dsp/reverb/CosmicReverb.h"
#include "dsp/reverb/ReverbCores.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

// Settled-control sketches, not measurements of live audio or hidden LFO phase.
namespace effect_preview
{
inline double TapePitchCents(double seconds, double wowPercent, double flutterPercent)
{
  const double wowMs = wowPercent * grid_tape::kWowMsPerPercent;
  const double flutterMs = flutterPercent * grid_tape::kFlutterMsPerPercent;
  constexpr double step = .00001;
  const double before = grid_tape::TransportDelayMs(seconds - step, wowMs, flutterMs);
  const double after = grid_tape::TransportDelayMs(seconds + step, wowMs, flutterMs);
  // The head reads at t - delay(t). A growing delay lowers playback pitch.
  const double playbackRate = 1. - .001 * (after - before) / (2. * step);
  return 1200. * std::log2(playbackRate);
}

struct CosmicLines { std::array<double, 16> seconds{}; int count=0; };
inline CosmicLines Cosmic(double milliseconds, double warpPercent, int style, double rate)
{
  CosmicLines plan; style=std::clamp(style, 0, effect_modes::cosmicCount-1); plan.count=grid_cosmic::LineCount(style);
  for (int i=0; i<plan.count; ++i)
    plan.seconds[i]=grid_cosmic::BaseSamples(milliseconds, warpPercent*.01, style, i, rate)/rate;
  return plan;
}
inline double DelaySeconds(const UtilityControls& c)
{ return c.sync ? grid_tempo::Seconds(c.tempo, c.division) : std::clamp(c.delay[0], 5., 4000.) * .001; }
inline double LowPass(double hz, double cutoff, double rate, int poles = 1, double limit = .4)
{
  const double a = std::exp(-2. * 3.14159265358979323846 * std::min(cutoff, limit * rate) / rate);
  const double magnitude = std::abs((1. - a) / (1. - a * std::polar(1., -2. * 3.14159265358979323846 * hz / rate)));
  return std::pow(magnitude, poles);
}
inline double DistortionTone(double hz, const UtilityControls& c, double rate)
{
  const auto z = std::polar(1., -2. * 3.14159265358979323846 * hz / rate);
  const double low = std::exp(-2. * 3.14159265358979323846 * std::min(c.distortion[2], .4 * rate) / rate);
  const double dc = std::exp(-2. * 3.14159265358979323846 * 5. / rate);
  auto wet = SlotDistortion::LinearResponse(hz, rate) * ((1. - z) / (1. - dc * z)) * ((1. - low) / (1. - low * z));
  if (c.distortionLowPreserve > 1.e-6)
  {
    const double pole = std::exp(-2. * grid_fx::pi * std::min(std::max(20., c.distortionLowPreserve), .4 * rate) / rate);
    const auto kept = std::min(1., c.distortionLowPreserve / 20.) * (1. - pole) / (1. - pole * z);
    wet = wet * (1. - kept) + kept;
  }
  const double mix = c.distortion[4] * .01;
  return std::abs(1. - mix + mix * wet) * std::pow(10., c.distortion[5] / 20.);
}
struct Echo
{
  double seconds = 0., left = 0., right = 0., treble = 0.;
};
struct Echoes
{
  std::array<Echo, 96> taps{};
  size_t count = 0;
  double horizon = 1., dry = 1.;
};
inline double TimeHorizon(double seconds)
{
  // Stable 1/2/5 windows let Time/Decay move marks instead of continuously
  // zooming the same picture to fill the panel after every small dial change.
  const double decade=std::pow(10.,std::floor(std::log10(std::max(.001,seconds))));
  if (seconds > 2. && seconds <= 4.) return 4.;
  for(double step : {1.,2.,5.,10.}) if(step*decade>=seconds) return step*decade;
  return 10.*decade;
}
inline int DigitalVoice(SlotEffect effect, const UtilityControls& c)
{ return effect == SlotEffect::DigitalDelay ? std::clamp(static_cast<int>(c.DelayOption(uDigitalDelayVoice)), 0, 2) : 0; }
inline Echoes Delay(SlotEffect effect, const UtilityControls& c, double rate)
{
  Echoes result;
  const bool dual = effect == SlotEffect::DualDelay;
  const double time = DelaySeconds(c), ratio = dual ? std::clamp(c.dual[0], .25, 2.) : 1.;
  result.horizon = TimeHorizon(4. * time * std::max(1., ratio));
  const double gain = std::pow(10., c.delayOutput / 20.), mix = std::clamp(c.delay[4] * .01, 0., 1.);
  result.dry = (1. - mix) * gain;
  const double feedback = std::clamp(c.delay[1] * .01, 0., .82);
  const double age = effect == SlotEffect::AnalogDelay ? 1. - .6 * c.delay[3] * .01 : 1.;
  const bool wideCutoff=dual || effect==SlotEffect::MultiHeadDelay || effect==SlotEffect::DiffusedDelay;
  double brightness = LowPass(5000., c.delay[2] * age, rate, effect == SlotEffect::AnalogDelay ? 2 : 1,wideCutoff ? .45 : .4);
  // Digital Delay's Rack and Lo-fi voices band-limit every pass around their converter.
  if (const int voice = DigitalVoice(effect, c); voice > 0)
  {
    const double converter = voice == 1 ? 24000. : 12000.;
    brightness *= LowPass(5000., .36 * converter, rate, 3, .45) * LowPass(5000., .45 * converter, rate, 2, .45);
  }
  const double balance = std::clamp(c.dual[1] * .01, 0., 1.);
  const double left = dual ? std::min(1., 2. * (1. - balance)) : 1.;
  const double right = dual ? std::min(1., 2. * balance) : 1.;
  const auto add = [&](double seconds, double l, double r, int passes) {
    if (seconds <= result.horizon && result.count < result.taps.size())
      result.taps[result.count++] = {seconds, l, r, std::pow(brightness, passes)};
  };
  double amplitude = mix * gain, elapsed = 0.;
  for (int repeat = 1; repeat <= 12 && amplitude > 1.e-5; ++repeat)
  {
    if (c.pingPong)
    {
      const bool onRight = repeat % 2 == 0;
      elapsed += time * (onRight ? ratio : 1.);
      add(elapsed, onRight ? 0. : amplitude * left, onRight ? amplitude * right : 0., repeat);
    }
    else
    {
      if (effect == SlotEffect::MultiHeadDelay)
      {
        const auto& pattern = effect_modes::TapeHeads(c.tapeHeads);
        const bool swap = pattern.crossFeedback && (repeat % 2 == 0);
        for (int head = 0; head < 4; ++head)
        {
          const double lg = pattern.gains[swap ? 1 : 0][head], rg = pattern.gains[swap ? 0 : 1][head];
          if (lg > 0. || rg > 0.)
            add((repeat - 1 + (head + 1) * .25) * time, amplitude * lg, amplitude * rg, repeat);
        }
      }
      else
      {
        add(repeat * time, amplitude * left, dual ? 0. : amplitude * right, repeat);
        if (dual) add(repeat * time * ratio, 0., amplitude * right, repeat);
      }
    }
    amplitude *= feedback;
  }
  return result;
}
inline double CapturePeriod(SlotEffect effect, double milliseconds, double fadeMilliseconds)
{
  const double window = milliseconds * .001;
  return effect == SlotEffect::Freeze ? window - std::min(window * .25, fadeMilliseconds * .001) : window;
}

inline std::complex<double> PoleResponse(double hz, double cutoff, double rate)
{
  const double a=std::exp(-2.*3.14159265358979323846*cutoff/rate);
  return (1.-a)/(1.-a*std::polar(1.,-2.*3.14159265358979323846*hz/rate));
}
inline double WahCenter(const UtilityControls& c, double rate)
{ return SlotWah::CenterHz(std::clamp(c.wahVoicing, 0, 2), std::clamp(c.wah[0] * .01, 0., 1.), c.wah[2] * .01, rate); }
inline double WahMagnitude(double hz, const UtilityControls& c, double rate)
{
  // Bilinear state-variable wah response (Classic bandpass, Crybaby/Vox high-pass-biased), including mix and trim.
  const int voicing = std::clamp(c.wahVoicing, 0, 2);
  const double pos = std::clamp(c.wah[0] * .01, 0., 1.);
  const double g = std::tan(3.14159265358979323846 * WahCenter(c, rate) / rate);
  const double k = 1. / SlotWah::EffectiveQ(voicing, c.wah[1], pos);
  const auto z = std::polar(1., -2. * 3.14159265358979323846 * hz / rate);
  const auto s = (1. - z) / (1. + z);
  const auto den = s * s + g * k * s + g * g;
  const auto band = g * s / den;
  const auto high = s * s / den;
  const auto wet = voicing == 1 ? (.18 + .38 * high + 1.45 * k * band)
                 : voicing == 2 ? (.26 + .42 * high + 1.35 * k * band)
                                : (.35 + 1.65 * k * band);
  const double mix = c.wah[3] * .01;
  return std::abs(1. - mix + mix * wet) * std::pow(10., c.wah[4] * .05);
}
inline double ModulationMagnitude(SlotEffect effect, double hz, double phase, const UtilityControls& c, double rate)
{
  constexpr double pi=3.14159265358979323846;
  const double depth=c.modulation[1]*.01,character=c.modulation[3]*.01,mix=c.modulation[4]*.01;
  const auto z=std::polar(1.,-2.*pi*hz/rate);
  std::complex<double> stage;
  const bool flange=effect==SlotEffect::Flanger;
  if (flange)
  {
    const int mode = std::clamp(c.flangerMode, 0, 2);
    const double wobble=(1.-.25*character)*std::sin(2.*pi*phase)+.25*character*std::sin(4.*pi*phase+.7);
    const double high = std::max(.0004, c.extra.flangerDelay * .001);
    const double seconds = mode == 0 ? high + .0025 * depth * wobble
      : high * std::exp2(-.5 * depth * std::log2(high / .00015) * (1. - std::sin(2. * pi * phase)));
    const double samples=std::max(1.,rate*seconds);
    const double whole=std::floor(samples),t=samples-whole;
    const auto interp=samples<2.
      ? std::complex<double>((1.-t))+t*z
      : (-.5*t*(1.-t)*(1.-t))/z+(1.-2.5*t*t+1.5*t*t*t)
        +(t*(.5+2.*t-1.5*t*t))*z+(-.5*t*t*(1.-t))*z*z;
    const auto delay=std::pow(z,whole)*interp;
    const double toneHz = mode == 0 ? 12000. - 9000. * character : 14000. * std::exp2(-2.65 * character);
    const auto tone=1.-character+character*PoleResponse(hz,std::min(toneHz, .45 * rate),rate);
    stage=delay*tone;
  }
  else
  {
    const double cutoff=std::min(.35*rate,650.*std::exp2(std::sin(2.*pi*phase)*depth*2.2+character));
    const double t=std::tan(pi*cutoff/rate),a=(t-1.)/(t+1.);
    stage=std::pow((a+z)/(1.+a*z),std::array<int,4>{4,6,8,12}[std::clamp(static_cast<int>(c.extra.phaserStages),0,3)]);
  }
  const double sign = flange ? (c.flangerMode == 1 ? 1. : c.flangerMode == 2 ? -1. : 1. - 2. * character) : 1.;
  const double feedback=c.modulation[2]*.01*sign;
  const auto wet=stage/(1.-feedback*(flange ? std::complex<double>(1.,0.) : z)*stage);
  return std::abs(1.-mix+mix*wet);
}
// Optical shows the photocell target; the audio follows it with asymmetric slew.
// Triangle and Square are the settled gain waveforms, including dry/wet blend.
inline double TremoloTargetGain(double phase, const UtilityControls& c, double rate)
{
  const double character = c.modulation[3] * .01;
  const double p = phase - std::floor(phase), sine = std::sin(2. * grid_fx::pi * phase);
  double dip = 0.;
  switch (c.tremoloMode)
  {
    case 1: dip = std::pow(std::clamp(.5 * (1. + sine), 0., 1.), 1. + 1.2 * character); break;
    case 2:
    {
      const double apex = .5 - .35 * character;
      dip = p < apex ? p / apex : (1. - p) / (1. - apex);
      break;
    }
    case 3:
    {
      const double edge = std::max(std::min(.24, .002 * rate), .16 * (1. - .85 * character));
      if (p < edge) dip = .5 - .5 * std::cos(grid_fx::pi * p / edge);
      else if (p < .5) dip = 1.;
      else if (p < .5 + edge) dip = .5 + .5 * std::cos(grid_fx::pi * (p - .5) / edge);
      break;
    }
    default:
    {
      const double shape = 1. + 5. * character;
      dip = .5 * (1. + std::tanh(shape * sine) / std::tanh(shape));
      break;
    }
  }
  return 1. - c.modulation[4] * .01 * c.modulation[1] * .01 * dip;
}
inline double RingGain(double phase, const UtilityControls& c, double rate)
{
  const double depth=c.ring[1]*.01,mix=c.ring[3]*.01;
  const auto tone=PoleResponse(c.ring[0],std::min(.45*rate,c.ring[2]),rate);
  return 1.-mix+mix*(1.-depth+depth*std::abs(tone)*std::sin(2.*3.14159265358979323846*phase+std::arg(tone)));
}
// Exact sample-and-hold/quantizer/post-filter on a quiet 220 Hz test tone.
// Only the UI/tests run this reference; it never touches a live processor.
// One cycle of a 220 Hz reference through the Bitcrusher's own steps, after one settling
// cycle: the quantized sample-and-hold staircase, and that staircase after High cut. Both
// are 100% wet; Mix and Output only blend and scale them.
struct CrusherCycle { std::vector<double> dry, held, wet; int start = 0; };
inline CrusherCycle CrusherReference(const UtilityControls& c, double rate)
{
  CrusherCycle result;
  const int period=std::max(8,static_cast<int>(std::lround(rate/220.)));
  const double drive = std::pow(10., c.crushDrive / 20.);
  const double g = std::tan(3.14159265358979323846 * std::min(.4 * rate, c.crusher[2]) / rate);
  std::array<grid_filter::StateVariable, 2> filters;
  double phase = 0., held = 0., previous = 0.;
  result.start = period;
  for (int i = 0; i <= 2 * period; ++i)
  {
    const double dry = .8 * std::sin(2. * 3.14159265358979323846 * 220. * i / rate);
    const double step = std::min(c.crusher[1], rate) / rate;
    phase += step;
    if (phase >= 1.)
    {
      phase -= 1.;
      held = grid_quantizer::Quantize(drive * (dry + phase / step * (previous - dry)), c.crusher[0], c.crushMode) / drive;
    }
    previous = dry;
    const double two = filters[0].Tick(held, g, std::sqrt(2.)).low;
    const double four = filters[1].Tick(two, g, std::sqrt(2.)).low;
    const double wet = c.crushMode == 2 ? four : two;
    if (i >= period) { result.dry.push_back(dry); result.held.push_back(held); result.wet.push_back(wet); }
  }
  return result;
}
inline double TailDB(double seconds, double decay)
{ return -60.*std::max(0.,seconds)/std::max(.001,decay); }

// Nominal decay time at one frequency. Room/Hall use the FDN's fixed shelf
// ratios (below 200 Hz, above Damping); Plate/Cloud apply their in-loop
// high-shelf damping once per loop pass, independent of Size.
inline double ReverbDecay(SlotEffect effect, double hz, double decay, double size, double damping, double rate)
{
  if (effect == SlotEffect::RoomReverb || effect == SlotEffect::HallReverb)
  {
    const double lowDecay = effect == SlotEffect::HallReverb
      ? grid_reverb::DiffusionFDN::kHallLowDecayRatio : grid_reverb::DiffusionFDN::kLowDecayRatio;
    return decay * (hz < 200. ? lowDecay
                    : hz > damping ? grid_reverb::DiffusionFDN::kHighDecayRatio : 1.);
  }
  const double pass = effect == SlotEffect::PlateReverb ? grid_reverb::PlateTank::PassSeconds(size)
                                                         : grid_reverb::CloudTank::PassSeconds(size);
  const double passGain = std::pow(.001, pass / std::max(.001, decay));
  const double highRatio = std::clamp(std::pow(passGain, 1. / grid_reverb::DiffusionFDN::kHighDecayRatio - 1.), 0., 1.);
  const auto shelf = highRatio + (1. - highRatio) * PoleResponse(hz, std::clamp(damping, 1., .4 * rate), rate);
  const double loss = -std::log10(std::max(1.e-12, std::abs(shelf)));
  return 3. * pass / (3. * pass / std::max(.001, decay) + loss);
}

// Peak pitch deviation of a delay line swept by d(t) = excursion * w(rate * t):
// pitch ratio = 1 - d'(t). slopeFactor is the peak of w' / (2 pi), e.g. 2.05
// for sin + .15 sin(7x). Returned in cents for the larger (upward) swing.
inline double SweepCents(double excursionSeconds, double rate, double slopeFactor = 1.)
{
  const double slope = excursionSeconds * 2. * 3.14159265358979323846 * rate * slopeFactor;
  return 1200. * std::log2(1. + std::min(.99, slope));
}

// Uni-Vibe magnitude at one lamp value (Classic sweep offset; Shin-ei photocell 0..1):
// four first-order allpasses; Chorus mode
// averages them with dry (notches), Vibrato mode is the allpass alone (flat).
inline double VibeMagnitude(double hz, double lamp, const UtilityControls& c, double rate)
{
  constexpr double pi = 3.14159265358979323846;
  constexpr double centers[]{180., 430., 1050., 2900.};
  constexpr double centers68[]{85., 310., 1180., 1680.};
  const auto z = std::polar(1., -2. * pi * hz / rate);
  std::complex<double> wet(1., 0.);
  for (int i = 0; i < 4; ++i)
  {
    const double sweep68 = (std::pow(std::clamp(lamp, 0., 1.), 1.35) - .42)
      * 2.1 * c.modulation[1] * .01 * (1.35 + c.modulation[3] * .014);
    const double f = c.vibeVoicing == 1
      ? std::clamp(centers68[i] * std::exp2(sweep68), 30., .4 * rate)
      : std::min(.4 * rate, centers[i] * std::exp2(lamp * (1.2 + c.modulation[3] * .012)));
    const double t = std::tan(pi * f / rate), a = (t - 1.) / (t + 1.);
    wet *= (a + z) / (1. + a * z);
  }
  const double mode = c.vibeMode >= .5 ? 1. : 0., mix = c.modulation[4] * .01;
  const auto voiced = .5 * (1. + wet) + .5 * mode * (wet - 1.);
  return std::abs(1. - mix + mix * voiced);
}
} // namespace effect_preview
