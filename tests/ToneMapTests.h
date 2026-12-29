#pragma once
#include "ToneMap.h"
#include <cassert>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

inline void TestToneMap(const std::filesystem::path& root)
{
  using namespace nam_library;

  // 1. NAM feature extraction: bright clean vs dark high-gain vs scooped crunch.
  auto makeNamProfile = [](double bass, double mid, double treble, double thd42, double thd30, double thd12,
                           double gainLow, double gainHigh) {
    CaptureProfile p;
    for (double hz : {63., 100., 160., 250., 400., 630., 1000., 1500., 2500., 4000., 6300., 8000.})
    {
      const double db = hz <= 250. ? bass : hz <= 1500. ? mid : treble;
      p.response[0].push_back({hz, db});
    }
    p.characterSweep.push_back({-42., gainLow, thd42});
    p.characterSweep.push_back({-30., 0.5 * (gainLow + gainHigh), thd30});
    p.characterSweep.push_back({-12., gainHigh, thd12});
    return p;
  };

  const auto fCleanBright = ExtractNamToneFeatures(makeNamProfile(-2., 0., +5., 0.4, 0.9, 3.0, 6., 5.5));
  const auto fDarkMetal = ExtractNamToneFeatures(makeNamProfile(+4., +1., -5., 18., 48., 75., 32., 4.));
  const auto fScooped = ExtractNamToneFeatures(makeNamProfile(+3., -5., +3., 2., 12., 35., 18., 6.));
  assert(fCleanBright && fDarkMetal && fScooped);
  assert(fCleanBright->hasTone && fCleanBright->hasGain && fCleanBright->hasCompression && fCleanBright->hasPick);
  assert(fCleanBright->tiltDb > fDarkMetal->tiltDb + 6.);
  assert(fDarkMetal->gain01 > fCleanBright->gain01 + 0.4);
  assert(fDarkMetal->compressionDb > fCleanBright->compressionDb + 15.);
  assert(fScooped->midScoopDb < -4.);

  // Legacy gainSweep-only fallback without characterSweep.
  CaptureProfile legacyNam;
  legacyNam.gainSweep = {{-42., 24.}, {-24., 14.}, {-6., 2.}};
  const auto fLegacy = ExtractNamToneFeatures(legacyNam);
  assert(fLegacy && !fLegacy->hasTone && fLegacy->hasCompression && fLegacy->hasGain);

  // 2. IR feature extraction: short bright cab vs dark bass cab vs long hall (stereo average).
  auto makeIrProfile = [](double bass, double mid, double treble, double decaySec, bool stereo = false) {
    IRProfile p;
    p.rate = 48000.;
    p.duration = decaySec * 1.2;
    p.sourceDuration = p.duration;
    p.energy95Time = decaySec;
    p.peakTime = 0.001;
    p.stereo = stereo;
    for (double hz : {63., 100., 160., 250., 400., 630., 1000., 1500., 2500., 4000., 6300., 8000.})
    {
      const double db = hz <= 250. ? bass : hz <= 1500. ? mid : treble;
      p.response[0].push_back({hz, db});
      if (stereo) p.response[1].push_back({hz, db - 2.});
    }
    return p;
  };
  const auto irBrightCab = ExtractIrToneFeatures(makeIrProfile(-4., 0., +4., 0.015));
  const auto irDarkCab = ExtractIrToneFeatures(makeIrProfile(+5., 0., -6., 0.025));
  const auto irHall = ExtractIrToneFeatures(makeIrProfile(+1., 0., -1., 1.8, true));
  assert(irBrightCab && irDarkCab && irHall);
  assert(irBrightCab->tiltDb > irDarkCab->tiltDb + 7.);
  assert(irDarkCab->bassWeightDb > irBrightCab->bassWeightDb + 6.);
  assert(irHall->logDecay > irBrightCab->logDecay + 1.5);

  // 3. Persistent SHA-1 cache round-trip & malformed input resilience.
  const auto tmDir = root / "tone-map-tests";
  std::filesystem::create_directories(tmDir);
  const auto cacheFile = tmDir / "tone-map-cache.json";
  ToneMapCache cache;
  const std::string h1(40, '1'), h2(40, '2'), h3(40, '3'), h4(40, '4');
  cache.nam[h1] = *fCleanBright;
  cache.nam[h2] = *fDarkMetal;
  cache.ir[h3] = *irBrightCab;
  cache.ir[h4] = *irHall;
  assert(WriteToneMapCache(cacheFile, cache));
  const auto loaded = ReadToneMapCache(cacheFile);
  assert(loaded.nam.size() == 2 && loaded.ir.size() == 2);
  assert(std::abs(loaded.nam.at(h1).tiltDb - fCleanBright->tiltDb) < 0.05);
  assert(std::abs(loaded.nam.at(h2).gainThd30 - fDarkMetal->gainThd30) < 0.05);
  assert(std::abs(loaded.ir.at(h4).decayMs - irHall->decayMs) < 0.2);

  const auto badCache = tmDir / "bad-cache.json";
  std::ofstream(badCache) << "{not valid json";
  assert(ReadToneMapCache(badCache).nam.empty());

  // Wrong JSON field types must never throw out of ReadToneMapCache.
  const auto badTypes = tmDir / "bad-types.json";
  std::ofstream(badTypes) << R"({"Version":"two","NAM":{"0123456789012345678901234567890123456789":{"ht":"yes","hg":123}}})";
  assert(ReadToneMapCache(badTypes).nam.empty());

  // Concurrent-instance merge: writing IR entries preserves existing NAM entries on disk.
  ToneMapCache irOnly;
  const std::string hIrExtra(40, '9');
  irOnly.ir[hIrExtra] = *irDarkCab;
  assert(WriteToneMapCache(cacheFile, irOnly));
  const auto mergedCache = ReadToneMapCache(cacheFile);
  assert(mergedCache.nam.size() == 2 && mergedCache.ir.size() == 3);

  // Anticorrelated Jacobi PCA regression: PC1 must capture the dominant anticorrelated variance.
  {
    std::vector<ToneMapPoint> anti(4);
    const std::array<std::pair<double, double>, 4> pairs{{{-1., +1.}, {-0.5, +0.5}, {+0.5, -0.5}, {+1., -1.}}};
    for (size_t i = 0; i < 4; ++i)
    {
      anti[i].kind = FileKind::NAM;
      anti[i].nam.hasTone = true;
      anti[i].nam.hasGain = true;
      anti[i].nam.tiltDb = pairs[i].first * 10.;
      anti[i].nam.gain01 = 0.5 + pairs[i].second * 0.4;
      anti[i].nam.bands.fill(0.);
    }
    detail::ComputePca2D(anti);
    double varX = 0., varY = 0.;
    for (const auto& p : anti) { varX += p.pcaX * p.pcaX; varY += p.pcaY * p.pcaY; }
    assert(varX > 1.0 && varY < 1e-6); // All variance along PC1, zero along PC2!
  }

  // Tied values in ProjectToneMap must share identical coordinates (average rank).
  {
    ToneMapSnapshot tied;
    tied.kind = FileKind::NAM;
    for (int i = 0; i < 3; ++i)
    {
      ToneMapPoint pt;
      pt.kind = FileKind::NAM;
      pt.priority = static_cast<uint32_t>(i + 1);
      pt.nam = *fCleanBright;
      if (i == 2) { pt.nam.tiltDb += 6.; pt.nam.gain01 = 0.9; }
      tied.points.push_back(pt);
    }
    std::vector<std::array<float, 2>> tc;
    ProjectToneMap(tied, 0, tc);
    assert(std::abs(tc[0][0] - tc[1][0]) < 1e-6f && std::abs(tc[0][1] - tc[1][1]) < 1e-6f);
  }

  // Incomparable candidates (no shared features) must never appear in FindSimilarTonePoints.
  {
    ToneMapSnapshot incomp;
    incomp.kind = FileKind::NAM;
    ToneMapPoint toneOnly; toneOnly.kind = FileKind::NAM; toneOnly.nam.hasTone = true; toneOnly.hash = std::string(40, 'x');
    ToneMapPoint gainOnly; gainOnly.kind = FileKind::NAM; gainOnly.nam.hasGain = true; gainOnly.hash = std::string(40, 'y');
    incomp.points = {toneOnly, gainOnly};
    assert(FindSimilarTonePoints(incomp, 0, {}, 10).empty());
  }

  // 4. BuildToneMap: cache hits + analyzer fallback + SHA-1 deduplication + PCA.
  Snapshot lib;
  auto addCap = [&](const std::string& name, FileKind kind, Gear gear, const std::string& hash) {
    Capture c;
    c.path = tmDir / name;
    c.relative = name;
    c.kind = kind;
    c.gear = gear;
    c.hash = hash;
    lib.captures.push_back(c);
  };
  const std::string hDup(40, '5');
  addCap("clean.nam", FileKind::NAM, Gear::AmpCab, h1);
  addCap("metal.nam", FileKind::NAM, Gear::AmpHead, h2);
  addCap("crunch_a.nam", FileKind::NAM, Gear::Pedal, hDup);
  addCap("crunch_b.nam", FileKind::NAM, Gear::Pedal, hDup); // Duplicate SHA-1!
  addCap("bright_cab.wav", FileKind::IR, Gear::Cabinet, h3);
  addCap("hall.wav", FileKind::IR, Gear::Spaces, h4);

  int namAnalyzeCalls = 0;
  bool cacheDirty = false;
  ToneMapCache workCache = loaded;
  auto namSnap = BuildToneMap(
    lib, FileKind::NAM, 1, &workCache,
    [&](const std::filesystem::path&) -> std::optional<NamToneFeatures> {
      ++namAnalyzeCalls;
      return fScooped;
    },
    {}, &cacheDirty);
  assert(namSnap && namSnap->points.size() == 4);
  assert(namAnalyzeCalls == 1); // Duplicate SHA-1 analyzed only once!
  assert(cacheDirty && workCache.nam.count(hDup) == 1);

  // 5. Projection monotonicity, bounds [0.025, 0.975], determinism, and single-point edge case.
  std::vector<std::array<float, 2>> coords, coords2;
  for (int v = 0; v < kToneMapViews; ++v)
  {
    ProjectToneMap(*namSnap, v, coords);
    ProjectToneMap(*namSnap, v, coords2);
    assert(coords == coords2);
    for (const auto& pt : coords)
    {
      assert(pt[0] >= 0.025f && pt[0] <= 0.975f);
      assert(pt[1] >= 0.025f && pt[1] <= 0.975f);
    }
  }
  ProjectToneMap(*namSnap, 0, coords); // View 0: Dark-Bright (X), Clean-HighGain (Y inverted so top = high gain)
  assert(coords[0][0] > coords[1][0]); // Clean bright is further right than dark metal.
  assert(coords[1][1] < coords[0][1]); // High gain metal is higher up (smaller screen Y) than clean.

  auto irSnap = BuildToneMap(lib, FileKind::IR, 2, &workCache);
  assert(irSnap && irSnap->points.size() == 2);
  std::vector<std::array<float, 2>> irCoords;
  ProjectToneMap(*irSnap, 0, irCoords); // IR View 0: Dark-Bright (X), Short-Long (Y inverted so top = long)
  assert(irCoords[0][0] > irCoords[1][0]); // Bright cab right of hall.
  assert(irCoords[1][1] < irCoords[0][1]); // Long hall higher up than short cab.

  // The cache can be ahead of the map during analysis. Missing points leave gaps
  // in source indices, and identical captures keep distinct browser rows.
  {
    auto source = std::make_shared<Snapshot>(lib);
    ToneMapSnapshot partial = *namSnap;
    partial.sourceLibrary = source;
    partial.points.erase(partial.points.begin() + 1);
    assert(partial.PointIndex(0) == 0 && !partial.FindCapture(1));
    assert(partial.PointIndex(2) == 1 && partial.PointIndex(3) == 2);
    assert(!partial.FindCapture(4));

    SharedToneCache live;
    std::vector<size_t> rows{1, 3, 0, 2};
    assert(SortByToneMetric(rows, *source, true, live, &partial));
    assert((rows == std::vector<size_t>{0, 3, 2, 1}));
    live.StoreNam(h2, {}, *fDarkMetal);
    assert(!SortByToneMetric(rows, *source, false, live, &partial));
    assert((rows == std::vector<size_t>{1, 3, 2, 0}));
    // A replacement snapshot must never inherit measurements by index.
    assert(SortByToneMetric(rows, lib, true, live, &partial));
    assert((rows == std::vector<size_t>{1, 3, 2, 0}));

    ToneMapSnapshot irMap = *irSnap;
    irMap.sourceLibrary = source;
    rows = {5, 4};
    assert(!SortByToneMetric(rows, *source, true, live, &irMap));
    assert((rows == std::vector<size_t>{4, 5}));
  }

  // Single-point edge case.
  ToneMapSnapshot singleSnap;
  singleSnap.kind = FileKind::NAM;
  singleSnap.points.push_back(namSnap->points.front());
  std::vector<std::array<float, 2>> singleCoords;
  ProjectToneMap(singleSnap, 0, singleCoords);
  assert(singleCoords.size() == 1 && singleCoords[0][0] == 0.5f && singleCoords[0][1] == 0.5f);

  // 6. FindSimilarTonePoints: anchor exclusion, SHA-1 dedup, ranking, scope mask.
  ToneMapSnapshot simSnap;
  simSnap.kind = FileKind::NAM;
  auto pushPt = [&](const std::string& name, const std::string& hash, const NamToneFeatures& f) {
    ToneMapPoint pt;
    pt.kind = FileKind::NAM;
    pt.name = name;
    pt.pathKey = name;
    pt.hash = hash;
    pt.priority = detail::Fnv1a32(name);
    pt.nam = f;
    simSnap.points.push_back(pt);
  };
  pushPt("anchor_clean", std::string(40, 'a'), *fCleanBright);
  auto nearClean = *fCleanBright; nearClean.tiltDb -= 0.5;
  pushPt("close_clean_1", std::string(40, 'b'), nearClean);
  pushPt("close_clean_dup", std::string(40, 'b'), nearClean); // Same hash -> deduped
  pushPt("mid_crunch", std::string(40, 'c'), *fScooped);
  pushPt("far_metal", std::string(40, 'd'), *fDarkMetal);

  const auto simAll = FindSimilarTonePoints(simSnap, 0, {}, 10);
  assert(simAll.size() == 3); // Anchor excluded, duplicate hash excluded, min floor 3 keeps remaining 3.
  assert(simAll[0] == 1 || simAll[0] == 2); // Closest clean ranks #1 (one of the two identical-hash copies).
  assert(simAll[1] == 3);     // Crunch ranks #2.
  assert(simAll[2] == 4);     // Far metal ranks last.

  std::vector<uint8_t> mask{1, 0, 0, 1, 1};
  const auto simMasked = FindSimilarTonePoints(simSnap, 0, mask, 10);
  assert(simMasked.size() == 2 && simMasked[0] == 3 && simMasked[1] == 4);

  // 7. Spatial grid nearest hit testing.
  ToneMapSpatialGrid grid;
  grid.Build(coords, namSnap->points);
  auto toX = [](float nx) { return nx * 500.f; };
  auto toY = [](float ny) { return ny * 300.f; };
  const size_t hit0 = grid.FindNearest(coords, toX(coords[0][0]) + 2.f, toY(coords[0][1]) - 1.f,
                                       15.f, 0.f, 0.f, 500.f, 300.f, toX, toY, {});
  assert(hit0 == 0);
  std::vector<uint8_t> skip0{0, 1, 1, 1};
  const size_t hitMasked = grid.FindNearest(coords, toX(coords[0][0]), toY(coords[0][1]),
                                            10.f, 0.f, 0.f, 500.f, 300.f, toX, toY, skip0);
  assert(hitMasked != 0);

  // 8. ToneMapWorker async execution & cache persistence.
  const auto workerCache = tmDir / "worker-cache.json";
  ToneMapWorker worker;
  worker.Configure(
    workerCache,
    [&](const std::filesystem::path&) -> std::optional<NamToneFeatures> { return fCleanBright; },
    {});
  worker.Request(std::make_shared<Snapshot>(lib), FileKind::NAM, true);
  std::shared_ptr<const ToneMapSnapshot> asyncResult;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
  while (std::chrono::steady_clock::now() < deadline)
  {
    if (auto res = worker.TakeResult()) asyncResult = std::move(res);
    if (!worker.Running() && asyncResult && asyncResult->points.size() == 4) break;
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  assert(asyncResult && asyncResult->points.size() == 4);
  assert(std::filesystem::is_regular_file(workerCache));
  assert(ReadToneMapCache(workerCache).nam.size() == 3); // 3 unique hashes across 4 NAM entries.

  // 9. Compact curve round-trip + BuildCaptureProfile / BuildIrProfile + SharedToneCache.
  {
    assert(!fDarkMetal->responseCurve.empty());
    assert(HasToneValue(fDarkMetal->fundGainDb[0]) && HasToneValue(fDarkMetal->fundGainDb[2]));
    const auto builtNam = BuildCaptureProfile(*fDarkMetal);
    assert(builtNam && builtNam->response[0].size() >= 6 && builtNam->gainSweep.size() == 3);
    const auto builtChar = DeriveCharacter(*builtNam);
    assert(builtChar && builtChar->thdPercent[1] && *builtChar->thdPercent[1] > 40.);

    IRProfile stereoIr = makeIrProfile(-2., 0., +3., 0.12, true);
    stereoIr.decay = {{0.0, 0.0}, {0.06, -10.0}, {0.12, -25.0}, {0.24, -50.0}};
    const auto fStereo = ExtractIrToneFeatures(stereoIr);
    assert(fStereo && fStereo->stereo && !fStereo->responseL.empty() && !fStereo->responseR.empty() && fStereo->decayCurve.size() == 4);
    const auto builtIr = BuildIrProfile(*fStereo);
    assert(builtIr && builtIr->stereo && !builtIr->response[0].empty() && !builtIr->response[1].empty() && builtIr->decay.size() == 4);

    const auto curveCacheFile = tmDir / "curve-cache.json";
    ToneMapCache c3;
    const std::string hNam(40, '7'), hIr(40, '8');
    c3.nam[hNam] = *fDarkMetal;
    c3.ir[hIr] = *fStereo;
    assert(WriteToneMapCache(curveCacheFile, c3));
    const auto loaded3 = ReadToneMapCache(curveCacheFile);
    assert(loaded3.nam.count(hNam) && loaded3.nam.at(hNam).responseCurve.size() == fDarkMetal->responseCurve.size());
    assert(HasToneValue(loaded3.nam.at(hNam).fundGainDb[0]) && HasToneValue(loaded3.nam.at(hNam).fundGainDb[2]));
    assert(loaded3.ir.count(hIr) && loaded3.ir.at(hIr).stereo && loaded3.ir.at(hIr).decayCurve.size() == 4);

    const uint64_t g0 = SharedToneCache::Instance().Generation();
    SharedToneCache::Instance().StoreNam(hNam, "/tmp/test.nam", *fDarkMetal);
    assert(SharedToneCache::Instance().Generation() > g0);
    assert(SharedToneCache::Instance().LookupNam(hNam).has_value());
    assert(SharedToneCache::Instance().LookupNam("", "/tmp/test.nam").has_value());
  }

  std::filesystem::remove_all(tmDir);
  std::cout << "Tone map feature extraction, cache, projection, Find Similar, grid and worker passed\n";
}
