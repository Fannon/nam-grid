#include "StageTestHarness.h"
#include "TimeEffectsTests.h"
#include "MultiHeadStereoTests.h"
#include "DelayTimeChangeTests.h"
#include "TapeEchoTransportTests.h"
#include "ExpandedDelayTests.h"
#include "ExpandedDelayPreviewTests.h"
#include "AnalogEchoRecordTests.h"
#include "DigitalDelayVoiceTests.h"
#include "DSPInvariantsTests.h"

std::vector<StageCase> StageCasesDelays()
{
  return {
    {"time-effects", "delays", TestTimeEffects},
    {"multi-head-stereo", "delays", TestMultiHeadStereo},
    {"delay-time-change", "delays", TestDelayTimeChange},
    {"tape-echo-transport", "delays", TestTapeEchoTransport},
    {"expanded-delays", "delays", TestExpandedDelays},
    {"expanded-delay-preview", "delays", TestExpandedDelayPreview},
    {"analog-echo-record-bandwidth", "delays", TestAnalogEchoRecordBandwidth},
    {"bbd-record-bandwidth", "delays", TestBBDRecordBandwidth},
    {"digital-delay-voice", "delays", TestDigitalDelayVoice},
    {"max-tempo-window", "delays", dsp_invariants::TestMaxTempoWindow},
  };
}
