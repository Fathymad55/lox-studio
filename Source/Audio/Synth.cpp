#include "Audio/Synth.h"

#include <cmath>

namespace lox
{

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    float polyBlep (double t, double dt)
    {
        if (dt <= 0.0)
            return 0.0f;

        if (t < dt)
        {
            t /= dt;
            return (float) (t + t - t * t - 1.0);
        }

        if (t > 1.0 - dt)
        {
            t = (t - 1.0) / dt;
            return (float) (t * t + t + t + 1.0);
        }

        return 0.0f;
    }
}

//==============================================================================
bool LoxVoice::canPlaySound (juce::SynthesiserSound* sound)
{
    return dynamic_cast<LoxSound*> (sound) != nullptr;
}

void LoxVoice::setCurrentPlaybackSampleRate (double newRate)
{
    juce::SynthesiserVoice::setCurrentPlaybackSampleRate (newRate);

    if (newRate > 0.0)
        adsr.setSampleRate (newRate);
}

void LoxVoice::startNote (int midiNoteNumber, float velocity, juce::SynthesiserSound*, int)
{
    const double sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;

    phase = 0.0;
    ic1eq = 0.0f;
    ic2eq = 0.0f;
    triangleState = 0.0f;
    velocityGain = juce::jlimit (0.0f, 1.0f, velocity);

    const double frequency = juce::MidiMessage::getMidiNoteInHertz (midiNoteNumber);
    phaseIncrement = frequency / sampleRate;

    adsr.setParameters ({ patch.attack.load(), patch.decay.load(),
                          patch.sustain.load(), patch.release.load() });
    adsr.setSampleRate (sampleRate);
    adsr.noteOn();
}

void LoxVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        adsr.noteOff();
    }
    else
    {
        adsr.reset();
        clearCurrentNote();
    }
}

float LoxVoice::renderOscillator()
{
    const int waveform = patch.waveform.load();
    const double dt = phaseIncrement;
    float sample = 0.0f;

    switch (static_cast<Waveform> (waveform))
    {
        case Waveform::sine:
            sample = (float) std::sin (twoPi * phase);
            break;

        case Waveform::saw:
            sample = (float) (2.0 * phase - 1.0) - polyBlep (phase, dt);
            break;

        case Waveform::square:
        {
            const double shifted = phase < 0.5 ? phase + 0.5 : phase - 0.5;
            sample = (phase < 0.5 ? 1.0f : -1.0f)
                       + polyBlep (phase, dt)
                       - polyBlep (shifted, dt);
            break;
        }

        case Waveform::triangle:
        {
            // Triangle from the square's BLEP edges: cheap and reasonably clean.
            const float square = (phase < 0.5 ? 1.0f : -1.0f)
                                   + polyBlep (phase, dt)
                                   - polyBlep (phase < 0.5 ? phase + 0.5 : phase - 0.5, dt);
            triangleState += square * (float) dt * 4.0f;
            triangleState = juce::jlimit (-1.0f, 1.0f, triangleState);
            sample = triangleState;
            break;
        }
    }

    phase += phaseIncrement;

    if (phase >= 1.0)
        phase -= 1.0;

    return sample;
}

float LoxVoice::processFilter (float input, float cutoffHz, float q, double sampleRate)
{
    // Topology-preserving state variable filter (Zavalishin), low pass output.
    const float g = (float) std::tan (juce::MathConstants<double>::pi * juce::jlimit (20.0, sampleRate * 0.45, (double) cutoffHz) / sampleRate);
    const float k = 1.0f / juce::jmax (0.5f, q);
    const float a1 = 1.0f / (1.0f + g * (g + k));
    const float a2 = g * a1;
    const float a3 = g * a2;

    const float v3 = input - ic2eq;
    const float v1 = a1 * ic1eq + a2 * v3;
    const float v2 = ic2eq + a2 * ic1eq + a3 * v3;

    ic1eq = 2.0f * v1 - ic1eq;
    ic2eq = 2.0f * v2 - ic2eq;

    return v2;
}

void LoxVoice::renderNextBlock (juce::AudioBuffer<float>& outputBuffer, int startSample, int numSamples)
{
    if (! adsr.isActive())
        return;

    const double sampleRate = getSampleRate() > 0.0 ? getSampleRate() : 44100.0;
    const float cutoff = patch.cutoff.load();
    const float q = 0.6f + patch.resonance.load() * 12.0f;
    const float level = patch.level.load() * velocityGain;

    for (int i = 0; i < numSamples; ++i)
    {
        const float envelope = adsr.getNextSample();

        if (! adsr.isActive())
        {
            clearCurrentNote();
            break;
        }

        const float raw = renderOscillator() * envelope * level;
        const float filtered = processFilter (raw, cutoff, q, sampleRate);

        for (int ch = 0; ch < outputBuffer.getNumChannels(); ++ch)
            outputBuffer.addSample (ch, startSample + i, filtered);
    }
}

//==============================================================================
SynthChannel::SynthChannel (int numVoices)
{
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new LoxVoice (patch));

    synth.addSound (new LoxSound());
}

void SynthChannel::prepare (double sampleRate, int maximumBlockSize)
{
    synth.setCurrentPlaybackSampleRate (sampleRate);
    juce::ignoreUnused (maximumBlockSize);
}

void SynthChannel::render (juce::AudioBuffer<float>& output, const juce::MidiBuffer& midi,
                           int startSample, int numSamples)
{
    synth.renderNextBlock (output, midi, startSample, numSamples);
}

void SynthChannel::allNotesOff()
{
    synth.allNotesOff (0, false);
}

void SynthChannel::reset()
{
    synth.allNotesOff (0, false);
    patch.set (PatchValues());
}

//==============================================================================
SynthBank::SynthBank (int numChannels)
{
    channels.reserve ((size_t) juce::jmax (0, numChannels));

    for (int i = 0; i < numChannels; ++i)
        channels.push_back (std::make_unique<SynthChannel>());
}

void SynthBank::prepare (double newSampleRate, int maximumBlockSize)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    blockSize = juce::jmax (16, maximumBlockSize);

    for (auto& channel : channels)
        channel->prepare (sampleRate, blockSize);
}

SynthChannel* SynthBank::getChannel (int index)
{
    if (index < 0 || index >= (int) channels.size())
        return nullptr;

    return channels[(size_t) index].get();
}

void SynthBank::render (int index, juce::AudioBuffer<float>& output, const juce::MidiBuffer& midi,
                        int startSample, int numSamples)
{
    if (auto* channel = getChannel (index))
        channel->render (output, midi, startSample, numSamples);
}

void SynthBank::allNotesOff()
{
    for (auto& channel : channels)
        channel->allNotesOff();
}

void SynthBank::reset()
{
    for (auto& channel : channels)
        channel->reset();
}

} // namespace lox
