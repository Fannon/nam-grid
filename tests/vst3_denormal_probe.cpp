// Windows VST3 float32 denormal regression: the host leaves IEEE-754 denormals enabled
// and passes 32-bit buffers. The wrapper converts them to double before ProcessBlock and
// back afterwards; both conversions and bypass must run with FTZ/DAZ, and the host's
// floating-point mode must be restored (patches/iplug2-vst3-process-denormals.patch).
#include "IsolatedUserHome.h"
#include <windows.h>
#include <immintrin.h>
#include <algorithm>
#include <array>
#include <cassert>
#include <cfloat>
#include <cmath>
#include <filesystem>
#include <iostream>
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/vstspeaker.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

namespace
{
// A single host-owned bypass event at the start of the block.
struct BypassEvent final : IParameterChanges, IParamValueQueue
{
  ParamID id = kNoParamId;
  tresult PLUGIN_API queryInterface(const TUID, void** obj) override { *obj = nullptr; return kNoInterface; }
  uint32 PLUGIN_API addRef() override { return 1; }
  uint32 PLUGIN_API release() override { return 1; }
  int32 PLUGIN_API getParameterCount() override { return 1; }
  IParamValueQueue* PLUGIN_API getParameterData(int32 index) override { return index == 0 ? this : nullptr; }
  IParamValueQueue* PLUGIN_API addParameterData(const ParamID&, int32&) override { return nullptr; }
  ParamID PLUGIN_API getParameterId() override { return id; }
  int32 PLUGIN_API getPointCount() override { return 1; }
  tresult PLUGIN_API getPoint(int32 index, int32& offset, ParamValue& value) override
  {
    offset = 0;
    value = 1.;
    return index == 0 ? kResultOk : kInvalidArgument;
  }
  tresult PLUGIN_API addPoint(int32, ParamValue, int32&) override { return kNotImplemented; }
};
} // namespace

int main(int argc, char** argv)
{
  IsolatedUserHome userHome("nam-grid-vst3-denormal-probe"); // Never the user's settings or library.
  assert(argc == 2);
  auto library = LoadLibraryW(std::filesystem::path(argv[1]).c_str());
  assert(library);
  auto initialize = reinterpret_cast<bool (*)()>(GetProcAddress(library, "InitDll"));
  auto terminate = reinterpret_cast<bool (*)()>(GetProcAddress(library, "ExitDll"));
  if (initialize)
    assert(initialize());
  auto getFactory = reinterpret_cast<GetFactoryProc>(GetProcAddress(library, "GetPluginFactory"));
  assert(getFactory);
  auto* factory = getFactory();
  assert(factory);

  IComponent* component = nullptr;
  for (int i = 0; i < factory->countClasses() && !component; ++i)
  {
    PClassInfo info{};
    assert(factory->getClassInfo(i, &info) == kResultOk);
    if (factory->createInstance(info.cid, INLINE_UID_OF(IComponent), reinterpret_cast<void**>(&component)) != kResultOk)
      component = nullptr;
  }
  assert(component && component->initialize(nullptr) == kResultOk);
  IAudioProcessor* processor = nullptr;
  assert(component->queryInterface(INLINE_UID_OF(IAudioProcessor), reinterpret_cast<void**>(&processor)) == kResultOk);

  constexpr int32 kBlock = 512;
  BypassEvent bypass;
  IEditController* controller = nullptr;
  assert(component->queryInterface(INLINE_UID_OF(IEditController), reinterpret_cast<void**>(&controller)) == kResultOk);
  for (int32 i = 0; i < controller->getParameterCount(); ++i)
  {
    ParameterInfo info{};
    assert(controller->getParameterInfo(i, info) == kResultOk);
    if (info.flags & ParameterInfo::kIsBypass) { bypass.id = info.id; break; }
  }
  controller->release();
  assert(bypass.id != kNoParamId);
  SpeakerArrangement stereo = SpeakerArr::kStereo;
  processor->setBusArrangements(&stereo, 1, &stereo, 1);
  SpeakerArrangement inArrangement = 0, outArrangement = 0;
  assert(processor->getBusArrangement(kInput, 0, inArrangement) == kResultOk);
  assert(processor->getBusArrangement(kOutput, 0, outArrangement) == kResultOk);
  const int32 inChannels = SpeakerArr::getChannelCount(inArrangement);
  const int32 outChannels = SpeakerArr::getChannelCount(outArrangement);
  assert(inChannels >= 1 && inChannels <= 2 && outChannels >= 1 && outChannels <= 2);
  assert(processor->canProcessSampleSize(kSample32) == kResultTrue);
  ProcessSetup setup{kRealtime, kSample32, kBlock, 48000.};
  assert(processor->setupProcessing(setup) == kResultOk);
  component->activateBus(kAudio, kInput, 0, true);
  component->activateBus(kAudio, kOutput, 0, true);
  assert(component->setActive(true) == kResultOk);
  processor->setProcessing(true);

  std::array<std::array<float, kBlock>, 2> in{}, out{};
  float* inPtrs[2]{in[0].data(), in[1].data()};
  float* outPtrs[2]{out[0].data(), out[1].data()};
  AudioBusBuffers inBus{}, outBus{};
  inBus.numChannels = inChannels;
  inBus.channelBuffers32 = inPtrs;
  outBus.numChannels = outChannels;
  outBus.channelBuffers32 = outPtrs;
  ProcessData data{};
  data.processMode = kRealtime;
  data.symbolicSampleSize = kSample32;
  data.numSamples = kBlock;
  data.numInputs = 1;
  data.numOutputs = 1;
  data.inputs = &inBus;
  data.outputs = &outBus;

  const unsigned original = _mm_getcsr();
  constexpr unsigned flush = 0x8040u; // FTZ and DAZ
  const auto process = [&](unsigned mode) {
    _mm_setcsr((original & ~flush) | mode);
    assert(processor->process(data) == kResultOk);
    assert((_mm_getcsr() & flush) == mode);
    _mm_setcsr(original & ~flush); // Inspect samples with denormals enabled.
    for (int32 c = 0; c < outChannels; ++c)
      for (float sample : out[c])
        assert(std::isfinite(sample) && std::fpclassify(sample) != FP_SUBNORMAL);
  };

  // Verify a live signal and let the active DSP decay through the float32 floor.
  _mm_setcsr(original & ~flush);
  constexpr float tiny = FLT_MIN * .25f;
  assert(std::fpclassify(tiny) == FP_SUBNORMAL);
  for (int32 i = 0; i < kBlock; ++i)
    in[0][i] = in[1][i] = .25f * std::sin(.05f * i);
  process(0);
  assert(*std::max_element(out[0].begin(), out[0].end()) > .1f);
  for (int block = 0; block < 200; ++block)
  {
    in[0].fill(block % 2 ? tiny : 0.f);
    in[1].fill(block % 2 ? -tiny : 0.f);
    process(0);
  }

  // Bypass skips ProcessBlock. A normal marker must pass exactly while the
  // neighboring float32 subnormals are flushed by the wrapper itself.
  std::cout << "Active processing passed. Checking VST3 bypass." << std::endl;
  data.inputParameterChanges = &bypass;
  for (unsigned mode : {0u, 0x40u, 0x8000u, flush})
  {
    in[0].fill(tiny);
    in[1].fill(-tiny);
    in[0][0] = in[1][0] = .375f;
    process(mode);
    for (int32 c = 0; c < outChannels; ++c)
    {
      assert(out[c][0] == .375f);
      assert(std::all_of(out[c].begin() + 1, out[c].end(), [](float x) { return x == 0.f; }));
    }
    data.inputParameterChanges = nullptr;
  }
  _mm_setcsr(original);
  processor->setProcessing(false);
  assert(component->setActive(false) == kResultOk);
  processor->release();
  assert(component->terminate() == kResultOk);
  component->release();
  factory->release();
  if (terminate)
    assert(terminate());
  FreeLibrary(library);
  std::cout << "VST3 float32 denormal guard: no subnormal output, host floating-point mode restored\n";
}
