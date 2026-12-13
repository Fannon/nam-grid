#pragma once
#include <filesystem>
#include <memory>
#include <string>
#include <thread>
#include <vector>
#include "A2Fixture.h"
#include "EffectPreview.h"
#include "FixedNAMGrid.h"
#include "GridPerformance.h"
#include "NAMStage.h"
#include "../NeuralAmpModelerCore/NAM/get_dsp.h"

#if defined(__APPLE__)
// The macOS Lanczos tables use explicit Mach-O BSS storage. Give the
// multi-file test host one definition instead of one per stage domain.
extern template class dsp::LanczosResampler<double, 1, 12>;
#endif

extern thread_local bool tracking;
extern thread_local int allocations, deletions;

std::unique_ptr<NAMStage::Prepared> prepare(nlohmann::json j, double rate);
const std::filesystem::path& StageSourceRoot();

struct StageCase
{
  const char* name;
  const char* domain;
  void (*fn)();
  bool runInDomain = true; // False for backwards-compatible alias names.
};

std::vector<StageCase> StageCasesCore();
std::vector<StageCase> StageCasesDynamics();
std::vector<StageCase> StageCasesDrives();
std::vector<StageCase> StageCasesEQ();
std::vector<StageCase> StageCasesDelays();
std::vector<StageCase> StageCasesReverbs();
std::vector<StageCase> StageCasesModPitch();
std::vector<StageCase> StageCasesClicksTrails();

void RunRealCaptureSuite(int count, char** paths);
