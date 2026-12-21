#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <memory>
#include <vector>

namespace lox
{

enum class Waveform { sine = 0, saw, square, triangle };

/** Parameters of one instrument channel. Plain values, copied into the engine. */
struct PatchValues
{
    int   waveform = (int) Waveform::saw;
    float cutoff = 3200.0f;
    float resonance = 0.22f;
    float attack = 0.004f;
    float decay = 0.16f;
    float sustain = 0.65f;
    float release = 0.25f;
    float levelDb = -6.0f;
};

/** Patch parameters shared with the audio thread through atomics. */
struct PatchState
{
    std::atomic<int> waveform { 1 };
    std::atomic<float> cutoff { 3200.0f };
    std::atomic<float> resonance { 0.22f };
    std::atomic<float> attack { 0.004f };
    std::atomic<float> decay { 0.16f };
    std::atomic<float> sustain { 0.65f };
    std::atomic<float> release { 0.25f };
    std::atomic<float> level { 0.5f };

    void set (const PatchValues& p)
    {
        waveform.store (p.waveform);
        cutoff.store (juce::jlimit (40.0f, 18000.0f, p.cutoff));
        resonance.store (juce::jlimit (0.0f, 1.0f, p.resonance));
        attack.store (juce::jlimit (0.0005f, 5.0f, p.attack));
        decay.store (juce::jlimit (0.001f, 5.0f, p.decay));
        sustain.store (juce::jlimit (0.0f, 1.0f, p.sustain));
        release.store (juce::jlimit (0.001f, 8.0f, p.release));
        level.store (juce::Decibels::decibelsToGain (juce::jlimit (-60.0f, 6.0f, p.levelDb), -60.0f));
    }
};

/** Polyphonic subtractive synth voice: PolyBLEP oscillator -> TPT state variable low pass -> ADSR. */
class LoxVoice : public juce::SynthesiserVoice
{
public:
    explicit LoxVoice (PatchState& patchToUse) : patch (patchToUse) {}

    bool canPlaySound (juce::SynthesiserSound*) override;
    void startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int currentPitchWheelPosition) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}
    void renderNextBlock (juce::AudioBuffer<float>&, int startSample, int numSamples) override;
    void setCurrentPlaybackSampleRate (double newRate) override;

    bool isVoiceActive() const { return adsr.isActive(); }

private:
    float renderOscillator();
    float processFilter (float input, float cutoffHz, float q, double sampleRate);

    PatchState& patch;
    juce::ADSR adsr;

    double phase = 0.0;
    double phaseIncrement = 0.0;
    float velocityGain = 0.0f;

    float ic1eq = 0.0f;
    float ic2eq = 0.0f;
    float triangleState = 0.0f;
};

class LoxSound : public juce::SynthesiserSound
{
public:
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

/** One instrument channel: a small polyphonic synth plus its patch. */
class SynthChannel
{
public:
    explicit SynthChannel (int numVoices = 10);

    void prepare (double sampleRate, int maximumBlockSize);
    void setPatch (const PatchValues& p) { patch.set (p); }
    void render (juce::AudioBuffer<float>& output, const juce::MidiBuffer& midi, int startSample, int numSamples);
    void allNotesOff();
    void reset();

private:
    PatchState patch;
    juce::Synthesiser synth;
};

/** All instrument channels of the project, owned by the engine and swapped atomically. */
class SynthBank
{
public:
    explicit SynthBank (int numChannels);

    void prepare (double sampleRate, int maximumBlockSize);
    int getNumChannels() const noexcept { return (int) channels.size(); }
    SynthChannel* getChannel (int index);
    void render (int index, juce::AudioBuffer<float>& output, const juce::MidiBuffer& midi,
                 int startSample, int numSamples);
    void allNotesOff();
    void reset();

private:
    std::vector<std::unique_ptr<SynthChannel>> channels;
    double sampleRate = 44100.0;
    int blockSize = 512;
};

} // namespace lox
