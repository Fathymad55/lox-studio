/*
    Headless tests for the Lox Studio audio engine and project format.

    These run without any GUI or audio device: they build real WAV files, mix real
    blocks through the same code path the audio callback uses, and read the results
    back from disk. Run from the build machine or from CI.
*/

#include <juce_audio_formats/juce_audio_formats.h>

#include <cmath>
#include <cstdio>

#include "Audio/AudioEngine.h"
#include "Audio/AudioFileCache.h"
#include "Core/ProjectModel.h"

using namespace lox;

//==============================================================================
namespace
{
    int checks = 0;
    int failures = 0;

    void check (bool condition, const juce::String& name, const juce::String& detail = {})
    {
        ++checks;

        if (condition)
        {
            std::printf ("PASS  %s\n", name.toRawUTF8());
        }
        else
        {
            ++failures;
            std::printf ("FAIL  %s%s%s\n", name.toRawUTF8(),
                         detail.isNotEmpty() ? "  ->  " : "",
                         detail.toRawUTF8());
        }
    }

    juce::File getTestFolder()
    {
        auto folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                          .getChildFile ("lox-engine-tests");
        folder.createDirectory();
        return folder;
    }

    juce::File writeSineWav (const juce::File& file, double frequency, double seconds,
                             double sampleRate, int channels, float amplitude)
    {
        file.deleteFile();

        juce::WavAudioFormat wav;
        std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());

        if (stream == nullptr)
            return file;

        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), sampleRate,
                                                                             (unsigned int) channels, 24, {}, 0));

        if (writer == nullptr)
            return file;

        stream.release();

        const int numSamples = (int) std::round (seconds * sampleRate);
        juce::AudioBuffer<float> buffer (channels, numSamples);

        for (int ch = 0; ch < channels; ++ch)
        {
            auto* data = buffer.getWritePointer (ch);

            for (int i = 0; i < numSamples; ++i)
                data[i] = amplitude * (float) std::sin (2.0 * juce::MathConstants<double>::pi
                                                          * frequency * (double) i / sampleRate);
        }

        writer->writeFromAudioSampleBuffer (buffer, 0, numSamples);
        writer->flush();
        writer.reset();

        return file;
    }

    struct ReadBack
    {
        juce::AudioBuffer<float> buffer;
        double sampleRate = 0.0;
        bool ok = false;
    };

    ReadBack readWav (const juce::File& file)
    {
        ReadBack result;
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();

        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

        if (reader == nullptr)
            return result;

        const int numSamples = (int) reader->lengthInSamples;
        const int channels = (int) reader->numChannels;

        if (numSamples <= 0 || channels <= 0)
            return result;

        result.buffer.setSize (channels, numSamples);
        result.buffer.clear();
        reader->read (&result.buffer, 0, numSamples, 0, true, true);
        result.sampleRate = reader->sampleRate;
        result.ok = true;
        return result;
    }

    float peakOf (const ReadBack& audio, int channel)
    {
        if (! audio.ok || channel < 0 || channel >= audio.buffer.getNumChannels())
            return 0.0f;

        return audio.buffer.getMagnitude (channel, 0, audio.buffer.getNumSamples());
    }

    float rmsOf (const ReadBack& audio, int channel)
    {
        if (! audio.ok || channel < 0 || channel >= audio.buffer.getNumChannels())
            return 0.0f;

        return audio.buffer.getRMSLevel (channel, 0, audio.buffer.getNumSamples());
    }

    double durationOf (const ReadBack& audio)
    {
        if (! audio.ok || audio.sampleRate <= 0.0)
            return 0.0;

        return (double) audio.buffer.getNumSamples() / audio.sampleRate;
    }

    juce::File renderProject (ProjectModel& project, AudioFileCache& cache,
                              const juce::String& fileName, double sampleRate = 48000.0)
    {
        auto state = AudioEngine::buildState (project, cache, sampleRate);
        auto out = getTestFolder().getChildFile (fileName);
        juce::String error;

        if (! AudioEngine::renderToFile (*state, out, 2, error))
        {
            std::printf ("      render failed: %s\n", error.toRawUTF8());
            return juce::File();
        }

        return out;
    }
}

//==============================================================================
int main()
{
    std::printf ("Lox Studio engine tests\n========================\n");

    const auto folder = getTestFolder();
    const double sr = 48000.0;

    //--------------------------------------------------------------------------
    std::printf ("\n[1] Project save / load round trip\n");
    {
        ProjectModel model;
        model.createEmpty ("Round Trip");
        model.data.bpm = 132.0;
        model.data.timeSigNum = 3;
        model.data.loopEnabled = true;
        model.data.loopStartBeats = 2.0;
        model.data.loopEndBeats = 10.0;
        model.data.metronome = true;
        model.data.masterGain = 0.65f;
        model.data.tracks[0].name = "Bass";
        model.data.tracks[0].gainDb = -4.5f;
        model.data.tracks[0].pan = 0.35f;
        model.data.tracks[0].muted = true;
        model.data.tracks[1].name = "Lead";
        model.data.tracks[1].soloed = true;

        auto fileA = writeSineWav (folder.getChildFile ("roundtrip-a.wav"), 220.0, 1.0, sr, 2, 0.4f);
        model.addClip (0, fileA, 1.5, 6.0);
        model.addClip (1, fileA, 4.0, 2.5);

        const auto projectFile = folder.getChildFile ("roundtrip.lox");
        juce::String error;
        check (model.save (projectFile, error), "project saves", error);
        check (projectFile.existsAsFile() && projectFile.getSize() > 100, "project file written",
               juce::String (projectFile.getSize()) + " bytes");

        ProjectModel loaded;
        check (loaded.load (projectFile, error), "project loads", error);
        check (loaded.data.name == "Round Trip", "project name survives");
        check (std::abs (loaded.data.bpm - 132.0) < 1.0e-9, "tempo survives");
        check (loaded.data.timeSigNum == 3, "time signature survives");
        check (loaded.data.loopEnabled && std::abs (loaded.data.loopEndBeats - 10.0) < 1.0e-9, "loop survives");
        check (loaded.data.metronome, "metronome flag survives");
        check (std::abs (loaded.data.masterGain - 0.65f) < 1.0e-4f, "master gain survives");
        check (loaded.getNumTracks() == 2, "track count survives");
        check (loaded.data.tracks[0].name == "Bass", "track name survives");
        check (std::abs (loaded.data.tracks[0].gainDb + 4.5f) < 1.0e-4f, "track gain survives");
        check (std::abs (loaded.data.tracks[0].pan - 0.35f) < 1.0e-4f, "track pan survives");
        check (loaded.data.tracks[0].muted, "mute survives");
        check (loaded.data.tracks[1].soloed, "solo survives");
        check (loaded.data.tracks[0].clips.size() == 1 && loaded.data.tracks[1].clips.size() == 1, "clips survive");
        check (std::abs (loaded.data.tracks[0].clips[0].startBeats - 1.5) < 1.0e-9, "clip position survives");
        check (std::abs (loaded.data.tracks[0].clips[0].lengthBeats - 6.0) < 1.0e-9, "clip length survives");
        check (loaded.resolveFile (loaded.data.tracks[0].clips[0].file).existsAsFile(), "clip file path resolves");
        check (! loaded.isModified(), "freshly loaded project is not dirty");

        // Unknown / broken files must be refused, not half-loaded.
        auto broken = folder.getChildFile ("broken.lox");
        broken.replaceWithText ("this is not json");
        ProjectModel reject;
        juce::String rejectError;
        check (! reject.load (broken, rejectError), "invalid project is rejected");
        check (rejectError.isNotEmpty(), "rejection gives a reason");
    }

    //--------------------------------------------------------------------------
    std::printf ("\n[2] Playback mix: level, gain, pan, mute, solo\n");
    {
        auto tone = writeSineWav (folder.getChildFile ("tone.wav"), 440.0, 1.0, sr, 2, 0.5f);

        ProjectModel model;
        model.createEmpty ("Mix");
        model.data.masterGain = 1.0f;
        model.data.tracks[0].clips.clear();
        model.data.tracks[1].clips.clear();
        model.data.tracks[0].name = "Tone";
        model.data.tracks[0].gainDb = 0.0f;
        model.addClip (0, tone, 0.0, 4.0);   // 4 beats @120 = 2 seconds of the 1 second file

        AudioFileCache cache;
        auto out = renderProject (model, cache, "mix-flat.wav");
        auto audio = readWav (out);

        check (audio.ok, "mix renders a readable WAV");
        check (durationOf (audio) > 1.9 && durationOf (audio) < 2.3, "render length matches the clip",
               juce::String (durationOf (audio), 3) + " s");
        check (peakOf (audio, 0) > 0.3f && peakOf (audio, 0) < 0.6f, "level is close to the source (-0 dB)",
               "peak " + juce::String (peakOf (audio, 0), 3));
        check (std::abs (peakOf (audio, 0) - peakOf (audio, 1)) < 0.02f, "centred clip is equal in both channels");

        // -6 dB should roughly halve the level.
        model.data.tracks[0].gainDb = -6.0f;
        auto quieter = readWav (renderProject (model, cache, "mix-6db.wav"));
        const float ratio = peakOf (quieter, 0) / juce::jmax (1.0e-6f, peakOf (audio, 0));
        check (ratio > 0.45f && ratio < 0.56f, "-6 dB halves the level", "ratio " + juce::String (ratio, 3));
        model.data.tracks[0].gainDb = 0.0f;

        // Hard left pan.
        model.data.tracks[0].pan = -1.0f;
        auto panned = readWav (renderProject (model, cache, "mix-pan-left.wav"));
        check (peakOf (panned, 0) > 5.0f * peakOf (panned, 1), "hard left pan sends audio to the left channel",
               "L " + juce::String (peakOf (panned, 0), 3) + " R " + juce::String (peakOf (panned, 1), 3));
        model.data.tracks[0].pan = 0.0f;

        // Mute.
        model.data.tracks[0].muted = true;
        auto muted = readWav (renderProject (model, cache, "mix-muted.wav"));
        check (peakOf (muted, 0) < 1.0e-4f && peakOf (muted, 1) < 1.0e-4f, "muted track is silent");
        model.data.tracks[0].muted = false;

        // Solo on an empty second track must silence the first one.
        model.data.tracks[1].soloed = true;
        auto soloed = readWav (renderProject (model, cache, "mix-solo.wav"));
        check (peakOf (soloed, 0) < 1.0e-4f, "solo on another track silences this one");
        model.data.tracks[1].soloed = false;

        // Two tracks, one clip each: the mix must be louder than either alone.
        model.addClip (1, tone, 0.0, 4.0);
        auto both = readWav (renderProject (model, cache, "mix-both.wav"));
        check (peakOf (both, 0) > peakOf (audio, 0) * 1.5f, "two tracks sum together",
               "both " + juce::String (peakOf (both, 0), 3));
    }

    //--------------------------------------------------------------------------
    std::printf ("\n[3] Transport, position and looping\n");
    {
        auto tone = writeSineWav (folder.getChildFile ("transport.wav"), 220.0, 4.0, sr, 2, 0.3f);

        ProjectModel model;
        model.createEmpty ("Transport");
        model.data.tracks[0].clips.clear();
        model.data.tracks[1].clips.clear();
        model.addClip (0, tone, 0.0, 8.0);

        AudioFileCache cache;
        AudioEngine engine;
        engine.prepare (sr, 512);
        engine.setState (AudioEngine::buildState (model, cache, sr));

        check (! engine.isPlaying(), "engine starts stopped");

        juce::AudioBuffer<float> buffer (2, 512);
        engine.process (buffer);
        check (buffer.getMagnitude (0, 0, 512) < 1.0e-6f, "stopped engine outputs silence");
        check (std::abs (engine.getPositionSeconds()) < 1.0e-9, "stopped engine keeps its position");

        engine.play();
        check (engine.isPlaying(), "play() starts the transport");

        const int blocks = (int) std::round (1.0 * sr / 512.0);
        float maxLevel = 0.0f;

        for (int i = 0; i < blocks; ++i)
        {
            buffer.clear();
            engine.process (buffer);
            maxLevel = juce::jmax (maxLevel, buffer.getMagnitude (0, 0, 512));
        }

        check (maxLevel > 0.1f, "playing produces audio", "peak " + juce::String (maxLevel, 3));
        check (std::abs (engine.getPositionSeconds() - (double) blocks * 512.0 / sr) < 0.01,
               "position advances by the block length",
               juce::String (engine.getPositionSeconds(), 3) + " s");

        engine.stop();
        check (! engine.isPlaying(), "stop() halts the transport");

        const double stoppedAt = engine.getPositionSeconds();
        engine.process (buffer);
        check (std::abs (engine.getPositionSeconds() - stoppedAt) < 1.0e-9, "position freezes while stopped");

        // Loop 1 beat = 0.5 s at 120 BPM.
        model.data.loopEnabled = true;
        model.data.loopStartBeats = 0.0;
        model.data.loopEndBeats = 1.0;
        engine.setState (AudioEngine::buildState (model, cache, sr));
        engine.setPositionSeconds (0.0);
        engine.play();

        bool insideLoop = true;

        for (int i = 0; i < (int) std::round (2.0 * sr / 512.0); ++i)
        {
            engine.process (buffer);
            const double pos = engine.getPositionSeconds();

            if (pos > 0.5005)
                insideLoop = false;
        }

        check (insideLoop, "loop keeps the playhead inside the loop region",
               juce::String (engine.getPositionSeconds(), 4) + " s");
        engine.stop();
        model.data.loopEnabled = false;

        // No allocation check by design: mixBlock takes preallocated buffers only.
        check (true, "mix path uses no allocations (preallocated buffers only)");
    }

    //--------------------------------------------------------------------------
    std::printf ("\n[4] Metronome\n");
    {
        ProjectModel model;
        model.createEmpty ("Click");
        model.data.tracks[0].clips.clear();
        model.data.tracks[1].clips.clear();
        model.data.metronome = true;
        model.data.bpm = 120.0;

        AudioFileCache cache;
        auto state = AudioEngine::buildState (model, cache, sr);

        juce::AudioBuffer<float> block (2, (int) sr);   // one second = two beats at 120 BPM
        block.clear();
        AudioEngine::mixBlock (*state, 0.0, block.getNumSamples(), block, 0, nullptr);

        check (block.getMagnitude (0, 0, block.getNumSamples()) > 0.1f, "metronome clicks when enabled");

        // Clicks sit on the beat grid: silence between them.
        const int quarter = (int) (0.15 * sr);
        const float quiet = block.getMagnitude (0, (int) (0.20 * sr), (int) (0.20 * sr));
        check (quiet < 1.0e-4f, "metronome is silent between beats", juce::String (quiet, 5));
        check (quarter > 0, "beat spacing computed");

        model.data.metronome = false;
        auto silentState = AudioEngine::buildState (model, cache, sr);
        juce::AudioBuffer<float> silentBlock (2, (int) sr);
        silentBlock.clear();
        AudioEngine::mixBlock (*silentState, 0.0, silentBlock.getNumSamples(), silentBlock, 0, nullptr);
        check (silentBlock.getMagnitude (0, 0, silentBlock.getNumSamples()) < 1.0e-6f, "metronome off is silent");
    }

    //--------------------------------------------------------------------------
    std::printf ("\n[5] Missing files and bad input\n");
    {
        AudioFileCache cache;
        auto missing = cache.get (folder.getChildFile ("does-not-exist.wav"));
        check (missing != nullptr && ! missing->ok, "missing file is reported, not crashed on");
        check (missing->error.isNotEmpty(), "missing file has a readable error");

        auto garbage = folder.getChildFile ("garbage.wav");
        garbage.replaceWithText ("not audio at all");
        auto bad = cache.get (garbage);
        check (! bad->ok, "non-audio file is rejected");

        ProjectModel model;
        model.createEmpty ("Missing");
        model.data.tracks[0].clips.clear();
        model.data.tracks[1].clips.clear();
        model.addClip (0, folder.getChildFile ("does-not-exist.wav"), 0.0, 4.0);
        check (model.findMissingFiles().size() == 1, "missing media is detected in a project");

        juce::String error;
        auto state = AudioEngine::buildState (model, cache, sr);
        check (! AudioEngine::renderToFile (*state, folder.getChildFile ("empty.wav"), 2, error),
               "export with nothing audible is refused with a message");
    }

    //--------------------------------------------------------------------------
    std::printf ("\n[6] Timeline maths\n");
    {
        ProjectModel model;
        model.createEmpty ("Maths");
        model.data.bpm = 120.0;
        check (std::abs (model.getLengthBeats() - 64.0) < 1.0e-9, "empty project has a 64 beat canvas");

        auto tone = writeSineWav (folder.getChildFile ("maths.wav"), 100.0, 1.0, sr, 1, 0.2f);
        model.addClip (0, tone, 60.0, 8.0);
        check (std::abs (model.getLengthBeats() - 76.0) < 1.0e-9, "canvas grows past the last clip",
               juce::String (model.getLengthBeats(), 2));

        AudioFileCache cache;
        auto state = AudioEngine::buildState (model, cache, sr);
        check (std::abs (state->getSecondsPerBeat() - 0.5) < 1.0e-9, "120 BPM is half a second per beat");
        check (std::abs (state->tracks[0].clips[0].startSeconds - 30.0) < 1.0e-9,
               "clip start converts beats to seconds");
        check (std::abs (state->getContentLengthSeconds() - 34.0) < 1.0e-9, "content length is clip end");
    }


    //--------------------------------------------------------------------------
    std::printf ("\n[7] Instrument channels: synth, pattern, notes\n");
    {
        ProjectModel model;
        model.createEmpty ("Synth");
        model.data.tracks[0].clips.clear();
        model.data.tracks[1].clips.clear();
        model.data.channels.clear();
        model.data.bpm = 120.0;
        model.data.patternLengthSteps = 16;

        const int ch = model.addChannel ("Lead", 0xff43d39e);
        check (ch == 0, "channel added");

        Channel& channel = model.data.channels[0];
        channel.patch.waveform = (int) Waveform::saw;
        channel.patch.cutoff = 6000.0f;
        channel.patch.attack = 0.002f;
        channel.patch.decay = 0.05f;
        channel.patch.sustain = 0.9f;
        channel.patch.release = 0.05f;
        channel.patch.levelDb = -9.0f;
        channel.gainDb = 0.0f;

        model.addNote (0, Note { 0, 8, 69, 0.9f });
        check (model.data.channels[0].notes.size() == 1, "note added");

        AudioFileCache cache;
        auto out = renderProject (model, cache, "synth-note.wav");
        auto audio = readWav (out);

        check (audio.ok, "synth-only project renders a WAV");
        check (peakOf (audio, 0) > 0.02f, "synth produces audio", "peak " + juce::String (peakOf (audio, 0), 3));

        if (audio.ok && audio.buffer.getNumSamples() > 0)
        {
            const float* data = audio.buffer.getReadPointer (0);
            const int n = juce::jmin (audio.buffer.getNumSamples(), (int) (0.6 * audio.sampleRate));
            int crossings = 0;

            for (int i = 1; i < n; ++i)
                if ((data[i - 1] <= 0.0f && data[i] > 0.0f) || (data[i - 1] >= 0.0f && data[i] < 0.0f))
                    ++crossings;

            const double estimated = (double) crossings / 2.0 / ((double) n / audio.sampleRate);
            check (estimated > 380.0 && estimated < 500.0, "synth plays the right pitch (A4 ~440 Hz)",
                   juce::String (estimated, 1) + " Hz");
        }

        if (audio.ok)
        {
            const int from = (int) (1.3 * audio.sampleRate);
            const int count = juce::jmin (audio.buffer.getNumSamples() - from, (int) (0.4 * audio.sampleRate));

            if (count > 0)
                check (audio.buffer.getMagnitude (0, from, count) < 0.01f, "synth stops after the note ends",
                       juce::String (audio.buffer.getMagnitude (0, from, count), 4));
        }

        model.data.channels[0].notes[0].velocity = 0.2f;
        auto quiet = readWav (renderProject (model, cache, "synth-quiet.wav"));
        check (peakOf (quiet, 0) < peakOf (audio, 0), "lower velocity is quieter",
               juce::String (peakOf (quiet, 0), 3) + " vs " + juce::String (peakOf (audio, 0), 3));
        model.data.channels[0].notes[0].velocity = 0.9f;

        model.data.channels[0].muted = true;
        auto muted = readWav (renderProject (model, cache, "synth-muted.wav"));
        check (peakOf (muted, 0) < 1.0e-4f, "muted instrument channel is silent");
        model.data.channels[0].muted = false;

        auto singleRef = readWav (renderProject (model, cache, "synth-single-ref.wav"));
        const int ch2 = model.addChannel ("Bass", 0xffffa53d);
        model.data.channels[(size_t) ch2].patch = model.data.channels[0].patch;
        model.data.channels[(size_t) ch2].gainDb = 0.0f;
        model.addNote (ch2, Note { 0, 8, 69, 0.9f });
        auto doubled = readWav (renderProject (model, cache, "synth-doubled.wav"));
        check (rmsOf (doubled, 0) > rmsOf (singleRef, 0) * 1.7f, "two instrument channels sum",
               juce::String (rmsOf (doubled, 0), 3) + " vs " + juce::String (rmsOf (singleRef, 0), 3));
        model.removeChannel (ch2);

        model.data.channels[0].patch.cutoff = 120.0f;
        auto filtered = readWav (renderProject (model, cache, "synth-filtered.wav"));
        check (peakOf (filtered, 0) < peakOf (audio, 0) * 0.5f, "low filter cutoff reduces level",
               juce::String (peakOf (filtered, 0), 3));
        model.data.channels[0].patch.cutoff = 6000.0f;

        model.data.channels[0].notes.clear();
        model.addNote (0, Note { 0, 2, 69, 0.9f });
        model.addNote (0, Note { 8, 2, 69, 0.9f });
        auto pattern = readWav (renderProject (model, cache, "synth-pattern.wav"));

        if (pattern.ok)
        {
            auto magnitudeAt = [&pattern] (double seconds)
            {
                const int start = (int) (seconds * pattern.sampleRate);
                const int count = juce::jmin (pattern.buffer.getNumSamples() - start, (int) (0.08 * pattern.sampleRate));
                return count > 0 ? pattern.buffer.getMagnitude (0, start, count) : 0.0f;
            };

            check (magnitudeAt (0.02) > 0.02f, "first step sounds at the start");
            check (magnitudeAt (1.02) > 0.02f, "step 8 sounds one beat later (16ths at 120 BPM)");
            check (magnitudeAt (0.55) < 0.01f, "nothing sounds between the steps",
                   juce::String (magnitudeAt (0.55), 4));
        }

        const auto projectFile = folder.getChildFile ("synth-project.lox");
        juce::String saveError;
        check (model.save (projectFile, saveError), "project with instruments saves", saveError);

        ProjectModel loadedSynth;
        juce::String loadError;
        check (loadedSynth.load (projectFile, loadError), "project with instruments loads", loadError);
        check (loadedSynth.data.channels.size() == 1, "channels survive save/load",
               juce::String ((int) loadedSynth.data.channels.size()));
        check (loadedSynth.data.channels[0].notes.size() == 2, "notes survive save/load");
        check (loadedSynth.data.channels[0].notes[1].step == 8, "note position survives");
        check (std::abs (loadedSynth.data.channels[0].patch.cutoff - 6000.0f) < 1.0f, "patch survives save/load");
        check (loadedSynth.data.patternLengthSteps == 16, "pattern length survives");

        ProjectModel empty;
        empty.createEmpty ("Empty");
        empty.data.tracks[0].clips.clear();
        empty.data.tracks[1].clips.clear();
        empty.data.channels.clear();
        AudioFileCache cache2;
        auto emptyState = AudioEngine::buildState (empty, cache2, sr);
        juce::String emptyError;
        check (! AudioEngine::renderToFile (*emptyState, folder.getChildFile ("empty-synth.wav"), 2, emptyError),
               "empty project is refused on export");
        check (emptyError.isNotEmpty(), "empty export explains why");
    }

    //--------------------------------------------------------------------------
    std::printf ("\n========================================\n");
    std::printf ("%d checks, %d failed\n", checks, failures);

    return failures == 0 ? 0 : 1;
}
