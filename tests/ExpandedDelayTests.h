#pragma once
#include <complex>
#include "ExpandedDelay.h"
#include "ExpandedDelayPreview.h"
#include "SlotDefaults.h"

namespace expanded_delay_test
{
using E = SlotEffect;
using Audio = std::array<std::vector<double>, 2>;

inline void Option(UtilityControls& controls, int parameter, double value)
{
  if (parameter == uEchoReverb) controls.extra.echoReverb = static_cast<int>(value);
  else controls.expandedDelay[parameter - uSpaceHeads] = value;
}

template<class Automate = void (*)(UtilityControls&, int)>
inline Audio Render(E effect, UtilityControls controls, double rate, int block, const Audio& source,
                    Automate automate = nullptr)
{
  SlotExpandedDelay delay;
  delay.Reset(rate, block, effect);
  auto result = source;
  const int before = allocations, destroyed = deletions;
  tracking = true;
  for (int first = 0, frames = static_cast<int>(source[0].size()); first < frames; first += block)
  {
    if constexpr (requires { static_cast<bool>(automate); })
    {
      if (automate) automate(controls, first);
    }
    else
      automate(controls, first);
    delay.Process(result[0].data() + first, result[1].data() + first, std::min(block, frames - first), controls, false);
  }
  tracking = false;
  assert(allocations == before && deletions == destroyed);
  return result;
}

inline double Peak(const std::vector<double>& signal, double rate, double start, double end)
{
  double peak = 0.;
  for (int i = static_cast<int>(rate * start); i < static_cast<int>(rate * end); ++i)
    peak = std::max(peak, std::abs(signal[i]));
  return peak;
}
inline double Band(const std::vector<double>& signal, double rate, double start, double end, double frequency)
{
  const int first = static_cast<int>(rate * start), count = static_cast<int>(rate * end) - first;
  const auto step = std::polar(1., -2. * grid_fx::pi * frequency / rate);
  std::complex<double> sum{}, phase{1., 0.};
  for (int i = 0; i < count; ++i)
  {
    const double window = .5 - .5 * std::cos(2. * grid_fx::pi * i / count);
    sum += window * signal[i + first] * phase;
    phase *= step;
  }
  return std::abs(sum);
}
}

void TestExpandedDelays()
{
  using namespace expanded_delay_test;
  {
    constexpr double rate = 4000.;
    expanded_delay::TapeTransport transport;
    for (const double start : {300., 600.})
    {
      const double end = 900. - start;
      transport.Reset(rate);
      transport.Tick(start, 0.);
      const int frames = static_cast<int>((end > start ? 1.89 : 1.07) * rate);
      for (int i = 0; i < frames; ++i) transport.Tick(end, 0.);
      assert(std::abs((transport.TimeMs() - end) / (start - end) - std::exp(-1.)) < .0001);
      assert(transport.Tap() == transport.TimeMs() * .001 * rate);
    }
    // At 420 ms the periodic components complete whole cycles in 100 seconds.
    // An additional displacement here comes from the slow transport drift.
    transport.Reset(rate);
    transport.Tick(420., 1.);
    const double first = transport.Tap();
    for (int i = 0; i < 100 * rate; ++i) transport.Tick(420., 1.);
    assert(std::abs(transport.Tap() - first) > .0001 * rate);
  }
  {
    constexpr int rate = 48000;
    Audio tone{std::vector<double>(120000), std::vector<double>(120000)};
    for (int i = 0; i < 30000; ++i)
      tone[0][i] = tone[1][i] = .25 * std::sin(2. * grid_fx::pi * 111. * i / rate);
    UtilityControls c;
    c.delay = {50., 0., 12000., 0., 100.};
    Option(c, uEchoShiftBlend, 100.);
    Option(c, uEchoInterval, 0.);
    const auto automated = Render(E::PitchDelay, c, rate, 64, tone, [](UtilityControls& controls, int frame) {
      if (frame == 24000) Option(controls, uEchoInterval, 1.);
    });
    for (int i = 24000; i < 25000; ++i)
      assert(std::abs(automated[0][i] - automated[0][i - 1]) < .015);

    Option(c, uEchoInterval, 12.);
    const auto resumed = Render(E::PitchDelay, c, rate, 64, tone, [](UtilityControls& controls, int frame) {
      if (frame == 24000) Option(controls, uPitchDelayMode, 1.);
      if (frame == 96000) Option(controls, uPitchDelayMode, 0.);
    });
    for (const auto& channel : resumed) assert(Peak(channel, rate, 1.9, 2.25) < 1.e-9);

    Option(c, uPitchDelayMode, 1.);
    const auto reverse = Render(E::PitchDelay, c, rate, 64, tone);
    Option(c, uEchoDetune, 25.);
    const auto detuned = Render(E::PitchDelay, c, rate, 64, tone);
    double difference = 0., stereo = 0.;
    for (int i = 4800; i < 24000; ++i)
    {
      difference = std::max(difference, std::abs(detuned[0][i] - reverse[0][i]));
      stereo = std::max(stereo, std::abs(detuned[0][i] - detuned[1][i]));
    }
    assert(difference > .01 && stereo > .01);

    // PitchDelay Reverse grain length scales with Time (not hardcoded to 60 ms stutter):
    // a 10 ms burst at t=100..110 ms with Time=300 ms is swept by a 300 ms reverse grain
    // at t=490..500 ms (a hardcoded 60 ms grain's max age is 360 ms, so it reads >125 ms and is silent there).
    {
      UtilityControls rev;
      rev.delay = {300., 0., 12000., 0., 100.};
      Option(rev, uPitchDelayMode, 1.);
      Option(rev, uEchoInterval, 0.);
      Option(rev, uEchoShiftBlend, 100.);
      Option(rev, uEchoDetune, 0.);
      const int total = static_cast<int>(rate * .7);
      Audio burst{std::vector<double>(total), std::vector<double>(total)};
      for (int i = static_cast<int>(rate * .10); i < static_cast<int>(rate * .11); ++i)
        burst[0][i] = burst[1][i] = .3 * std::sin(2. * grid_fx::pi * 440. * i / rate);
      const auto out = Render(E::PitchDelay, rev, rate, 64, burst);
      assert(Peak(out[0], rate, .485, .515) > .05);
    }

    // PitchDelay Stereo Octaves in mono (right == nullptr) sums both +interval and -interval voices.
    {
      UtilityControls monoOct;
      monoOct.delay = {50., 0., 12000., 0., 100.};
      Option(monoOct, uPitchDelayMode, 2.);
      Option(monoOct, uEchoInterval, 12.);
      Option(monoOct, uEchoShiftBlend, 100.);
      Option(monoOct, uEchoDetune, 0.);
      SlotExpandedDelay delay;
      delay.Reset(rate, 64, E::PitchDelay);
      std::vector<double> mono(static_cast<size_t>(rate * .6));
      for (size_t i = 0; i < mono.size(); ++i)
        mono[i] = .25 * std::sin(2. * grid_fx::pi * 220. * i / rate);
      for (size_t pos = 0; pos < mono.size(); pos += 64)
        delay.Process(mono.data() + pos, nullptr, static_cast<int>(std::min<size_t>(64, mono.size() - pos)), monoOct, false);
      const double up = Band(mono, rate, .2, .55, 440.);
      const double down = Band(mono, rate, .2, .55, 110.);
      assert(up > 10. && down > 10. && down > .25 * up);
    }

    // Stereo Octaves keeps the downshift's upper harmonics even when its
    // companion octave-up voice needs strong input band-limiting.
    for (double interval : {-12., 12.})
    {
      constexpr double inputHz = 13500., downHz = .5 * inputHz;
      UtilityControls octaves;
      octaves.delay = {120., 0., 16000., 0., 100.};
      Option(octaves, uEchoInterval, interval);
      Option(octaves, uEchoShiftBlend, 100.);
      Option(octaves, uPitchDelayMode, 2.);
      Audio source{std::vector<double>(rate), std::vector<double>(rate)};
      for (int i = 0; i < rate; ++i)
        source[0][i] = source[1][i] = .2 * std::sin(2. * grid_fx::pi * inputHz * i / rate);
      const auto stereo = Render(E::PitchDelay, octaves, rate, 64, source);
      const double down = Band(stereo[interval < 0. ? 0 : 1], rate, .5, 1., downHz);
      Option(octaves, uPitchDelayMode, 0.);
      Option(octaves, uEchoInterval, -12.);
      const auto forward = Render(E::PitchDelay, octaves, rate, 64, source);
      const double reference = Band(forward[0], rate, .5, 1., downHz);
      assert(reference > 100. && down > .95 * reference);
      Option(octaves, uPitchDelayMode, 2.);
      Option(octaves, uEchoInterval, interval);
      SlotExpandedDelay delay;
      delay.Reset(rate, 64, E::PitchDelay);
      for (int i = 0; i < rate; i += 64)
        delay.Process(source[0].data() + i, nullptr, std::min(64, rate - i), octaves, false);
      const double mono = Band(source[0], rate, .5, 1., downHz);
      assert(mono > .475 * reference && mono < .525 * reference);
    }

    // FeedbackFXDelay: Phaser preserves deep notches at Resonance = 100%, Sweep narrows Q with
    // Resonance, and Ring mode produces distinct quadrature stereo channels.
    {
      const auto tonePower = [&](int mode, double resonance, double freqHz) {
        UtilityControls fc;
        fc.delay = {20., 0., 18000., 0., 100.};
        Option(fc, uFeedbackFX, mode);
        Option(fc, uEchoRate, .05); // Nearly stationary at phase ~0 (center ~1091 Hz).
        Option(fc, uEchoDepth, 100.);
        Option(fc, uEchoResonance, resonance);
        const int frames = static_cast<int>(rate * .3);
        Audio sig{std::vector<double>(frames), std::vector<double>(frames)};
        for (int i = 0; i < frames; ++i)
          sig[0][i] = sig[1][i] = .25 * std::sin(2. * grid_fx::pi * freqHz * i / rate);
        const auto out = Render(E::FeedbackFXDelay, fc, rate, 64, sig);
        double energy = 0.;
        for (int i = static_cast<int>(rate * .05); i < static_cast<int>(rate * .12); ++i)
          energy += out[0][i] * out[0][i];
        return std::sqrt(energy / (rate * .07));
      };
      // Phaser at Resonance=100% must keep a deep notch (previously blend=1.0 turned it into a flat allpass).
      const double phaserCenter = 180. * std::exp2(2.6); // ~1091 Hz at sin(0)=0 -> position=0.5.
      const double phaserNotch = tonePower(1, 100., phaserCenter * .4142); // 4-stage notch near tan(pi/8) * f0.
      const double phaserPass = tonePower(1, 100., phaserCenter);
      assert(phaserPass > .05 && phaserNotch < .35 * phaserPass);
      // Phaser at high sweep center (6618 Hz, sin(pi/2)=1 at t=1.0 s for Rate=0.25 Hz) matches FilterEffect preview.
      {
        UtilityControls hc;
        hc.delay = {20., 0., 18000., 0., 100.};
        Option(hc, uFeedbackFX, 1.);
        Option(hc, uEchoRate, .25);
        Option(hc, uEchoDepth, 100.);
        Option(hc, uEchoResonance, 100.);
        const int frames = static_cast<int>(rate * 1.05);
        Audio sig{std::vector<double>(frames), std::vector<double>(frames)};
        for (int i = 0; i < frames; ++i)
          sig[0][i] = sig[1][i] = .05 * std::sin(2. * grid_fx::pi * 6618. * i / rate);
        const auto out = Render(E::FeedbackFXDelay, hc, rate, 64, sig);
        double inE = 0., outE = 0.;
        for (int i = static_cast<int>(rate * .99); i < static_cast<int>(rate * 1.01); ++i)
        {
          inE += sig[0][i] * sig[0][i];
          outE += out[0][i] * out[0][i];
        }
        const double measured = std::sqrt(outE / inE);
        const double toneLoss = std::abs(delay_preview::OnePole(18000., rate, std::polar(1., -2. * grid_fx::pi * 6618. / rate)));
        const double expected = delay_preview::FilterEffect(1, 6618., rate, 6618., 1., 1.) * toneLoss;
        assert(std::abs(measured - expected) < .05);
      }
      // Sweep at Resonance=100% must narrow off-center bandwidth relative to Resonance=0%.
      const double sweepBroadRatio = tonePower(0, 0., 250.) / std::max(1.e-9, tonePower(0, 0., phaserCenter));
      const double sweepSharpRatio = tonePower(0, 100., 250.) / std::max(1.e-9, tonePower(0, 100., phaserCenter));
      assert(sweepSharpRatio < .3 * sweepBroadRatio);
      // Ring mode produces quadrature stereo channels on identical L/R input.
      UtilityControls rc;
      rc.delay = {20., 0., 18000., 0., 100.};
      Option(rc, uFeedbackFX, 3.);
      Option(rc, uEchoRingRate, 110.);
      Option(rc, uEchoDepth, 100.);
      const int frames = static_cast<int>(rate * .2);
      Audio sig{std::vector<double>(frames), std::vector<double>(frames)};
      for (int i = 0; i < frames; ++i)
        sig[0][i] = sig[1][i] = .25 * std::sin(2. * grid_fx::pi * 330. * i / rate);
      const auto ringOut = Render(E::FeedbackFXDelay, rc, rate, 64, sig);
      double stereoDiff = 0.;
      for (int i = static_cast<int>(rate * .05); i < frames; ++i)
        stereoDiff = std::max(stereoDiff, std::abs(ringOut[0][i] - ringOut[1][i]));
      assert(stereoDiff > .05);
    }
  }
  for (const double rate : {44100., 48000., 96000.})
  {
    const int count = static_cast<int>(rate * 1.25);
    Audio impulse{std::vector<double>(count), std::vector<double>(count)};
    impulse[0][0] = impulse[1][0] = .25;
    UtilityControls c;
    c.delay = {300., 0., 10000., 0., 100.};
    c.delayMotion = 0.;
    Option(c, uSpaceHeads, 6.);
    Option(c, uEchoSpring, 0.);
    const auto tape = Render(E::SpaceTapeEcho, c, rate, 127, impulse);
    assert(Peak(tape[0], rate, 0., .099) == 0.);
    for (double head : {.1, .2, .3})
      assert(Peak(tape[0], rate, head - .001, head + .006) > .04);
    Option(c, uEchoSpring, 100.);
    const auto spring = Render(E::SpaceTapeEcho, c, rate, 37, impulse);
    assert(Peak(spring[0], rate, .047, .099) > .005); // Spring is excited before the first tape head.

    c.extra.tapePan = {-100., 100.};
    const auto split = Render(E::SpaceTapeEcho, c, rate, 37, impulse);
    for (int i = 0; i < count; ++i)
    {
      // Only echoes on the left, only the spring on the right, and the same mono sum.
      assert(std::abs(split[0][i] - (tape[0][i] + tape[1][i])) < 1.e-12);
      assert(std::abs(split[0][i] + split[1][i] - spring[0][i] - spring[1][i]) < 1.e-12);
    }
    c.extra.tapePan = {};
    c.delay[0] = 400.;
    Option(c, uTapTime1, 30.);
    Option(c, uTapTime3, 64.);
    Option(c, uTapLevel2, 0.);
    Option(c, uEchoWidth, 100.);
    Option(c, uTapPan1, -100.);
    const auto pattern = Render(E::PatternDelay, c, rate, 37, impulse);
    assert(Peak(pattern[0], rate, .119, .125) > .05 && Peak(pattern[1], rate, .119, .125) == 0.);
    assert(Peak(pattern[0], rate, .199, .205) < 1.e-12);
    assert(Peak(pattern[0], rate, .255, .262) > .025);
    assert(Peak(pattern[0], rate, .399, .405) > .025);

    Audio note{std::vector<double>(count), std::vector<double>(count)};
    for (int i = 0, n = static_cast<int>(rate * .094); i < n; ++i)
      note[0][i] = note[1][i] = .23 * std::sin(2. * grid_fx::pi * 220. * i / rate) * std::sin(grid_fx::pi * i / n);
    c.delay = {200., 65., 9800., 0., 100.};
    Option(c, uEchoInterval, 12.);
    Option(c, uEchoShiftBlend, 100.);
    const auto pitch = Render(E::PitchDelay, c, rate, 37, note);
    assert(Band(pitch[0], rate, .225, .35, 440.) > 5. * Band(pitch[0], rate, .225, .35, 220.));
    assert(Band(pitch[0], rate, .445, .58, 880.) > 3. * Band(pitch[0], rate, .445, .58, 440.));

    // Every selector must produce a stable wet signal, and sample-based scheduling
    // must produce the same result in irregular and regular callback partitions.
    for (int id = static_cast<int>(E::SpaceTapeEcho); id <= static_cast<int>(E::GranularDelay); ++id)
    {
      const E effect = static_cast<E>(id);
      const int selector = ExpandedDelayModeControl(effect);
      c.delay = {140., 82., 9000., 65., 100.};
      c.delayMotion = 26.;
      Option(c, uEchoSpring, 15.);
      for (int mode = 0; mode < static_cast<int>(EffectChoices(selector).size()); ++mode)
      {
        Option(c, selector, mode);
        const auto a = Render(effect, c, rate, 37, note), b = Render(effect, c, rate, 128, note);
        assert(a == b);
        for (const auto& channel : a) for (const auto sample : channel) assert(std::isfinite(sample) && std::abs(sample) < 1.2);
        if (effect != E::FeedbackFXDelay || mode != 3) assert(Peak(a[0], rate, .025, .6) > .002);
        if (effect != E::SpaceTapeEcho && effect != E::BucketBrigade) assert(Peak(a[0], rate, 1.05, 1.24) < .15); // Space Tape & BBD run away by design.
      }
    }
  }
  {
    // Spring at 0% parks the parallel tank after it rings out. Raised again, it
    // must start from silence rather than replay the tail it held when parked.
    const double rate = 48000.;
    const int block = 64;
    UtilityControls c;
    c.delay = {4000., 0., 10000., 0., 100.}; // Tape heads arrive after each measured window.
    c.delayMotion = 0.;
    Option(c, uEchoSpring, 0.);
    SlotExpandedDelay delay;
    delay.Reset(rate, block, E::SpaceTapeEcho);
    Audio buffer{std::vector<double>(block), std::vector<double>(block)};
    const auto run = [&](double seconds, bool impulse) {
      double peak = 0.;
      for (int n = 0; n < static_cast<int>(seconds * rate / block); ++n)
      {
        for (auto& channel : buffer) std::fill(channel.begin(), channel.end(), 0.);
        if (impulse && n == 0) buffer[0][0] = buffer[1][0] = .25;
        delay.Process(buffer[0].data(), buffer[1].data(), block, c, false);
        for (const auto& channel : buffer) for (const double sample : channel) peak = std::max(peak, std::abs(sample));
      }
      return peak;
    };
    assert(run(.5, true) == 0. && !delay.ReverbRunning()); // A reverb inserted at 0% never runs.
    Option(c, uEchoSpring, 100.);
    assert(run(.5, true) > .005 && delay.ReverbRunning());
    Option(c, uEchoSpring, 0.);
    run(4.5, false);
    assert(!delay.ReverbRunning());
    Option(c, uEchoSpring, 100.);
    assert(run(.3, false) < 1.e-9);
  }
  {
    // Spring only plays no tape heads: silent without the spring, and no echo at the heads with it.
    const double rate = 48000.;
    const int count = static_cast<int>(rate * .6);
    Audio impulse{std::vector<double>(count), std::vector<double>(count)};
    impulse[0][0] = impulse[1][0] = .25;
    UtilityControls c;
    c.delay = {300., 60., 10000., 0., 100.};
    c.delayMotion = 0.;
    Option(c, uSpaceHeads, 7.);
    Option(c, uEchoSpring, 0.);
    const auto silent = Render(E::SpaceTapeEcho, c, rate, 64, impulse);
    assert(Peak(silent[0], rate, 0., .6) == 0. && Peak(silent[1], rate, 0., .6) == 0.);
    Option(c, uEchoSpring, 100.);
    assert(Peak(Render(E::SpaceTapeEcho, c, rate, 64, impulse)[0], rate, .047, .099) > .005);
    // The longest grains, reversed and an octave up at a long Time, stay inside the
    // history and bounded, independently of callback partitioning.
    UtilityControls grains;
    grains.delay = {4000., 60., 9000., 0., 100.};
    for (const auto& [p, v] : {std::pair{uGrainLength, 1000.}, {uGrainDensity, 0.}, {uGrainScatter, 100.}, {uEchoInterval, 12.}})
      Option(grains, p, v);
    const int longCount = static_cast<int>(rate * 9.);
    Audio phrase{std::vector<double>(longCount), std::vector<double>(longCount)};
    for (int i = 0; i < static_cast<int>(rate * .5); ++i)
      phrase[0][i] = phrase[1][i] = .3 * std::sin(2. * grid_fx::pi * 330. * i / rate);
    for (const int mode : {1, 2, 3})
    {
      Option(grains, uGrainDelayMode, mode);
      const auto a = Render(E::GranularDelay, grains, rate, 61, phrase), b = Render(E::GranularDelay, grains, rate, 512, phrase);
      assert(a == b && Peak(a[0], rate, 3., 6.) > .001);
      for (const auto& channel : a) for (const double sample : channel) assert(std::isfinite(sample) && std::abs(sample) < 1.2);
    }
    // Granular Delay Shimmer: every repeat carries an octave layer that is shifted
    // again on each pass, so a 220 Hz note climbs to 880 Hz within a few repeats.
    // Scatter at Interval 0 keeps the note's pitch.
    {
      UtilityControls shimmer;
      shimmer.delay = {420., 60., 7000., 0., 100.};
      Option(shimmer, uEchoInterval, 0.); // The shared parameter starts at Pitch Delay's +12.
      // Scattered starts smear the phase that a narrow-band probe relies on.
      Option(shimmer, uGrainScatter, 0.);
      const int count = static_cast<int>(rate * 3.);
      Audio note{std::vector<double>(count), std::vector<double>(count)};
      for (int i = 0; i < static_cast<int>(rate * .4); ++i)
        note[0][i] = note[1][i] = .25 * std::sin(2. * grid_fx::pi * 220. * i / rate);
      // Band levels of the first two repeats (0.4-1.3 s) relative to the note's pitch.
      const auto climb = [&](int mode, double hz) {
        Option(shimmer, uGrainDelayMode, mode);
        const auto out = Render(E::GranularDelay, shimmer, rate, 128, note);
        return Band(out[0], rate, .4, 1.3, hz) / Band(out[0], rate, .4, 1.3, 220.);
      };
      assert(climb(3, 440.) > .4 && climb(3, 880.) > .1);
      assert(climb(0, 440.) < .05 && climb(0, 880.) < .05);
    }
    // Space Tape Echo: at 82% Feedback the repeats sustain (self-oscillation) yet stay
    // bounded by the tape; at 60% they still die away.
    {
      UtilityControls tape;
      tape.delay = {200., 82., 6000., 20., 100.};
      tape.delayMotion = 0.;
      Option(tape, uSpaceHeads, 2.);
      Option(tape, uEchoSpring, 0.);
      const int seconds = static_cast<int>(rate * 4.);
      Audio pluck{std::vector<double>(seconds), std::vector<double>(seconds)};
      for (int i = 0; i < static_cast<int>(rate * .03); ++i)
        pluck[0][i] = pluck[1][i] = .3 * std::sin(2. * grid_fx::pi * 440. * i / rate);
      const auto runaway = Render(E::SpaceTapeEcho, tape, rate, 64, pluck);
      assert(Peak(runaway[0], rate, 3.4, 4.) > .05 && Peak(runaway[0], rate, 0., 4.) < .9);
      tape.delay[1] = 60.;
      assert(Peak(Render(E::SpaceTapeEcho, tape, rate, 64, pluck)[0], rate, 3.4, 4.) < .01);
    }
    // Bucket Brigade: at 82% Feedback repeats sustain in bounded analog self-oscillation;
    // at 65% they decay cleanly. Stereo modulation uses quadrature phase while mono matches L.
    {
      UtilityControls bbd;
      bbd.delay = {200., 82., 6000., 22., 100.};
      bbd.delayMotion = 0.;
      Option(bbd, uBBDVoice, 1.); // Chorus
      const int seconds = static_cast<int>(rate * 4.);
      Audio pluck{std::vector<double>(seconds), std::vector<double>(seconds)};
      for (int i = 0; i < static_cast<int>(rate * .03); ++i)
        pluck[0][i] = pluck[1][i] = .3 * std::sin(2. * grid_fx::pi * 440. * i / rate);
      const auto runaway = Render(E::BucketBrigade, bbd, rate, 64, pluck);
      assert(Peak(runaway[0], rate, 3.4, 4.) > .05 && Peak(runaway[0], rate, 0., 4.) < 1.);
      bbd.delay[1] = 65.;
      assert(Peak(Render(E::BucketBrigade, bbd, rate, 64, pluck)[0], rate, 3.4, 4.) < .02);

      // Stereo quadrature modulation produces distinct L/R channels on identical stereo input,
      // while mono processing matches the stereo left channel bit-identically.
      bbd.delay = {60., 0., 8000., 20., 100.};
      bbd.delayMotion = 60.;
      Option(bbd, uEchoRate, 1.5);
      const int frames = static_cast<int>(rate * .4);
      Audio sig{std::vector<double>(frames), std::vector<double>(frames)};
      for (int i = 0; i < frames; ++i) sig[0][i] = sig[1][i] = .25 * std::sin(2. * grid_fx::pi * 440. * i / rate);
      const auto stereoOut = Render(E::BucketBrigade, bbd, rate, 64, sig);
      double stereoDiff = 0.;
      for (int i = static_cast<int>(rate * .1); i < frames; ++i)
        stereoDiff = std::max(stereoDiff, std::abs(stereoOut[0][i] - stereoOut[1][i]));
      assert(stereoDiff > .02);
      SlotExpandedDelay monoDelay;
      monoDelay.Reset(rate, 64, E::BucketBrigade);
      auto monoOut = sig[0];
      for (int pos = 0; pos < frames; pos += 64)
        monoDelay.Process(monoOut.data() + pos, nullptr, std::min(64, frames - pos), bbd, false);
      assert(monoOut == stereoOut[0]);
    }
    // Granular Delay: Density scales overlapping grains from 2 up to 6 at true Grain length,
    // increasing echo density while remaining bounded and partition-invariant.
    {
      UtilityControls gd;
      gd.delay = {180., 0., 10000., 0., 100.};
      Option(gd, uGrainDelayMode, 0.);
      Option(gd, uGrainLength, 120.);
      Option(gd, uGrainScatter, 45.);
      Option(gd, uEchoInterval, 0.);
      const int frames = static_cast<int>(rate * .7);
      Audio burst{std::vector<double>(frames), std::vector<double>(frames)};
      for (int i = 0; i < static_cast<int>(rate * .025); ++i)
        burst[0][i] = burst[1][i] = .3 * std::sin(2. * grid_fx::pi * 330. * i / rate);
      auto activeShare = [&](double density) {
        Option(gd, uGrainDensity, density);
        const auto a = Render(E::GranularDelay, gd, rate, 37, burst);
        const auto b = Render(E::GranularDelay, gd, rate, 128, burst);
        assert(a == b);
        int active = 0;
        for (int i = static_cast<int>(rate * .12); i < static_cast<int>(rate * .45); ++i)
        {
          assert(std::isfinite(a[0][i]) && std::abs(a[0][i]) < 1.);
          if (std::abs(a[0][i]) > .01) ++active;
        }
        return active;
      };
      const int sparse = activeShare(0.), dense = activeShare(100.);
      assert(sparse > 200 && dense > sparse);
    }
    // Regression (PR #215 P1): Correlated periodic input in Granular Delay Reverse at Density=100%,
    // Scatter=0%, Interval=0 must decay cleanly at Feedback=75% and 60% rather than self-oscillating.
    {
      UtilityControls gd;
      gd.delay = {240., 75., 12000., 0., 100.};
      Option(gd, uGrainDelayMode, 1.); // Reverse
      Option(gd, uGrainLength, 120.);
      Option(gd, uGrainDensity, 100.);
      Option(gd, uGrainScatter, 0.);
      Option(gd, uEchoInterval, 0.);
      const int frames = static_cast<int>(rate * 8.);
      Audio tone{std::vector<double>(frames), std::vector<double>(frames)};
      for (int i = 0; i < static_cast<int>(rate * .5); ++i)
        tone[0][i] = tone[1][i] = .1 * std::sin(2. * grid_fx::pi * 500. * i / rate);
      const auto out75 = Render(E::GranularDelay, gd, rate, 128, tone);
      assert(Peak(out75[0], rate, 7., 8.) < .005);
      gd.delay[1] = 60.;
      const auto out60 = Render(E::GranularDelay, gd, rate, 128, tone);
      assert(Peak(out60[0], rate, 7., 8.) < .001);
    }
    // A stereo quadrature tone encodes read direction. A slowing tape must
    // keep advancing even across a jump to several seconds of delay.
    {
      UtilityControls tape;
      tape.delay = {140., 0., 12000., 0., 100.};
      tape.delayMotion = 100.;
      Option(tape, uSpaceHeads, 2.);
      Option(tape, uEchoSpring, 0.);
      const int frames = static_cast<int>(rate), jump = frames / 2;
      Audio tone{std::vector<double>(frames), std::vector<double>(frames)};
      for (int i = 0; i < frames; ++i)
      {
        const double phase = 2. * grid_fx::pi * 440. * i / rate;
        tone[0][i] = .05 * std::cos(phase);
        tone[1][i] = .05 * std::sin(phase);
      }
      SlotExpandedDelay motor;
      motor.Reset(rate, 64, E::SpaceTapeEcho);
      for (int first = 0; first < frames; first += 64)
      {
        if (first >= jump) tape.delay[0] = 4000.;
        motor.Process(tone[0].data()+first, tone[1].data()+first, std::min(64, frames-first), tape, false);
      }
      for (int i = jump + 128; i < frames; ++i)
        assert(tone[0][i-1] * tone[1][i] - tone[1][i-1] * tone[0][i] > 0.);
    }
    // The transport follows a Time jump like a motor: well after the old 20 ms glide, a steady
    // tone still comes back pitch-shifted. Bass also drops on the first repeat.
    {
      UtilityControls tape;
      tape.delay = {300., 0., 12000., 0., 100.};
      tape.delayMotion = 0.;
      Option(tape, uSpaceHeads, 2.);
      Option(tape, uEchoSpring, 0.);
      SlotExpandedDelay delay;
      delay.Reset(rate, 64, E::SpaceTapeEcho);
      const int frames = static_cast<int>(rate * 1.6), jump = static_cast<int>(rate * 1.);
      Audio tone{std::vector<double>(frames), std::vector<double>(frames)};
      for (int i = 0; i < frames; ++i) tone[0][i] = tone[1][i] = .1 * std::sin(2. * grid_fx::pi * 1000. * i / rate);
      for (int first = 0; first < frames; first += 64)
      {
        if (first >= jump) tape.delay[0] = 600.;
        delay.Process(tone[0].data() + first, tone[1].data() + first, std::min(64, frames - first), tape, false);
      }
      const double steady = Band(tone[0], rate, .6, .9, 1000.), gliding = Band(tone[0], rate, 1.15, 1.45, 1000.);
      assert(gliding < .3 * steady);
      const auto echo = [&](double frequency) {
        Audio note{std::vector<double>(count), std::vector<double>(count)};
        for (int i = 0; i < static_cast<int>(rate * .2); ++i)
          note[0][i] = note[1][i] = .1 * std::sin(2. * grid_fx::pi * frequency * i / rate);
        UtilityControls quiet = tape;
        quiet.delay[0] = 300.;
        return Peak(Render(E::SpaceTapeEcho, quiet, rate, 64, note)[0], rate, .4, .5) / .1;
      };
      assert(echo(60.) < .7 && echo(1000.) > .85);
    }
    // Every parallel reverb voice returns a bounded early response in mono and stereo:
    // Spring, Plate, Hall and Space all respond before the first tape head and differ
    // between channels. They render identically across callback partitions and park at 0%.
    for (const double testRate : {44100., 48000., 96000.})
    {
      const int reverbCount = static_cast<int>(testRate * 1.25);
      for (int type = 0; type < 4; ++type)
      {
        UtilityControls reverb;
        reverb.delay = {300., 0., 10000., 0., 100.};
        reverb.delayMotion = 0.;
        Option(reverb, uSpaceHeads, 7.);
        Option(reverb, uEchoSpring, 100.);
        Option(reverb, uEchoReverb, type);
        Audio mono{std::vector<double>(reverbCount), std::vector<double>(reverbCount)};
        mono[0][0] = mono[1][0] = .25;
        const auto response = Render(E::SpaceTapeEcho, reverb, testRate, 41, mono);
        const auto other = Render(E::SpaceTapeEcho, reverb, testRate, 127, mono);
        assert(response == other);
        assert(Peak(response[0], testRate, .01, .35) > .001);
        double spread = 0.;
        for (int i = static_cast<int>(testRate * .02); i < static_cast<int>(testRate * .6); ++i)
        {
          assert(std::isfinite(response[0][i]) && std::abs(response[0][i]) < 1.2);
          spread = std::max(spread, std::abs(response[0][i] - response[1][i]));
        }
        assert(spread > .001);
        // The selected engine clears when parked at 0% and restarts from silence.
        SlotExpandedDelay delay;
        delay.Reset(testRate, 64, E::SpaceTapeEcho);
        Audio buffer{std::vector<double>(64), std::vector<double>(64)};
        const auto run = [&](double seconds, bool impulse) {
          double peak = 0.;
          for (int n = 0; n < static_cast<int>(seconds * testRate / 64); ++n)
          {
            for (auto& channel : buffer) std::fill(channel.begin(), channel.end(), 0.);
            if (impulse && n == 0) buffer[0][0] = buffer[1][0] = .25;
            delay.Process(buffer[0].data(), buffer[1].data(), 64, reverb, false);
            for (const auto& channel : buffer) for (const double sample : channel) peak = std::max(peak, std::abs(sample));
          }
          return peak;
        };
        assert(run(.3, true) > .001 && delay.ReverbRunning());
        Option(reverb, uEchoSpring, 0.);
        run(space_echo_reverb::DrainSeconds(type) + .5, false);
        assert(!delay.ReverbRunning());
        Option(reverb, uEchoSpring, 100.);
        assert(run(.3, false) < 1.e-9);
      }
      // Live reverb-type changes crossfade without stepping the wet signal.
      {
        UtilityControls reverb;
        reverb.delay = {300., 0., 10000., 0., 100.};
        reverb.delayMotion = 0.;
        Option(reverb, uSpaceHeads, 7.);
        Option(reverb, uEchoSpring, 100.);
        const int frames = static_cast<int>(testRate * .8), switchAt = static_cast<int>(.35 * testRate);
        Audio tone{std::vector<double>(frames), std::vector<double>(frames)};
        for (int i = 0; i < frames; ++i)
          tone[0][i] = tone[1][i] = .2 * std::sin(2. * grid_fx::pi * 330. * i / testRate);
        for (int from = 0; from < 4; ++from)
          for (int to = 0; to < 4; ++to)
            if (from != to)
            {
              Option(reverb, uEchoReverb, from);
              const auto switched = Render(E::SpaceTapeEcho, reverb, testRate, 64, tone,
                [to, switchAt](UtilityControls& c, int frame) { if (frame >= switchAt) c.extra.echoReverb = to; });
              double jump = 0.;
              for (int i = 1; i < frames; ++i)
              {
                assert(std::isfinite(switched[0][i]) && std::abs(switched[0][i]) < 1.2);
                jump = std::max(jump, std::abs(switched[0][i] - switched[0][i - 1]));
              }
              assert(jump < .08);
            }
        // Changing type in the same block as Reverb drops to 0% must still fade smoothly.
        Option(reverb, uEchoReverb, 0);
        Option(reverb, uEchoSpring, 100.);
        const auto switchedOff = Render(E::SpaceTapeEcho, reverb, testRate, 64, tone,
          [switchAt](UtilityControls& c, int frame) {
            if (frame >= switchAt)
            {
              c.extra.echoReverb = 1;
              c.expandedDelay[uEchoSpring - uSpaceHeads] = 0.;
            }
          });
        for (int i = 1; i < frames; ++i)
        {
          assert(std::isfinite(switchedOff[0][i]) && std::abs(switchedOff[0][i]) < 1.2);
          assert(std::abs(switchedOff[0][i] - switchedOff[0][i - 1]) < .08);
        }
      }
      // A second type request during a fade starts at the same sample regardless of block splits.
      {
        const int fadeEnd = 100 + static_cast<int>(std::ceil(space_echo_reverb::kTransitionSeconds * testRate));
        const int frames = 600 + 4096 + 1024;
        Audio source{std::vector<double>(frames), std::vector<double>(frames)};
        for (int i = 0; i < frames; ++i)
          source[0][i] = source[1][i] = .2 * std::sin(2. * grid_fx::pi * 330. * i / testRate);
        const auto render = [&](std::initializer_list<int> after) {
          SlotExpandedDelay delay;
          delay.Reset(testRate, 4096, E::SpaceTapeEcho);
          UtilityControls c;
          c.delay = {300., 0., 10000., 0., 100.};
          c.delayMotion = 0.;
          Option(c, uSpaceHeads, 7.);
          Option(c, uEchoSpring, 100.);
          Option(c, uEchoReverb, 0);
          Audio audio = source;
          int pos = 0;
          const auto feed = [&](int n) {
            delay.Process(audio[0].data() + pos, audio[1].data() + pos, n, c, false);
            pos += n;
          };
          while (pos < 100) feed(std::min(64, 100 - pos));
          c.extra.echoReverb = 1;
          while (pos < 600) feed(std::min(64, 600 - pos));
          c.extra.echoReverb = 2;
          int remaining = frames - pos;
          for (int n : after)
          {
            n = std::min(n, remaining);
            if (n <= 0) break;
            feed(n);
            remaining -= n;
          }
          while (remaining > 0)
          {
            const int n = std::min(1024, remaining);
            feed(n);
            remaining -= n;
          }
          return audio;
        };
        const auto a = render({fadeEnd - 600, 4096, 1024});
        const auto b = render({4096, 1024});
        double diff = 0.;
        for (int ch = 0; ch < 2; ++ch)
          for (int i = 0; i < frames; ++i) diff = std::max(diff, std::abs(a[ch][i] - b[ch][i]));
        assert(diff < 1.e-12);
      }
      // Clearing Space clears its in-loop bass/treble filter histories as well as delay lines.
      {
        grid_reverb::SpaceReverb space;
        space.Reset(testRate);
        space.Configure(space_echo_reverb::kSpaceReplace, space_echo_reverb::kSpaceBrightness,
                        space_echo_reverb::kSpaceDetune, space_echo_reverb::kSpaceSize,
                        space_echo_reverb::kSpaceResolution);
        for (int i = 0; i < static_cast<int>(testRate); ++i)
        {
          const double x = .8 * std::sin(2. * grid_fx::pi * 175. * i / testRate);
          space.Tick({x, x}, 1.);
        }
        space.Clear();
        double peak = 0.;
        for (int i = 0; i < static_cast<int>(testRate); ++i)
        {
          const auto wet = space.Tick({}, 1.);
          peak = std::max({peak, std::abs(wet[0]), std::abs(wet[1])});
        }
        assert(peak < 1.e-12);
      }
    }
    // Tape saturation never folds back: a louder note never records a quieter echo.
    Option(c, uSpaceHeads, 0.);
    Option(c, uEchoSpring, 0.);
    c.delay = {300., 0., 12000., 100., 100.};
    double previous = 0.;
    for (const double level : {.1, .2, .3, .5, .7, .9})
    {
      Audio note{std::vector<double>(count), std::vector<double>(count)};
      for (int i = 0; i < static_cast<int>(rate * .05); ++i)
        note[0][i] = note[1][i] = level * std::sin(2. * grid_fx::pi * 220. * i / rate);
      const double echo = Peak(Render(E::SpaceTapeEcho, c, rate, 64, note)[0], rate, .1, .2); // Head 1 at 100 ms.
      assert(echo >= previous - 1.e-4);
      previous = echo;
    }
    // PitchDelay Forward pre-advances its shifter feed so shifted notes arrive aligned with direct repeats (no ~25 ms flam).
    {
      UtilityControls pc;
      pc.delay = {120., 0., 12000., 0., 100.};
      Option(pc, uPitchDelayMode, 0.);
      Option(pc, uEchoInterval, 12.);
      Option(pc, uEchoDetune, 0.);
      const int total = static_cast<int>(rate * .3);
      Audio burst{std::vector<double>(total), std::vector<double>(total)};
      for (int i = static_cast<int>(rate * .05); i < static_cast<int>(rate * .06); ++i)
        burst[0][i] = burst[1][i] = .25 * std::sin(2. * grid_fx::pi * 220. * i / rate);
      Option(pc, uEchoShiftBlend, 0.);
      const auto directOnly = Render(E::PitchDelay, pc, rate, 64, burst);
      Option(pc, uEchoShiftBlend, 100.);
      const auto shiftedOnly = Render(E::PitchDelay, pc, rate, 64, burst);
      const auto centroid = [&](const std::vector<double>& x) {
        double sum = 0., weighted = 0.;
        for (int i = static_cast<int>(rate * .10); i < total; ++i)
        {
          const double e = x[i] * x[i];
          sum += e;
          weighted += (static_cast<double>(i) / rate) * e;
        }
        return weighted / std::max(1.e-18, sum);
      };
      assert(std::abs(centroid(shiftedOnly[0]) - centroid(directOnly[0])) < .012);
    }
  }
  std::cout << "Expanded delays: tap timing, parallel reverbs, reverb parking and switching, Reverb only, monotonic tape saturation, Pitch Delay alignment, octave regeneration, bounded tails and partition identity passed\n";
}
