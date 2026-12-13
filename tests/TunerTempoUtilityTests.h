#pragma once
#include "GridTuner.h"
#include "SlotOperations.h"

void TestTunerTempoUtility()
{
  // Timestamped history wraps, expires and excludes a previous enable generation.
  {
    grid_tuner::PitchTracker tracker;
    constexpr double hop = 256. / 12000.;
    constexpr double lowE = 82.406889;
    const double sharp = lowE * std::exp2(12. / 1200.);
    assert(tracker.Update(lowE, hop) == lowE);
    assert(tracker.Update(lowE * 2., hop) == lowE);
    assert(tracker.Update(0., hop) == lowE);
    assert(tracker.Update(lowE, hop) == lowE);
    const double nudged = tracker.Update(sharp, hop);
    assert(nudged > lowE && nudged < sharp);
    for (int i = 0; i < 16; ++i) tracker.Update(sharp, hop);
    assert(std::abs(1200. * std::log2(tracker.Update(sharp, hop) / sharp)) < .1);
    assert(tracker.Update(110., hop) != 110.);
    assert(tracker.Update(110., hop) == 110.);
    for (int i = 0; i < 4; ++i) tracker.Update(0., hop);
    assert(tracker.Update(0., hop) == 0.);
    assert(tracker.Update(lowE, hop) == lowE);
  }
  grid_tuner::History history;
  const double sharpA = 440. * std::pow(2., 20. / 1200.);
  const auto pitch = grid_tuner::ToPitch(sharpA, 440.);
  assert(pitch.valid && pitch.note == 69 && std::abs(pitch.cents - 20.) < 1.e-9);
  assert(std::abs(grid_tuner::ToPitch(sharpA, sharpA).cents) < 1.e-9);
  assert(!grid_tuner::ToPitch(0., 440.).valid);
  assert(!grid_tuner::ToPitch(440., 0.).valid);
  assert(!grid_tuner::Connect(pitch, grid_tuner::ToPitch(0., 440.)));
  assert(!grid_tuner::Connect(pitch, grid_tuner::ToPitch(493.883, 440.)));
  assert(!grid_tuner::Connect(grid_tuner::ToPitch(440. * std::pow(2., -20. / 1200.), 440.), pitch));
  assert(grid_tuner::Connect(pitch, grid_tuner::ToPitch(440. * std::pow(2., 21. / 1200.), 440.)));
  for (int i = 0; i < grid_tuner::historyLength + 7; ++i) history.Append(sharpA, i * 20, 1);
  const long long now = (grid_tuner::historyLength + 6) * 20;
  const auto points = history.Read(now, 1);
  int visible = 0;
  long long previous = 0;
  for (const auto& point : points)
    if (point.frequency > 0.)
    {
      assert(point.milliseconds >= previous && now - point.milliseconds <= grid_tuner::historyDurationMs);
      previous = point.milliseconds; ++visible;
    }
  assert(visible == grid_tuner::historyDurationMs / 20 + 1);
  for (const auto& point : history.Read(now + grid_tuner::historyDurationMs + 1, 1)) assert(point.frequency == 0.);
  for (const auto& point : history.Read(now, 2)) assert(point.frequency == 0.);
  history.Append(0., now + 20, 2); // Silence is an explicit break, not a held pitch.
  assert(history.Read(now + 20, 2).back().frequency == 0.);
  // Guitar/bass fundamentals with realistic harmonics, DC and changing level.
  std::array<double, grid_tuner::window> signal{};
  for (double rate : {11025., 12000.})
    for (double hz : {41.203, 61.735, 82.407, 110., 146.832, 196., 246.942, 329.628, 440., 659.255})
      for (double level : {.003, .2})
      {
        for (int i = 0; i < signal.size(); ++i)
        {
          const double phase = 6.283185307179586 * hz * i / rate;
          signal[i] = .07 + level * (std::sin(phase) + .45 * std::sin(phase * 2.) + .2 * std::sin(phase * 3.));
        }
        const double found = grid_tuner::Detect(signal.data(), rate);
        assert(found > 0. && std::abs(1200. * std::log2(found / hz)) < 2.);
      }
  signal.fill(.1);
  assert(grid_tuner::Detect(signal.data(), 12000.) == 0.);
  signal[10] = std::numeric_limits<double>::quiet_NaN();
  assert(grid_tuner::Detect(signal.data(), 12000.) == 0.);
  // Exercise the real decimator/worker at each host rate, including right-only input.
  auto tuner = std::make_unique<grid_tuner::Tuner>();
  std::array<double, 512> left{}, right{};
  for (double rate : {44100., 48000., 88200., 96000., 192000.})
  {
    tuner->Enable(true);
    const int blocks = static_cast<int>(std::ceil(rate * .24 / 512.));
    for (int b = 0; b < blocks; ++b)
    {
      left.fill(0.);
      for (int i = 0; i < 512; ++i)
        right[i] = .1 * std::sin(6.283185307179586 * 110. * (b * 512 + i) / rate);
      allocations = deletions = 0;
      tracking = true;
      tuner->Push(left.data(), right.data(), 512, rate);
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      // Simulate host pacing and allow the worker to consume a bounded ring.
      std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    while (!tuner->Frequency() && std::chrono::steady_clock::now() < deadline)
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    assert(tuner->Frequency() > 0. && std::abs(1200. * std::log2(tuner->Frequency() / 110.)) < 2.);
    bool hasHistory = false;
    for (const auto& point : tuner->ReadHistory()) hasHistory |= point.frequency > 0.;
    assert(hasHistory);
    tuner->Enable(false);
    assert(tuner->Frequency() == 0.);
    for (const auto& point : tuner->ReadHistory()) assert(point.frequency == 0.);
  }

  // Chord recognition (chord-lens port) + arpeggio accumulator + polyphonic Goertzel harmonic peeling.
  {
    const auto expectChord = [](std::initializer_list<uint8_t> notes, const char* expectedName, const char* expectedInv = "") {
      std::vector<uint8_t> v(notes);
      const auto info = grid_chord::DetectChord(v.data(), v.size());
      assert(grid_chord::DisplayName(info) == expectedName);
      assert(std::string(info.inversion) == expectedInv);
    };
    expectChord({48, 52, 55}, "C");
    expectChord({45, 52, 57, 60}, "Am");
    expectChord({43, 47, 50, 53}, "G7");
    expectChord({48, 52, 55, 59}, "Cmaj7");
    expectChord({40, 47, 50, 55}, "Em7");
    expectChord({40, 47, 50, 54, 55}, "Em9");
    expectChord({47, 50, 55}, "G/B", "1st inv.");
    expectChord({43, 48, 52}, "C/G", "2nd inv.");
    expectChord({40, 47}, "E5");
    expectChord({45}, "A");

    // Polyphonic harmonic suppression: one rich string (E2 + 2nd..5th harmonics) must not hallucinate a triad.
    grid_chord::Analyzer analyzer;
    constexpr double sr = 12000.;
    std::array<double, grid_chord::Analyzer::kWindow> buf{};
    const auto addGuitarNote = [&](int midi, double amp) {
      const double f = 440. * std::exp2((midi - 69.) / 12.);
      for (int i = 0; i < grid_chord::Analyzer::kWindow; ++i)
      {
        const double ph = 6.283185307179586 * f * i / sr;
        buf[i] += amp * (std::sin(ph) + .55 * std::sin(2. * ph) + .35 * std::sin(3. * ph)
                       + .20 * std::sin(4. * ph) + .12 * std::sin(5. * ph));
      }
    };
    addGuitarNote(40, .2); // E2 only
    std::array<uint8_t, 6> polyNotes{};
    std::array<float, 12> chroma{};
    const size_t singleCount = analyzer.AnalyzePolyphonicBuffer(buf.data(), static_cast<int>(buf.size()), sr, 440., polyNotes, chroma);
    assert(singleCount >= 1);
    for (size_t i = 0; i < singleCount; ++i) assert((polyNotes[i] % 12) == (40 % 12));

    // Strummed Am (A2 + E3 + C4) with harmonics must resolve cleanly to Am.
    buf.fill(0.);
    addGuitarNote(45, .20); // A2
    addGuitarNote(52, .18); // E3
    addGuitarNote(60, .18); // C4
    const size_t amCount = analyzer.AnalyzePolyphonicBuffer(buf.data(), static_cast<int>(buf.size()), sr, 440., polyNotes, chroma);
    assert(amCount >= 3);
    assert(grid_chord::DisplayName(grid_chord::DetectChord(polyNotes.data(), amCount)) == "Am");

    // Arpeggio accumulator: sequential notes C3 -> E3 -> G3 -> B3 form Cmaj7, respect Hold and Clear.
    analyzer.Reset();
    for (int i = 0; i < 600; ++i) analyzer.PushSample(.15 * std::sin(6.283185307179586 * 261.63 * i / sr));
    long long t = 1000;
    for (int midi : {48, 52, 55, 59})
    {
      const double hz = 440. * std::exp2((midi - 69.) / 12.);
      analyzer.Step(sr, hz, 440., t, grid_chord::Mode::Arpeggio, false); t += 25;
      analyzer.Step(sr, hz, 440., t, grid_chord::Mode::Arpeggio, false); t += 60;
    }
    auto snap = analyzer.GetSnapshot(grid_chord::Mode::Arpeggio, false);
    assert(grid_chord::DisplayName(snap.chord) == "Cmaj7");
    assert(snap.recentCount >= 1 && snap.recentChords[0] == "Cmaj7");
    // Hold keeps Cmaj7 even if a different note arrives.
    analyzer.Step(sr, 440., 440., t, grid_chord::Mode::Arpeggio, true); t += 25;
    analyzer.Step(sr, 440., 440., t, grid_chord::Mode::Arpeggio, true);
    assert(grid_chord::DisplayName(analyzer.GetSnapshot(grid_chord::Mode::Arpeggio, true).chord) == "Cmaj7");
    analyzer.Clear();
    assert(!analyzer.GetSnapshot(grid_chord::Mode::Arpeggio, false).chord.HasChord());

    // Zero audio-thread allocations when chord analyzer is active inside Tuner.
    tuner->Enable(true);
    tuner->SetChordActive(true);
    left.fill(.05);
    allocations = deletions = 0;
    tracking = true;
    tuner->Push(left.data(), left.data(), 512, 48000.);
    tracking = false;
    assert(allocations == 0 && deletions == 0);
    tuner->SetChordActive(false);
    tuner->Enable(false);
  }

  for (double rate : {44100., 48000., 96000., 192000.})
  {
    // Empty stereo grid preserves channel identity; utilities in opposite lanes pan
    // duplicated mono to independent outputs without correlated-lane gain buildup.
    FixedNAMGrid grid;
    std::array<FixedNAMGrid::Controls, 16> c{};
    grid.ResetStopped(rate, 512);
    left.fill(.1);
    right.fill(-.2);
    grid.Process(left.data(), 512, c, .37, right.data());
    for (int i = 0; i < 512; ++i)
    {
      assert(std::abs(left[i] - .1) < 1.e-12);
      assert(std::abs(right[i] + .2) < 1.e-12);
    }
    SlotConfig utility;
    utility.effect = SlotEffect::Utility;
    grid.stages[4].Publish(PrepareSlot(utility, rate, 512).dsp);
    grid.stages[8].Publish(PrepareSlot(utility, rate, 512).dsp);
    grid.ResetStopped(rate, 512);
    c[4].utility.balance = -100.;
    c[8].utility.balance = 100.;
    c[8].utility.invertR = true;
    left.fill(.2);
    right.fill(.2);
    allocations = deletions = 0;
    tracking = true;
    grid.Process(left.data(), 512, c, .5, right.data());
    tracking = false;
    assert(allocations == 0 && deletions == 0);
    for (int i = 0; i < 512; ++i)
    {
      assert(std::abs(left[i] - .1) < 1.e-12);
      assert(std::abs(right[i] + .1) < 1.e-12);
    }
    c[4].enabled = c[8].enabled = false;
    for (int b = 0; b < 8; ++b)
    {
      left.fill(.2);
      right.fill(-.1);
      grid.Process(left.data(), 512, c, .5, right.data());
    }
    assert(std::abs(left.back() - .2) < 1.e-12 && std::abs(right.back() + .1) < 1.e-12);
  }
  // A stereo input into a mono A2 stage matches a single explicitly downmixed
  // reference. Dry bypass retains both original channels, including resampling delay.
  for (double rate : {48000., 44100., 96000.})
  {
    auto model = fixture::model(3, 123);
    NAMStage stereo, mono;
    stereo.Publish(prepare(model, rate));
    mono.Publish(prepare(model, rate));
    stereo.ResetStopped(rate, 512);
    mono.ResetStopped(rate, 512);
    std::array<double, 512> average{};
    for (int b = 0; b < 6; ++b)
    {
      for (int i = 0; i < 512; ++i)
      {
        left[i] = .1 * std::sin((b * 512 + i) * .05);
        right[i] = .2 * std::cos((b * 512 + i) * .03);
        average[i] = .5 * (left[i] + right[i]);
      }
      allocations = deletions = 0;
      tracking = true;
      Eigen::internal::set_is_malloc_allowed(false);
      stereo.Process(left.data(), 512, true, 0, 0, {}, {}, {}, right.data());
      mono.Process(average.data(), 512, true, 0, 0);
      Eigen::internal::set_is_malloc_allowed(true);
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      for (int i = 0; i < 512; ++i)
        assert(std::abs(left[i] - average[i]) < 1.e-7 && left[i] == right[i]);
    }
    stereo.ResetStopped(rate, 512);
    left.fill(0.);
    right.fill(0.);
    left[0] = 1.;
    right[0] = -.5;
    stereo.Process(left.data(), 512, false, 0, 0, {}, {}, {}, right.data());
    for (int i = 0; i < 512; ++i)
    {
      assert(left[i] == (i == stereo.Latency() ? 1. : 0.));
      assert(right[i] == (i == stereo.Latency() ? -.5 : 0.));
    }
  }
  // Independent IR histories must neither collapse nor leak into the silent side.
  for (double rate : {44100., 48000., 96000.})
  {
    auto prepared = std::make_unique<NAMStage::Prepared>();
    prepared->effect = SlotEffect::CabinetIR;
    dsp::ImpulseResponse::IRData irData;
    irData.mRawAudio = {1.f, .5f, .25f};
    irData.mRawAudioSampleRate = 48000.;
    prepared->ir = std::make_unique<AdaptiveIR>(irData, rate, 512);
    prepared->Reset(rate, 512);
    NAMStage stage;
    stage.Publish(std::move(prepared));
    stage.ResetStopped(rate, 512);
    double energy = 0.;
    for (int block = 0; block < 4; ++block)
    {
      const int n = std::array<int, 4>{1, 127, 512, 64}[block];
      left.fill(0.);
      right.fill(0.);
      if (block == 0)
        right[0] = 1.;
      allocations = deletions = 0;
      tracking = true;
      Eigen::internal::set_is_malloc_allowed(false);
      stage.Process(left.data(), n, true, 0, 0, {}, {}, {}, right.data());
      Eigen::internal::set_is_malloc_allowed(true);
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      for (int i = 0; i < n; ++i)
      {
        assert(left[i] == 0.);
        energy += right[i] * right[i];
      }
    }
    assert(energy > .001);
  }
  // Modulation sync follows the beat, including an Auto Tremolo Character
  // setting that normally accelerates with the envelope when unsynced.
  for (double bpm : {60., 120., 300.})
  {
    constexpr double rate = 48000.;
    SlotConfig cfg;
    cfg.effect = SlotEffect::Tremolo;
    NAMStage stage;
    stage.Publish(PrepareSlot(cfg, rate, 512).dsp);
    stage.ResetStopped(rate, 512);
    UtilityControls c;
    c.sync = true;
    c.tempo = bpm;
    c.division = 5;
    c.modulation = {.31, 100., 0., 100., 100.};
    double phase = 0.;
    for (int block = 0; block < 20; ++block)
    {
      const int n = std::array<int, 4>{1, 127, 512, 64}[block % 4];
      left.fill(.2);
      stage.Process(left.data(), n, true, 0, 0, {}, {}, c);
      for (int i = 0; i < n; ++i)
      {
        phase += (bpm / 60.) / rate;
        if (phase >= 1.)
          phase -= 1.;
        const double expected =
          .2 * (1. - .5 * (1. + std::tanh(6. * std::sin(6.283185307179586 * phase)) / std::tanh(6.)));
        assert(std::abs(left[i] - expected) < 1.e-10);
      }
    }
  }
  // Actual first repeat: all divisions at changing tempos, variable block sizes.
  for (double bpm : {30., 60., 90., 120., 300., 0.})
    for (int division : {0, 1, 2, 3, 4, 5, 6, 7, 8, 9})
    {
      constexpr double rate = 12000.;
      SlotConfig cfg;
      cfg.effect = SlotEffect::DigitalDelay;
      NAMStage stage;
      stage.Publish(PrepareSlot(cfg, rate, 512).dsp);
      stage.ResetStopped(rate, 512);
      UtilityControls c;
      c.sync = true;
      c.tempo = bpm;
      c.division = division;
      c.delay = {37., 0., 5000., 0., 100.};
      c.delayMotion = 0.; // Digital Delay's insertion default: stable timing.
      const int expected = static_cast<int>(std::floor(grid_tempo::Seconds(bpm, division) * rate));
      int first = -1, block = 0;
      for (int pos = 0; pos < expected + 512;)
      {
        const int n = std::min(std::array<int, 4>{1, 127, 512, 64}[block++ % 4], expected + 512 - pos);
        left.fill(0.);
        if (pos == 0)
          left[0] = 1.;
        allocations = deletions = 0;
        tracking = true;
        stage.Process(left.data(), n, true, 0, 0, {}, {}, c);
        tracking = false;
        assert(allocations == 0 && deletions == 0);
        for (int i = 0; i < n; ++i)
          if (first < 0 && std::abs(left[i]) > 1.e-8)
            first = pos + i;
        pos += n;
      }
      if (std::abs(first - expected) > 1)
        std::cerr << "tempo=" << bpm << " division=" << division << " expected=" << expected << " first=" << first
                  << "\n";
      assert(std::abs(first - expected) <= 1);
    }

  // PR 5: GridTuner batched SPSC push/pop + mLP denormal flush under zero audio allocations.
  {
    grid_tuner::Tuner tuner;
    tuner.Enable(true);
    std::array<double, 256> buf{};
    for (int block = 0; block < 40; ++block)
    {
      for (int i = 0; i < 256; ++i)
        buf[i] = block < 10 ? .3 * std::sin(2. * grid_fx::pi * 440. * (block * 256 + i) / 48000.) : 0.;
      allocations = deletions = 0; tracking = true;
      tuner.Push(buf.data(), nullptr, 256, 48000.);
      tracking = false;
      assert(allocations == 0 && deletions == 0);
    }
    // Push another 440 Hz tone and verify worker wakes/reads batched ring cleanly.
    for (int block = 0; block < 40; ++block)
    {
      for (int i = 0; i < 256; ++i)
        buf[i] = .3 * std::sin(2. * grid_fx::pi * 440. * (block * 256 + i) / 48000.);
      tuner.Push(buf.data(), nullptr, 256, 48000.);
      std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    double hz = 0.;
    for (int attempt = 0; attempt < 30 && hz <= 0.; ++attempt)
    {
      hz = tuner.Frequency();
      if (hz <= 0.) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    assert(std::abs(hz - 440.) < 2.);
  }
  std::cout << "Tuner accuracy/worker, stereo Utility/A2, synced repeats and callback allocations passed\n";
}
