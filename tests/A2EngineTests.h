#pragma once
#include "A2Fixture.h"
#include "../NeuralAmpModelerCore/NAM/get_dsp.h"
#include "../NeuralAmpModelerCore/NAM/slimmable.h"
#include "../NeuralAmpModelerCore/NAM/standard/a2/model.h"
#include "../nam-a2-engine/adapters/nam-core/a2_engine_install.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <typeinfo>
#include <vector>

inline void TestA2Engine()
{
  struct RestoreA2Engine
  {
    ~RestoreA2Engine() { nam_a2_engine::install(); }
  } restore;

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
