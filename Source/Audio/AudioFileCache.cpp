#include "Audio/AudioFileCache.h"

namespace lox
{

std::shared_ptr<const ClipAudio> AudioFileCache::get (const juce::File& file)
{
    const auto key = file.getFullPathName();

    {
        const juce::ScopedLock sl (lock);
        auto it = cache.find (key);

        if (it != cache.end())
            return it->second;
    }

    auto loaded = load (file);

    const juce::ScopedLock sl (lock);
    cache[key] = loaded;
    return loaded;
}

bool AudioFileCache::contains (const juce::File& file) const
{
    const juce::ScopedLock sl (lock);
    return cache.find (file.getFullPathName()) != cache.end();
}

void AudioFileCache::clear()
{
    const juce::ScopedLock sl (lock);
    cache.clear();
}

int AudioFileCache::getNumFiles() const
{
    const juce::ScopedLock sl (lock);
    return (int) cache.size();
}

juce::int64 AudioFileCache::getTotalMemoryBytes() const
{
    const juce::ScopedLock sl (lock);
    juce::int64 total = 0;

    for (const auto& entry : cache)
        total += entry.second->getMemoryBytes();

    return total;
}

std::shared_ptr<const ClipAudio> AudioFileCache::load (const juce::File& file) const
{
    auto audio = std::make_shared<ClipAudio>();
    audio->path = file.getFullPathName();

    if (! file.existsAsFile())
    {
        audio->error = "File not found: " + file.getFullPathName();
        return audio;
    }

    juce::AudioFormatManager formats;
    formats.registerBasicFormats();

    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

    if (reader == nullptr)
    {
        audio->error = "Unsupported or damaged audio file: " + file.getFileName();
        return audio;
    }

    const juce::int64 totalBytes = reader->lengthInSamples
                                     * (juce::int64) juce::jmax (1, (int) reader->numChannels)
                                     * (juce::int64) sizeof (float);

    if (totalBytes > maxFileBytes)
    {
        audio->error = "File is too large to load (over 512 MB decoded): " + file.getFileName();
        return audio;
    }

    if (reader->lengthInSamples <= 0 || reader->numChannels == 0)
    {
        audio->error = "The audio file is empty: " + file.getFileName();
        return audio;
    }

    const int numChannels = juce::jlimit (1, 2, (int) reader->numChannels);
    const int numSamples  = (int) juce::jmin (reader->lengthInSamples, (juce::int64) std::numeric_limits<int>::max());

    audio->buffer.setSize (numChannels, numSamples);
    audio->buffer.clear();

    if (! reader->read (&audio->buffer, 0, numSamples, 0, true, true))
    {
        audio->error = "Could not read audio data from " + file.getFileName();
        return audio;
    }

    audio->sampleRate = reader->sampleRate > 0 ? reader->sampleRate : 44100.0;
    audio->lengthSeconds = (double) numSamples / audio->sampleRate;

    // Waveform peaks for drawing (mono mix of the first two channels).
    const int blockSize = audio->peakBlockSize;
    const int numPeaks = juce::jmax (1, (numSamples + blockSize - 1) / blockSize);
    audio->peakMin.assign ((size_t) numPeaks, 0.0f);
    audio->peakMax.assign ((size_t) numPeaks, 0.0f);

    const float* left  = audio->buffer.getReadPointer (0);
    const float* right = numChannels > 1 ? audio->buffer.getReadPointer (1) : nullptr;

    for (int p = 0; p < numPeaks; ++p)
    {
        const int start = p * blockSize;
        const int end = juce::jmin (numSamples, start + blockSize);
        float lo = 0.0f, hi = 0.0f;

        for (int i = start; i < end; ++i)
        {
            const float s = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
            lo = juce::jmin (lo, s);
            hi = juce::jmax (hi, s);
        }

        audio->peakMin[(size_t) p] = lo;
        audio->peakMax[(size_t) p] = hi;
    }

    audio->ok = true;
    return audio;
}

} // namespace lox
