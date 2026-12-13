#pragma once
#include "SlotOperations.h"

inline UtilityControls CandidateControls(SlotEffect effect)
{
  const auto v = SlotDefaultValues(effect);
  UtilityControls c;
  for (int i = 0; i < 5; ++i) { c.delay[i] = v[17+uDelayTime+i]; c.reverb[i] = v[17+uReverbDecay+i]; }
  c.delayMotion = v[17+uDelayMotion]; c.delayOutput = v[17+uDelayOutput];
  c.reverbMotion = v[17+uReverbMotion]; c.reverbHighPass = v[17+uReverbHighPass];
  c.tapeHeads = static_cast<int>(v[17+uTapeHeads]); c.delayDiffusion = v[17+uDelayDiffusion];
  for (int i = 0; i < 7; ++i)
  { c.airPlate[i] = v[17+uAirPlateInput+i]; c.airHall[i] = v[17+uAirHallSustain+i]; c.space[i] = v[17+uSpaceReplace+i]; }
  return c;
}

void TestReverbDelayCandidates()
{
  constexpr std::array effects{SlotEffect::RoomReverb, SlotEffect::PlateReverb, SlotEffect::CloudReverb,
    SlotEffect::HallReverb, SlotEffect::MultiHeadDelay, SlotEffect::DiffusedDelay,
    SlotEffect::AirPlate, SlotEffect::AirHall, SlotEffect::GalacticSpace};
  for (double rate : {44100., 48000., 96000., 192000.})
    for (auto effect : effects)
    {
      const auto render = [&](bool tiny, bool dry, bool automate) {
        SlotConfig config; config.effect = effect;
        NAMStage stage; stage.Publish(PrepareSlot(config, rate, 512).dsp); stage.ResetStopped(rate, 512);
        auto c = CandidateControls(effect);
        const int count = static_cast<int>(rate * .45);
        std::array<std::vector<double>, 2> audio{std::vector<double>(count), std::vector<double>(count)};
        for (int i = 0; i < count; ++i)
        { audio[0][i] = .1 * std::sin(i * .071); audio[1][i] = .08 * std::cos(i * .053); }
        if (dry)
        { c.delay[4] = c.reverb[4] = c.airPlate[4] = c.airHall[5] = c.space[5] = 0.; }
        for (int pos = 0, block = 0; pos < count;)
        {
          const int segment = pos / 2048;
          if (automate)
          {
            const bool high = segment % 2;
            const auto extreme = [&](int p) { return high ? kEffectParameters[p].maximum : kEffectParameters[p].minimum; };
            for (int i = 0; i < 5; ++i)
            { c.delay[i] = extreme(uDelayTime+i); c.reverb[i] = extreme(uReverbDecay+i); }
            c.delayMotion = high ? 100. : 0.; c.reverbMotion = high ? 100. : 0.;
            c.delayOutput = high ? 6. : -18.; c.delayDiffusion = high ? 100. : 0.;
            c.tapeHeads = segment % static_cast<int>(effect_modes::tapeHeadNames.size());
            c.reverbHighPass = high ? 500. : 0.;
            for (int i = 0; i < 7; ++i)
            { c.airPlate[i] = extreme(uAirPlateInput+i); c.airHall[i] = extreme(uAirHallSustain+i); c.space[i] = extreme(uSpaceReplace+i); }
          }
          const int boundary = std::min(count, (segment + 1) * 2048);
          const int n = std::min(boundary-pos, tiny ? std::array<int, 5>{1, 3, 64, 127, 256}[block++%5] : 512);
          allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
          stage.Process(audio[0].data()+pos, n, true, 0., 0., {}, {}, c, audio[1].data()+pos);
          Eigen::internal::set_is_malloc_allowed(true); tracking = false;
          assert(allocations == 0 && deletions == 0); pos += n;
        }
        return audio;
      };
      for (bool automate : {false, true})
      {
        const auto a = render(false, false, automate), b = render(true, false, automate);
        for (int ch = 0; ch < 2; ++ch)
          for (int i = 0; i < a[ch].size(); ++i)
          {
            if (!std::isfinite(b[ch][i]) || std::abs(b[ch][i]) >= 16.)
              std::cerr << "Unbounded candidate " << SlotEffectName(effect) << " rate=" << rate << " sample=" << i << " value=" << b[ch][i] << '\n';
            assert(std::isfinite(b[ch][i]) && std::abs(b[ch][i]) < 16.);
            assert(std::abs(a[ch][i]-b[ch][i]) < 1.e-11);
          }
      }
      const auto dry = render(true, true, false);
      for (int i = 0; i < dry[0].size(); ++i)
      {
        assert(std::abs(dry[0][i]-.1*std::sin(i*.071)) < 1.e-12);
        assert(std::abs(dry[1][i]-.08*std::cos(i*.053)) < 1.e-12);
      }
    }

  // Hold the longest native feedback settings long enough to exercise their
  // tanks, including low-resolution processing. Short automation bursts alone
  // cannot detect a growing tail or a delayed non-finite sample.
  for (double rate : {48000., 96000.})
    for (auto effect : {SlotEffect::AirPlate, SlotEffect::AirHall, SlotEffect::GalacticSpace})
      for (bool lowResolution : {false, true})
      {
        SlotAirReverb reverb; reverb.Reset(rate, effect);
        auto c = CandidateControls(effect);
        c.airPlate[1] = 100.; c.airHall[0] = 95.; c.space[0] = 5.; c.space[3] = 100.;
        c.airPlate[2] = c.airHall[1] = c.space[4] = lowResolution ? 25. : 100.;
        c.airPlate[4] = c.airHall[5] = c.space[5] = 100.;
        std::array<double, 512> left{}, right{};
        double energy = 0.;
        const int count = static_cast<int>(rate * 16.);
        for (int pos = 0; pos < count; pos += 512)
        {
          const int n = std::min(512, count-pos);
          for (int i = 0; i < n; ++i)
          {
            left[i] = pos+i < rate*2. ? .25*std::sin((pos+i)*.071) : 0.;
            right[i] = pos+i < rate*2. ? .2*std::cos((pos+i)*.053) : 0.;
          }
          allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
          reverb.Process(left.data(), right.data(), n, c);
          Eigen::internal::set_is_malloc_allowed(true); tracking = false;
          assert(allocations == 0 && deletions == 0);
          for (int i = 0; i < n; ++i)
          {
            assert(std::isfinite(left[i]) && std::isfinite(right[i]));
            assert(std::abs(left[i]) < 8. && std::abs(right[i]) < 8.);
            energy += left[i]*left[i]+right[i]*right[i];
          }
        }
        assert(energy > .001);
      }

  // Multi-head timing is checked against actual audio, for every head pattern.
  constexpr double rate = 48000.;
  for (int pattern = 0; pattern < effect_modes::tapeHeadNames.size(); ++pattern)
  {
    SlotMultiHeadDelay delay; delay.Reset(rate);
    UtilityControls c; c.delay = {40., 0., 12000., 0., 100.}; c.delayMotion = 0.; c.tapeHeads = pattern;
    std::vector<double> l(3000), r(3000); l[0] = 1.;
    delay.Process(l.data(), r.data(), static_cast<int>(l.size()), c);
    int first = -1; for (int i = 0; i < l.size(); ++i) if (std::abs(l[i]) > 1.e-9) { first = i; break; }
    const auto preview = effect_preview::Delay(SlotEffect::MultiHeadDelay, c, rate);
    assert(preview.count > 0 && std::abs(first - preview.taps[0].seconds*rate) <= 1.);
    for (double sample : r) assert(sample == 0.);
  }
  // Diffusion adds a stereo reflection cluster; its zero endpoint is a plain echo.
  std::array<std::vector<double>, 2> outputs;
  for (int variant = 0; variant < 2; ++variant)
  {
    SlotDiffusedDelay delay; delay.Reset(rate);
    UtilityControls c; c.delay = {20., 0., 12000., 0., 100.}; c.delayMotion = 0.; c.delayDiffusion = variant * 100.;
    auto& left = outputs[variant]; left.assign(12000, 0.); std::vector<double> right(left.size()); left[0] = 1.;
    delay.Process(left.data(), right.data(), static_cast<int>(left.size()), c);
    double rightEnergy = 0.; for (double x : right) rightEnergy += x*x;
    assert(variant ? rightEnergy > .001 : rightEnergy == 0.);
  }
  double lateClear = 0., lateBlur = 0.;
  for (int i = 2000; i < 12000; ++i)
  { lateClear += outputs[0][i]*outputs[0][i]; lateBlur += outputs[1][i]*outputs[1][i]; }
  assert(lateBlur > .001 && lateClear < 1.e-15);
  // Position changes the early geometry, and small knob moves also shift the first reflection.
  {
    auto arrival = [&](double position) {
      SlotAirReverb hall;
      hall.Reset(rate, SlotEffect::AirHall);
      auto c = CandidateControls(SlotEffect::AirHall);
      c.airHall = {55., 100., 55., 100., position, 100., 0.};
      std::array<double, 2048> left{}, right{};
      left[0] = 1.;
      hall.Process(left.data(), right.data(), static_cast<int>(left.size()), c);
      return std::find_if(left.begin(), left.end(), [](double sample) { return std::abs(sample) > 1.e-3; }) - left.begin();
    };
    const auto closeSample = arrival(40.), distantSample = arrival(60.);
    assert(closeSample > 400 && closeSample < 750 && distantSample > closeSample + 40 && distantSample < 1000);
    assert(arrival(49.) < arrival(50.));
  }
  // Isolate the early field from the same late tank. Dense, quieter arrivals
  // should overlap its onset, and Position should darken and attenuate them.
  {
    const auto wet = [&](double position, double resolution, double early) {
      SlotAirReverb hall;
      hall.Reset(rate, SlotEffect::AirHall);
      auto c = CandidateControls(SlotEffect::AirHall);
      c.airHall = {55., resolution, 55., early, position, 100., 0.};
      const int count = static_cast<int>(rate * .13);
      std::array<std::vector<double>, 2> field{std::vector<double>(count), std::vector<double>(count)};
      field[0][0] = field[1][0] = 1.;
      hall.Process(field[0].data(), field[1].data(), count, c);
      return field;
    };
    struct ReflectionEnergy
    {
      int first = 0, arrivals = 0;
      double total = 0., after50ms = 0., difference = 0.;
    };
    const auto measure = [&](double position, double resolution) {
      const auto withEarly = wet(position, resolution, 100.);
      const auto tail = wet(position, resolution, 0.);
      ReflectionEnergy energy;
      std::array<double, 2> previous{};
      int lastAbove = -static_cast<int>(rate);
      for (int i = 0; i < static_cast<int>(tail[0].size()); ++i)
      {
        const double left = withEarly[0][i] - tail[0][i];
        const double right = withEarly[1][i] - tail[1][i];
        const double power = left * left + right * right;
        energy.total += power;
        if (i >= .050 * rate) energy.after50ms += power;
        energy.difference += (left - previous[0]) * (left - previous[0])
                             + (right - previous[1]) * (right - previous[1]);
        previous = {left, right};
        if (std::max(std::abs(left), std::abs(right)) > .0015)
        {
          if (energy.arrivals == 0) energy.first = i;
          if (i - lastAbove > .0007 * rate) ++energy.arrivals;
          lastAbove = i;
        }
      }
      return energy;
    };
    const auto center = measure(50., 100.);
    assert(center.arrivals >= 12 && center.after50ms > .01 * center.total);
    const auto close = measure(0., 100.), distant = measure(100., 100.);
    assert(distant.first > close.first + .008 * rate && distant.total < .75 * close.total);
    assert(distant.difference / distant.total < .75 * close.difference / close.total);
    const auto low = measure(50., 25.);
    assert(std::abs(low.first - center.first) < .001 * rate);
    assert(wet(0., 100., 0.) == wet(100., 100., 0.));
  }
  // SlotReverb & SlotAirReverb low-cut (at 0 -> 0.02 Hz) and pre-delay (at 0 -> 0.002 ms)
  // must transition smoothly instead of hard-stepping at 0.01 Hz / 0.001 ms.
  {
    const auto maxDiffStep = [](const std::vector<double>& a, const std::vector<double>& b) {
      double best = 0.;
      for (size_t i = 1; i < a.size(); ++i)
        best = std::max(best, std::abs((a[i] - b[i]) - (a[i - 1] - b[i - 1])));
      return best;
    };
    // AirPlate low-cut crossing 0.01 Hz on DC input must not inject a full-scale step.
    auto airA = std::make_unique<SlotAirReverb>(), airB = std::make_unique<SlotAirReverb>();
    airA->Reset(rate, SlotEffect::AirPlate); airB->Reset(rate, SlotEffect::AirPlate);
    auto ac = CandidateControls(SlotEffect::AirPlate);
    ac.airPlate = {100., 20., 100., 0., 100., 0., 0.}; // lowCut=0, predelay=0, mix=100%
    std::vector<double> la(static_cast<int>(rate * .2), .3), ra = la, lb = la, rb = la;
    airA->Process(la.data(), ra.data(), static_cast<int>(la.size()), ac);
    airB->Process(lb.data(), rb.data(), static_cast<int>(lb.size()), ac);
    std::vector<double> la2(2048, .3), ra2 = la2, lb2 = la2, rb2 = la2;
    airA->Process(la2.data(), ra2.data(), static_cast<int>(la2.size()), ac);
    ac.airPlate[5] = .02; // just above old .01 Hz threshold
    airB->Process(lb2.data(), rb2.data(), static_cast<int>(lb2.size()), ac);
    assert(maxDiffStep(lb2, la2) < .002);

    // RoomReverb low-cut crossing 0.01 Hz on DC input must not inject a full-scale step.
    auto revA = std::make_unique<SlotReverb>(), revB = std::make_unique<SlotReverb>();
    revA->Reset(rate, SlotEffect::RoomReverb); revB->Reset(rate, SlotEffect::RoomReverb);
    auto rc = CandidateControls(SlotEffect::RoomReverb);
    rc.reverb = {1., 100., 12000., 0., 100.}; rc.reverbHighPass = 0.;
    std::vector<double> rla(static_cast<int>(rate * .2), .3), rra = rla, rlb = rla, rrb = rla;
    revA->Process(rla.data(), rra.data(), static_cast<int>(rla.size()), rc);
    revB->Process(rlb.data(), rrb.data(), static_cast<int>(rlb.size()), rc);
    std::vector<double> rla2(2048, .3), rra2 = rla2, rlb2 = rla2, rrb2 = rla2;
    revA->Process(rla2.data(), rra2.data(), static_cast<int>(rla2.size()), rc);
    rc.reverbHighPass = .02;
    revB->Process(rlb2.data(), rrb2.data(), static_cast<int>(rlb2.size()), rc);
    assert(maxDiffStep(rlb2, rla2) < .002);
  }
  // DiffusedDelay modulation must sweep continuously (not via MovingDelay's 40 ms crossfades,
  // which comb-filter a high tone into deep periodic amplitude dips).
  {
    SlotDiffusedDelay delay; delay.Reset(rate);
    UtilityControls c; c.delay = {50., 0., 18000., 0., 100.}; c.delayMotion = 100.; c.delayDiffusion = 0.;
    const int total = static_cast<int>(rate * 1.5);
    std::vector<double> l(total), r(total);
    for (int i = 0; i < total; ++i) l[i] = r[i] = .2 * std::sin(2. * grid_fx::pi * 6000. * i / rate);
    delay.Process(l.data(), r.data(), total, c);
    double minRms = 1e9, maxRms = 0.;
    const int step = static_cast<int>(.01 * rate);
    for (int pos = static_cast<int>(.2 * rate); pos + step <= total; pos += step)
    {
      double sum = 0.;
      for (int i = pos; i < pos + step; ++i) sum += l[i] * l[i];
      const double rms = std::sqrt(sum / step);
      minRms = std::min(minRms, rms); maxRms = std::max(maxRms, rms);
    }
    assert(maxRms > .05 && minRms / maxRms > .92);

    // With modulation off, large base Time jumps must crossfade taps rather than
    // sweeping the read head across the buffer into a pitch burst.
    delay.Reset(rate);
    c.delay = {50., 0., 18000., 0., 100.}; c.delayMotion = 0.; c.delayDiffusion = 0.;
    const int warm = static_cast<int>(.25 * rate), after = static_cast<int>(.3 * rate);
    std::vector<double> jl(warm + after), jr(warm + after);
    for (int i = 0; i < warm + after; ++i)
      jl[i] = jr[i] = .35 * std::sin(2. * grid_fx::pi * 440. * i / rate);
    delay.Process(jl.data(), jr.data(), warm, c);
    c.delay[0] = 2000.;
    for (int pos = warm; pos < warm + after; pos += 128)
    {
      const int n = std::min(128, warm + after - pos);
      delay.Process(jl.data() + pos, jr.data() + pos, n, c);
    }
    double maxJump = 0.;
    for (int i = warm + 1; i < warm + after; ++i)
      maxJump = std::max(maxJump, std::abs(jl[i] - jl[i - 1]));
    assert(maxJump < .05);
  }
  // Pedal Plate should build a dense wet onset and smooth late tail across the tank clock range.
  // Sparse reflections occupy fewer samples above each window's local RMS.
  for (const double sampleRate : {48000., 96000.})
    for (const double resolution : {25., 100.})
    {
      SlotAirReverb plate;
      plate.Reset(sampleRate, SlotEffect::AirPlate);
      UtilityControls c;
      c.airPlate = {0., 50., resolution, 0., 100., 100., 0.};
      const int window = static_cast<int>(sampleRate * .005);
      std::vector<double> left(40 * window), right(left.size());
      left[0] = right[0] = .25;
      plate.Process(left.data(), right.data(), static_cast<int>(left.size()), c);

      int aboveEarly = 0, aboveLate = 0;
      for (const auto* channel : {&left, &right})
      {
        for (int first = 4 * window; first < 16 * window; first += window)
        {
          double energy = 0.;
          for (int i = first; i < first + window; ++i)
            energy += (*channel)[i] * (*channel)[i];
          const double rms = std::sqrt(energy / window);
          for (int i = first; i < first + window; ++i)
            aboveEarly += std::abs((*channel)[i]) > rms;
        }
        for (int first = 16 * window; first < 40 * window; first += window)
        {
          double energy = 0.;
          for (int i = first; i < first + window; ++i)
            energy += (*channel)[i] * (*channel)[i];
          const double rms = std::sqrt(energy / window);
          for (int i = first; i < first + window; ++i)
            aboveLate += std::abs((*channel)[i]) > .75 * rms;
        }
      }
      double m2 = 0., m4 = 0.;
      const int kFirst = 10 * window, kLast = 40 * window;
      for (const auto* channel : {&left, &right})
        for (int i = kFirst; i < kLast; ++i)
        {
          const double x2 = (*channel)[i] * (*channel)[i];
          m2 += x2;
          m4 += x2 * x2;
        }
      const int kCount = 2 * (kLast - kFirst);
      const double mean2 = m2 / kCount;
      const double kurtosis = (m4 / kCount) / (mean2 * mean2);
      assert(aboveEarly > .275 * (24 * window));
      assert(aboveLate > .42 * (48 * window));
      assert(kurtosis < 3.85);
    }

  // Wet-tail level remains comparable across rates. Rate comparisons use
  // integrated energy rather than individual samples of the modulated tail.
  for (const auto effect : {SlotEffect::AirPlate, SlotEffect::AirHall, SlotEffect::GalacticSpace})
  {
    const auto measure = [&](double rate, double resolution, double frequency) {
      SlotAirReverb slot;
      slot.Reset(rate, effect);
      UtilityControls c;
      c.airPlate = {0., 75., resolution, 12., 100., 90., 0.};
      c.airHall = {80., resolution, 68., 35., 50., 100., 0.};
      c.space = {36., 68., 40., 70., resolution, 100., 0.};
      std::vector<double> left(static_cast<int>(rate * 2.)), right(left.size());
      for (int i = 0; i < static_cast<int>(.1 * rate); ++i)
        left[i] = right[i] = .2 * std::sin(2. * grid_fx::pi * frequency * i / rate);
      slot.Process(left.data(), right.data(), static_cast<int>(left.size()), c);
      double early = 0., late = 0.;
      for (int i = static_cast<int>(.15 * rate); i < left.size(); ++i)
      {
        const double power = (left[i] * left[i] + right[i] * right[i]) / rate;
        if (i < rate * .8) early += power;
        if (i >= rate * 1.2) late += power;
      }
      return std::array<double, 2>{early, late};
    };
    const auto ref = measure(48000., 100., 330.);
    assert(ref[0] > 1.e-6 && ref[1] > 1.e-10);
    for (double rate : {44100., 96000., 192000.})
    {
      const auto cur = measure(rate, 100., 330.);
      assert(cur[0] > .55 * ref[0] && cur[0] < 1.8 * ref[0]);
      assert(cur[1] > .40 * ref[1] && cur[1] < 2.5 * ref[1]);
    }
    const auto bright = measure(48000., 100., 4200.), dark = measure(48000., 25., 4200.);
    assert(dark[0] < .6 * bright[0]);
    if (effect == SlotEffect::AirPlate || effect == SlotEffect::AirHall)
    {
      // The moving feedback taps should preserve pick detail without letting
      // the treble ring as long as the body of the note. Normalize each burst
      // by its own early energy so changing the wet level cannot pass this test.
      const auto body = measure(48000., 100., 500.);
      const auto pick = measure(48000., 100., 6500.);
      const double bodyRatio = body[1] / body[0], pickRatio = pick[1] / pick[0];
      assert(pickRatio > .06 * bodyRatio && pickRatio < .75 * bodyRatio);
    }
    // At a 12 kHz tank clock, an 11 kHz pick harmonic folds onto 1 kHz.
    // Compare the wet response at both frequencies, including the late tail.
    for (double rate : {48000., 96000.})
    {
      const auto fundamental = measure(rate, 25., 1000.);
      const auto folded = measure(rate, 25., 11000.);
      for (int window = 0; window < 2; ++window)
      {
        assert(fundamental[window] > 1.e-7);
        assert(folded[window] < .001 * fundamental[window]);
      }
    }
  }

  // Space Reverb (ambient space engine): stereo bloom decorrelation from mono input,
  // Replace decay ordering, Brightness treble shaping and delay capacity at both Detune extremes.
  {
    grid_reverb::SpaceReverb space;
    space.Reset(48000.);
    space.Configure(50., 50., 35., 60., 100.);
    double ll = 0., rr = 0., lr = 0., peak = 0., energy = 0.;
    const int n = 48000;
    for (int i = 0; i < n; ++i)
    {
      const double s = i == 0 ? 1. : 0.;
      const auto y = space.Tick({s, s}, 1.);
      ll += y[0] * y[0];
      rr += y[1] * y[1];
      lr += y[0] * y[1];
      energy += y[0] * y[0] + y[1] * y[1];
      peak = std::max(peak, std::max(std::abs(y[0]), std::abs(y[1])));
    }
    assert(!space.Clipped());
    assert(ll > .01 && rr > .01);
    const double stereoCorr = std::abs(lr) / std::sqrt(ll * rr);
    assert(stereoCorr < .35); // Six-stage rotating bloom + Hadamard tank yields wide stereo from mono.
    const double crest = peak / std::sqrt(energy / (2. * n));
    assert(crest < 18.); // Dense bloom smears a unit impulse instead of producing sparse high-crest spikes.

    // Lower Replace sustains longer. Brightness shapes treble.
    const auto tailEnergy = [](double replace, double brightness, double detune, double freq) {
      grid_reverb::SpaceReverb rev;
      rev.Reset(48000.);
      rev.Configure(replace, brightness, detune, 65., 100.);
      double late = 0.;
      for (int i = 0; i < 48000 * 3; ++i)
      {
        const double x = i < 9600 ? .2 * std::sin(2. * grid_fx::pi * freq * i / 48000.) : 0.;
        const auto y = rev.Tick({x, x}, 1.);
        if (i >= 48000 * 2) late += y[0] * y[0] + y[1] * y[1];
      }
      assert(!rev.Clipped());
      return late;
    };
    const double longTail = tailEnergy(15., 55., 35., 330.);
    const double shortTail = tailEnergy(85., 55., 35., 330.);
    assert(longTail > 6. * shortTail && shortTail > 1.e-5);
    const double darkTreble = tailEnergy(40., 15., 35., 4500.);
    const double brightTreble = tailEnergy(40., 90., 35., 4500.);
    assert(darkTreble < .2 * brightTreble && brightTreble > 1.e-4);

    // Extreme Size/Detune/Resolution never clips any internal delay line.
    for (double size : {5., 100.})
      for (double res : {25., 100.})
        for (double detune : {0., 100.})
        {
          space.Reset(48000.);
          space.Configure(5., 100., detune, size, res);
          for (int i = 0; i < 4096; ++i)
            space.Tick({i == 0 ? .5 : 0., i == 0 ? .5 : 0.}, 1.);
          assert(!space.Clipped());
        }
  }

  // Space Reverb Ducking attenuates only the wet output during playing and restores the
  // full circulated tail once dry input stops.
  {
    const auto runDuck = [](double duckAmount) {
      SlotAirReverb slot;
      slot.Reset(48000., SlotEffect::GalacticSpace);
      UtilityControls c;
      c.space = {14., 65., 35., 85., 100., 100., 0.}; // Wet-only Mix=100% so active window isolates wet gain.
      c.extra.reverbDuck = duckAmount;
      double activeEnergy = 0., tailEnergy = 0.;
      std::vector<double> left(48000), right(48000);
      for (int i = 0; i < 9600; ++i) // 200 ms sustained tone.
        left[i] = right[i] = .25 * std::sin(2. * grid_fx::pi * 330. * i / 48000.);
      slot.Process(left.data(), right.data(), static_cast<int>(left.size()), c);
      for (int i = 2400; i < 9600; ++i) activeEnergy += left[i] * left[i] + right[i] * right[i];
      for (int i = 32000; i < 48000; ++i) tailEnergy += left[i] * left[i] + right[i] * right[i];
      return std::pair{activeEnergy, tailEnergy};
    };
    const auto [dryActive, dryTail] = runDuck(0.);
    const auto [duckActive, duckTail] = runDuck(65.);
    assert(dryActive > 1.e-3 && duckActive < .5 * dryActive);
    assert(duckTail > .85 * dryTail && dryTail > 1.e-3);
  }

  // Space Reverb and Diffused Delay use cubic interpolation on moving feedback taps
  // so upper harmonics survive repeated passes at small sizes / short times.
  {
    const auto measureSpace = [&](double detune, double freq) {
      SlotAirReverb slot;
      slot.Reset(rate, SlotEffect::GalacticSpace);
      UtilityControls c;
      c.space = {10., 100., detune, 10., 100., 100., 0.};
      std::vector<double> left(static_cast<int>(rate * 2.2)), right(left.size());
      for (int i = 0; i < static_cast<int>(.1 * rate); ++i)
        left[i] = right[i] = .2 * std::sin(2. * grid_fx::pi * freq * i / rate);
      slot.Process(left.data(), right.data(), static_cast<int>(left.size()), c);
      double early = 0., late = 0.;
      for (int i = static_cast<int>(.15 * rate); i < static_cast<int>(2. * rate); ++i)
      {
        const double power = (left[i] * left[i] + right[i] * right[i]) / rate;
        if (i < static_cast<int>(.6 * rate)) early += power;
        if (i >= static_cast<int>(1.2 * rate)) late += power;
      }
      return late / early;
    };
    for (double detune : {0., 100.})
    {
      const double bodyRatio = measureSpace(detune, 500.), pickRatio = measureSpace(detune, 6500.);
      assert(pickRatio > .35 * bodyRatio && pickRatio < .85 * bodyRatio);
    }

    const auto measureDiffused = [&](double motion, double freq) {
      SlotDiffusedDelay delay;
      delay.Reset(rate);
      UtilityControls c;
      // 960.5 samples at 48 kHz sits halfway between taps so linear interpolation damps treble.
      c.delay = {960.5 / rate * 1000., 80., 12000., 0., 100.};
      c.delayMotion = motion;
      c.delayDiffusion = 0.;
      std::vector<double> left(static_cast<int>(rate * .45)), right(left.size());
      for (int i = 0; i < static_cast<int>(.04 * rate); ++i)
        left[i] = right[i] = .2 * std::sin(2. * grid_fx::pi * freq * i / rate);
      delay.Process(left.data(), right.data(), static_cast<int>(left.size()), c);
      double early = 0., late = 0.;
      for (int i = static_cast<int>(.05 * rate); i < static_cast<int>(.35 * rate); ++i)
      {
        const double power = (left[i] * left[i] + right[i] * right[i]) / rate;
        if (i < static_cast<int>(.13 * rate)) early += power;
        if (i >= static_cast<int>(.23 * rate)) late += power;
      }
      return late / early;
    };
    for (double motion : {0., 100.})
    {
      const double bodyRatio = measureDiffused(motion, 500.), pickRatio = measureDiffused(motion, 5000.);
      assert(pickRatio > .25 * bodyRatio && pickRatio < .65 * bodyRatio);
    }
  }
}
