#pragma once
#include "A2Fixture.h"
#include "../NeuralAmpModelerCore/NAM/get_dsp.h"
#include "../NeuralAmpModelerCore/NAM/slimmable.h"
#include "../NeuralAmpModelerCore/NAM/standard/a2/model.h"
#include "../nam-a2-engine/adapters/nam-core/a2_engine_install.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <cmath>
#include <iostream>
#include <string_view>
#include <thread>
#include <typeinfo>
#include <vector>

inline void TestConcurrentA2Loads()
{
  const auto lite = fixture::model(3, 123);
  const auto full = fixture::model(8, 456);
  std::array<std::thread, 4> loaders;
  std::atomic<size_t> ready{0};
  nam_a2_engine::install();
  for (size_t i = 0; i < loaders.size(); ++i)
    loaders[i] = std::thread([&, i] {
      ++ready;
      while (ready.load() < loaders.size())
        std::this_thread::yield();
      auto model = nam::get_dsp(i % 2 == 0 ? lite : full);
      model->ResetAndPrewarm(48000., 37);
      NAM_SAMPLE input = .1, output = 0.;
      NAM_SAMPLE* inputs[] = {&input};
      NAM_SAMPLE* outputs[] = {&output};
      model->process(inputs, outputs, 1);
      assert(std::isfinite(output));
    });
  for (auto& loader : loaders)
    loader.join();
}

inline void TestA2LoadCopies()
{
  const auto packed = fixture::packed();
  nam::dspData snapshot;
  auto warm = nam::get_dsp(packed);
  allocations = 0;
  tracking = true;
  auto direct = nam::get_dsp(packed);
  tracking = false;
  const int directAllocations = allocations;
  allocations = 0;
  tracking = true;
  auto saved = nam::get_dsp(packed, snapshot);
  tracking = false;
  // Skip the extra copy of both child models unless the caller keeps it.
  assert(directAllocations < allocations);
  assert(snapshot.config == packed.at("config"));
  const auto& child = packed.at("config").at("submodels").at(0).at("model");
  auto model = nam::get_dsp(child, snapshot);
  assert(snapshot.weights == child.at("weights").get<std::vector<float>>());
}

inline void TestA2InheritedSampleRate()
{
  static int engineCreations = 0;
  nam::a2::set_factory([](nam::a2::SlimmingMode mode, const std::vector<float>& weights) {
    ++engineCreations;
    return nam_a2_engine::factory(mode, weights);
  });

  auto packed = fixture::packed();
  for (auto& entry : packed["config"]["submodels"])
    entry["model"].erase("sample_rate");
  engineCreations = 0;
  auto container = nam::get_dsp(packed);
  assert(container->GetExpectedSampleRate() == 48000. && engineCreations == 2);

  const auto& child = packed["config"]["submodels"][0]["model"];
  auto sequential = nlohmann::json{{"version", "0.7.0"}, {"architecture", "Sequential"},
                                  {"sample_rate", 48000.}, {"weights", nlohmann::json::array()},
                                  {"config", {{"models", nlohmann::json::array({child})}}}};
  engineCreations = 0;
  auto sequence = nam::get_dsp(sequential);
  assert(sequence->GetExpectedSampleRate() == 48000. && engineCreations == 1);

  packed["sample_rate"] = 44100.;
  packed["config"]["submodels"][1]["model"]["sample_rate"] = 44100.;
  engineCreations = 0;
  auto otherRate = nam::get_dsp(packed);
  assert(otherRate->GetExpectedSampleRate() == 44100. && engineCreations == 0);

  packed["config"]["submodels"][1]["model"]["sample_rate"] = 48000.;
  bool rejectedMismatch = false;
  try
  {
    nam::get_dsp(packed);
  }
  catch (const std::runtime_error& error)
  {
    rejectedMismatch = std::string_view(error.what()).find("submodel sample rate mismatch") != std::string_view::npos;
  }
  assert(rejectedMismatch);
}

inline void TestA2Engine()
{
  struct RestoreA2Engine
  {
    ~RestoreA2Engine() { nam_a2_engine::install(); }
  } restore;

  TestConcurrentA2Loads();
  TestA2LoadCopies();
  TestA2InheritedSampleRate();

  auto esrDb = [](const std::vector<NAM_SAMPLE>& expected, const std::vector<NAM_SAMPLE>& actual) {
    double err = 0., energy = 0.;
    for (size_t i = 0; i < expected.size(); ++i)
    {
      assert(std::isfinite(actual[i]));
      const double d = static_cast<double>(actual[i]) - static_cast<double>(expected[i]);
      const double e = static_cast<double>(expected[i]);
      err += d * d;
      energy += e * e;
    }
    return err == 0. ? -300. : 10. * std::log10(err / std::max(energy, 1e-30));
  };

  for (int channels : {3, 8})
  {
    const auto model = fixture::model(channels, 0xA2 + channels);
    const auto weights = model["weights"].get<std::vector<float>>();
    nam_a2_engine::uninstall();
    auto reference = nam::a2::create_a2_fast_config(model["config"], 48000.)->create(weights, 48000.);
    nam_a2_engine::install();
    auto engine = nam::a2::create_a2_fast_config(model["config"], 48000.)->create(weights, 48000.);
    assert(reference && engine);
    const auto& engineRef = *engine;
    const auto& referenceRef = *reference;
    assert(typeid(engineRef) != typeid(referenceRef));
    assert(engine->ConstantInputGivesConstantOutput());

    std::vector<NAM_SAMPLE> input(20000), expected(input.size()), actual(input.size());
    for (double rate : {44100., 48000., 96000.})
    {
      for (size_t i = 0; i < input.size(); ++i)
        input[i] = i < 15000 ? .25 * std::sin(6.283185307179586 * 220. * i / rate)
                              + .1 * std::sin(6.283185307179586 * 1230. * i / rate) : 0.;
      input[0] += .5;
      for (int block : {1, 3, 4, 7, 8, 15, 16, 31, 32, 33, 64, 65, 128, 512})
      {
        reference->ResetAndPrewarm(rate, block);
        engine->ResetAndPrewarm(rate, block);
        const NAM_SAMPLE dcIn = .15;
        NAM_SAMPLE dcRef = 0., dcActual = 0.;
        reference->prewarm(&dcIn, &dcRef);
        allocations = deletions = 0;
        tracking = true;
        engine->prewarm(&dcIn, &dcActual);
        for (size_t offset = 0; offset < input.size(); offset += block)
        {
          const int frames = std::min<size_t>(block, input.size() - offset);
          NAM_SAMPLE* in[] = {input.data() + offset};
          NAM_SAMPLE* a[] = {expected.data() + offset};
          NAM_SAMPLE* b[] = {actual.data() + offset};
          reference->process(in, a, frames);
          engine->process(in, b, frames);
        }
        tracking = false;
        assert(allocations == 0 && deletions == 0);
        assert(std::abs(dcActual - dcRef) < 1e-5);
        const double esr = esrDb(expected, actual);
        if (esr >= -100.)
          std::cerr << "A2 engine ESR=" << esr << " dB for ch=" << channels << " rate=" << rate << " block=" << block << '\n';
        assert(esr < -100.);
      }
    }

    // At every boundary the padded lanes must be overwritten before they can
    // enter the history. Exercise all tile sizes in one stream, including
    // transitions between the narrow and wide A2 Lite kernels.
    auto render = [&](std::vector<NAM_SAMPLE>& result, bool vary) {
      engine->ResetAndPrewarm(48000., 64);
      size_t block = vary ? 1 : 64;
      for (size_t offset = 0; offset < input.size();)
      {
        const auto frames = std::min(block, input.size() - offset);
        NAM_SAMPLE* in[] = {input.data() + offset};
        NAM_SAMPLE* out[] = {result.data() + offset};
        engine->process(in, out, static_cast<int>(frames));
        offset += frames;
        if (vary) block = block % 64 + 1;
      }
    };
    render(expected, false);
    render(actual, true);
    assert(actual == expected);
  }

  if (!StageSourceRoot().empty())
  {
    const auto capture = StageSourceRoot() / "tests/fixtures/gallery/riffsmith-clean.nam";
    if (std::filesystem::exists(capture))
    {
      for (double slim : {0., 1.})
      {
        nam_a2_engine::uninstall();
        auto core = nam::get_dsp(capture);
        nam_a2_engine::install();
        auto engine = nam::get_dsp(capture);
        auto* sCore = dynamic_cast<nam::SlimmableModel*>(core.get());
        auto* sEng = dynamic_cast<nam::SlimmableModel*>(engine.get());
        assert(sCore && sEng);
        sCore->SetSlimmableSize(slim);
        sEng->SetSlimmableSize(slim);
        core->ResetAndPrewarm(48000., 128);
        engine->ResetAndPrewarm(48000., 128);
        std::vector<NAM_SAMPLE> in(4800), outCore(4800), outEng(4800);
        for (size_t i = 0; i < in.size(); ++i)
          in[i] = .2 * std::sin(6.283185307179586 * 196. * i / 48000.);
        for (size_t offset = 0; offset < in.size(); offset += 128)
        {
          const int frames = std::min<size_t>(128, in.size() - offset);
          NAM_SAMPLE* pIn[] = {in.data() + offset};
          NAM_SAMPLE* pCore[] = {outCore.data() + offset};
          NAM_SAMPLE* pEng[] = {outEng.data() + offset};
          core->process(pIn, pCore, frames);
          engine->process(pIn, pEng, frames);
        }
        assert(esrDb(outCore, outEng) < -100.);
      }
    }
  }
  std::cout << "A2 engine parity, factory dispatch, prewarm and allocation-free processing passed\n";
}
