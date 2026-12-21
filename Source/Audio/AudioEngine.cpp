#include "Audio/AudioEngine.h"

#include <algorithm>
#include <cmath>

namespace lox
{

double PlaybackState::getContentLengthSeconds() const
{
    double end = 0.0;

    for (const auto& t : tracks)
        for (const auto& c : t.clips)
            end = juce::jmax (end, c.startSeconds + c.lengthSeconds);

    bool hasNotes = false;

    for (const auto& c : pattern.channels)
        if (! c.notes.empty())
            hasNotes = true;

    if (hasNotes)
    {
        const double stepsPerBeat = pattern.stepsPerBeat > 0.0 ? pattern.stepsPerBeat : 4.0;
        const double patternSeconds = juce::jmax (1, pattern.lengthSteps) / stepsPerBeat * getSecondsPerBeat();
        end = juce::jmax (end, patternSeconds);
    }

    return end;
}

//==============================================================================
AudioEngine::AudioEngine()
{
    for (auto& p : trackPeak)
        p.store (0.0f, std::memory_order_relaxed);

    for (auto& p : channelPeak)
        p.store (0.0f, std::memory_order_relaxed);
}

void AudioEngine::prepare (double sampleRate, int maxBlockSize)
{
    currentSampleRate = sampleRate > 0 ? sampleRate : 44100.0;
    currentBlockSize = juce::jmax (16, maxBlockSize);
    playing.store (false);

    for (auto& p : trackPeak)
        p.store (0.0f, std::memory_order_relaxed);

    for (auto& p : channelPeak)
        p.store (0.0f, std::memory_order_relaxed);

    masterPeakLeft.store (0.0f, std::memory_order_relaxed);
    masterPeakRight.store (0.0f, std::memory_order_relaxed);

    synthScratch.setSize (2, currentBlockSize);
    synthScratch.clear();

    midiBuffers.clear();
    midiBuffers.resize ((size_t) maxChannels);

    for (auto& buffer : midiBuffers)
        buffer.ensureSize (4096);

    if (auto bank = std::atomic_load (&synthBank))
        bank->prepare (currentSampleRate, currentBlockSize);
}

void AudioEngine::releaseResources()
{
    playing.store (false);
}

void AudioEngine::setState (std::shared_ptr<const PlaybackState> newState)
{
    std::atomic_store (&state, newState);

    if (newState != nullptr)
        syncSynthBank (*newState);

    // Keep recent snapshots alive so the audio thread can never be the last owner
    // (which would mean freeing memory inside the audio callback).
    keepAlive.push_back (newState);

    if (keepAlive.size() > 8)
        keepAlive.erase (keepAlive.begin());
}

std::shared_ptr<const PlaybackState> AudioEngine::getState() const
{
    return std::atomic_load (&state);
}

void AudioEngine::play()
{
    if (auto st = getState())
        if (st->loop)
            if (getPositionSeconds() >= st->loopEndBeats * st->getSecondsPerBeat())
                setPositionSeconds (st->loopStartBeats * st->getSecondsPerBeat());

    playing.store (true);
}

void AudioEngine::stop()
{
    playing.store (false);
    needsAllNotesOff.store (true);
}

void AudioEngine::togglePlay()
{
    if (isPlaying())
        stop();
    else
        play();
}

void AudioEngine::setPositionSeconds (double seconds)
{
    positionSeconds.store (juce::jmax (0.0, seconds));
}

float AudioEngine::getMasterPeak (int channel) const noexcept
{
    return channel == 1 ? masterPeakRight.load (std::memory_order_relaxed)
                        : masterPeakLeft.load (std::memory_order_relaxed);
}

float AudioEngine::getChannelPeak (int channelIndex) const noexcept
{
    if (channelIndex < 0 || channelIndex >= maxChannels)
        return 0.0f;

    return channelPeak[channelIndex].load (std::memory_order_relaxed);
}

float AudioEngine::getTrackPeak (int trackIndex) const noexcept
{
    if (trackIndex < 0 || trackIndex >= maxTracks)
        return 0.0f;

    return trackPeak[trackIndex].load (std::memory_order_relaxed);
}

void AudioEngine::publishPeaks (const float* peaks, int numTracks, float blockPeakL, float blockPeakR, double blockSeconds)
{
    // ~250 ms fall time, so the meters read like a real meter instead of flickering.
    const float decay = (float) std::exp (-blockSeconds / 0.25);
    const int n = juce::jmin (numTracks, maxTracks);

    for (int i = 0; i < n; ++i)
    {
        const float previous = trackPeak[i].load (std::memory_order_relaxed) * decay;
        trackPeak[i].store (juce::jmax (previous, peaks[i]), std::memory_order_relaxed);
    }

    for (int i = n; i < maxTracks; ++i)
        trackPeak[i].store (trackPeak[i].load (std::memory_order_relaxed) * decay, std::memory_order_relaxed);

    masterPeakLeft.store (juce::jmax (masterPeakLeft.load (std::memory_order_relaxed) * decay, blockPeakL),
                          std::memory_order_relaxed);
    masterPeakRight.store (juce::jmax (masterPeakRight.load (std::memory_order_relaxed) * decay, blockPeakR),
                           std::memory_order_relaxed);
}

void AudioEngine::process (juce::AudioBuffer<float>& buffer)
{
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    auto st = std::atomic_load (&state);

    auto bank = std::atomic_load (&synthBank);

    if (st == nullptr || ! playing.load (std::memory_order_relaxed) || numSamples <= 0)
    {
        if (bank != nullptr && needsAllNotesOff.exchange (false))
            bank->allNotesOff();

        const float decay = 0.85f;

        for (auto& p : trackPeak)
            p.store (p.load (std::memory_order_relaxed) * decay, std::memory_order_relaxed);

        for (auto& p : channelPeak)
            p.store (p.load (std::memory_order_relaxed) * decay, std::memory_order_relaxed);

        masterPeakLeft.store (masterPeakLeft.load (std::memory_order_relaxed) * decay, std::memory_order_relaxed);
        masterPeakRight.store (masterPeakRight.load (std::memory_order_relaxed) * decay, std::memory_order_relaxed);
        return;
    }

    const double sr = st->sampleRate > 0 ? st->sampleRate : currentSampleRate;
    const double secondsPerBeat = st->getSecondsPerBeat();
    const double loopStart = st->loopStartBeats * secondsPerBeat;
    const double loopEnd   = st->loopEndBeats * secondsPerBeat;
    const bool loopValid = st->loop && loopEnd > loopStart + 1.0e-6;

    float peaks[maxTracks] = {};
    float channelPeaksBlock[maxChannels] = {};
    double pos = positionSeconds.load (std::memory_order_relaxed);
    int done = 0;
    int guard = 0;

    while (done < numSamples && guard++ < 128)
    {
        int chunk = numSamples - done;

        if (loopValid)
        {
            if (pos >= loopEnd)
                pos = loopStart;

            const double remainingSeconds = loopEnd - pos;
            const int remainingSamples = (int) std::floor (remainingSeconds * sr);
            chunk = juce::jmin (chunk, juce::jmax (1, remainingSamples));
            chunk = juce::jmin (chunk, numSamples - done);
        }

        if (chunk <= 0)
            break;

        float blockPeaks[maxTracks] = {};
        mixBlock (*st, pos, chunk, buffer, done, blockPeaks);

        if (bank != nullptr)
        {
            float channelPeaksNow[maxChannels] = {};
            const int scratchSamples = juce::jmin (chunk, synthScratch.getNumSamples());

            if (scratchSamples > 0)
                renderSynthBlock (*st, *bank, pos, scratchSamples, buffer, done, synthScratch,
                                  midiBuffers, channelPeaksNow);

            for (int i = 0; i < maxChannels; ++i)
                channelPeaksBlock[i] = juce::jmax (channelPeaksBlock[i], channelPeaksNow[i]);
        }

        for (int i = 0; i < maxTracks; ++i)
            peaks[i] = juce::jmax (peaks[i], blockPeaks[i]);

        pos += (double) chunk / sr;
        done += chunk;
    }

    positionSeconds.store (pos, std::memory_order_relaxed);

    buffer.applyGain (st->masterGain);

    const float blockPeakL = buffer.getMagnitude (0, 0, numSamples);
    const float blockPeakR = buffer.getNumChannels() > 1 ? buffer.getMagnitude (1, 0, numSamples) : blockPeakL;

    publishPeaks (peaks, (int) st->tracks.size(), blockPeakL, blockPeakR, (double) numSamples / sr);

    const float channelDecay = (float) std::exp (-((double) numSamples / sr) / 0.25);

    for (int i = 0; i < maxChannels; ++i)
        channelPeak[i].store (juce::jmax (channelPeak[i].load (std::memory_order_relaxed) * channelDecay,
                                         channelPeaksBlock[i]),
                              std::memory_order_relaxed);
}

//==============================================================================
void AudioEngine::mixBlock (const PlaybackState& state,
                            double positionSeconds,
                            int numSamples,
                            juce::AudioBuffer<float>& output,
                            int outputOffset,
                            float* trackPeaks)
{
    const int numOutChannels = output.getNumChannels();

    if (numOutChannels <= 0 || numSamples <= 0)
        return;

    const double sampleRate = state.sampleRate > 0 ? state.sampleRate : 44100.0;
    const double blockEnd = positionSeconds + (double) numSamples / sampleRate;

    bool anySolo = false;

    for (const auto& t : state.tracks)
        if (t.soloed)
            anySolo = true;

    for (size_t ti = 0; ti < state.tracks.size(); ++ti)
    {
        const auto& track = state.tracks[ti];
        float peak = 0.0f;

        if (! track.muted && (! anySolo || track.soloed))
        {
            const float trackGain = juce::Decibels::decibelsToGain (track.gainDb, -60.0f);
            const float angle = (juce::jlimit (-1.0f, 1.0f, track.pan) + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            const float gainL = trackGain * std::cos (angle) * juce::MathConstants<float>::sqrt2;
            const float gainR = trackGain * std::sin (angle) * juce::MathConstants<float>::sqrt2;

            for (const auto& clip : track.clips)
            {
                if (clip.audio == nullptr || ! clip.audio->ok)
                    continue;

                const double clipStart = clip.startSeconds;
                const double clipEnd   = clip.startSeconds + clip.lengthSeconds;

                if (positionSeconds >= clipEnd || blockEnd <= clipStart)
                    continue;

                const double from = juce::jmax (positionSeconds, clipStart);
                const double to   = juce::jmin (blockEnd, clipEnd);
                const int offsetInBlock = (int) std::llround ((from - positionSeconds) * sampleRate);
                int n = (int) std::llround ((to - from) * sampleRate);

                n = juce::jmin (n, numSamples - offsetInBlock);

                if (n <= 0)
                    continue;

                const auto& src = clip.audio->buffer;
                const int srcLength = src.getNumSamples();
                const int srcChannels = src.getNumChannels();

                if (srcLength < 2 || srcChannels < 1)
                    continue;

                const double srcRate = clip.audio->sampleRate > 0 ? clip.audio->sampleRate : sampleRate;
                const double ratio = srcRate / sampleRate;
                double srcPos = (clip.offsetSeconds + (from - clipStart)) * srcRate;

                const float clipGain = juce::Decibels::decibelsToGain (clip.gainDb, -60.0f);
                const double fadeSeconds = 0.005;

                const float* left  = src.getReadPointer (0);
                const float* right = srcChannels > 1 ? src.getReadPointer (1) : left;

                for (int i = 0; i < n; ++i)
                {
                    const int idx = (int) srcPos;

                    if (idx + 1 >= srcLength)
                        break;

                    const float frac = (float) (srcPos - (double) idx);
                    const double positionInClip = (from - clipStart) + (double) i / sampleRate;

                    float fade = 1.0f;

                    if (positionInClip < fadeSeconds)
                        fade = (float) (positionInClip / fadeSeconds);

                    const double untilEnd = clip.lengthSeconds - positionInClip;

                    if (untilEnd < fadeSeconds)
                        fade *= (float) juce::jmax (0.0, untilEnd / fadeSeconds);

                    const float l = left[idx]  * (1.0f - frac) + left[idx + 1]  * frac;
                    const float r = right[idx] * (1.0f - frac) + right[idx + 1] * frac;

                    const float outL = l * gainL * clipGain * fade;
                    const float outR = r * gainR * clipGain * fade;

                    output.addSample (0, outputOffset + i, outL);
                    peak = juce::jmax (peak, std::abs (outL));

                    if (numOutChannels > 1)
                    {
                        output.addSample (1, outputOffset + i, outR);
                        peak = juce::jmax (peak, std::abs (outR));
                    }

                    srcPos += ratio;
                }
            }
        }

        if (trackPeaks != nullptr && ti < (size_t) maxTracks)
            trackPeaks[ti] = peak;
    }

    // Metronome click, generated from the beat grid (no samples needed on disk).
    if (state.metronome)
    {
        const double secondsPerBeat = state.getSecondsPerBeat();

        if (secondsPerBeat > 0.0)
        {
            const double blockStartBeat = positionSeconds / secondsPerBeat;
            const double blockEndBeat = blockEnd / secondsPerBeat;
            const long long firstBeat = (long long) std::floor (blockStartBeat);
            const long long lastBeat  = (long long) std::ceil (blockEndBeat);
            const int clickLength = (int) (0.05 * sampleRate);

            for (long long b = firstBeat; b <= lastBeat; ++b)
            {
                const double beatTime = (double) b * secondsPerBeat;

                if (beatTime < positionSeconds || beatTime >= blockEnd)
                    continue;

                const int startIndex = (int) std::llround ((beatTime - positionSeconds) * sampleRate);
                const bool accent = state.timeSigNum > 0 && (b % state.timeSigNum) == 0;
                const double frequency = accent ? 1568.0 : 1046.5;
                const float amplitude = accent ? 0.55f : 0.35f;

                for (int i = 0; i < clickLength && startIndex + i < numSamples; ++i)
                {
                    const double t = (double) i / sampleRate;
                    const float envelope = (float) std::exp (-t * 60.0);
                    const float s = amplitude * envelope
                                      * (float) std::sin (2.0 * juce::MathConstants<double>::pi * frequency * t);

                    if (startIndex + i >= 0)
                    {
                        output.addSample (0, outputOffset + startIndex + i, s);

                        if (numOutChannels > 1)
                            output.addSample (1, outputOffset + startIndex + i, s);
                    }
                }
            }
        }
    }
}

//==============================================================================
std::shared_ptr<PlaybackState> AudioEngine::buildState (const ProjectModel& project,
                                                        AudioFileCache& cache,
                                                        double sampleRate)
{
    auto st = std::make_shared<PlaybackState>();

    const auto& p = project.data;
    st->bpm = juce::jlimit (20.0, 300.0, p.bpm);
    st->sampleRate = sampleRate > 0 ? sampleRate : 44100.0;
    st->loop = p.loopEnabled;
    st->loopStartBeats = p.loopStartBeats;
    st->loopEndBeats = juce::jmax (p.loopStartBeats + 1.0, p.loopEndBeats);
    st->metronome = p.metronome;
    st->masterGain = juce::jlimit (0.0f, 1.5f, p.masterGain);
    st->timeSigNum = juce::jmax (1, p.timeSigNum);
    st->timeSigDen = juce::jmax (1, p.timeSigDen);
    st->lengthBeats = project.getLengthBeats();

    const double secondsPerBeat = st->getSecondsPerBeat();

    for (const auto& track : p.tracks)
    {
        TrackPlayback tp;
        tp.name = track.name;
        tp.colour = track.colour;
        tp.gainDb = track.gainDb;
        tp.pan = track.pan;
        tp.muted = track.muted;
        tp.soloed = track.soloed;

        for (const auto& clip : track.clips)
        {
            ClipPlayback cp;
            cp.audio = cache.get (project.resolveFile (clip.file));
            cp.startSeconds  = clip.startBeats * secondsPerBeat;
            cp.lengthSeconds = clip.lengthBeats * secondsPerBeat;
            cp.offsetSeconds = clip.offsetBeats * secondsPerBeat;
            cp.gainDb = clip.gainDb;
            tp.clips.push_back (cp);
        }

        st->tracks.push_back (tp);
    }

    st->pattern.lengthSteps = juce::jmax (1, p.patternLengthSteps);
    st->pattern.stepsPerBeat = (double) juce::jmax (1, p.stepsPerBeat);
    const double beatsPerStep = 1.0 / st->pattern.stepsPerBeat;

    for (const auto& channel : p.channels)
    {
        ChannelPlayback cp;
        cp.name = channel.name;
        cp.colour = channel.colour;
        cp.gainDb = channel.gainDb;
        cp.pan = channel.pan;
        cp.muted = channel.muted;
        cp.soloed = channel.soloed;
        cp.patch = channel.patch;

        for (const auto& note : channel.notes)
        {
            NotePlayback np;
            np.startBeats = note.step * beatsPerStep;
            np.lengthBeats = juce::jmax (1, note.lengthSteps) * beatsPerStep;
            np.pitch = note.pitch;
            np.velocity = note.velocity;
            cp.notes.push_back (np);
        }

        st->pattern.channels.push_back (cp);
    }

    return st;
}

void AudioEngine::syncSynthBank (const PlaybackState& state)
{
    const int needed = (int) state.pattern.channels.size();
    auto bank = std::atomic_load (&synthBank);

    if (bank == nullptr || bank->getNumChannels() != needed)
    {
        auto newBank = std::make_shared<SynthBank> (needed);
        newBank->prepare (currentSampleRate, currentBlockSize);

        bank = newBank;
        bankKeepAlive.push_back (newBank);

        if (bankKeepAlive.size() > 8)
            bankKeepAlive.erase (bankKeepAlive.begin());

        std::atomic_store (&synthBank, newBank);
    }

    for (int i = 0; i < needed; ++i)
        if (auto* channel = bank->getChannel (i))
            channel->setPatch (state.pattern.channels[(size_t) i].patch);
}

void AudioEngine::renderSynthBlock (const PlaybackState& state,
                                    SynthBank& bank,
                                    double positionSeconds,
                                    int numSamples,
                                    juce::AudioBuffer<float>& output,
                                    int outputOffset,
                                    juce::AudioBuffer<float>& scratch,
                                    std::vector<juce::MidiBuffer>& midiBuffers,
                                    float* channelPeaks)
{
    const auto& pattern = state.pattern;

    if (pattern.channels.empty() || numSamples <= 0)
        return;

    const double sampleRate = state.sampleRate > 0.0 ? state.sampleRate : 44100.0;
    const double beatsPerSecond = juce::jmax (1.0, state.bpm) / 60.0;
    const double blockStartBeat = positionSeconds * beatsPerSecond;
    const double blockEndBeat = (positionSeconds + (double) numSamples / sampleRate) * beatsPerSecond;
    const double stepsPerBeat = pattern.stepsPerBeat > 0.0 ? pattern.stepsPerBeat : 4.0;
    const double patternBeats = juce::jmax (1, pattern.lengthSteps) / stepsPerBeat;

    bool anySolo = false;

    for (const auto& c : pattern.channels)
        if (c.soloed)
            anySolo = true;

    const int numOutChannels = output.getNumChannels();

    for (int ci = 0; ci < (int) pattern.channels.size(); ++ci)
    {
        const auto& channel = pattern.channels[(size_t) ci];
        float peak = 0.0f;

        if (! channel.muted && (! anySolo || channel.soloed))
        {
            if (ci >= (int) midiBuffers.size())
                break;

            auto& midi = midiBuffers[(size_t) ci];
            midi.clear();

            const int firstRepeat = (int) std::floor (blockStartBeat / patternBeats) - 1;
            const int lastRepeat  = (int) std::floor (blockEndBeat / patternBeats) + 1;

            for (const auto& note : channel.notes)
            {
                for (int repeat = firstRepeat; repeat <= lastRepeat; ++repeat)
                {
                    const double noteStart = repeat * patternBeats + note.startBeats;
                    const double noteEnd = noteStart + note.lengthBeats;

                    if (noteStart >= blockStartBeat && noteStart < blockEndBeat)
                    {
                        const int offset = juce::jlimit (0, numSamples - 1,
                                                         (int) std::round ((noteStart - blockStartBeat) / beatsPerSecond * sampleRate));
                        midi.addEvent (juce::MidiMessage::noteOn (1, note.pitch, note.velocity), offset);
                    }

                    if (noteEnd >= blockStartBeat && noteEnd < blockEndBeat)
                    {
                        const int offset = juce::jlimit (0, numSamples - 1,
                                                         (int) std::round ((noteEnd - blockStartBeat) / beatsPerSecond * sampleRate));
                        midi.addEvent (juce::MidiMessage::noteOff (1, note.pitch), offset);
                    }
                }
            }

            scratch.clear();
            bank.render (ci, scratch, midi, 0, numSamples);

            const float gain = juce::Decibels::decibelsToGain (channel.gainDb, -60.0f);
            const float angle = (juce::jlimit (-1.0f, 1.0f, channel.pan) + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            const float gainL = gain * std::cos (angle) * juce::MathConstants<float>::sqrt2;
            const float gainR = gain * std::sin (angle) * juce::MathConstants<float>::sqrt2;

            for (int i = 0; i < numSamples; ++i)
            {
                const float l = scratch.getSample (0, i) * gainL;
                const float r = scratch.getNumChannels() > 1 ? scratch.getSample (1, i) * gainR : l;

                if (numOutChannels > 0)
                {
                    output.addSample (0, outputOffset + i, l);
                    peak = juce::jmax (peak, std::abs (l));
                }

                if (numOutChannels > 1)
                {
                    output.addSample (1, outputOffset + i, r);
                    peak = juce::jmax (peak, std::abs (r));
                }
            }
        }

        if (channelPeaks != nullptr && ci < maxChannels)
            channelPeaks[ci] = peak;
    }
}

bool AudioEngine::renderToFile (const PlaybackState& state,
                                const juce::File& outputFile,
                                int numChannels,
                                juce::String& errorMessage)
{
    const double endSeconds = state.getContentLengthSeconds();

    if (endSeconds <= 0.0)
    {
        errorMessage = "The playlist is empty, so there is nothing to export.";
        return false;
    }

    const double sampleRate = state.sampleRate > 0 ? state.sampleRate : 44100.0;
    const int channels = juce::jlimit (1, 2, numChannels);

    bool anyLoadedAudio = false;

    for (const auto& t : state.tracks)
        for (const auto& c : t.clips)
            if (c.audio != nullptr && c.audio->ok)
                anyLoadedAudio = true;

    bool hasNotes = false;

    for (const auto& c : state.pattern.channels)
        if (! c.notes.empty())
            hasNotes = true;

    if (! anyLoadedAudio && ! hasNotes)
    {
        errorMessage = "No clip audio and no pattern notes, so there is nothing to export.";
        return false;
    }
    const juce::int64 totalSamples = (juce::int64) std::ceil ((endSeconds + 0.25) * sampleRate);

    outputFile.deleteFile();

    std::unique_ptr<juce::FileOutputStream> stream (outputFile.createOutputStream());

    if (stream == nullptr)
    {
        errorMessage = "Could not create the export file: " + outputFile.getFullPathName();
        return false;
    }

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), sampleRate,
                                                                         (unsigned int) channels, 24, {}, 0));

    if (writer == nullptr)
    {
        errorMessage = "Could not start writing the WAV file.";
        return false;
    }

    stream.release();

    const int blockSize = 1024;
    juce::AudioBuffer<float> buffer (channels, blockSize);

    SynthBank bank ((int) state.pattern.channels.size());
    bank.prepare (sampleRate, blockSize);

    for (int i = 0; i < (int) state.pattern.channels.size(); ++i)
        if (auto* channel = bank.getChannel (i))
            channel->setPatch (state.pattern.channels[(size_t) i].patch);

    juce::AudioBuffer<float> scratch (2, blockSize);
    std::vector<juce::MidiBuffer> midiBuffers ((size_t) juce::jmax (1, AudioEngine::maxChannels));

    for (auto& midi : midiBuffers)
        midi.ensureSize (4096);

    juce::int64 done = 0;
    bool ok = true;

    while (done < totalSamples)
    {
        const int n = (int) juce::jmin ((juce::int64) blockSize, totalSamples - done);
        buffer.clear();
        mixBlock (state, (double) done / sampleRate, n, buffer, 0, nullptr);
        renderSynthBlock (state, bank, (double) done / sampleRate, n, buffer, 0, scratch, midiBuffers, nullptr);
        buffer.applyGain (state.masterGain);

        if (! writer->writeFromAudioSampleBuffer (buffer, 0, n))
        {
            errorMessage = "Writing audio to disk failed (is the disk full?).";
            ok = false;
            break;
        }

        done += n;
    }

    writer->flush();
    writer.reset();

    if (! ok)
        outputFile.deleteFile();

    return ok;
}

} // namespace lox
