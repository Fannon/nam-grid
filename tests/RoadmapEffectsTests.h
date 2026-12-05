#pragma once
#include "SlotOperations.h"

void TestVibeCoefficientClock()
{
  // The 16-sample coefficient quantum must follow the exact per-sample optical sweep:
  // an independent reference recomputes the lamp and allpass coefficients every sample.
  for (double rate : {44100., 48000., 96000.})
    for (double speed : {1.2, 10.})
    {
      UtilityControls c; c.modulation = {speed, 100., 0., 50., 100.}; c.vibeMode = 1.;
      grid_roadmap::Vibe vibe; vibe.Reset(rate);
      constexpr double centers[]{180., 430., 1050., 2900.};
      std::array<double, 4> state{};
      double phase = 0., error = 0., energy = 0.;
      for (int i = 0; i < static_cast<int>(rate); ++i)
      {
        const double input = .1 * std::sin(.073 * i) + .05 * std::sin(.31 * i);
        double processed = input;
        vibe.Process(&processed, 1, c);
        // Controls start settled, so the reference uses them directly.
        phase = std::fmod(phase + speed / rate, 1.);
        const double lamp = (std::sin(2. * grid_fx::pi * phase) + .28 * std::sin(4. * grid_fx::pi * phase + .6)) * 1.;
        double wet = input;
        for (int j = 0; j < 4; ++j)
        {
          const double t = std::tan(grid_fx::pi * std::min(.4 * rate, centers[j] * std::exp2(lamp * 1.8)) / rate);
          const double a = (t - 1.) / (t + 1.), y = a * wet + state[j];
          state[j] = wet - a * y; wet = y;
        }
        const double expected = wet; // Vibrato mode at full Mix: the wet signal alone.
        if (i > rate * .1) { error += (processed - expected) * (processed - expected); energy += expected * expected; }
      }
      assert(std::sqrt(error / energy) < .005); // Holding coefficients per quantum gave up to ~2.5%.
    }
  // Host blocks do not move the quantum.
  for (double rate : {44100., 96000.})
  {
    UtilityControls c; c.modulation = {7., 80., 0., 50., 100.};
    grid_roadmap::Vibe whole, split; whole.Reset(rate); split.Reset(rate);
    std::vector<double> a(4096), b(4096);
    for (int i = 0; i < 4096; ++i) a[i] = b[i] = .1 * std::sin(.051 * i);
    whole.Process(a.data(), 4096, c);
    for (int at = 0, k = 0; at < 4096; ++k)
    {
      const int n = std::min(4096 - at, std::array<int, 4>{1, 37, 16, 255}[k % 4]);
      split.Process(b.data() + at, n, c); at += n;
    }
    assert(a == b);
  }
}

void TestRoadmapEffects()
{
  TestVibeCoefficientClock();
  for (double rate : {44100., 48000., 96000., 192000.})
  {
    for (int id = static_cast<int>(SlotEffect::Rotary); id <= static_cast<int>(SlotEffect::Distortion); ++id)
    {
      SlotConfig cfg; cfg.effect = static_cast<SlotEffect>(id);
      NAMStage a, b;
      a.Publish(PrepareSlot(cfg, rate, 512).dsp); b.Publish(PrepareSlot(cfg, rate, 512).dsp);
      a.ResetStopped(rate, 512); b.ResetStopped(rate, 512);
      const int count = static_cast<int>(rate * .16);
      std::vector<double> l(count), r(count), expectedL(count), expectedR(count);
      for (int i = 0; i < count; ++i)
      {
        l[i] = expectedL[i] = .15 * std::sin(2. * grid_fx::pi * 220. * i / rate);
        r[i] = expectedR[i] = .1 * std::cos(2. * grid_fx::pi * 131. * i / rate);
      }
      UtilityControls c; c.delay[0] = 35.; c.stutter[0] = 20.;
      for (int pos = 0; pos < count; pos += 512)
        a.Process(expectedL.data() + pos, std::min(512, count - pos), true, 0, 0, {}, {}, c, expectedR.data() + pos);
      int block = 0;
      for (int pos = 0; pos < count;)
      {
        const int n = std::min(std::array<int, 5>{1, 3, 127, 64, 512}[block++ % 5], count - pos);
        allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
        b.Process(l.data() + pos, n, true, 0, 0, {}, {}, c, r.data() + pos);
        Eigen::internal::set_is_malloc_allowed(true); tracking = false;
        assert(allocations == 0 && deletions == 0);
        pos += n;
      }
      double energy = 0.;
      for (int i = 0; i < count; ++i)
      {
        assert(std::isfinite(l[i]) && std::isfinite(r[i]));
        assert(std::abs(l[i] - expectedL[i]) < 1.e-9 && std::abs(r[i] - expectedR[i]) < 1.e-9);
        energy += l[i] * l[i] + r[i] * r[i];
      }
      assert(energy > .001);
      std::array<double, 512> x{}, y{};
      for (int n = 0; n < 8; ++n)
      {
        x.fill(.123); y.fill(-.234);
        b.Process(x.data(), 512, false, 0, 0, {}, {}, c, y.data());
      }
      assert(std::abs(x.back() - .123) < 1.e-12 && std::abs(y.back() + .234) < 1.e-12);
    }

    // Fractional timing has exact zero-delay passthrough, and a half-sample
    // impulse uses symmetric 4-point Catmull-Rom weights (-1/16, 9/16, 9/16, -1/16) summing to unity.
    StereoUtility utility; utility.Reset(rate); UtilityControls c;
    c.fineDelay = 10.5 * 1000. / rate;
    std::array<double, 512> l{}, r{}; l[0] = 1.; r[0] = -.5;
    utility.Process(l.data(), r.data(), 512, c);
    assert(std::abs(l[10] - .5625) < 1.e-10 && std::abs(l[11] - .5625) < 1.e-10);
    assert(std::abs(l[9] + .0625) < 1.e-10 && std::abs(l[12] + .0625) < 1.e-10);
    assert(std::abs(r[10] + .28125) < 1.e-10 && std::abs(r[11] + .28125) < 1.e-10);

    grid_roadmap::Limiter limiter; limiter.Reset(rate); c = {}; c.limiter = {-6., 75.};
    for (int block = 0; block < 8; ++block)
    {
      for (int i = 0; i < 512; ++i) { l[i] = 4. * std::sin(i * .15 + block); r[i] = -.25 * l[i]; }
      limiter.Process(l.data(), r.data(), 512, c);
      for (int i = 0; i < 512; ++i)
      {
        assert(std::abs(l[i]) <= std::pow(10., -.3) + 1.e-12);
        assert(std::abs(r[i] + .25 * l[i]) < 1.e-12); // stereo-linked gain
      }
    }
    assert(limiter.Reduction() > 6.);
    {
      // Clip: 0% is the plain limiter exactly; 100% still holds the ceiling, and shaving
      // peaks first leaves the limiter less gain reduction to apply.
      const auto run = [&](double clip, std::array<double, 512>& out) {
        grid_roadmap::Limiter clipped; clipped.Reset(rate); UtilityControls cc; cc.limiter = {-6., 75.}; cc.limiterClip = clip;
        double reduction = 0.;
        for (int block = 0; block < 8; ++block)
        {
          for (int i = 0; i < 512; ++i) { out[i] = 1.2 * std::sin(i * .15 + block); }
          clipped.Process(out.data(), nullptr, 512, cc);
          for (double x : out) assert(std::abs(x) <= std::pow(10., -.3) + 1.e-12);
          reduction = std::max(reduction, clipped.Reduction());
        }
        return reduction;
      };
      std::array<double, 512> plain{}, none{}, full{};
      grid_roadmap::Limiter reference; reference.Reset(rate); UtilityControls rc; rc.limiter = {-6., 75.};
      for (int block = 0; block < 8; ++block)
      {
        for (int i = 0; i < 512; ++i) plain[i] = 1.2 * std::sin(i * .15 + block);
        reference.Process(plain.data(), nullptr, 512, rc);
      }
      const double withoutClip = run(0., none), withClip = run(100., full);
      assert(none == plain);
      assert(withClip < withoutClip - 1.);
      assert(std::abs(grid_roadmap::Limiter::SoftClip(.1, .5) - .1) < 1.e-15); // Below the knee: untouched.
      assert(grid_roadmap::Limiter::SoftClip(100., .5) <= .5 * 1.41253754462 + 1.e-12); // Never past +3 dB.
    }

    // A held capture continues after input stops and resets to actual silence.
    grid_roadmap::Capture capture; capture.Reset(rate); c = {}; c.freeze[1] = 50.;
    for (int block = 0; block < 30; ++block)
    {
      for (int i = 0; i < 512; ++i) l[i] = r[i] = .2 * std::sin((block * 512 + i) * .07);
      capture.Process(l.data(), r.data(), 512, SlotEffect::Freeze, c);
    }
    c.freeze[0] = 1.; double held = 0.;
    for (int block = 0; block < 15; ++block)
    {
      l.fill(0.); r.fill(0.); capture.Process(l.data(), r.data(), 512, SlotEffect::Freeze, c);
      for (double x : l) held += x * x;
    }
    assert(held > .01);
    capture.Reset(rate); l.fill(0.); r.fill(0.); capture.Process(l.data(), r.data(), 512, SlotEffect::Freeze, c);
    for (double x : l) assert(x == 0.);
    // Freeze keeps recording while held so releasing Hold and strumming a new chord
    // re-latches immediately instead of waiting a full Window for mAvailable to refill.
    if (rate == 48000.)
    {
      grid_roadmap::Capture relatch; relatch.Reset(rate);
      UtilityControls fc; fc.freeze = {0., 200., 20., 12000., 100.};
      fc.extra.freezeAttack = 5.; fc.extra.freezeRelease = 5.;
      const int n1 = static_cast<int>(rate * .3);
      std::vector<double> fl(n1), fr(n1);
      for (int i = 0; i < n1; ++i) fl[i] = fr[i] = .25 * std::sin(2. * grid_fx::pi * 220. * i / rate);
      relatch.Process(fl.data(), fr.data(), n1, SlotEffect::Freeze, fc);
      // Hold chord A for 400 ms while playing chord B (550 Hz) underneath.
      fc.freeze[0] = 1.;
      const int nHold = static_cast<int>(rate * .4);
      fl.resize(nHold); fr.resize(nHold);
      for (int i = 0; i < nHold; ++i) fl[i] = fr[i] = .25 * std::sin(2. * grid_fx::pi * 550. * i / rate);
      relatch.Process(fl.data(), fr.data(), nHold, SlotEffect::Freeze, fc);
      // Release Hold briefly (30 ms < 200 ms Window) and re-engage Hold immediately.
      fc.freeze[0] = 0.;
      const int nGap = static_cast<int>(rate * .03);
      fl.resize(nGap); fr.resize(nGap);
      for (int i = 0; i < nGap; ++i) fl[i] = fr[i] = .25 * std::sin(2. * grid_fx::pi * 550. * i / rate);
      relatch.Process(fl.data(), fr.data(), nGap, SlotEffect::Freeze, fc);
      fc.freeze[0] = 1.;
      const int nNew = static_cast<int>(rate * .12);
      fl.assign(nNew, 0.); fr.assign(nNew, 0.);
      relatch.Process(fl.data(), fr.data(), nNew, SlotEffect::Freeze, fc);
      double energy550 = 0.;
      for (int i = static_cast<int>(rate * .02); i < nNew; ++i) energy550 += fl[i] * fl[i];
      assert(energy550 > 5.); // Must immediately hold chord B (550 Hz), not stay silent.

      // Correlated sustained tone must not pulse +3 dB during Freeze loop seams, while
      // uncorrelated broadband noise must not dip -3 dB at the seam.
      grid_roadmap::Capture corr; corr.Reset(rate);
      UtilityControls sc; sc.freeze = {0., 200., 20., 20000., 100.};
      sc.extra.freezeAttack = 1.; sc.extra.freezeRelease = 1.;
      const int cap = static_cast<int>(rate * .25), holdLen = static_cast<int>(rate * .6);
      std::vector<double> sl(cap), sr(cap);
      for (int i = 0; i < cap; ++i) sl[i] = sr[i] = .25 * std::sin(2. * grid_fx::pi * 200. * i / rate);
      corr.Process(sl.data(), sr.data(), cap, SlotEffect::Freeze, sc);
      sc.freeze[0] = 1.;
      sl.assign(holdLen, 0.); sr.assign(holdLen, 0.);
      corr.Process(sl.data(), sr.data(), holdLen, SlotEffect::Freeze, sc);
      double seamPeak = 0.;
      for (int i = static_cast<int>(rate * .05); i < holdLen; ++i) seamPeak = std::max(seamPeak, std::abs(sl[i]));
      assert(seamPeak > .22 && seamPeak < .27); // Equal-power alone pulsed to ~0.352 (+3 dB).

      grid_roadmap::Capture uncorr; uncorr.Reset(rate);
      sc.freeze[0] = 0.;
      uint32_t seed = 0x13579bdfu;
      sl.resize(cap); sr.resize(cap);
      for (int i = 0; i < cap; ++i)
      {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        sl[i] = sr[i] = (static_cast<double>(seed) / 4294967296. - .5) * .4;
      }
      uncorr.Process(sl.data(), sr.data(), cap, SlotEffect::Freeze, sc);
      sc.freeze[0] = 1.;
      sl.assign(holdLen, 0.); sr.assign(holdLen, 0.);
      uncorr.Process(sl.data(), sr.data(), holdLen, SlotEffect::Freeze, sc);
      // Compare 5 ms RMS centered at the seam midpoint (190 ms into the 200 ms capture) vs body (80 ms).
      const int winHalf = static_cast<int>(rate * .005);
      const auto rmsAt = [&](int center) {
        double sum = 0.;
        for (int i = center - winHalf; i < center + winHalf; ++i) sum += sl[i] * sl[i];
        return std::sqrt(sum / (2 * winHalf));
      };
      const double bodyRms = rmsAt(static_cast<int>(rate * .08));
      const double seamRms = rmsAt(static_cast<int>(rate * .19));
      assert(bodyRms > .05 && seamRms > .8 * bodyRms); // Linear crossfade dipped to ~0.707.

      // Automated Freeze Crossfade must stay block-partition invariant and bounded.
      grid_roadmap::Capture autoA, autoB; autoA.Reset(rate); autoB.Reset(rate);
      UtilityControls ac; ac.freeze = {0., 200., 20., 20000., 100.};
      ac.extra.freezeAttack = 1.; ac.extra.freezeRelease = 1.;
      std::vector<double> aL(cap), aR(cap), bL(cap), bR(cap);
      for (int i = 0; i < cap; ++i) aL[i] = aR[i] = bL[i] = bR[i] = .25 * std::sin(2. * grid_fx::pi * 200. * i / rate);
      autoA.Process(aL.data(), aR.data(), cap, SlotEffect::Freeze, ac);
      autoB.Process(bL.data(), bR.data(), cap, SlotEffect::Freeze, ac);
      ac.freeze[0] = 1.;
      const int autoBlocks = 150;
      double autoPeak = 0.;
      for (int b = 0; b < autoBlocks; ++b)
      {
        ac.freeze[2] = 1. + 99. * (.5 + .5 * std::sin(2. * grid_fx::pi * 20. * (b * 128) / rate));
        std::array<double, 128> lA{}, rA{}, lB{}, rB{};
        autoA.Process(lA.data(), rA.data(), 128, SlotEffect::Freeze, ac);
        const int parts[]{1, 31, 96};
        int off = 0;
        for (int p : parts) { autoB.Process(lB.data() + off, rB.data() + off, p, SlotEffect::Freeze, ac); off += p; }
        for (int i = 0; i < 128; ++i)
        {
          assert(lA[i] == lB[i] && rA[i] == rB[i]);
          if (b >= 15) autoPeak = std::max(autoPeak, std::abs(lA[i]));
        }
      }
      assert(autoPeak > .22 && autoPeak < .4);
    }
    // Doubler High Cut crossing 20 kHz must fade smoothly instead of hard-stepping at < 20000 Hz.
    if (rate == 48000.)
    {
      grid_roadmap::Doubler doubler; doubler.Reset(rate);
      UtilityControls dc; dc.doubler = {6., 12., 100., 100., 0.}; dc.extra.doubleHighCut = 20000.;
      const int settle = 2400, check = 256;
      std::vector<double> dl(settle + check), dr(settle + check);
      for (size_t i = 0; i < dl.size(); ++i) dl[i] = dr[i] = .25 * std::sin(2. * grid_fx::pi * 100. * i / rate);
      doubler.Process(dl.data(), dr.data(), settle, dc);
      double settledDiff = 0.;
      for (int i = settle - 256; i < settle; ++i)
        settledDiff = std::max(settledDiff, std::abs(dl[i] - 2. * dl[i - 1] + dl[i - 2]));
      dc.extra.doubleHighCut = 19999.;
      doubler.Process(dl.data() + settle, dr.data() + settle, check, dc);
      double jumpDiff = 0.;
      for (int i = settle; i < settle + check; ++i)
        jumpDiff = std::max(jumpDiff, std::abs(dl[i] - 2. * dl[i - 1] + dl[i - 2]));
      assert(jumpDiff < 1.5 * settledDiff);
    }
    // ReverseDelay switches banks via mTransition and must not also loop-wrap fade
    // the end of a reversed chunk back into its own beginning.
    if (rate == 48000.)
    {
      grid_roadmap::Capture rev; rev.Reset(rate);
      UtilityControls rc; rc.delay = {50., 0., 20000., 0., 100.}; rc.extra.reverseFeedback = 0.;
      const int win = static_cast<int>(.05 * rate);
      std::vector<double> rl(win * 2), rr(win * 2);
      for (int i = 0; i < win; ++i) rl[i] = rr[i] = .5 * static_cast<double>(i) / win;
      rev.Process(rl.data(), rr.data(), static_cast<int>(rl.size()), SlotEffect::ReverseDelay, rc);
      // During the final 3 ms of the second window, the reversed ramp decays toward 0;
      // a stray loop-wrap crossfade pulls it back up toward ~0.48.
      double endMax = 0.;
      for (int i = win * 2 - static_cast<int>(.003 * rate); i < win * 2; ++i)
        endMax = std::max(endMax, std::abs(rl[i]));
      assert(endMax < .08);

      // Increasing Time mid-capture can wrap the old bank before the longer bank is ready;
      // the wrap must still crossfade rather than clicking on a steady tone.
      rev.Reset(rate);
      rc.delay = {100., 0., 20000., 0., 100.};
      const int warm = static_cast<int>(.25 * rate), grown = static_cast<int>(.4 * rate);
      std::vector<double> tl(warm + grown), tr(warm + grown);
      for (int i = 0; i < warm + grown; ++i)
        tl[i] = tr[i] = .35 * std::cos(2. * grid_fx::pi * 445. * i / rate);
      rev.Process(tl.data(), tr.data(), warm, SlotEffect::ReverseDelay, rc);
      rc.delay[0] = 300.;
      for (int pos = warm; pos < warm + grown; pos += 128)
      {
        const int n = std::min(128, warm + grown - pos);
        rev.Process(tl.data() + pos, tr.data() + pos, n, SlotEffect::ReverseDelay, rc);
      }
      double maxJump = 0.;
      for (int i = warm + 1; i < warm + grown; ++i)
        maxJump = std::max(maxJump, std::abs(tl[i] - tl[i - 1]));
      assert(maxJump < .05);

      // Dual 50%-overlapped Hann heads keep steady-state amplitude near constant without dips,
      // and the 70 Hz feedback HPF keeps sustained low-frequency buildup bounded.
      rev.Reset(rate);
      rc.delay = {100., 0., 20000., 0., 100.}; rc.extra.reverseFeedback = 0.;
      std::vector<double> steady(static_cast<int>(.6 * rate)), steadyR(static_cast<int>(.6 * rate));
      for (int i = 0; i < static_cast<int>(steady.size()); ++i)
        steady[i] = steadyR[i] = .25 * std::sin(2. * grid_fx::pi * 330. * i / rate);
      rev.Process(steady.data(), steadyR.data(), static_cast<int>(steady.size()), SlotEffect::ReverseDelay, rc);
      double minWinPeak = 1.;
      const int seg = static_cast<int>(.02 * rate);
      for (int pos = static_cast<int>(.2 * rate); pos + seg <= static_cast<int>(steady.size()); pos += seg)
      {
        double segPeak = 0.;
        for (int i = pos; i < pos + seg; ++i) segPeak = std::max(segPeak, std::abs(steady[i]));
        minWinPeak = std::min(minWinPeak, segPeak);
      }
      assert(minWinPeak > .12);

      rev.Reset(rate);
      rc.extra.reverseFeedback = 85.;
      std::vector<double> sub(static_cast<int>(1.5 * rate)), subR(static_cast<int>(1.5 * rate));
      for (int i = 0; i < static_cast<int>(.2 * rate); ++i)
        sub[i] = subR[i] = .25 * std::sin(2. * grid_fx::pi * 35. * i / rate);
      rev.Process(sub.data(), subR.data(), static_cast<int>(sub.size()), SlotEffect::ReverseDelay, rc);
      double earlySub = 0., lateSub = 0.;
      for (int i = static_cast<int>(.2 * rate); i < static_cast<int>(.4 * rate); ++i)
        earlySub = std::max(earlySub, std::abs(sub[i]));
      for (int i = static_cast<int>(1.2 * rate); i < static_cast<int>(1.5 * rate); ++i)
        lateSub = std::max(lateSub, std::abs(sub[i]));
      assert(lateSub < .1 * earlySub);

      // Long synced reverse windows up to 8 s (30 BPM, 1/1) require 2x window history
      // so moving read cursors never hit overwritten writer samples (e.g. at ~13.06 s).
      const int total = static_cast<int>(15. * rate);
      const int startup = static_cast<int>(8.05 * rate);
      UtilityControls longSync;
      longSync.delay = {100., 0., 20000., 0., 100.};
      longSync.extra.reverseFeedback = 0.;
      longSync.sync = true; longSync.tempo = 30.; longSync.division = 9; // 8.0 s

      grid_roadmap::Capture longRev; longRev.Reset(rate);
      double prevRev = 0., maxRevJump = 0.;
      std::array<double, 512> bl{}, br{};
      for (int pos = 0; pos < total; pos += 512)
      {
        const int n = std::min(512, total - pos);
        for (int i = 0; i < n; ++i)
          bl[i] = br[i] = .5 * static_cast<double>(pos + i) / total;
        longRev.Process(bl.data(), br.data(), n, SlotEffect::ReverseDelay, longSync);
        for (int i = 0; i < n; ++i)
        {
          if (pos + i > startup)
            maxRevJump = std::max(maxRevJump, std::abs(bl[i] - prevRev));
          prevRev = bl[i];
        }
      }
      assert(maxRevJump < 1.e-4);

      SlotConfig revCfg; revCfg.effect = SlotEffect::ReverseDelay;
      NAMStage revStage;
      revStage.Publish(PrepareSlot(revCfg, rate, 512).dsp);
      revStage.ResetStopped(rate, 512);
      prevRev = 0.; maxRevJump = 0.;
      for (int pos = 0; pos < total; pos += 512)
      {
        const int n = std::min(512, total - pos);
        for (int i = 0; i < n; ++i)
          bl[i] = br[i] = .5 * static_cast<double>(pos + i) / total;
        revStage.Process(bl.data(), n, true, 0., 0., {}, {}, longSync, br.data());
        for (int i = 0; i < n; ++i)
        {
          if (pos + i > startup)
            maxRevJump = std::max(maxRevJump, std::abs(bl[i] - prevRev));
          prevRev = bl[i];
        }
      }
      assert(maxRevJump < 1.e-4);
    }
  }
  UtilityControls c;
  std::array<double, 512> x{};
  // The expanded EQ's notch rejects its selected center without requiring gain.
  SlotParametricEQ notch; notch.Reset(48000.); c = {}; c.frequency = 1000.; c.q = 8.; c.eqMode = 1.;
  double notchEnergy = 0.;
  for (int block = 0; block < 60; ++block)
  {
    for (int i = 0; i < 512; ++i) x[i] = .2 * std::sin(2. * grid_fx::pi * 1000. * (block * 512 + i) / 48000.);
    notch.Process(x.data(), 512, c, {});
    if (block >= 50) for (double value : x) notchEnergy += value * value;
  }
  assert(notchEnergy / 5120. < 1.e-8);
  grid_roadmap::Vibe chorus, vibrato, changing;
  chorus.Reset(48000.); vibrato.Reset(48000.); changing.Reset(48000.);
  std::array<double, 512> chorusOut{}, vibratoOut{}, changingOut{};
  for (int block = 0; block < 4; ++block)
  {
    for (int i = 0; i < 512; ++i)
      chorusOut[i] = vibratoOut[i] = changingOut[i] = .2 * std::sin((block * 512 + i) * .1);
    c = {}; chorus.Process(chorusOut.data(), 512, c);
    c.vibeMode = 1.; vibrato.Process(vibratoOut.data(), 512, c);
    c.vibeMode = block == 3 ? 1. : 0.; changing.Process(changingOut.data(), 512, c);
    if (block == 3) for (int i = 0; i < 512; ++i)
    {
      assert(changingOut[i] >= std::min(chorusOut[i], vibratoOut[i]) - 1.e-12);
      assert(changingOut[i] <= std::max(chorusOut[i], vibratoOut[i]) + 1.e-12);
      if (i >= 240) assert(std::abs(changingOut[i] - vibratoOut[i]) < 1.e-12);
    }
  }
  for (double rate : {44100., 48000., 96000.})
  {
    FixedNAMGrid grid; grid.ResetStopped(rate, 512);
    std::array<FixedNAMGrid::Controls, 16> controls{};
    grid_performance::Routing route;
    std::array<double, 512> l{}, r{}, originalL{}, originalR{};
    for (int block = 0; block < 20; ++block)
    {
      route.crossover = block % 2 != 0;
      for (int i = 0; i < 512; ++i)
      {
        l[i] = originalL[i] = .2 * std::sin((block * 512 + i) * .023);
        r[i] = originalR[i] = .1 * std::cos((block * 512 + i) * .13);
      }
      allocations = deletions = 0; tracking = true;
      grid.Process(l.data(), 512, controls, .5, r.data(), route);
      tracking = false; assert(allocations == 0 && deletions == 0);
      for (int i = 0; i < 512; ++i)
      {
        assert(std::abs(l[i] - originalL[i]) < 1.e-12);
        assert(std::abs(r[i] - originalR[i]) < 1.e-12);
      }
    }
    grid.ResetStopped(rate, 512); route = {}; route.timing = 8.5 * 1000. / rate;
    l.fill(0.); r.fill(0.); l[0] = 1.; r[0] = -.5;
    grid.Process(l.data(), 512, controls, 0., r.data(), route);
    assert(std::abs(l[8] - .5625) < 1.e-10 && std::abs(l[9] - .5625) < 1.e-10);
    assert(std::abs(l[7] + .0625) < 1.e-10 && std::abs(l[10] + .0625) < 1.e-10);
    grid.ResetStopped(rate, 512); route = {}; route.soloA = true;
    l.fill(.2); r.fill(-.1); grid.Process(l.data(), 512, controls, .5, r.data(), route);
    assert(std::abs(l.back() - .1) < 1.e-12 && std::abs(r.back() + .05) < 1.e-12);
  }
  // Shared sources preserve their clock across arbitrary host block boundaries.
  const auto renderModulation = [](bool variable) {
    grid_performance::Modulation mod; mod.Reset(48000.);
    auto v = grid_performance::Defaults();
    std::vector<double> values(16384); std::array<double, 512> signal{}; signal.fill(.1);
    int block = 0;
    for (int pos = 0; pos < values.size();)
    {
      const int n = std::min(static_cast<int>(values.size()) - pos, variable ? std::array<int, 4>{1, 127, 3, 512}[block++ % 4] : 512);
      for (int offset = 0; offset < n;)
      {
        const int count = std::min(mod.Quantum(), n - offset);
        using namespace grid_performance;
        const double value = .35 * mod.Value(SourceLFO, v) + .2 * mod.Value(SourceEnvelope, v) + .1 * mod.Value(SourceSequencer, v);
        std::fill_n(values.data() + pos + offset, count, value);
        mod.Advance(signal.data(), nullptr, count, v, 120.); offset += count;
      }
      pos += n;
    }
    return values;
  };
  const auto fixed = renderModulation(false), variable = renderModulation(true);
  assert(fixed == variable && std::abs(fixed.front() - fixed.back()) > .1);

  // PR 5: Mono-lane parity for Rotary (Stereo Spread = 0) under zero audio allocations.
  {
    grid_roadmap::Rotary monoRotary, stereoRotary;
    monoRotary.Reset(48000.);
    stereoRotary.Reset(48000.);
    UtilityControls rc;
    rc.rotary = {.8, 6.5, 1., 1.5, 6., 0., 100.};
    rc.extra.rotaryWetOutput = -6.;
    std::array<double, 512> mL{}, sL{}, sR{};
    for (int i = 0; i < 512; ++i)
      mL[i] = sL[i] = sR[i] = .25 * std::sin(i * .071);
    allocations = deletions = 0; tracking = true;
    Eigen::internal::set_is_malloc_allowed(false);
    monoRotary.Process(mL.data(), nullptr, 512, rc);
    Eigen::internal::set_is_malloc_allowed(true);
    tracking = false;
    assert(allocations == 0 && deletions == 0);
    stereoRotary.Process(sL.data(), sR.data(), 512, rc);
    for (int i = 0; i < 512; ++i) assert(mL[i] == sL[i]);
  }
  // Trim only the wet branch. A driven cabinet at half Mix must retain its dry gain.
  {
    UtilityControls rc;
    rc.rotary = {.8, 6.5, 1., 1.5, 9., 80., 100.};
    std::array<double, 1024> dryL{}, dryR{};
    for (size_t i = 0; i < dryL.size(); ++i)
    {
      dryL[i] = .25 * std::sin(i * .071);
      dryR[i] = .19 * std::cos(i * .043);
    }
    auto wetL = dryL, wetR = dryR;
    grid_roadmap::Rotary rotary;
    rotary.Reset(48000.);
    rotary.Process(wetL.data(), wetR.data(), static_cast<int>(wetL.size()), rc);
    assert(wetL != dryL && wetR != dryR);

    auto mixedL = dryL, mixedR = dryR;
    rc.rotary[6] = 50.;
    rc.extra.rotaryWetOutput = -12.;
    rotary.Reset(48000.);
    rotary.Process(mixedL.data(), mixedR.data(), static_cast<int>(mixedL.size()), rc);
    const double wetGain = std::pow(10., -.6);
    for (size_t i = 0; i < mixedL.size(); ++i)
    {
      assert(std::abs(mixedL[i] - .5 * (dryL[i] + wetGain * wetL[i])) < 1.e-12);
      assert(std::abs(mixedR[i] - .5 * (dryR[i] + wetGain * wetR[i])) < 1.e-12);
    }
  }
  std::cout << "Roadmap effects: variable partitions, stereo limiter, fractional timing, hold/reset, Rotary mono-lane and octave spectrum passed\n";
}
