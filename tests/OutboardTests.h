#pragma once
#include <random>
#include "SlotOperations.h"

// Measure the actual wet path and detector with a repeatable 220 Hz pick.
static void TestButterResponse()
{
  constexpr double rate = 48000.;
  auto measure = [&](double compress, double peakDB, double output, bool pluck) {
    SlotOutboard cell;
    cell.Reset(rate, SlotEffect::ButterComp);
    UtilityControls controls;
    controls.butter = {compress, output, 100.};
    double dryEnergy = 0., wetEnergy = 0., peakGR = 0.;
    for (int i = 0; i < 12000; ++i)
    {
      const double dry = std::pow(10., peakDB / 20.) * std::sin(2. * grid_fx::pi * 220. * i / rate)
                         * (pluck ? std::exp(-i / (.12 * rate)) : 1.);
      double wet = dry;
      cell.Process(&wet, nullptr, 1, controls);
      if (compress == 0. && output == 0.) assert(wet == dry);
      dryEnergy += dry * dry;
      wetEnergy += wet * wet;
      peakGR = std::max(peakGR, cell.Reduction());
    }
    return std::pair{peakGR, 10. * std::log10(wetEnergy / dryEnergy)};
  };
  const auto di = measure(35., -18., -1., true);
  const auto hot = measure(35., -6., -1., true);
  const auto full = measure(100., -18., -1., true);
  const auto idle = measure(100., -72., 0., false);
  std::cout << "Butter Comp pick GR (DI, post-amp, full DI) " << di.first << ", " << hot.first << ", "
            << full.first << " dB; DI wet/bypass " << di.second << ", " << full.second
            << " dB; idle gain " << idle.second << " dB" << std::endl;
  assert(di.first > .5 && hot.first > di.first + 3. && full.first > di.first + 4.);
  assert(std::abs(di.second) < 1. && std::abs(full.second) < 2. && std::abs(idle.second) < .05);
  assert(measure(0., -3., 0., false).first == 0.);

  // Feed a quiet, inverted copy on the right. In Silk even the onset of a
  // loud left-hand chord must apply exactly the same gain to both channels.
  const auto burst = [](int style, double speed, double hz, double rate) {
    SlotOutboard cell;
    cell.Reset(rate, SlotEffect::ButterComp);
    UtilityControls c;
    c.butter = {100., 0., 100.};
    c.butterStyle = style;
    c.butterSpeed = speed;
    std::array<double, 4> gr{}; // 10 ms into chord, end of chord, 100 and 500 ms after it.
    for (int i = 0; i <= int(rate); ++i)
    {
      double l = i < int(.5 * rate) ? .5 * std::sin(2. * grid_fx::pi * hz * i / rate) : 0.;
      double r = -.25 * l;
      cell.Process(&l, &r, 1, c);
      if (style == 0) assert(r == -.25 * l);
      if (i == int(.01 * rate)) gr[0] = cell.Reduction();
      if (i == int(.50 * rate)) gr[1] = cell.Reduction();
      if (i == int(.60 * rate)) gr[2] = cell.Reduction();
      if (i == int(rate)) gr[3] = cell.Reduction();
    }
    return gr;
  };
  const auto balanced = burst(0, 50., 220., rate);
  assert(balanced[1] > 15. && balanced[2] < .6 * balanced[1]);
  assert(balanced[3] > .5 && balanced[3] < 3.); // slow branch survives the fast release
  assert(burst(0, 50., 40., rate)[1] < balanced[1] - 7.);
  assert(burst(2, 50., 220., rate)[0] > balanced[0] + 1.);
  const auto slow = burst(0, 0., 220., rate), fast = burst(0, 100., 220., rate);
  assert(fast[0] > slow[0] + 2. && fast[2] < slow[2] - 2.);
  const auto highRate = burst(0, 50., 220., 192000.);
  for (int j = 0; j < 4; ++j) assert(std::abs(balanced[j] - highRate[j]) < .15);

  // Isolate Cream's even harmonic on a coherent full-wet tone. Compare with
  // the clean voice at the same drive, under identical detector gain.
  const auto spectralLine = [](int style, int toneKHz, int lineKHz, double level, double amount = 100.) {
    SlotOutboard cell;
    cell.Reset(48000., SlotEffect::ButterComp);
    UtilityControls c;
    c.butter = {amount, 0., 100.};
    c.butterStyle = style;
    double sine[2]{}, cosine[2]{};
    for (int i = 0; i < 48000; ++i)
    {
      const double phase = 2. * grid_fx::pi * (i % 48) / 48.;
      double x = level * std::sin(toneKHz * phase);
      cell.Process(&x, nullptr, 1, c);
      if (i < 24000) continue;
      for (int h = 1; h <= 2; ++h)
      {
        const double angle = (h == 1 ? toneKHz : lineKHz) * phase;
        sine[h - 1] += x * std::sin(angle);
        cosine[h - 1] += x * std::cos(angle);
      }
    }
    return 20. * std::log10(std::hypot(sine[1], cosine[1]) / std::hypot(sine[0], cosine[0]));
  };
  const double cream = spectralLine(1, 1, 2, .5);
  // At moderate level the two coloured cells should be audible and distinct.
  const double snap = spectralLine(2, 1, 2, .25, 60.);
  const double warm = spectralLine(1, 1, 2, .25, 60.);
  assert(snap > -56. && snap < -52. && warm > -43. && warm < -41.);
  const double foldedThird = spectralLine(1, 10, 18, .8);
  std::cout << "Butter Comp chord GR at note-off, +100 ms, +500 ms: " << balanced[1] << ", "
            << balanced[2] << ", " << balanced[3] << " dB; Cream second harmonic " << cream
            << " dBc; 10 kHz folded third " << foldedThird << " dBc\n";
  assert(foldedThird < -65.);
  assert(cream > -48. && cream < -32. && spectralLine(0, 1, 2, .5) < -90.);

  // Sustained levels 12 dB apart (-18 vs -6 dBFS) must compress noticeably at 100% Compress.
  const auto sustainedOutRms = [rate](double peakDB) {
    SlotOutboard cell;
    cell.Reset(rate, SlotEffect::ButterComp);
    UtilityControls c;
    c.butter = {100., 0., 100.};
    const double amp = std::pow(10., peakDB / 20.);
    const int total = int(2. * rate), tail = int(.1 * rate);
    double energy = 0.;
    for (int i = 0; i < total; ++i)
    {
      double x = amp * std::sin(2. * grid_fx::pi * 220. * i / rate);
      cell.Process(&x, nullptr, 1, c);
      if (i >= total - tail) energy += x * x;
    }
    return std::sqrt(energy / tail);
  };
  const double outDiffDB = 20. * std::log10(sustainedOutRms(-6.) / sustainedOutRms(-18.));
  std::cout << "Butter Comp sustained -6 vs -18 dBFS output diff: " << outDiffDB << " dB\n";

  // After a loud -6 dBFS chord, quiet -40 dBFS playing must not swell above steady quiet gain.
  {
    SlotOutboard cell;
    cell.Reset(rate, SlotEffect::ButterComp);
    UtilityControls c;
    c.butter = {100., 0., 100.};
    const double aLoud = std::pow(10., -6. / 20.), aQuiet = std::pow(10., -40. / 20.);
    const int settle = int(rate), loud = int(.3 * rate), after = int(1.5 * rate), win = int(.02 * rate);
    std::vector<double> in(settle + loud + after), out(settle + loud + after);
    for (size_t i = 0; i < in.size(); ++i)
    {
      const double a = (i >= size_t(settle) && i < size_t(settle + loud)) ? aLoud : aQuiet;
      in[i] = out[i] = a * std::sin(2. * grid_fx::pi * 220. * i / rate);
    }
    cell.Process(out.data(), nullptr, int(out.size()), c);
    const auto gainWindowDB = [&](int start) {
      double ei = 0., eo = 0.;
      for (int i = start; i < start + win; ++i) { ei += in[i] * in[i]; eo += out[i] * out[i]; }
      return 10. * std::log10(eo / ei);
    };
    const double steadyQuiet = gainWindowDB(settle - win);
    const double g100 = gainWindowDB(settle + loud + int(.1 * rate));
    const double g300 = gainWindowDB(settle + loud + int(.3 * rate));
    const double g600 = gainWindowDB(settle + loud + int(.6 * rate));
    std::cout << "Butter Comp post-chord quiet gain vs steady (" << steadyQuiet << " dB): +100ms "
              << g100 << ", +300ms " << g300 << ", +600ms " << g600 << " dB\n";
    for (int start = settle + loud; start + win <= int(in.size()); start += win)
      assert(gainWindowDB(start) <= steadyQuiet + .5);
  }
  assert(outDiffDB < 6.);
}

void TestOutboard()
{
  TestButterResponse();
  const std::array effects{
    SlotEffect::OutboardChannel, SlotEffect::ConsoleColour, SlotEffect::ConsoleEQ, SlotEffect::ButterComp};
  for (double rate : {44100., 48000., 88200., 96000., 192000.})
    for (const auto effect : effects)
    {
      const auto render = [&](bool shortBlocks, bool automate) {
        SlotConfig config;
        config.effect = effect;
        NAMStage stage;
        stage.Publish(PrepareSlot(config, rate, 512).dsp);
        stage.ResetStopped(rate, 512);
        assert(stage.Latency() == 0);
        UtilityControls c;
        const int count = 16384;
        std::array<std::vector<double>, 2> audio{std::vector<double>(count), std::vector<double>(count)};
        for (int i = 0; i < count; ++i)
        {
          audio[0][i] = .4 * std::sin(i * .071);
          audio[1][i] = .2 * std::cos(i * .053);
        }
        for (int pos = 0, block = 0; pos < count;)
        {
          const int segment = pos / 2048;
          if (automate)
          {
            const auto extreme = [&](int p) {
              return segment % 2 ? kEffectParameters[p].maximum : kEffectParameters[p].minimum;
            };
            for (int j = 0; j < 7; ++j)
            {
              c.strip[j] = extreme(uStripLowCut + j);
              c.consoleEQ[j] = extreme(uConsoleTreble + j);
            }
            for (int j = 0; j < 3; ++j)
            {
              c.colour[j] = extreme(uColourInput + j);
              c.butter[j] = extreme(uButterCompress + j);
            }
            c.butterSpeed = extreme(uButterSpeed);
            c.butterStyle = segment % 3;
            c.colourDesk = segment;
          }
          const int boundary = std::min(count, (segment + 1) * 2048);
          const int n =
            std::min(boundary - pos, shortBlocks ? std::array<int, 5>{1, 3, 64, 127, 256}[block++ % 5] : 512);
          allocations = deletions = 0;
          tracking = true;
          Eigen::internal::set_is_malloc_allowed(false);
          stage.Process(audio[0].data() + pos, n, true, 0., 0., {}, {}, c, audio[1].data() + pos);
          Eigen::internal::set_is_malloc_allowed(true);
          tracking = false;
          assert(allocations == 0 && deletions == 0);
          pos += n;
        }
        return audio;
      };
      for (bool automate : {false, true})
      {
        const auto normal = render(false, automate), varied = render(true, automate);
        for (int ch = 0; ch < 2; ++ch)
          for (size_t i = 0; i < varied[ch].size(); ++i)
          {
            assert(std::isfinite(varied[ch][i]) && std::abs(varied[ch][i]) < 64.);
            assert(std::abs(normal[ch][i] - varied[ch][i]) < 1.e-12);
          }
      }
      // Exact dry semantics include true digital black and above-unity input.
      SlotOutboard outboard;
      outboard.Reset(rate, effect);
      UtilityControls c;
      c.colour = {18., 18., 0.};
      c.strip[5] = c.butter[1] = 0.;
      c.strip[6] = c.butter[2] = 0.;
      std::array<double, 5> left{0., .1, -.5, 2., -1.5}, right{-.1, 0., .4, -2., 1.5};
      const auto originalL = left, originalR = right;
      outboard.Process(left.data(), right.data(), 5, c);
      assert(left == originalL && right == originalR);

      // Dual-mono cores must not feed left input into a silent right channel.
      outboard.Reset(rate, effect);
      c = {};
      std::array<double, 512> l{}, r{};
      l.fill(.2);
      outboard.Process(l.data(), r.data(), 512, c);
      for (double x : r)
        assert(std::abs(x) < 1.e-5); // no crosstalk
    }

  // Open cuts and zero compression/saturation are exact dry.
  SlotOutboard neutral;
  neutral.Reset(48000., SlotEffect::OutboardChannel);
  UtilityControls c;
  c.strip = {0., 100., 0., 0., 0., 0., 100.};
  std::array<double, 4> l{.2, -.2, .6, -.6};
  const auto dry = l;
  neutral.Process(l.data(), nullptr, 4, c);
  assert(l == dry);

  // Mono-lane parity across both strip paths and all eight consoles.
  for (const auto effect : effects)
    for (double rate : {44100., 48000., 192000.})
    {
      const int desks = effect == SlotEffect::ConsoleColour ? 8 : 1;
      for (int desk = 0; desk < desks; ++desk)
      {
        SlotOutboard monoFx, stereoFx;
        monoFx.Reset(rate, effect);
        stereoFx.Reset(rate, effect);
        UtilityControls uc;
        uc.colourDesk = desk;
        uc.strip = {60., 8000., 35., 45., 25., 0., 100.};
        uc.consoleEQ = {4., -2., 3., 600., 100., 10000., 40.};
        uc.butter = {65., 0., 100.};
        uc.colour = {6., 0., 100.};
        std::array<double, 512> mL{}, sL{}, sR{};
        for (int i = 0; i < 512; ++i)
          mL[i] = sL[i] = sR[i] = .25 * std::sin(i * .071) + .05 * std::cos(i * .19);
        allocations = deletions = 0; tracking = true;
        Eigen::internal::set_is_malloc_allowed(false);
        monoFx.Process(mL.data(), nullptr, 512, uc);
        Eigen::internal::set_is_malloc_allowed(true);
        tracking = false;
        assert(allocations == 0 && deletions == 0);
        stereoFx.Process(sL.data(), sR.data(), 512, uc);
        for (int i = 0; i < 512; ++i)
          assert(std::isfinite(mL[i]) && mL[i] == sL[i]);
      }
    }
  // All eight desk voicings are distinct and channel independent.
  for (double rate : {44100., 48000., 192000.})
  {
    std::array<double, 8> consoleSums{};
    for (int desk = 0; desk < 8; ++desk)
    {
      grid_colour::ConsoleColour mono, stereo;
      mono.Reset(rate); stereo.Reset(rate);
      mono.Set(desk); stereo.Set(desk);
      for (int i = 0; i < 2048; ++i)
      {
        double m = .37 * std::sin(i * .083) + .11 * std::cos(i * .53);
        double left = m, right = -.15 * std::cos(i * .041);
        mono.TickMono(m); stereo.Tick(left, right);
        assert(std::isfinite(m) && m == left);
        consoleSums[desk] += m * m;
      }
      for (int prev = 0; prev < desk; ++prev)
        assert(std::abs(consoleSums[desk] - consoleSums[prev]) > 1.e-5);
    }
  }
  // PR D: Guitar headroom calibration (+12 dB pre / -12 dB post) on Tape & Console Colour,
  // Outboard Channel active compression at 20%, stereo-linked detector, and 2x oversampled soft saturation.
  {
    constexpr double rate = 48000., testHz = 437.5; // Exact 56 cycles in 6144 samples -> zero spectral leakage.
    constexpr int frames = 8192, skip = 2048;
    auto harmonicRatio = [&](const std::vector<double>& y, double freq) {
      double f1c = 0., f1s = 0., f3c = 0., f3s = 0.;
      for (int i = skip; i < frames; ++i)
      {
        const double ph = 2. * grid_fx::pi * freq * i / rate;
        f1c += y[i] * std::cos(ph); f1s += y[i] * std::sin(ph);
        f3c += y[i] * std::cos(3. * ph); f3s += y[i] * std::sin(3. * ph);
      }
      return std::hypot(f3c, f3s) / std::max(1.e-12, std::hypot(f1c, f1s));
    };
    auto rms = [&](const std::vector<double>& y) {
      double e = 0.;
      for (int i = skip; i < frames; ++i) e += y[i] * y[i];
      return std::sqrt(e / (frames - skip));
    };
    // Tape: Guitar headroom saturates guitar-level (-18 dBFS) signals more than Studio while keeping unity level.
    {
      SlotTape studioTape, guitarTape;
      studioTape.Reset(rate); guitarTape.Reset(rate);
      UtilityControls cs, cg;
      cs.tape = {0., 0., 100., 0.}; cs.tapeHeadroom = 0;
      cg.tape = {0., 0., 100., 0.}; cg.tapeHeadroom = 1;
      std::vector<double> ys(frames), yg(frames);
      for (int i = 0; i < frames; ++i) ys[i] = yg[i] = .2 * std::sin(2. * grid_fx::pi * testHz * i / rate);
      studioTape.Process(ys.data(), frames, cs);
      guitarTape.Process(yg.data(), frames, cg);
      assert(harmonicRatio(yg, testHz) > 4. * harmonicRatio(ys, testHz));
      const double gainRatio = rms(yg) / std::max(1.e-12, rms(ys));
      assert(gainRatio > .8 && gainRatio < 1.05);
    }
    // Console Colour: Guitar headroom increases harmonic richness on guitar-level signals while staying near unity.
    {
      SlotOutboard studioCol, guitarCol;
      studioCol.Reset(rate, SlotEffect::ConsoleColour);
      guitarCol.Reset(rate, SlotEffect::ConsoleColour);
      UtilityControls cs, cg;
      cs.colourDesk = cg.colourDesk = 2; // Lush
      cs.colour = cg.colour = {0., 0., 100.};
      cs.colourHeadroom = 0; cg.colourHeadroom = 1;
      std::vector<double> ls(frames), rs(frames), lg(frames), rg(frames);
      for (int i = 0; i < frames; ++i) ls[i] = rs[i] = lg[i] = rg[i] = .125 * std::sin(2. * grid_fx::pi * testHz * i / rate);
      studioCol.Process(ls.data(), rs.data(), frames, cs);
      guitarCol.Process(lg.data(), rg.data(), frames, cg);
      assert(harmonicRatio(lg, testHz) > 2. * harmonicRatio(ls, testHz));
      const double gainRatio = rms(lg) / std::max(1.e-12, rms(ls));
      assert(gainRatio > .75 && gainRatio < 1.15);
    }
    // Outboard Channel: 20% Compress actively compresses, detector is stereo-linked, and saturation keeps the quiet gain.
    {
      SlotOutboard strip;
      strip.Reset(rate, SlotEffect::OutboardChannel);
      UtilityControls uc;
      uc.strip = {0., 100., 20., 25., 0., 0., 100.};
      std::vector<double> l(frames), r(frames);
      for (int i = 0; i < frames; ++i) l[i] = r[i] = .25 * std::sin(2. * grid_fx::pi * 330. * i / rate);
      strip.Process(l.data(), r.data(), frames, uc);
      assert(strip.Reduction() > .4);

      // The soft note gets bounded makeup. Across the two moderate levels,
      // the change in output gain equals the change in metered reduction.
      std::array<double, 3> levelDB{}, reductionDB{};
      const std::array<double, 3> peaks{.005, .10, .20};
      for (size_t j = 0; j < peaks.size(); ++j)
      {
        strip.Reset(rate, SlotEffect::OutboardChannel);
        for (int i = 0; i < frames; ++i)
          l[i] = r[i] = peaks[j] * std::sin(2. * grid_fx::pi * testHz * i / rate);
        strip.Process(l.data(), r.data(), frames, uc);
        levelDB[j] = 20. * std::log10(rms(l) / (peaks[j] / std::sqrt(2.)));
        reductionDB[j] = strip.Reduction();
      }
      assert(reductionDB[2] - reductionDB[1] > 3.);
      assert(std::abs((levelDB[1] - levelDB[2]) - (reductionDB[2] - reductionDB[1])) < .1);
      assert(reductionDB[0] < .01 && levelDB[0] > 3.5 && levelDB[0] < 4.5);

      // Compare active parallel compression with a reference wet signal built
      // from the compressor output and the same saturation stage.
      for (double testRate : {48000., 96000.})
      {
        constexpr double amount = .20, speed = .25;
        grid_colour::ChannelStrip compressor;
        compressor.Reset(testRate);
        compressor.Set(0., 1., amount, speed);
        std::vector<double> dry(frames), wet(frames);
        for (int i = 0; i < frames; ++i)
        {
          dry[i] = wet[i] = .25 * std::sin(2. * grid_fx::pi * testHz * i / testRate);
          compressor.Tick(wet[i], nullptr);
        }

        SlotOutboard saturation, parallel;
        saturation.Reset(testRate, SlotEffect::OutboardChannel);
        parallel.Reset(testRate, SlotEffect::OutboardChannel);
        UtilityControls satOnly, mixed;
        satOnly.strip = {0., 100., 0., 25., 100., 0., 100.};
        mixed.strip = {0., 100., 20., 25., 100., 0., 50.};
        saturation.Process(wet.data(), nullptr, frames, satOnly);
        l = r = dry;
        parallel.Process(l.data(), r.data(), frames, mixed);

        grid_oversampling::IIR<2> dryPhase;
        dryPhase.Reset();
        for (int i = 0; i < frames; ++i)
        {
          const double dryRef = testRate < 88200. ? dryPhase.Tick(dry[i], [](double x) { return x; }) : dry[i];
          if (i >= frames / 2)
          {
            const double expected = .5 * (dryRef + wet[i] * compressor.MakeupGain());
            assert(std::abs(l[i] - expected) < 1.e-8 && l[i] == r[i]);
          }
        }

        // A running strip returns to exact stereo dry after Mix settles at 0%.
        mixed.strip[6] = 0.;
        for (int sample = 0; sample < static_cast<int>(.8 * testRate); sample += frames)
        {
          l = r = dry;
          parallel.Process(l.data(), r.data(), frames, mixed);
        }
        assert(l == dry && r == dry);
      }

      // Stereo-linked detector: loud L compresses quiet R equally (no center-image shift).
      SlotOutboard linked, soloR;
      linked.Reset(rate, SlotEffect::OutboardChannel);
      soloR.Reset(rate, SlotEffect::OutboardChannel);
      uc.strip = {0., 100., 60., 40., 0., 0., 100.};
      std::vector<double> lLoud(frames), rLinked(frames), lZero(frames, 0.), rSolo(frames);
      for (int i = 0; i < frames; ++i)
      {
        lLoud[i] = .5 * std::sin(2. * grid_fx::pi * 220. * i / rate);
        rLinked[i] = rSolo[i] = .03 * std::sin(2. * grid_fx::pi * 660. * i / rate);
      }
      linked.Process(lLoud.data(), rLinked.data(), frames, uc);
      soloR.Process(lZero.data(), rSolo.data(), frames, uc);
      assert(rms(rLinked) < .75 * rms(rSolo));

      // Unity-slope saturation: quiet signal stays within +-0.5 dB from 0% to 100% Saturate; hot signal saturates.
      SlotOutboard cleanS, satS;
      cleanS.Reset(rate, SlotEffect::OutboardChannel);
      satS.Reset(rate, SlotEffect::OutboardChannel);
      UtilityControls u0, u100;
      u0.strip = {0., 100., 0., 25., 0., 0., 100.};
      u100.strip = {0., 100., 0., 25., 100., 0., 100.};
      std::vector<double> q0(frames), q100(frames), h0(frames), h100(frames);
      for (int i = 0; i < frames; ++i)
      {
        q0[i] = q100[i] = .03 * std::sin(2. * grid_fx::pi * testHz * i / rate);
        h0[i] = h100[i] = .35 * std::sin(2. * grid_fx::pi * testHz * i / rate);
      }
      cleanS.Process(q0.data(), nullptr, frames, u0);
      satS.Process(q100.data(), nullptr, frames, u100);
      const double quietRatio = rms(q100) / std::max(1.e-12, rms(q0));
      assert(quietRatio > .94 && quietRatio < 1.06);
      cleanS.Reset(rate, SlotEffect::OutboardChannel);
      satS.Reset(rate, SlotEffect::OutboardChannel);
      cleanS.Process(h0.data(), nullptr, frames, u0);
      satS.Process(h100.data(), nullptr, frames, u100);
      assert(harmonicRatio(h100, testHz) > .02 && harmonicRatio(h0, testHz) < 1.e-5);

      // Regression (PR #215 P2): Outboard Channel small-signal partial Mix (50%) must stay phase-aligned
      // with the 2x saturation oversampler across frequencies and across the 88.2 kHz rate boundary.
      for (double testRate : {48000., 88200., 96000.})
        for (double hz : {1000., 3000., 6000., 12000.})
        {
          SlotOutboard halfMix;
          halfMix.Reset(testRate, SlotEffect::OutboardChannel);
          UtilityControls pm;
          pm.strip = {0., 100., 0., 25., .1, 0., 50.};
          const int n = static_cast<int>(testRate * .1), settle = n / 2;
          std::vector<double> pl(n), pr(n);
          for (int i = 0; i < n; ++i) pl[i] = pr[i] = 1.e-4 * std::sin(2. * grid_fx::pi * hz * i / testRate);
          halfMix.Process(pl.data(), pr.data(), n, pm);
          double inE = 0., outE = 0.;
          for (int i = settle; i < n; ++i)
          {
            const double ref = 1.e-4 * std::sin(2. * grid_fx::pi * hz * i / testRate);
            inE += ref * ref;
            outE += pl[i] * pl[i];
          }
          const double gain = std::sqrt(outE / std::max(1.e-30, inE));
          assert(gain > .95 && gain < 1.05);
        }
    }
  }
  std::cout << "Outboard: five rates, stereo, extremes, variable blocks, exact dry, mono-lane, BussColors4 ring, headroom, linked strip, no allocation\n";
}

void TestAirDynamics()
{
  std::array<std::array<double, 5>, 2> closure{};
  int rateIndex = 0;
  for (double rate : {44100., 48000., 88200., 96000., 192000.})
  {
    for (auto effect : {SlotEffect::DigitalBlack})
      for (int mode = 0; mode < 2; ++mode)
      {
        const auto render = [&](bool varied, bool automate) {
          SlotConfig config;
          config.effect = effect;
          NAMStage stage;
          stage.Publish(PrepareSlot(config, rate, 512).dsp);
          stage.ResetStopped(rate, 512);
          assert(stage.Latency() == 0);
          UtilityControls c;
          c.blackMode = mode;
          std::array<std::vector<double>, 2> audio{std::vector<double>(16384), std::vector<double>(16384)};
          for (int i = 0; i < 16384; ++i)
          {
            audio[0][i] = .9 * std::sin(i * .071);
            audio[1][i] = .2 * std::cos(i * .053);
          }
          for (int pos = 0, block = 0; pos < 16384;)
          {
            const int segment = pos / 2048;
            if (automate)
            {
              for (int j = 0; j < 3; ++j)
              {
                const auto& b = kEffectParameters[uBlackThreshold + j];
                c.black[j] = segment % 2 ? b.maximum : b.minimum;
              }
              c.blackMode = segment % 2;
            }
            const int n =
              std::min((segment + 1) * 2048 - pos, varied ? std::array<int, 5>{1, 3, 64, 127, 256}[block++ % 5] : 512);
            allocations = deletions = 0;
            tracking = true;
            Eigen::internal::set_is_malloc_allowed(false);
            stage.Process(audio[0].data() + pos, n, true, 0., 0., {}, {}, c, audio[1].data() + pos);
            Eigen::internal::set_is_malloc_allowed(true);
            tracking = false;
            assert(allocations == 0 && deletions == 0);
            pos += n;
          }
          return audio;
        };
        for (bool automate : {false, true})
        {
          const auto a = render(false, automate), b = render(true, automate);
          for (int ch = 0; ch < 2; ++ch)
            for (size_t i = 0; i < a[ch].size(); ++i)
            {
              assert(std::isfinite(a[ch][i]) && std::abs(a[ch][i]) < 16.);
              assert(std::abs(a[ch][i] - b[ch][i]) < 1.e-12);
            }
        }
        SlotAirDynamics dry;
        dry.Reset(rate, effect);
        UtilityControls c;
        c.blackMode = mode;
        c.black = {-55., 0., 0.};
        std::array<double, 4> l{0., .1, -.2, 1.2}, r{-.1, 0., .3, -1.1};
        const auto beforeL = l, beforeR = r;
        dry.Process(l.data(), r.data(), 4, c);
        assert(l == beforeL && r == beforeR);
      }
    // A low-level tail must become true digital silence in both gate modes.
    // Normalized counters keep closing times stable at the same physical pitch.
    for (int mode = 0; mode < 2; ++mode)
    {
      SlotAirDynamics gate;
      gate.Reset(rate, SlotEffect::DigitalBlack);
      UtilityControls c;
      c.blackMode = mode;
      int last = -1;
      const int count = static_cast<int>(rate * 1.2);
      for (int pos = 0; pos < count;)
      {
        std::array<double, 128> l{}, r{};
        const int n = std::min(128, count - pos);
        for (int i = 0; i < n; ++i)
        {
          const double t = (pos + i) / rate;
          l[i] = r[i] = (t < .1 ? .2 : .0001) * std::sin(2. * grid_fx::pi * 220. * t);
        }
        gate.Process(l.data(), r.data(), n, c);
        for (int i = 0; i < n; ++i)
          if (std::abs(l[i]) > 1.e-12)
            last = pos + i;
        pos += n;
      }
      closure[mode][rateIndex] = last / rate - .1;
      assert(closure[mode][rateIndex] > .015 && closure[mode][rateIndex] < .8);
    }
    ++rateIndex;
  }
  for (const auto& times : closure)
    assert(*std::max_element(times.begin(), times.end()) - *std::min_element(times.begin(), times.end()) < .015);
  // Hold adds time to automatic recovery, independently of the retired mode field.
  for (int mode : {0, 1})
  {
    const auto closeTime = [&](double hold) {
      SlotAirDynamics gate; gate.Reset(48000., SlotEffect::DigitalBlack);
      UtilityControls c; c.blackMode = mode; c.blackHold = hold;
      int last = -1;
      for (int i = 0; i < 48000; ++i)
      {
        double x = (i < 4800 ? .2 : .0001) * std::sin(2. * grid_fx::pi * 220. * i / 48000.);
        gate.Process(&x, nullptr, 1, c);
        if (i >= 4800 && std::abs(x) > 1.e-12) last = i;
      }
      return (last - 4800) / 48000.;
    };
    const double extra = closeTime(100.) - closeTime(0.);
    assert(extra > .09 && extra < .11);
  }
  // PR 5: Mono-lane parity for SlotAirDynamics (both modes) under zero audio allocations.
  for (int mode = 0; mode < 2; ++mode)
  {
    SlotAirDynamics monoFx, stereoFx;
    monoFx.Reset(48000., SlotEffect::DigitalBlack);
    stereoFx.Reset(48000., SlotEffect::DigitalBlack);
    UtilityControls uc;
    uc.blackMode = mode;
    uc.black = {-40., 100., 0.};
    std::array<double, 512> mL{}, sL{}, sR{};
    for (int i = 0; i < 512; ++i)
      mL[i] = sL[i] = sR[i] = (i < 256 ? .25 : .0002) * std::sin(i * .11);
    allocations = deletions = 0; tracking = true;
    Eigen::internal::set_is_malloc_allowed(false);
    monoFx.Process(mL.data(), nullptr, 512, uc);
    Eigen::internal::set_is_malloc_allowed(true);
    tracking = false;
    assert(allocations == 0 && deletions == 0);
    stereoFx.Process(sL.data(), sR.data(), 512, uc);
    for (int i = 0; i < 512; ++i) assert(mL[i] == sL[i]);
  }
  // Digital Black Gate: linked detection and a short causal opening ramp.
  for (int mode = 0; mode < 2; ++mode)
  {
    constexpr double rate = 48000.;
    SlotAirDynamics gate;
    gate.Reset(rate, SlotEffect::DigitalBlack);
    UtilityControls c;
    c.black = {-40., 100., 0.};
    c.blackMode = mode;
    // Open from silence with a loud cosine (peak at sample 0): sample 0 ramps instead of clicking.
    double firstL = .5, firstR = .001;
    gate.Process(&firstL, &firstR, 1, c);
    assert(std::abs(firstL) < .06);
    for (int i = 1; i < 2400; ++i)
    {
      double l = .25 * std::sin(2. * grid_fx::pi * 220. * i / rate);
      double r = .002 * l; // -68 dB right channel, well below -40 dB threshold
      gate.Process(&l, &r, 1, c);
      if (i >= 240) assert(std::abs(r - .002 * l) < 1.e-12); // Stereo link preserves L/R balance.
    }

  }
  // Above-threshold upper notes (659/1000/2000 Hz) in Mode 0 must reach exact unity,
  // including across Mode 1 -> Mode 0 entry, at 44.1-192 kHz.
  for (double rate : {44100., 48000., 96000., 192000.})
    for (double hz : {659., 1000., 2000.})
      for (bool modeSwitch : {false, true})
      {
        if (modeSwitch && (rate != 48000. || hz != 1000.)) continue;
        SlotAirDynamics gate;
        gate.Reset(rate, SlotEffect::DigitalBlack);
        UtilityControls c;
        c.black = {-55., 100., 0.};
        c.blackMode = modeSwitch ? 1 : 0;
        const double amp = std::pow(10., -20. / 20.);
        if (modeSwitch)
        {
          for (int i = 0; i < int(.06 * rate); ++i)
          {
            double l = amp * std::sin(2. * grid_fx::pi * hz * i / rate), r = l;
            gate.Process(&l, &r, 1, c);
          }
          c.blackMode = 0;
        }
        const int total = int(.12 * rate), tail = int(.04 * rate);
        double inE = 0., outE = 0.;
        for (int i = 0; i < total; ++i)
        {
          const double dry = amp * std::sin(2. * grid_fx::pi * hz * i / rate);
          double l = dry, r = dry;
          gate.Process(&l, &r, 1, c);
          if (i >= total - tail) { inE += dry * dry; outE += l * l; }
        }
        assert(std::abs(20. * std::log10(std::sqrt(outE / inE))) < .05);
        assert(gate.Reduction() < .05);
      }
  // Preceding exact-zero idle silence must not inflate Zero crossing hold duration.
  {
    constexpr double rate = 48000.;
    const auto measureClose = [&](bool withSilence) {
      SlotAirDynamics gate;
      gate.Reset(rate, SlotEffect::DigitalBlack);
      UtilityControls c;
      c.black = {-55., 100., 0.};
      c.blackMode = 0;
      if (withSilence)
      {
        std::vector<double> zl(int(.5 * rate), 0.), zr(int(.5 * rate), 0.);
        gate.Process(zl.data(), zr.data(), int(zl.size()), c);
      }
      const double aBurst = std::pow(10., -20. / 20.), aTail = std::pow(10., -80. / 20.);
      const int nBurst = int(.1 * rate), nTail = int(.5 * rate);
      for (int i = 0; i < nBurst; ++i)
      {
        double l = aBurst * std::sin(2. * grid_fx::pi * 220. * i / rate), r = l;
        gate.Process(&l, &r, 1, c);
      }
      int last = -1;
      for (int i = 0; i < nTail; ++i)
      {
        double l = aTail * std::sin(2. * grid_fx::pi * 220. * (nBurst + i) / rate), r = l;
        gate.Process(&l, &r, 1, c);
        if (std::abs(l) > 1.e-12) last = i;
      }
      return last >= 0 ? (last + 1) / rate : 0.;
    };
    const double tImmediate = measureClose(false), tAfterSilence = measureClose(true);
    assert(tImmediate > .02 && tImmediate < .5 && std::abs(tAfterSilence - tImmediate) < .005);
  }
  // Quiet low notes retain their fundamentals, including exact-zero crossings.
  // Their phase/brightness intentionally changes with the dark-tail filter.
  for (double rate : {44100., 48000., 96000., 192000.})
    for (double hz : {82.4, 100., 125.})
      for (double phase : {0., .1})
      {
        SlotAirDynamics gate;
        gate.Reset(rate, SlotEffect::DigitalBlack);
        UtilityControls c;
        c.black = {-55., 100., 0.};
        c.blackHold = 0.;
        c.blackMode = 0;
        const double amp = .002; // -53.98 dBFS, ~1 dB above -55 dB Threshold
        const int total = int(.8 * rate), tailStart = int(.6 * rate);
        double inE = 0., outE = 0.;
        for (int pos = 0; pos < total;)
        {
          std::array<double, 128> l{}, r{}, dry{};
          const int n = std::min(128, total - pos);
          for (int i = 0; i < n; ++i)
          {
            const double x = amp * std::sin(2. * grid_fx::pi * hz * (pos + i) / rate + phase);
            l[i] = r[i] = dry[i] = x;
          }
          gate.Process(l.data(), r.data(), n, c);
          if (pos >= tailStart)
          {
            assert(gate.Reduction() < .15);
            for (int i = 0; i < n; ++i)
            {
              inE += dry[i] * dry[i];
              outE += l[i] * l[i];
            }
          }
          pos += n;
        }
        assert(std::abs(20. * std::log10(std::sqrt(outE / inE))) < .05);
      }
  // Raising Mix to 100 must eventually land on exact silence, not a smoothed dry leak.
  {
    SlotAirDynamics gate; gate.Reset(48000., SlotEffect::DigitalBlack);
    UtilityControls c; c.black = {-48., 50., 0.};
    for (int i = 0; i < 96000; ++i)
    {
      if (i == 24000) c.black[1] = 100.;
      double x = .0002 * std::sin(i * .05);
      gate.Process(&x, nullptr, 1, c);
      if (i > 72000) assert(x == 0.);
    }
  }
  // The distinctive behavior: hush high-frequency content before muting the low note.
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    SlotAirDynamics gate; gate.Reset(rate, SlotEffect::DigitalBlack);
    UtilityControls c; c.black = {-48., 100., 0.};
    double lowS = 0., lowC = 0., highS = 0., highC = 0.;
    for (int i = 0; i < int(2 * rate); ++i)
    {
      double l = .0045 * std::sin(2. * grid_fx::pi * 110. * i / rate)
                 + .0005 * std::sin(2. * grid_fx::pi * 8000. * i / rate), r = -.17 * l;
      gate.Process(&l, &r, 1, c);
      assert(std::abs(r + .17 * l) < 1.e-12);
      if (i >= rate)
      {
        lowS += l * std::sin(2. * grid_fx::pi * 110. * i / rate);
        lowC += l * std::cos(2. * grid_fx::pi * 110. * i / rate);
        highS += l * std::sin(2. * grid_fx::pi * 8000. * i / rate);
        highC += l * std::cos(2. * grid_fx::pi * 8000. * i / rate);
      }
    }
    assert(2. * std::hypot(lowS, lowC) / rate > .0044);
    assert(2. * std::hypot(highS, highC) / rate < .0002);
    assert(gate.Reduction() < 1.); // Phase shifts must not masquerade as 120 dB closure.
    // Both historical mode values give the same samples; changing one cannot reset a tail.
    SlotAirDynamics a, b; a.Reset(rate, SlotEffect::DigitalBlack); b.Reset(rate, SlotEffect::DigitalBlack);
    for (int i = 0; i < int(rate); ++i)
    {
      double x = .02 * std::sin(i * .05), y = x;
      c.blackMode = 0; a.Process(&x, nullptr, 1, c);
      c.blackMode = (i / 512) % 2; b.Process(&y, nullptr, 1, c);
      assert(x == y);
    }
  }
  std::cout << "Dark gate: five rates, legacy mode parity, tail filtering, exact dry, mono-lane, no "
               "allocation and hold/recovery tests passed\n";
}
