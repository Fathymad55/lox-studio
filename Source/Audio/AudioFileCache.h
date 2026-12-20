#pragma once

#include <juce_audio_formats/juce_audio_formats.h>

#include <map>
#include <memory>
#include <vector>

namespace lox
{

/** One decoded audio file: samples in RAM at the file's own sample rate, plus waveform peaks. */
struct ClipAudio
{
    juce::String path;
    juce::AudioBuffer<float> buffer;
    double sampleRate   = 44100.0;
    double lengthSeconds = 0.0;
    int    peakBlockSize = 256;
    std::vector<float> peakMin;
    std::vector<float> peakMax;
    bool   ok = false;
    juce::String error;

    juce::String getFileName() const { return juce::File (path).getFileName(); }
    juce::int64 getMemoryBytes() const
    {
        return (juce::int64) buffer.getNumChannels() * buffer.getNumSamples() * (juce::int64) sizeof (float);
    }
};

/**
    Loads audio files once and keeps them in memory for both playback and waveform drawing.

    Only touched from the message thread. The audio engine holds shared_ptr copies of the
    ClipAudio objects inside its playback snapshot, so loading never blocks or frees
    anything the audio thread is using.
*/
class AudioFileCache
{
public:
    AudioFileCache() = default;

    std::shared_ptr<const ClipAudio> get (const juce::File& file);
    bool contains (const juce::File& file) const;
    void clear();
    int getNumFiles() const;
    juce::int64 getTotalMemoryBytes() const;

    /** Hard limit per file so a huge file cannot exhaust RAM. */
    static constexpr juce::int64 maxFileBytes = (juce::int64) 512 * 1024 * 1024;

private:
    std::shared_ptr<const ClipAudio> load (const juce::File& file) const;

    mutable juce::CriticalSection lock;
    std::map<juce::String, std::shared_ptr<const ClipAudio>> cache;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioFileCache)
};

} // namespace lox
