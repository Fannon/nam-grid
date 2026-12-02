#pragma once
#include "ClapTestHost.h"
#include "../NeuralAmpModeler/SlotDynamics.h"
#include <array>
#include <cassert>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <vector>
#if defined(__SSE__) || defined(_M_AMD64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
#include <immintrin.h>
#endif

namespace float32_denormal_probe
{
inline uint64_t EnableHostDenormals() noexcept
{
#if defined(__SSE__) || defined(_M_AMD64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
  const unsigned int mxcsr = _mm_getcsr() & ~0x8040u;
  _mm_setcsr(mxcsr);
  return static_cast<uint64_t>(mxcsr);
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
  unsigned long long fpcr = 0;
  __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
  fpcr &= ~(1ull << 24);
  __asm__ volatile("msr fpcr, %0" : : "r"(fpcr));
  return static_cast<uint64_t>(fpcr);
#else
  return 0;
#endif
}

inline uint64_t ReadHostDenormalMode() noexcept
{
#if defined(__SSE__) || defined(_M_AMD64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 1)
  return static_cast<uint64_t>(_mm_getcsr() & 0x8040u);
#elif defined(__aarch64__) && (defined(__GNUC__) || defined(__clang__))
  unsigned long long fpcr = 0;
  __asm__ volatile("mrs %0, fpcr" : "=r"(fpcr));
  return static_cast<uint64_t>(fpcr & (1ull << 24));
#else
  return 0;
#endif
}
} // namespace float32_denormal_probe

// Headless CLAP float32 (data32) denormal timing and conversion regression probe.
// Exercises IPlugCLAP::Process's real float32 <-> double conversion buffers and the
// ScopedNoDenormals guard from patches/iplug2-process-denormals.patch by re-enabling
// host IEEE-754 denormals before every plugin->process() call.
template <typename Load>
void TestFloat32DenormalProbe(const clap_plugin* plugin, json cleared, Load load)
{
  constexpr double kRate = 48000.;
  constexpr uint32_t kBlock = 512;
  constexpr int kWarmBlocks = 16;
  constexpr int kMeasureBlocks = 120;

  const float subnormal = FLT_MIN * 0.25f;
  assert(std::fpclassify(subnormal) == FP_SUBNORMAL);

  // Empty rig isolates IPlugCLAP::Process's float32 <-> double conversion overhead
  // (highest sensitivity to x86 float32 subnormal stalls when ScopedNoDenormals is missing),
  // followed by representative stateful DSP modules.
  struct Case
  {
    const char* label;
    SlotEffect effect;
    bool emptySlot;
  };
  constexpr Case kCases[] = {
    {"EmptyPassThrough", SlotEffect::NAM, true},
    {"ToneEQ", SlotEffect::ToneEQ, false},
    {"ConsoleEQ", SlotEffect::ConsoleEQ, false},
    {"NoiseGate", SlotEffect::NoiseGate, false},
    {"DigitalBlack", SlotEffect::DigitalBlack, false},
    {"ButterComp", SlotEffect::ButterComp, false},
    {"Distortion", SlotEffect::Distortion, false},
    {"AnalogDelay", SlotEffect::AnalogDelay, false},
    {"PlateReverb", SlotEffect::PlateReverb, false},
    {"SpringReverb", SlotEffect::SpringReverb, false},
    {"ShimmerReverb", SlotEffect::ShimmerReverb, false},
    {"CosmicEcho", SlotEffect::CosmicEcho, false},
  };

  std::array<float, kBlock> inL{}, inR{}, outL{}, outR{};
  float* inPtrs[2]{inL.data(), inR.data()};
  float* outPtrs[2]{outL.data(), outR.data()};
  clap_audio_buffer_t inBuf{};
  inBuf.data32 = inPtrs;
  inBuf.data64 = nullptr;
  inBuf.channel_count = 2;
  clap_audio_buffer_t outBuf{};
  outBuf.data32 = outPtrs;
  outBuf.data64 = nullptr;
  outBuf.channel_count = 2;

  clap_input_events noIn{nullptr, [](const clap_input_events*) -> uint32_t { return 0; },
                         [](const clap_input_events*, uint32_t) -> const clap_event_header* { return nullptr; }};
  clap_output_events noOut{nullptr, [](const clap_output_events*, const clap_event_header*) { return true; }};
  clap_process_t proc{};
  proc.steady_time = 0;
  proc.frames_count = kBlock;
  proc.audio_inputs = &inBuf;
  proc.audio_outputs = &outBuf;
  proc.audio_inputs_count = 1;
  proc.audio_outputs_count = 1;
  proc.in_events = &noIn;
  proc.out_events = &noOut;

  volatile float sink = 0.f;
  for (const auto& entry : kCases)
  {
    auto rig = cleared;
    if (!entry.emptySlot)
    {
      rig["SlotEffects"][0] = static_cast<int>(entry.effect);
      rig["Pre 1 Enabled"] = 1.;
    }
    rig["Output"] = 0.;
    load(rig);
    assert(plugin->activate(plugin, kRate, 1, kBlock));
    assert(plugin->start_processing(plugin));

    const auto measure = [&]() -> std::pair<double, double> {
      for (int b = 0; b < kWarmBlocks; ++b)
      {
        for (uint32_t i = 0; i < kBlock; ++i)
        {
          inL[i] = 0.25f * std::sin((b * kBlock + i) * 0.05f);
          inR[i] = 0.25f * std::cos((b * kBlock + i) * 0.04f);
        }
        (void)float32_denormal_probe::EnableHostDenormals();
        assert(plugin->process(plugin, &proc) != CLAP_PROCESS_ERROR);
      }

      const auto t0 = std::chrono::steady_clock::now();
      for (int b = 0; b < kMeasureBlocks; ++b)
      {
        for (uint32_t i = 0; i < kBlock; ++i)
        {
          inL[i] = 0.25f * std::sin((b * kBlock + i) * 0.05f);
          inR[i] = 0.25f * std::cos((b * kBlock + i) * 0.04f);
        }
        (void)float32_denormal_probe::EnableHostDenormals();
        assert(plugin->process(plugin, &proc) != CLAP_PROCESS_ERROR);
        assert(float32_denormal_probe::ReadHostDenormalMode() == 0);
        sink += outL[0] + outR[0];
      }
      const double activeSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

      // Feed real float32 subnormals + silence decay through data32 with host denormals enabled.
      const auto t1 = std::chrono::steady_clock::now();
      for (int b = 0; b < kMeasureBlocks; ++b)
      {
        const float tiny = (b % 2 == 0) ? subnormal : 0.f;
        inL.fill(tiny);
        inR.fill(-tiny);
        (void)float32_denormal_probe::EnableHostDenormals();
        assert(plugin->process(plugin, &proc) != CLAP_PROCESS_ERROR);
        assert(float32_denormal_probe::ReadHostDenormalMode() == 0);
        for (uint32_t i = 0; i < kBlock; ++i)
        {
          assert(std::isfinite(outL[i]) && std::isfinite(outR[i]));
          if (std::fpclassify(outL[i]) == FP_SUBNORMAL || std::fpclassify(outR[i]) == FP_SUBNORMAL)
          {
            std::cerr << "Float32 subnormal escaped CLAP data32 output in " << entry.label
                      << " (outL=" << outL[i] << ", outR=" << outR[i] << ")\n";
            assert(false && "Float32 subnormal output detected: check iplug2-process-denormals.patch");
          }
        }
        sink += outL[0] + outR[0];
      }
      const double denormalSec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t1).count();
      return {activeSec, denormalSec};
    };

    bool ok = false;
    double lastRatio = 0.;
    for (int attempt = 0; attempt < 3 && !ok; ++attempt)
    {
      const auto [activeSec, denormalSec] = measure();
      const double floorSec = std::max(activeSec, 5.e-4);
      lastRatio = denormalSec / floorSec;
      if (lastRatio <= 2.0) ok = true;
    }
    plugin->stop_processing(plugin);
    plugin->deactivate(plugin);
    if (!ok)
    {
      std::cerr << "CLAP float32 denormal slowdown in " << entry.label << ": ratio=" << lastRatio << "x\n";
      assert(false && "CLAP float32 denormal timing regression (>2x slowdown)");
    }
  }
  (void)sink;
  std::cout << "Headless CLAP float32 (data32) denormal guard & timing probe passed across 12 rigs\n";
}
