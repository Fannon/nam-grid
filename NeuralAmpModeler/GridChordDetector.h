#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

// Pure interval-math chord recognition adapted from chord-lens/src/chord.rs
// (MIT, Simon Heimler, 2026; see ThirdPartyNotices.txt), paired with an
// off-thread guitar note & chord analyzer (arpeggio note accumulator +
// harmonic-suppressed Goertzel polyphonic estimator).
// Runs exclusively on GridTuner's worker thread, never on the audio callback.
namespace grid_chord
{
enum class NoteRole : uint8_t { Normal = 0, Root = 1, Bass = 2 };
enum class Mode : uint8_t { Auto = 0, Arpeggio = 1, Strum = 2 };

struct ActiveNote
{
  uint8_t midi = 0;
  NoteRole role = NoteRole::Normal;
};

struct ChordInfo
{
  int rootPc = -1; // 0..11, or -1 if none
  const char* quality = "";
  const char* omitted = "";
  int bassPc = -1; // 0..11, or -1 if none
  const char* inversion = "";
  std::array<ActiveNote, 12> notes{};
  size_t noteCount = 0;

  bool HasChord() const { return rootPc >= 0; }
};

inline const char* PcName(int pc, bool preferFlats = false)
{
  static constexpr const char* kSharp[12]{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
  static constexpr const char* kFlat[12]{"C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"};
  const int idx = ((pc % 12) + 12) % 12;
  return preferFlats ? kFlat[idx] : kSharp[idx];
}

inline std::string MidiName(uint8_t midi, bool preferFlats = false)
{
  const int octave = static_cast<int>(midi) / 12 - 1;
  return std::string(PcName(midi % 12, preferFlats)) + std::to_string(octave);
}

inline std::string DisplayName(const ChordInfo& info, bool preferFlats = false)
{
  if (info.rootPc < 0) return {};
  std::string out = PcName(info.rootPc, preferFlats);
  out += info.quality;
  out += info.omitted;
  if (info.bassPc >= 0 && info.bassPc != info.rootPc)
  {
    out += '/';
    out += PcName(info.bassPc, preferFlats);
  }
  return out;
}

namespace detail
{
struct Template
{
  std::array<uint8_t, 6> intervals{};
  uint8_t count = 0;
  const char* quality = "";
  const char* omitted = "";
};

// Ordered by complexity (matching richest chords first), matching chord-lens/src/chord.rs.
inline constexpr Template kTemplates[] = {
  // 13th chords
  {{4, 7, 10, 14, 17, 21}, 6, "13", ""},
  {{4, 10, 14, 17, 21, 0}, 5, "13", "(no5)"},
  {{3, 7, 10, 14, 17, 21}, 6, "m13", ""},
  {{3, 10, 14, 17, 21, 0}, 5, "m13", "(no5)"},
  {{4, 7, 11, 14, 17, 21}, 6, "maj13", ""},
  {{4, 11, 14, 17, 21, 0}, 5, "maj13", "(no5)"},
  // 11th chords
  {{4, 7, 10, 14, 17, 0}, 5, "11", ""},
  {{4, 10, 14, 17, 0, 0}, 4, "11", "(no5)"},
  {{3, 7, 10, 14, 17, 0}, 5, "m11", ""},
  {{3, 10, 14, 17, 0, 0}, 4, "m11", "(no5)"},
  {{3, 6, 10, 14, 17, 0}, 5, "m11b5", ""},
  {{4, 7, 11, 14, 18, 0}, 5, "maj7#11", ""},
  {{4, 11, 14, 18, 0, 0}, 4, "maj7#11", "(no5)"},
  {{4, 7, 10, 14, 18, 0}, 5, "9#11", ""},
  {{4, 10, 14, 18, 0, 0}, 4, "9#11", "(no5)"},
  // 9th chords
  {{4, 7, 10, 14, 20, 0}, 5, "9b13", ""},
  {{4, 10, 14, 20, 0, 0}, 4, "9b13", "(no5)"},
  {{4, 7, 9, 14, 0, 0}, 4, "6/9", ""},
  {{3, 7, 9, 14, 0, 0}, 4, "m6/9", ""},
  {{5, 7, 10, 14, 0, 0}, 4, "9sus4", ""},
  {{4, 7, 10, 14, 0, 0}, 4, "9", ""},
  {{3, 7, 10, 14, 0, 0}, 4, "m9", ""},
  {{3, 10, 14, 0, 0, 0}, 3, "m9", "(no5)"},
  {{4, 7, 11, 14, 0, 0}, 4, "maj9", ""},
  {{4, 11, 14, 0, 0, 0}, 3, "maj9", "(no5)"},
  {{4, 7, 10, 13, 0, 0}, 4, "7b9", ""},
  {{4, 10, 13, 0, 0, 0}, 3, "7b9", "(no5)"},
  {{4, 7, 10, 15, 0, 0}, 4, "7#9", ""},
  {{4, 10, 15, 0, 0, 0}, 3, "7#9", "(no5)"},
  // 7th chords
  {{4, 7, 10, 18, 0, 0}, 4, "7#11", ""},
  {{4, 10, 18, 0, 0, 0}, 3, "7#11", "(no5)"},
  {{5, 7, 10, 0, 0, 0}, 3, "7sus4", ""},
  {{4, 7, 10, 0, 0, 0}, 3, "7", ""},
  {{4, 7, 11, 0, 0, 0}, 3, "maj7", ""},
  {{4, 11, 0, 0, 0, 0}, 2, "maj7", "(no5)"},
  {{3, 7, 10, 0, 0, 0}, 3, "m7", ""},
  {{3, 6, 10, 0, 0, 0}, 3, "m7b5", ""},
  {{3, 6, 9, 0, 0, 0}, 3, "dim7", ""},
  {{4, 8, 10, 0, 0, 0}, 3, "7aug", ""},
  // Jazz omissions
  {{4, 10, 21, 0, 0, 0}, 3, "13", "(no5,no9,no11)"},
  {{4, 10, 14, 21, 0, 0}, 4, "13", "(no5,no11)"},
  {{4, 10, 14, 0, 0, 0}, 3, "9", "(no5)"},
  {{4, 10, 0, 0, 0, 0}, 2, "7", "(no5)"},
  {{3, 10, 0, 0, 0, 0}, 2, "m7", "(no5)"},
  // Added tones
  {{4, 7, 9, 0, 0, 0}, 3, "6", ""},
  {{3, 7, 9, 0, 0, 0}, 3, "m6", ""},
  {{3, 7, 14, 0, 0, 0}, 3, "madd9", ""},
  {{3, 14, 0, 0, 0, 0}, 2, "madd9", "(no5)"},
  {{4, 7, 14, 0, 0, 0}, 3, "add9", ""},
  {{4, 14, 0, 0, 0, 0}, 2, "add9", "(no5)"},
  // Basic triads & dyads
  {{4, 7, 0, 0, 0, 0}, 2, "", ""},
  {{3, 7, 0, 0, 0, 0}, 2, "m", ""},
  {{3, 6, 0, 0, 0, 0}, 2, "dim", ""},
  {{4, 8, 0, 0, 0, 0}, 2, "aug", ""},
  {{2, 7, 0, 0, 0, 0}, 2, "sus2", ""},
  {{5, 7, 0, 0, 0, 0}, 2, "sus4", ""},
  {{7, 0, 0, 0, 0, 0}, 1, "5", ""},
  {{3, 0, 0, 0, 0, 0}, 1, "m", "(no5)"},
  {{4, 0, 0, 0, 0, 0}, 1, "", "(no5)"},
};
} // namespace detail

inline ChordInfo DetectChord(const uint8_t* activeNotes, size_t count)
{
  ChordInfo info;
  if (!activeNotes || count == 0) return info;

  std::array<uint8_t, 12> sorted{};
  const size_t n = std::min(count, sorted.size());
  for (size_t i = 0; i < n; ++i) sorted[i] = activeNotes[i];
  std::sort(sorted.begin(), sorted.begin() + n);

  // Deduplicate identical MIDI notes while preserving octave order.
  size_t uniqueMidi = 0;
  for (size_t i = 0; i < n; ++i)
    if (uniqueMidi == 0 || sorted[i] != sorted[uniqueMidi - 1])
      sorted[uniqueMidi++] = sorted[i];

  std::array<uint8_t, 12> pcs{};
  size_t pcsLen = 0;
  for (size_t i = 0; i < uniqueMidi; ++i)
  {
    const uint8_t pc = sorted[i] % 12;
    if (std::find(pcs.begin(), pcs.begin() + pcsLen, pc) == pcs.begin() + pcsLen)
      pcs[pcsLen++] = pc;
  }

  const uint8_t bassMidi = sorted[0];
  const int bassPc = bassMidi % 12;

  if (pcsLen == 1)
  {
    info.rootPc = bassPc;
    info.bassPc = bassPc;
    info.noteCount = uniqueMidi;
    for (size_t i = 0; i < uniqueMidi; ++i) info.notes[i] = {sorted[i], NoteRole::Root};
    return info;
  }

  int bestRoot = -1;
  const detail::Template* bestTmpl = nullptr;
  int bestScore = -1;

  for (size_t ri = 0; ri < pcsLen; ++ri)
  {
    const int rootPc = pcs[ri];
    uint8_t rootMidi = static_cast<uint8_t>(rootPc);
    for (size_t i = 0; i < uniqueMidi; ++i)
      if ((sorted[i] % 12) == rootPc) { rootMidi = sorted[i]; break; }

    std::array<bool, 12> intervalsPc{};
    std::array<bool, 37> compound{};
    for (size_t i = 0; i < uniqueMidi; ++i)
    {
      const int pc = sorted[i] % 12;
      if (pc == rootPc) continue;
      intervalsPc[(pc + 12 - rootPc) % 12] = true;
      const int diff = static_cast<int>(sorted[i]) - static_cast<int>(rootMidi);
      const int idx = (diff >= 0 && diff <= 36) ? diff : (((diff % 12) + 12) % 12);
      compound[idx] = true;
    }

    for (const auto& tmpl : detail::kTemplates)
    {
      bool ok = true;
      for (uint8_t j = 0; j < tmpl.count; ++j)
      {
        const uint8_t ti = tmpl.intervals[j];
        if (!compound[ti] && !intervalsPc[ti % 12]) { ok = false; break; }
      }
      if (!ok) continue;

      std::array<bool, 12> covered{};
      covered[rootPc] = true;
      for (uint8_t j = 0; j < tmpl.count; ++j)
        covered[(rootPc + tmpl.intervals[j]) % 12] = true;
      for (size_t j = 0; j < pcsLen; ++j)
        if (!covered[pcs[j]]) { ok = false; break; }
      if (!ok) continue;

      const int score = static_cast<int>(tmpl.count);
      const bool better = !bestTmpl || score > bestScore ||
                          (score == bestScore && rootPc == bassPc && bestRoot != bassPc);
      if (better)
      {
        bestRoot = rootPc;
        bestTmpl = &tmpl;
        bestScore = score;
      }
    }
  }

  info.bassPc = bassPc;
  info.noteCount = uniqueMidi;
  if (!bestTmpl)
  {
    for (size_t i = 0; i < uniqueMidi; ++i)
      info.notes[i] = {sorted[i], sorted[i] == bassMidi ? NoteRole::Bass : NoteRole::Normal};
    return info;
  }

  info.rootPc = bestRoot;
  info.quality = bestTmpl->quality;
  info.omitted = bestTmpl->omitted;

  if (bassPc != bestRoot)
  {
    uint8_t firstRootMidi = bassMidi;
    for (size_t i = 0; i < uniqueMidi; ++i)
      if ((sorted[i] % 12) == bestRoot) { firstRootMidi = sorted[i]; break; }

    std::array<bool, 12> chordTones{};
    chordTones[bestRoot] = true;
    for (uint8_t j = 0; j < bestTmpl->count; ++j)
      chordTones[(bestRoot + bestTmpl->intervals[j]) % 12] = true;

    bool hasToneBelowRoot = false;
    for (size_t i = 0; i < uniqueMidi; ++i)
      if (sorted[i] < firstRootMidi && chordTones[sorted[i] % 12])
        hasToneBelowRoot = true;

    if (hasToneBelowRoot)
    {
      const int bassRel = (bassPc + 12 - bestRoot) % 12;
      if (bassRel == 3 || bassRel == 4) info.inversion = "1st inv.";
      else if (bassRel >= 6 && bassRel <= 8) info.inversion = "2nd inv.";
      else if (bassRel >= 9 && bassRel <= 11) info.inversion = "3rd inv.";
    }
  }

  for (size_t i = 0; i < uniqueMidi; ++i)
  {
    NoteRole role = NoteRole::Normal;
    if (sorted[i] == bassMidi && bassPc != bestRoot) role = NoteRole::Bass;
    else if ((sorted[i] % 12) == bestRoot) role = NoteRole::Root;
    info.notes[i] = {sorted[i], role};
  }
  return info;
}

struct Snapshot
{
  ChordInfo chord{};
  std::array<float, 12> chroma{};
  std::array<std::string, 8> recentChords{};
  size_t recentCount = 0;
  Mode mode = Mode::Auto;
  bool hold = false;
};

// Off-thread audio-to-chord analyzer combining:
// 1. An arpeggio note accumulator fed by GridTuner's MPM pitch tracker.
// 2. A Hann-windowed Goertzel note bank (E2..C6) with harmonic-comb peeling for strummed chords.
class Analyzer
{
public:
  static constexpr int kWindow = 3072; // ~256 ms at 12 kHz (~3.9 Hz resolution)
  static constexpr int kMinMidi = 40;  // E2 (82.41 Hz)
  static constexpr int kMaxMidi = 84;  // C6 (1046.5 Hz)
  static constexpr int kNumNotes = kMaxMidi - kMinMidi + 1;

  Analyzer()
  {
    constexpr double twoPi = 6.28318530717958647692;
    for (int i = 0; i < kWindow; ++i)
      mHann[i] = .5 * (1. - std::cos(twoPi * i / (kWindow - 1)));
  }

  void Reset()
  {
    mRing = {};
    mRingIndex = 0;
    mRingFill = 0;
    mArpCount = 0;
    mCandidateMidi = -1;
    mCandidateHits = 0;
    mLastAudioMs = 0;
    mLastNoteMs = 0;
    mPolyCandidateCount = 0;
    mPolyStableHits = 0;
    mChroma = {};
    mCurrentChord = {};
    mRecentCount = 0;
    mLastPushedChord.clear();
  }

  void Clear()
  {
    mArpCount = 0;
    mCandidateMidi = -1;
    mCandidateHits = 0;
    mPolyCandidateCount = 0;
    mPolyStableHits = 0;
    mChroma = {};
    mCurrentChord = {};
    mRecentCount = 0;
    mLastPushedChord.clear();
  }

  void PushSample(double x)
  {
    mRing[mRingIndex] = x;
    mRingIndex = (mRingIndex + 1) % kWindow;
    mRingFill = std::min(kWindow, mRingFill + 1);
  }

  // Called once per hop on GridTuner's worker thread.
  void Step(double sampleRate, double mpmFrequency, double referenceHz, long long nowMs, Mode mode, bool hold)
  {
    if (sampleRate < 4000. || mRingFill < 512) return;

    // 1. Compute windowed RMS to gate silence cleanly.
    const int n = mRingFill;
    const int start = (mRingIndex + kWindow - n) % kWindow;
    double energy = 0.;
    for (int i = 0; i < n; ++i)
    {
      const double v = mRing[(start + i) % kWindow];
      energy += v * v;
    }
    const double rms = std::sqrt(energy / n);
    const bool active = rms > 1.8e-3;
    if (active) mLastAudioMs = nowMs;

    // 2. Arpeggio single-note accumulator (from MPM frequency).
    if (mpmFrequency > 35. && active)
    {
      const double exactMidi = 69. + 12. * std::log2(mpmFrequency / std::max(400., referenceHz));
      const int rounded = static_cast<int>(std::lround(exactMidi));
      const double cents = (exactMidi - rounded) * 100.;
      if (rounded >= 28 && rounded <= 96 && std::abs(cents) <= 38.)
      {
        if (rounded == mCandidateMidi)
          ++mCandidateHits;
        else
        {
          mCandidateMidi = rounded;
          mCandidateHits = 1;
        }
        if (mCandidateHits >= 2)
        {
          // If there was a clear silence gap before this new note, start a fresh chord.
          if (mArpCount > 0 && nowMs - mLastNoteMs > 750)
            mArpCount = 0;
          AddOrRefreshArpNote(static_cast<uint8_t>(rounded), nowMs);
          mLastNoteMs = nowMs;
        }
      }
    }
    else
    {
      mCandidateMidi = -1;
      mCandidateHits = 0;
    }

    // Expire old arpeggiated notes gently.
    if (mArpCount > 0)
    {
      const long long maxAge = active ? 4000 : 2200;
      size_t kept = 0;
      for (size_t i = 0; i < mArpCount; ++i)
        if (nowMs - mArpNotes[i].timestampMs <= maxAge)
          mArpNotes[kept++] = mArpNotes[i];
      mArpCount = kept;
    }

    // 3. Polyphonic Goertzel note bank + harmonic peeling (runs when window is full).
    std::array<uint8_t, 6> polyNotes{};
    size_t polyCount = 0;
    std::array<float, 12> instantChroma{};
    if (active && mRingFill == kWindow)
      polyCount = AnalyzePolyphonic(sampleRate, referenceHz, polyNotes, instantChroma);

    // Smooth chroma bars for UI.
    for (size_t i = 0; i < 12; ++i)
      mChroma[i] = active ? (0.55f * mChroma[i] + 0.45f * instantChroma[i]) : (0.72f * mChroma[i]);

    // Stabilize polyphonic chord changes across 2 consecutive hops to suppress pick-attack flicker.
    if (polyCount > 0)
    {
      const bool same = polyCount == mPolyCandidateCount &&
                        std::equal(polyNotes.begin(), polyNotes.begin() + polyCount, mPolyCandidate.begin());
      if (same)
        ++mPolyStableHits;
      else
      {
        mPolyCandidate = polyNotes;
        mPolyCandidateCount = polyCount;
        mPolyStableHits = 1;
      }
    }
    else
    {
      mPolyCandidateCount = 0;
      mPolyStableHits = 0;
    }

    if (hold) return;

    // 4. Select notes according to mode and detect chord.
    std::array<uint8_t, 12> chosen{};
    size_t chosenCount = 0;

    auto countDistinctPcs = [](const uint8_t* notes, size_t cnt) {
      std::array<bool, 12> seen{};
      size_t u = 0;
      for (size_t i = 0; i < cnt; ++i)
        if (!seen[notes[i] % 12]) { seen[notes[i] % 12] = true; ++u; }
      return u;
    };

    const bool polyReady = mPolyStableHits >= 2 && mPolyCandidateCount > 0;
    if (mode == Mode::Arpeggio)
    {
      for (size_t i = 0; i < mArpCount && chosenCount < chosen.size(); ++i)
        chosen[chosenCount++] = mArpNotes[i].midi;
    }
    else if (mode == Mode::Strum)
    {
      if (polyReady)
        for (size_t i = 0; i < mPolyCandidateCount && chosenCount < chosen.size(); ++i)
          chosen[chosenCount++] = mPolyCandidate[i];
    }
    else // Mode::Auto
    {
      const size_t polyPcs = polyReady ? countDistinctPcs(mPolyCandidate.data(), mPolyCandidateCount) : 0;
      if (polyPcs >= 2)
      {
        for (size_t i = 0; i < mPolyCandidateCount && chosenCount < chosen.size(); ++i)
          chosen[chosenCount++] = mPolyCandidate[i];
      }
      else if (mArpCount > 0)
      {
        for (size_t i = 0; i < mArpCount && chosenCount < chosen.size(); ++i)
          chosen[chosenCount++] = mArpNotes[i].midi;
      }
      else if (polyReady)
      {
        for (size_t i = 0; i < mPolyCandidateCount && chosenCount < chosen.size(); ++i)
          chosen[chosenCount++] = mPolyCandidate[i];
      }
    }

    if (chosenCount > 0)
    {
      mCurrentChord = DetectChord(chosen.data(), chosenCount);
      // Record distinct multi-note chords in recent history.
      if (mCurrentChord.HasChord() && countDistinctPcs(chosen.data(), chosenCount) >= 2)
      {
        const std::string name = DisplayName(mCurrentChord);
        if (!name.empty() && name != mLastPushedChord)
        {
          mLastPushedChord = name;
          const size_t shift = std::min(mRecentCount, mRecentChords.size() - 1);
          for (size_t i = shift; i > 0; --i) mRecentChords[i] = mRecentChords[i - 1];
          mRecentChords[0] = name;
          mRecentCount = std::min(mRecentChords.size(), mRecentCount + 1);
        }
      }
    }
    else if (!active && nowMs - mLastAudioMs > 2200)
    {
      mCurrentChord = {};
    }
  }

  Snapshot GetSnapshot(Mode mode, bool hold) const
  {
    Snapshot snap;
    snap.chord = mCurrentChord;
    snap.chroma = mChroma;
    snap.recentChords = mRecentChords;
    snap.recentCount = mRecentCount;
    snap.mode = mode;
    snap.hold = hold;
    return snap;
  }

  // Exposed for deterministic unit testing on synthetic polyphonic buffers.
  size_t AnalyzePolyphonicBuffer(const double* samples, int length, double sampleRate, double referenceHz,
                                 std::array<uint8_t, 6>& outNotes, std::array<float, 12>& outChroma) const
  {
    if (!samples || length < kWindow || sampleRate < 4000.) return 0;
    return AnalyzePolyphonicRaw(samples, sampleRate, referenceHz, outNotes, outChroma);
  }

private:
  struct TimedNote
  {
    uint8_t midi = 0;
    long long timestampMs = 0;
  };

  void AddOrRefreshArpNote(uint8_t midi, long long nowMs)
  {
    for (size_t i = 0; i < mArpCount; ++i)
      if (mArpNotes[i].midi == midi) { mArpNotes[i].timestampMs = nowMs; return; }
    if (mArpCount < mArpNotes.size())
      mArpNotes[mArpCount++] = {midi, nowMs};
    else
    {
      // Replace oldest entry.
      size_t oldest = 0;
      for (size_t i = 1; i < mArpCount; ++i)
        if (mArpNotes[i].timestampMs < mArpNotes[oldest].timestampMs) oldest = i;
      mArpNotes[oldest] = {midi, nowMs};
    }
  }

  size_t AnalyzePolyphonic(double sampleRate, double referenceHz,
                           std::array<uint8_t, 6>& outNotes, std::array<float, 12>& outChroma) const
  {
    std::array<double, kWindow> ordered{};
    for (int i = 0; i < kWindow; ++i)
      ordered[i] = mRing[(mRingIndex + i) % kWindow];
    return AnalyzePolyphonicRaw(ordered.data(), sampleRate, referenceHz, outNotes, outChroma);
  }

  size_t AnalyzePolyphonicRaw(const double* ordered, double sampleRate, double referenceHz,
                              std::array<uint8_t, 6>& outNotes, std::array<float, 12>& outChroma) const
  {
    std::array<double, kWindow> win{};
    for (int i = 0; i < kWindow; ++i) win[i] = ordered[i] * mHann[i];

    constexpr double twoPi = 6.28318530717958647692;
    std::array<double, kNumNotes> mag{};
    double maxMag = 0.;
    for (int idx = 0; idx < kNumNotes; ++idx)
    {
      const int midi = kMinMidi + idx;
      const double freq = referenceHz * std::exp2((midi - 69.) / 12.);
      if (freq >= .45 * sampleRate) continue;
      const double w = twoPi * freq / sampleRate;
      const double coeff = 2. * std::cos(w);
      double s1 = 0., s2 = 0.;
      for (int i = 0; i < kWindow; ++i)
      {
        const double s0 = win[i] + coeff * s1 - s2;
        s2 = s1;
        s1 = s0;
      }
      const double power = std::max(0., s1 * s1 + s2 * s2 - coeff * s1 * s2);
      mag[idx] = std::sqrt(power) / (kWindow * .5);
      maxMag = std::max(maxMag, mag[idx]);
    }
    if (maxMag < 1.e-4) return 0;

    // Iterative greedy matching pursuit with harmonic-comb subtraction to prevent
    // single-string 2nd/3rd/5th harmonics from registering as false chord tones.
    std::array<double, kNumNotes> residual = mag;
    std::array<double, 12> pcEnergy{};
    size_t count = 0;
    double firstPeak = 0.;

    for (int iter = 0; iter < 6; ++iter)
    {
      int bestIdx = -1;
      double bestScore = 0.;
      for (int idx = 0; idx < kNumNotes; ++idx)
      {
        if (residual[idx] < 1.e-5) continue;
        // Require actual fundamental energy (not purely upper harmonics).
        double score = residual[idx];
        if (idx + 12 < kNumNotes) score += .35 * residual[idx + 12];
        if (idx + 19 < kNumNotes) score += .20 * residual[idx + 19];
        if (idx + 24 < kNumNotes) score += .12 * residual[idx + 24];
        if (score > bestScore)
        {
          bestScore = score;
          bestIdx = idx;
        }
      }
      if (bestIdx < 0) break;
      const double peakAmp = residual[bestIdx];
      if (iter == 0) firstPeak = peakAmp;
      else if (peakAmp < .32 * firstPeak) break;

      const uint8_t midi = static_cast<uint8_t>(kMinMidi + bestIdx);
      outNotes[count++] = midi;
      pcEnergy[midi % 12] = std::max(pcEnergy[midi % 12], peakAmp);

      // Peel fundamental and its first four harmonics (and adjacent leakage bins).
      constexpr std::array<std::pair<int, double>, 5> harmonics{{{0, 1.0}, {12, .65}, {19, .45}, {24, .30}, {28, .20}}};
      for (const auto& [offset, weight] : harmonics)
      {
        const int h = bestIdx + offset;
        if (h < kNumNotes)
          residual[h] = std::max(0., residual[h] - weight * peakAmp);
        if (offset == 0 && h > 0)
          residual[h - 1] = std::max(0., residual[h - 1] - .35 * peakAmp);
        if (offset == 0 && h + 1 < kNumNotes)
          residual[h + 1] = std::max(0., residual[h + 1] - .35 * peakAmp);
      }
    }

    // Normalize pitch-class chroma for UI display.
    double maxPc = 0.;
    for (double v : pcEnergy) maxPc = std::max(maxPc, v);
    if (maxPc > 1.e-9)
      for (size_t i = 0; i < 12; ++i)
        outChroma[i] = static_cast<float>(std::clamp(pcEnergy[i] / maxPc, 0., 1.));

    std::sort(outNotes.begin(), outNotes.begin() + count);
    return count;
  }

  std::array<double, kWindow> mHann{};
  std::array<double, kWindow> mRing{};
  int mRingIndex = 0, mRingFill = 0;

  std::array<TimedNote, 12> mArpNotes{};
  size_t mArpCount = 0;
  int mCandidateMidi = -1;
  int mCandidateHits = 0;
  long long mLastAudioMs = 0;
  long long mLastNoteMs = 0;

  std::array<uint8_t, 6> mPolyCandidate{};
  size_t mPolyCandidateCount = 0;
  int mPolyStableHits = 0;

  std::array<float, 12> mChroma{};
  ChordInfo mCurrentChord{};
  std::array<std::string, 8> mRecentChords{};
  size_t mRecentCount = 0;
  std::string mLastPushedChord;
};
} // namespace grid_chord
