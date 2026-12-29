#include "StageTestHarness.h"
#include "A2EngineTests.h"
#include "GridDCBlocker.h"
#include "../AudioDSPTools/dsp/RecursiveLinearFilter.h"
#include "../NeuralAmpModelerCore/NAM/activations.h"
#if defined(__APPLE__) && defined(__aarch64__) && defined(EIGEN_VECTORIZE_NEON)
#include "../NeuralAmpModelerCore/NAM/direct_product.h"
#endif
#include "GridTests.h"
#include "AudioControlCacheTests.h"
#include "RigTransitionTests.h"
#include "SlotFeaturesTests.h"
#include "IRControlsTests.h"
#include "TunerTempoUtilityTests.h"
#include "ModulationMatrixTests.h"
#include "SignalMonitorTests.h"
#include "ModulePresetTests.h"
#include "VisualizationTests.h"
#include "MeteringTests.h"
#include "SmoothControlsTests.h"
#include "DSPSafetyTests.h"
#include "DSPInvariantsTests.h"
#include "NeonParityTests.h"
#include <array>
#include <atomic>
#include <cassert>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <thread>

namespace
{
class StubSampleRateDSP final : public nam::DSP
{
public:
  explicit StubSampleRateDSP(double expectedSampleRate) : nam::DSP(1, 1, expectedSampleRate) {}
  void process(NAM_SAMPLE** input, NAM_SAMPLE** output, const int num_frames) override
  {
    for (int i = 0; i < num_frames; ++i)
      output[0][i] = input[0][i];
  }
};

void TestStageAdoptionAndSampleRate()
{
  // Item 6: Adopt() must set mFirst = true so a replaced module's input/output gains do not bleed.
  {
    const nlohmann::json unity{{"architecture", "Linear"},
                               {"config", {{"receptive_field", 1}, {"bias", false}}},
                               {"weights", {1.}},
                               {"sample_rate", 48000.}};
    const nlohmann::json avg8{{"architecture", "Linear"},
                              {"config", {{"receptive_field", 8}, {"bias", false}}},
                              {"weights", {0.125, 0.125, 0.125, 0.125, 0.125, 0.125, 0.125, 0.125}},
                              {"sample_rate", 48000.}};
    NAMStage stage;
    stage.Publish(prepare(unity, 48000.));
    stage.ResetStopped(48000., 512);
    std::array<double, 64> block{};
    for (int b = 0; b < 4; ++b)
    {
      block.fill(0.01);
      stage.Process(block.data(), 64, true, 20., 20.);
    }
    stage.Publish(prepare(avg8, 48000.));
    for (int b = 0; b < 4; ++b)
    {
      block.fill(0.1);
      stage.Process(block.data(), 64, true, 20., 20.);
    }
    block.fill(0.1);
    stage.Process(block.data(), 8, true, 0., 0.);
    block.fill(0.1);
    stage.Process(block.data(), 8, true, 0., 0.);
    const double step = 1. / (48000. * .005);
    const double expected0 = 0.1 * (5.5 * step) * step;
    assert(std::abs(block[0] - expected0) < 1e-12);
  }
  // Item 9: GetNAMSampleRate must fall back to 48000.0 for NaN, +/-Inf, 0, and negative values.
  for (double badRate : {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
                         -std::numeric_limits<double>::infinity(), 0., -44100.})
  {
    std::unique_ptr<nam::DSP> stub = std::make_unique<StubSampleRateDSP>(badRate);
    assert(GetNAMSampleRate(stub) == 48000.);
    ResamplingNAM resampled(std::make_unique<StubSampleRateDSP>(badRate), 44100.);
    assert(resampled.GetEncapsulatedSampleRate() == 48000.);
    std::array<NAM_SAMPLE, 64> in{}, out{};
    in.fill(0.25);
    NAM_SAMPLE* inPtr = in.data();
    NAM_SAMPLE* outPtr = out.data();
    resampled.process(&inPtr, &outPtr, 64);
    for (double sample : out)
      assert(std::isfinite(sample));
  }
  std::cout << "Stage adoption mFirst and NAM sample-rate fallback passed\n";
}

void TestLinearPrewarm()
{
  constexpr int length = 4096, block = 64;
  std::vector<float> taps(length, 0.f);
  taps.front() = .5f;
  taps.back() = .25f;
  for (const auto implementation : {nam::LinearImplementation::Direct, nam::LinearImplementation::FFT})
  {
    nam::Linear model(1, 1, length, false, taps, 48000., implementation);
    model.ResetAndPrewarm(48000., block);
    std::array<NAM_SAMPLE, block> input{}, output{};
    NAM_SAMPLE* in[] = {input.data()};
    NAM_SAMPLE* out[] = {output.data()};
    input.fill(.5);
    for (int i = 0; i <= length / block; ++i)
      model.process(in, out, block);
    assert(std::abs(output.back() - .375) < 1.e-6);

    allocations = deletions = 0;
    tracking = true;
    Eigen::internal::set_is_malloc_allowed(false);
    model.prewarm();
    input.fill(0.);
    for (int i = 0; i <= length / block; ++i)
    {
      model.process(in, out, block);
      for (const auto sample : output) assert(sample == 0.);
    }
    Eigen::internal::set_is_malloc_allowed(true);
    tracking = false;
    assert(allocations == 0 && deletions == 0);
    assert(model.GetPrewarmSamples() == length);
  }
}

void TestPR4HotPathAndPrewarm()
{
  {
    const auto dir = std::filesystem::current_path() / "pr4-stage-fixtures";
    std::filesystem::create_directories(dir);
    const auto irFile = dir / "impulse-stereo.wav";
    std::vector<uint32_t> samples(2 * 64, 0);
    samples[0] = 16384;
    samples[1] = 16384;
    samples[2 * 20] = 8192;
    samples[2 * 20 + 1] = 8192;
    wav_fixture::Write(irFile, 16, false, samples, 256, 256, false, 2);

    SlotConfig irConfig;
    irConfig.effect = SlotEffect::CabinetIR;
    irConfig.path = irFile.string();
    const uint64_t beforePrepare = AdaptiveIR::ConstructionCount();
    auto prepared = PrepareSlot(irConfig, 48000., 512);
    NAMStage stage;
    stage.Publish(std::move(prepared.dsp));
    stage.ResetStopped(48000., 512);
    assert(AdaptiveIR::ConstructionCount() - beforePrepare == 2);

    std::array<double, 16> l{}, r{};
    l[0] = 1.;
    r[0] = 1.;
    EQControls eq;
    eq.irLevel = 0.;
    stage.Process(l.data(), 16, true, 0., 0., {}, eq, {}, r.data());
    assert(std::abs(l[0]) > 0.1 && std::abs(r[0]) > 0.1);

    const uint64_t beforeDirtyReset = AdaptiveIR::ConstructionCount();
    stage.ResetStopped(48000., 512);
    assert(AdaptiveIR::ConstructionCount() - beforeDirtyReset == 2);
    l.fill(0.);
    r.fill(0.);
    stage.Process(l.data(), 16, true, 0., 0., {}, eq, {}, r.data());
    for (int i = 0; i < 16; ++i)
      assert(l[i] == 0. && r[i] == 0.);

    const uint64_t beforeRateChange = AdaptiveIR::ConstructionCount();
    stage.ResetStopped(96000., 256);
    assert(AdaptiveIR::ConstructionCount() - beforeRateChange == 2);
    const uint64_t beforeCleanReset = AdaptiveIR::ConstructionCount();
    stage.ResetStopped(96000., 256);
    assert(AdaptiveIR::ConstructionCount() == beforeCleanReset);
    std::filesystem::remove_all(dir);
  }

  {
    constexpr double rate = 48000.;
    constexpr int block = 512;
    const auto dir = std::filesystem::current_path() / "nam-startup-fixture";
    std::filesystem::create_directories(dir);
    const auto modelFile = dir / "slow-lstm.nam";
    const nlohmann::json model{
      {"version", "0.7.0"}, {"architecture", "LSTM"}, {"sample_rate", rate},
      {"config", {{"num_layers", 1}, {"input_size", 1}, {"hidden_size", 1}}},
      {"weights", {0., 0., 0., 0., .2, 0., 0., 0., 0., 10., 0., 2., 0., 1., 1., 0.}}};
    std::ofstream(modelFile) << model.dump();

    auto reference = nam::get_dsp(modelFile);
    reference->ResetAndPrewarm(rate, 2048);
    reference->ResetAndPrewarm(rate, block);
    reference->ResetAndPrewarm(rate, block);

    SlotConfig config;
    config.path = modelFile.string();
    auto prepared = PrepareSlot(config, rate, block);
    auto* processor = prepared.dsp->model.get();
    NAMStage stage;
    stage.Publish(std::move(prepared.dsp));
    stage.ResetStopped(rate, block);

    std::array<NAM_SAMPLE, block> input{}, expected{}, actual{};
    input.fill(.2);
    auto* in = input.data();
    auto* out = expected.data();
    reference->process(&in, &out, block);
    out = actual.data();
    processor->process(&in, &out, block);
    assert(actual == expected);
    std::filesystem::remove_all(dir);
  }

  {
    ResamplingNAM linear(std::make_unique<nam::Linear>(1, 1, 2, false, std::vector<float>{.5f, .5f}, 48000.), 48000., true);
    linear.Reset(48000., 512);
    allocations = deletions = 0;
    tracking = true;
    linear.Reset(48000., 512);
    tracking = false;
    assert(allocations == 0 && deletions == 0);

    NAM_SAMPLE input[]{.5, .5}, output[]{0., 0.};
    auto* in = input;
    auto* out = output;
    linear.process(&in, &out, 2);
    assert(output[0] == .25 && output[1] == .5);
    linear.Reset(48000., 512);
    linear.process(&in, &out, 2);
    assert(output[0] == .25 && output[1] == .5);
  }

  {
    const nlohmann::json unity{{"architecture", "Linear"},
                               {"config", {{"receptive_field", 1}, {"bias", false}}},
                               {"weights", {1.}},
                               {"sample_rate", 48000.}};
    {
      NAMStage::Prepared emptyNam;
      emptyNam.effect = SlotEffect::NAM;
      assert(emptyNam.IsLoaded() == emptyNam.Info().loaded && !emptyNam.IsLoaded());

      NAMStage::Prepared emptyIr;
      emptyIr.effect = SlotEffect::CabinetIR;
      assert(emptyIr.IsLoaded() == emptyIr.Info().loaded && !emptyIr.IsLoaded());

      NAMStage::Prepared loadedIr;
      loadedIr.effect = SlotEffect::CabinetIR;
      loadedIr.ir = std::make_unique<AdaptiveIR>(AdaptiveIR::IRData{{1.f}, 48000.}, 48000., 64);
      assert(loadedIr.IsLoaded() == loadedIr.Info().loaded && loadedIr.IsLoaded());

      NAMStage::Prepared boost;
      boost.effect = SlotEffect::Boost;
      assert(boost.IsLoaded() == boost.Info().loaded && boost.IsLoaded());

      auto loadedNam = prepare(unity, 48000.);
      assert(loadedNam->IsLoaded() == loadedNam->Info().loaded && loadedNam->IsLoaded());
    }

    NAMStage emptyStage;
    emptyStage.ResetStopped(48000., 64);
    std::array<double, 64> emptyBuf{};
    emptyBuf.fill(0.25);
    allocations = deletions = 0;
    tracking = true;
    emptyStage.Process(emptyBuf.data(), 64, true, 12., -12.);
    tracking = false;
    assert(allocations == 0 && deletions == 0);
    for (double s : emptyBuf)
      assert(s == 0.25);

    auto p = std::make_unique<NAMStage::Prepared>();
    p->effect = SlotEffect::NAM;
    p->model = std::make_unique<ResamplingNAM>(std::make_unique<nam::DSP>(1, 1, 48000.), 48000.);
    NAMStage stage;
    stage.Publish(std::move(p));
    stage.ResetStopped(48000., 64);
    SlotEQ eqRef, cutsRef;
    eqRef.Reset(48000.);
    eqRef.Process(nullptr, 0, false, {});
    cutsRef.Reset(48000.);
    cutsRef.Process(nullptr, 0, true, {});
    double refIn = 1., refOut = 1.;
    for (const double db : {0., 6., -6., 0.})
    {
      std::array<double, 64> block{}, refWet{};
      block.fill(0.5);
      allocations = deletions = 0;
      tracking = true;
      stage.Process(block.data(), 64, true, db, db);
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      const double inTarget = std::pow(10., db * .05);
      const double outTarget = std::pow(10., db * .05);
      const double inDelta = (inTarget - refIn) / 64.;
      const double outDelta = (outTarget - refOut) / 64.;
      for (int i = 0; i < 64; ++i)
      {
        refIn += inDelta;
        refWet[i] = 0.5 * refIn;
      }
      eqRef.Process(refWet.data(), 64, false, {});
      cutsRef.Process(refWet.data(), 64, true, {});
      for (int i = 0; i < 64; ++i)
      {
        refOut += outDelta;
        const double expected = refWet[i] * refOut;
        assert(block[i] == expected);
      }
    }
  }

  for (double rate : {44100., 48000., 96000., 192000.})
  {
    GridDCBlocker blocker;
    allocations = deletions = 0;
    tracking = true;
    blocker.Prepare(rate, 2, 512);
    tracking = false;
    assert(allocations == 0 && deletions == 0);

    recursive_linear_filter::HighPass refFresh;
    refFresh.SetParams(recursive_linear_filter::HighPassParams(rate, 5.));
    std::array<double, 512> candL{}, candR{}, refInL{}, refInR{};
    const std::array<int, 6> blocks{1, 3, 31, 64, 127, 512};
    for (int b = 0; b < 18; ++b)
    {
      const int n = blocks[b % blocks.size()];
      for (int i = 0; i < n; ++i)
      {
        const double vL = 0.4 + 0.3 * std::sin((b * 512 + i) * 0.05);
        const double vR = -0.25 + 0.2 * std::cos((b * 512 + i) * 0.03);
        candL[i] = refInL[i] = vL;
        candR[i] = refInR[i] = vR;
      }
      if (b == 7)
        candL[0] = refInL[0] = std::numeric_limits<double>::quiet_NaN();
      double* candPtrs[]{candL.data(), candR.data()};
      double* refInPtrs[]{refInL.data(), refInR.data()};
      double** refOut = refFresh.Process(refInPtrs, 2, static_cast<size_t>(n));
      allocations = deletions = 0;
      tracking = true;
      double** candOut = blocker.Process(candPtrs, 2, static_cast<size_t>(n));
      tracking = false;
      assert(allocations == 0 && deletions == 0);
      for (int i = 0; i < n; ++i)
      {
        assert(candOut[0][i] == refOut[0][i]);
        assert(candOut[1][i] == refOut[1][i]);
      }
    }
  }
  std::cout << "PR4 hot path, NAM startup parity, AdaptiveIR reuse, and GridDCBlocker bit identity passed\n";
}

void TestIRLengthDetection()
{
  const auto dir = std::filesystem::current_path() / "ir-length-fixtures";
  std::filesystem::create_directories(dir);
  const auto padded = dir / "padded.wav";
  const auto room = dir / "stereo-room.wav";
  const auto frames = AdaptiveIR::cabinetSamples + 2048;
  std::vector<uint32_t> taps(frames * 2);
  taps[0] = taps[1] = 16384;
  taps.back() = 1; // Below the threshold. Neither zero padding nor low residual noise selects Long IR.
  wav_fixture::Write(padded, 16, false, taps, -1, -1, false, 2);
  taps.back() = 4096; // Only the right channel extends beyond the Cabinet limit.
  wav_fixture::Write(room, 16, false, taps, -1, -1, false, 2);

  SlotConfig config;
  config.effect = SlotEffect::CabinetIR;
  config.path = padded.string();
  const auto cabinet = PrepareSlot(config, 48000., 128, IRLengthChoice::Detect);
  assert(cabinet.config.values[17 + uIRLength] == 0. && cabinet.dsp->ir->Length() == AdaptiveIR::cabinetSamples);
  config.pathB = room.string();
  const auto detected = PrepareSlot(config, 48000., 128, IRLengthChoice::Detect);
  assert(detected.config.values[17 + uIRLength] == 1. && detected.dsp->ir->Length() == frames);
  assert(detected.dsp->right->irB->Length() == frames && detected.irPreview.seconds == frames / 48000.);
  const auto saved = PrepareSlot(config, 48000., 128);
  assert(saved.config.values[17 + uIRLength] == 0. && saved.dsp->right->irB->Length() == AdaptiveIR::cabinetSamples);
  std::filesystem::remove(padded);
  std::filesystem::remove(room);
  std::filesystem::remove(dir);
}

void TestPreparedFootprintAndAllocation()
{
  static_assert(sizeof(NAMStage::Prepared) < 16384);
  static_assert(sizeof(NAMStage::ChannelDSP) < 4096);
  std::cout << "NAMStage::Prepared size=" << sizeof(NAMStage::Prepared)
            << " RightChannel size=" << sizeof(NAMStage::RightChannel)
            << " ChannelDSP size=" << sizeof(NAMStage::ChannelDSP) << '\n';
  assert(sizeof(NAMStage::Prepared) < 16384);
  assert(sizeof(NAMStage::ChannelDSP) < 4096);

  {
    auto p = prepare(fixture::model(3, 123), 48000.);
    assert(p->right && p->right->dsp == nullptr);
    NAMStage stage;
    stage.Publish(std::move(p));
    stage.ResetStopped(48000., 128);
    std::array<double, 128> l{}, r{};
    l.fill(.1); r.fill(-.1);
    allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
    stage.Process(l.data(), 128, true, 0., 0., {}, {}, {}, r.data());
    Eigen::internal::set_is_malloc_allowed(true); tracking = false;
    assert(allocations == 0 && deletions == 0);
  }
  for (bool stereoIR : {false, true})
  {
    auto p = std::make_unique<NAMStage::Prepared>();
    p->effect = SlotEffect::CabinetIR;
    dsp::ImpulseResponse::IRData irData;
    irData.mRawAudio = {1.f, -.25f, .125f};
    irData.mRawAudioSampleRate = 48000.;
    p->ir = std::make_unique<AdaptiveIR>(irData, 48000., 128);
    if (stereoIR)
      p->rightIRData = std::make_unique<AdaptiveIR::IRData>(AdaptiveIR::IRData{{.5f, -.1f}, 48000.});
    p->Reset(48000., 128);
    assert(p->right && p->right->dsp == nullptr && p->right->ir != nullptr);
    NAMStage stage;
    stage.Publish(std::move(p));
    stage.ResetStopped(48000., 128);
    std::array<double, 128> l{}, r{};
    l[0] = 1.; r[0] = .5;
    allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
    stage.Process(l.data(), 128, true, 0., 0., {}, {}, {}, stereoIR ? r.data() : nullptr);
    Eigen::internal::set_is_malloc_allowed(true); tracking = false;
    assert(allocations == 0 && deletions == 0);
  }
  const auto checkSlot = [](SlotEffect effect, std::initializer_list<double> rates) {
    for (double rate : rates)
    {
      SlotConfig cfg; cfg.effect = effect;
      auto prep = PrepareSlot(cfg, rate, 128);
      NAMStage stage;
      stage.Publish(std::move(prep.dsp));
      stage.ResetStopped(rate, 128);
      UtilityControls uc;
      uc.tube = {12., 20., 100., 0.};
      uc.tape = {6., 3., 100., 0.};
      uc.colour = {6., 0., 100.};
      uc.extra.lofiDrive = 12.;
      std::array<double, 128> l{}, r{};
      for (int i = 0; i < 128; ++i) { l[i] = .2 * std::sin(i * .07); r[i] = .15 * std::cos(i * .05); }
      allocations = deletions = 0; tracking = true; Eigen::internal::set_is_malloc_allowed(false);
      stage.Process(l.data(), 128, true, 0., 0., {}, {}, uc, r.data());
      stage.Process(l.data(), 128, true, 0., 0., {}, {}, uc, nullptr);
      Eigen::internal::set_is_malloc_allowed(true); tracking = false;
      assert(allocations == 0 && deletions == 0);
    }
  };
  checkSlot(SlotEffect::TubeBoost, {44100., 96000., 192000.});
  checkSlot(SlotEffect::Tape, {44100., 96000.});
  checkSlot(SlotEffect::ConsoleColour, {44100., 96000.});
  checkSlot(SlotEffect::LoFiTape, {48000.});
  checkSlot(SlotEffect::DigitalDelay, {48000.});
  for (int id = 0; id <= static_cast<int>(SlotEffect::Last); ++id)
  {
    const auto effect = static_cast<SlotEffect>(id);
    if (!IsValidSlotEffect(effect) || effect == SlotEffect::NAM || effect == SlotEffect::CabinetIR)
      continue;
    checkSlot(effect, {48000.});
  }
}

#if defined(__APPLE__) && defined(__aarch64__) && defined(EIGEN_VECTORIZE_NEON)
void TestDirectNAMProducts()
{
  // Compare with the pinned Eigen expressions, including a nonzero accumulator
  // for later convolution taps. Partial panels must keep Eigen's reduction order.
  for (int channels : {8, 16})
  {
    const Eigen::MatrixXf weights = Eigen::MatrixXf::Random(channels, channels);
    const Eigen::MatrixXf input = Eigen::MatrixXf::Random(channels, 128);
    const Eigen::MatrixXf initial = Eigen::MatrixXf::Random(channels, 128);
    for (int frames : {1, 4, 8, 12, 16, 32, 37, 64, 128})
    {
      Eigen::MatrixXf sum = initial, product = initial;
      Eigen::internal::set_is_malloc_allowed(false);
      const bool added = nam::detail::try_direct_product<true>(weights, input, sum, frames);
      const bool assigned = nam::detail::try_direct_product<false>(weights, input, product, frames);
      Eigen::internal::set_is_malloc_allowed(true);
      assert(added == assigned && added == (frames % 8 == 0));
      Eigen::MatrixXf expected = initial;
      if (added) expected.leftCols(frames).noalias() += weights * input.leftCols(frames);
      assert(sum == expected);
      if (assigned) expected.leftCols(frames).noalias() = weights * input.leftCols(frames);
      assert(product == expected);
    }
    // A gated layer may pass a topRows view whose stride exceeds its width.
    Eigen::MatrixXf padded = Eigen::MatrixXf::Random(2 * channels, 128);
    auto output = initial;
    assert(!nam::detail::try_direct_product<false>(weights, padded.topRows(channels), output, 128));
    assert(output == initial);
    const Eigen::MatrixXf mono = weights.leftCols(1);
    assert(nam::detail::try_direct_product<false>(mono, padded.topRows(1), output, 128));
    assert(output == (mono * padded.topRows(1)).eval());
  }
}
#endif

void TestStageCoreNAMAndExchange()
{
#if defined(__APPLE__) && defined(__aarch64__) && defined(EIGEN_VECTORIZE_NEON)
  TestDirectNAMProducts();
#endif
  nam::activations::ActivationPReLU prelu(std::vector<float>{.01f, .05f});
  Eigen::MatrixXf activationInput(2, 3);
  activationInput.setConstant(-1.f);
  allocations = deletions = 0;
  tracking = true;
  prelu.apply(activationInput);
  tracking = false;
  assert(allocations == 0 && deletions == 0);
  assert(std::abs(activationInput(0, 0) + .01f) < 1e-6 && std::abs(activationInput(1, 0) + .05f) < 1e-6);

  if (!StageSourceRoot().empty())
  {
    const auto lstmPath = StageSourceRoot() / "NeuralAmpModelerCore/example_models/lstm.nam";
    if (std::filesystem::exists(lstmPath))
    {
      std::ifstream lstmFile(lstmPath);
      auto lstmJson = nlohmann::json::parse(lstmFile);
      NAMStage lstm;
      lstm.Publish(prepare(lstmJson, 48000.));
      lstm.ResetStopped(48000., 512);
      std::array<double, 512> lstmInput{};
      allocations = deletions = 0;
      tracking = true;
      Eigen::internal::set_is_malloc_allowed(false);
      lstm.Process(lstmInput.data(), 512, true, 0, 0);
      Eigen::internal::set_is_malloc_allowed(true);
      tracking = false;
      assert(allocations == 0 && deletions == 0);
    }
  }

  const nlohmann::json linear{{"architecture", "Linear"},
                              {"config", {{"receptive_field", 1}, {"bias", true}}},
                              {"weights", {2., .1}},
                              {"sample_rate", 48000.}};
  auto second = linear;
  second["weights"] = {3., .4};
  NAMStage drive, amp;
  drive.Publish(prepare(linear, 48000.));
  amp.Publish(prepare(second, 48000.));
  drive.ResetStopped(48000., 512);
  amp.ResetStopped(48000., 512);
  std::array<double, 512> data{};
  data.fill(.05);
  drive.Process(data.data(), 512, true, 0, 0);
  amp.Process(data.data(), 512, true, 0, 0);
  assert(std::abs(data[500] - 1.) < 1e-6);
  for (int b = 0; b < 5; ++b)
  {
    data.fill(.05);
    drive.Process(data.data(), 512, false, 0, 0);
  }
  assert(std::abs(data[500] - .05) < 1e-9);
  for (int b = 0; b < 5; ++b)
  {
    data.fill(.05);
    drive.Process(data.data(), 512, true, 6.020599913, -6.020599913);
  }
  assert(std::abs(data[500] - .15) < 1e-6);

  auto a2 = fixture::model(3, 123), other = fixture::model(8, 456);
  for (double rate : {48000., 44100., 96000.})
  {
    NAMStage one, two;
    one.Publish(prepare(a2, rate));
    two.Publish(prepare(other, rate));
    one.ResetStopped(rate, 512);
    two.ResetStopped(rate, 512);
    auto ref1 = prepare(a2, rate), ref2 = prepare(other, rate);
    std::array<double, 512> expected{}, intermediate{}, output{};
    for (int b = 0; b < 12; ++b)
    {
      int n = std::array<int, 6>{512, 1, 127, 64, 256, 3}[b % 6];
      for (int i = 0; i < n; ++i)
        data[i] = expected[i] = .1 * std::sin((b * 512 + i) * .03);
      double* in = expected.data();
      double* mid = intermediate.data();
      double* out = output.data();
      ref1->model->process(&in, &mid, n);
      ref2->model->process(&mid, &out, n);
      allocations = deletions = 0;
      tracking = true;
      Eigen::internal::set_is_malloc_allowed(false);
      one.Process(data.data(), n, true, 0, 0);
      two.Process(data.data(), n, true, 0, 0);
      Eigen::internal::set_is_malloc_allowed(true);
      tracking = false;
      if (allocations || deletions)
        std::cerr << "rate=" << rate << " block=" << b << " n=" << n << " new/delete=" << allocations << "/"
                  << deletions << '\n';
      assert(allocations == 0 && deletions == 0);
      for (int i = 0; i < n; ++i)
        assert(std::isfinite(data[i]) && std::abs(data[i] - output[i]) < 1e-6);
    }
    std::cout << "A2 series/reference, variable blocks, no new/delete or Eigen allocation at " << rate << " Hz\n";
    NAMStage bypass;
    bypass.Publish(prepare(a2, rate));
    bypass.ResetStopped(rate, 512);
    data.fill(0.);
    data[0] = 1.;
    bypass.Process(data.data(), 512, false, 0, 0);
    for (int i = 0; i < 512; ++i)
      assert(data[i] == (i == bypass.Latency() ? 1. : 0.));
    bypass.ResetStopped(rate, 1);
    data[0] = .05;
    bypass.Process(data.data(), 1, true, 0, 0);
    assert(std::isfinite(data[0]));
  }

  struct Item
  {
    int id;
    static void check() { assert(!tracking); }
    ~Item() { check(); }
  };
  RealtimeExchange<Item> exchange;
  std::atomic<bool> done{false};
  std::thread audio([&] {
    tracking = true;
    while (!done.load())
      exchange.Adopt();
    tracking = false;
  });
  for (int i = 0; i < 10000; ++i)
    exchange.Publish(std::make_unique<Item>(Item{i}));
  done = true;
  audio.join();
  exchange.Collect();
  std::cout << "10,000 publication/reclamation operations passed\n";
}
} // namespace

void RunRealCaptureSuite(int count, char** paths)
{
  TestRealGrid(count, paths);
  TestRealCaptureQuality(paths[0]);
}

std::vector<StageCase> StageCasesCore()
{
  return {
    {"a2-engine", "core", TestA2Engine},
    {"stage-core-nam", "core", TestStageCoreNAMAndExchange},
    {"metering-transparency", "core", TestMeteringTransparency},
    {"settled-smoothing", "core", TestSettledSmoothing},
    {"fixed-grid", "core", TestFixedGrid},
    {"audio-control-cache", "core", TestAudioControlCache},
    {"rig-transition", "core", TestRigTransition},
    {"stage-adoption-and-rate", "core", TestStageAdoptionAndSampleRate},
    {"linear-prewarm", "core", TestLinearPrewarm},
    {"pr4-hotpath-prewarm", "core", TestPR4HotPathAndPrewarm},
    {"slot-features", "core", TestSlotFeatures},
    {"ir-controls", "core", TestIRControls},
    {"ir-length-detection", "core", TestIRLengthDetection},
    {"tuner-tempo-utility", "core", TestTunerTempoUtility},
    {"modulation-matrix", "core", TestModulationMatrix},
    {"signal-monitor", "core", TestSignalMonitor},
    {"module-preset-coverage", "core", TestModulePresetCoverage},
    {"module-preset-shared-controls", "core", TestModulePresetSharedControls},
    {"smart-gate-user-preset", "core", TestSmartGateUserPreset},
    {"noise-print-user-preset", "core", TestSmartGateUserPreset, false},
    {"factory-vibe-vibrato", "core", TestFactoryVibeVibrato},
    {"named-user-preset", "core", TestNamedUserPreset},
    {"visualization-interactions", "core", TestVisualizationInteractions},
    {"measured-visualizations", "core", TestMeasuredVisualizations},
    {"dsp-safety", "core", TestDSPSafety},
    {"neon-parity", "core", TestNeonParity},
    {"prepared-footprint", "core", TestPreparedFootprintAndAllocation},
    {"denormal-regression", "core", dsp_invariants::TestDenormalTimingRegression},
  };
}
