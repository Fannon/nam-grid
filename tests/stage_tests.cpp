#include "StageTestHarness.h"
#include "../NeuralAmpModelerCore/NAM/activations.h"
#include "../nam-a2-engine/adapters/nam-core/a2_engine_install.h"
#include <mutex>
#include <cassert>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <new>
#include <sstream>
#include <string>
#include <vector>

#if defined(__APPLE__)
template class dsp::LanczosResampler<double, 1, 12>;
#endif

thread_local bool tracking = false;
thread_local int allocations = 0, deletions = 0;

void* operator new(size_t n)
{
  if (tracking)
    ++allocations;
  auto* p = std::malloc(n ? n : 1);
  if (!p)
    throw std::bad_alloc();
  return p;
}
void* operator new[](size_t n)
{ return ::operator new(n); }
void operator delete(void* p) noexcept
{
  if (tracking && p)
    ++deletions;
  std::free(p);
}
void operator delete[](void* p) noexcept
{ ::operator delete(p); }
void operator delete(void* p, size_t) noexcept
{ ::operator delete(p); }
void operator delete[](void* p, size_t) noexcept
{ ::operator delete(p); }

std::unique_ptr<NAMStage::Prepared> prepare(nlohmann::json j, double rate)
{
  static std::once_flag a2Once;
  std::call_once(a2Once, [] { nam_a2_engine::install(); });
  nam::dspData config;
  config.version = j.value("version", "0.7.0");
  config.architecture = j["architecture"];
  config.config = j["config"];
  config.weights = j["weights"].get<std::vector<float>>();
  config.expected_sample_rate = j.value("sample_rate", 48000.);
  auto p = std::make_unique<NAMStage::Prepared>();
  p->model = std::make_unique<ResamplingNAM>(nam::get_dsp(config), rate);
  p->Reset(rate, 512);
  return p;
}

namespace
{
std::filesystem::path gSourceRoot;

std::vector<StageCase> AllStageCases()
{
  std::vector<StageCase> all;
  const auto append = [&](std::vector<StageCase> chunk) {
    all.insert(all.end(), chunk.begin(), chunk.end());
  };
  append(StageCasesCore());
  append(StageCasesDynamics());
  append(StageCasesDrives());
  append(StageCasesEQ());
  append(StageCasesDelays());
  append(StageCasesReverbs());
  append(StageCasesModPitch());
  append(StageCasesClicksTrails());
  return all;
}

std::vector<std::string> SplitComma(const std::string& text)
{
  std::vector<std::string> out;
  std::stringstream ss(text);
  std::string item;
  while (std::getline(ss, item, ','))
  {
    if (!item.empty()) out.push_back(item);
  }
  return out;
}

void RunCase(const StageCase& entry)
{
  const auto start = std::chrono::steady_clock::now();
  std::cout << "[ RUN ] " << entry.name << std::endl;
  entry.fn();
  const auto elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  std::cout << "[ PASS ] " << entry.name << " (" << elapsed << " s)" << std::endl;
}

const StageCase* FindCase(const std::vector<StageCase>& cases, const std::string& name)
{
  for (const auto& entry : cases)
    if (name == entry.name) return &entry;
  return nullptr;
}
} // namespace

const std::filesystem::path& StageSourceRoot()
{ return gSourceRoot; }

int main(int argc, char** argv)
try
{
  if (argc < 2)
  {
    std::cerr << "Usage: nam-stage-tests <source-root> [--domain NAME] [--case A[,B,...]] [--list] [--list-domains]\n";
    return 2;
  }
  nam::activations::Activation::enable_fast_tanh();
  const auto cases = AllStageCases();
  const auto findAndRun = [&](const std::string& name) -> bool {
    if (const auto* c = FindCase(cases, name))
    {
      RunCase(*c);
      return true;
    }
    return false;
  };

  bool listCases = false;
  bool listDomains = false;
  std::string domainFilter;
  std::vector<std::string> caseFilters;
  std::vector<char*> positional;

  for (int i = 1; i < argc; ++i)
  {
    const std::string arg = argv[i];
    if (arg == "--list") listCases = true;
    else if (arg == "--list-domains") listDomains = true;
    else if (arg == "--domain" && i + 1 < argc) domainFilter = argv[++i];
    else if (arg == "--case" && i + 1 < argc)
    {
      auto parts = SplitComma(argv[++i]);
      caseFilters.insert(caseFilters.end(), parts.begin(), parts.end());
    }
    else if (arg == "--module-presets-only")
    {
      for (const char* n : {"named-user-preset", "smart-gate-user-preset", "module-preset-coverage",
                            "module-preset-shared-controls", "module-presets"})
        assert(findAndRun(n));
      return 0;
    }
    else if (arg == "--mix-law-only") { assert(findAndRun("mix-law")); return 0; }
    else if (arg == "--delay-time-change-only") { assert(findAndRun("delay-time-change")); return 0; }
    else if (arg == "--chorus-voices-only") { assert(findAndRun("chorus-voices")); return 0; }
    else if (arg == "--trails-only") { assert(findAndRun("trails")); return 0; }
    else if (arg == "--clicks-only") { assert(findAndRun("clicks")); return 0; }
    else if (!arg.empty() && arg[0] == '-')
    {
      std::cerr << "Unknown option: " << arg << '\n';
      return 2;
    }
    else
      positional.push_back(argv[i]);
  }

  if (!positional.empty())
    gSourceRoot = positional[0];

  if (listCases)
  {
    for (const auto& entry : cases)
      if (domainFilter.empty() || domainFilter == entry.domain)
        std::cout << entry.name << '\n';
    return 0;
  }
  if (listDomains)
  {
    for (const char* d : {"core", "dynamics", "drives", "eq", "delays", "reverbs", "mod-pitch", "clicks-trails"})
      std::cout << d << '\n';
    return 0;
  }
  if (!caseFilters.empty())
  {
    for (const auto& name : caseFilters)
    {
      if (!findAndRun(name))
      {
        std::cerr << "Unknown stage case: " << name << " (use --list to discover names)\n";
        return 2;
      }
    }
    return 0;
  }
  if (!domainFilter.empty())
  {
    int ran = 0;
    for (const auto& entry : cases)
      if (entry.runInDomain && domainFilter == entry.domain)
      {
        RunCase(entry);
        ++ran;
      }
    if (ran == 0)
    {
      std::cerr << "Unknown domain: " << domainFilter << " (use --list-domains to discover names)\n";
      return 2;
    }
    return 0;
  }

  for (const auto& entry : cases)
    if (entry.runInDomain)
      RunCase(entry);

  if (positional.size() > 1)
    RunRealCaptureSuite(static_cast<int>(positional.size() - 1), positional.data() + 1);
  return 0;
}
catch (const std::exception& e)
{
  std::cerr << e.what() << '\n';
  return 1;
}
