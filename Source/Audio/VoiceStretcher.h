#pragma once

#include <memory>

/**
    Pitch-kept time stretching for the voice track: Signalsmith Stretch (MIT, modules/signalsmith_stretch) behind a
    plain interface, so that this one file holds the library.

    VoiceStretcher.cpp is compiled optimised even in Debug builds (Directory.Build.targets): unoptimised, the library
    took 3.3 ms per 512-sample block at 48 kHz (31 % of the block) with 99th-percentile blocks over the budget;
    optimised inside a Debug build 0.35 ms (harness, spec 2026-12-11-voice-track section 6). So it includes no JUCE
    header and uses no precompiled header.

    prepare allocates; after it, outputSeek, process and reset never do (measured with a counting allocator).
*/
class VoiceStretcher
{
public:
    VoiceStretcher();
    ~VoiceStretcher();

    /** Off the audio thread. fastestRate: the fastest rate process / outputSeek will be asked for. */
    void prepare (int channels, double sampleRate, double fastestRate);

    int inputLatency() const;
    int outputLatency() const;
    /** Input samples outputSeek needs to start playing at this rate. */
    int outputSeekLength (double rate) const;

    /** Starts over at the given input: the next process() output begins with input sample 0. */
    void outputSeek (const float* const* input, int inputLength);
    /** inputCount / outputCount is the rate (time only, the pitch is kept). */
    void process (const float* const* input, int inputCount, float* const* output, int outputCount);

private:
    struct Engine;
    std::unique_ptr<Engine> engine;
};
