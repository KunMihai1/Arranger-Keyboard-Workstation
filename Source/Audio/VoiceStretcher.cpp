#include "VoiceStretcher.h"

// The vendored library is kept unchanged; its level-4 warnings (float / double conversions) are its own.
#if defined (_MSC_VER)
 #pragma warning (push, 0)
#endif
#include "../../modules/signalsmith_stretch/signalsmith-stretch.h"
#if defined (_MSC_VER)
 #pragma warning (pop)
#endif

#include <vector>

namespace
{
    constexpr long fixedSeed         = 20261211;   // the same output on every run
    constexpr bool splitComputation  = true;       // evens the CPU per block (harness: 99th-percentile block ~5x lower)
}

struct VoiceStretcher::Engine
{
    signalsmith::stretch::SignalsmithStretch<float> stretch { fixedSeed };
};

VoiceStretcher::VoiceStretcher() : engine (std::make_unique<Engine>()) {}
VoiceStretcher::~VoiceStretcher() = default;

void VoiceStretcher::prepare (int channels, double sampleRate, double fastestRate)
{
    engine->stretch.presetDefault (channels, static_cast<float> (sampleRate), splitComputation);

    // outputSeek sizes a pre-roll buffer the first time: do it here, on silence, so the audio thread never does.
    const int warmUpLength = outputSeekLength (fastestRate);
    std::vector<std::vector<float>> silence (static_cast<size_t> (channels), std::vector<float> (static_cast<size_t> (warmUpLength)));
    std::vector<const float*> inputs;
    for (const auto& channel : silence)
        inputs.push_back (channel.data());
    outputSeek (inputs.data(), warmUpLength);
    engine->stretch.reset();
}

int VoiceStretcher::inputLatency() const  { return engine->stretch.inputLatency(); }
int VoiceStretcher::outputLatency() const { return engine->stretch.outputLatency(); }

int VoiceStretcher::outputSeekLength (double rate) const
{
    return engine->stretch.outputSeekLength (static_cast<float> (rate));
}

void VoiceStretcher::outputSeek (const float* const* input, int inputLength)
{
    engine->stretch.outputSeek (input, inputLength);
}

void VoiceStretcher::process (const float* const* input, int inputCount, float* const* output, int outputCount)
{
    engine->stretch.process (input, inputCount, output, outputCount);
}
