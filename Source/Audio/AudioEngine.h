#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <memory>
#include <vector>

#include "Audio/AudioFileCache.h"
#include "Audio/Synth.h"
#include "Core/ProjectModel.h"

namespace lox
{

/** One clip, flattened to seconds and pointing at decoded audio. Read-only on the audio thread. */
struct ClipPlayback
{
    std::shared_ptr<const ClipAudio> audio;
    double startSeconds  = 0.0;
    double lengthSeconds = 0.0;
    double offsetSeconds = 0.0;
    float  gainDb = 0.0f;
};

struct TrackPlayback
{
    juce::String name;
    juce::uint32 colour = 0xff4cc2ff;
    float gainDb = 0.0f;
    float pan    = 0.0f;
    bool  muted  = false;
    bool  soloed = false;
    std::vector<ClipPlayback> clips;
};

struct NotePlayback
{
    double startBeats = 0.0;
    double lengthBeats = 1.0;
    int pitch = 60;
    float velocity = 0.8f;
};

struct ChannelPlayback
{
    juce::String name;
    juce::uint32 colour = 0xff4cc2ff;
    float gainDb = 0.0f;
    float pan = 0.0f;
    bool muted = false;
    bool soloed = false;
    PatchValues patch;
    std::vector<NotePlayback> notes;
};

struct PatternState
{
    int lengthSteps = 16;
    double stepsPerBeat = 4.0;
    std::vector<ChannelPlayback> channels;
};

/** An immutable snapshot of everything the audio thread needs. Swapped in atomically. */
struct PlaybackState
{
    std::vector<TrackPlayback> tracks;
    double bpm = 120.0;
    double sampleRate = 44100.0;
    bool   loop = false;
    double loopStartBeats = 0.0;
    double loopEndBeats = 16.0;
    bool   metronome = false;
    float  masterGain = 0.8f;
    int    timeSigNum = 4;
    int    timeSigDen = 4;
    double lengthBeats = 64.0;
    PatternState pattern;

    double getSamplesPerBeat() const noexcept { return sampleRate * 60.0 / juce::jmax (20.0, bpm); }
    double getSecondsPerBeat() const noexcept { return 60.0 / juce::jmax (20.0, bpm); }

    /** Length of the arrangement in seconds (0 when there are no clips). */
    double getContentLengthSeconds() const;
};

/**
    Multitrack audio engine.

    Rules it follows:
      - the audio callback never allocates, never touches files and never takes a blocking lock;
      - all project data arrives as an immutable PlaybackState built on the message thread;
      - transport state is published through atomics for the UI.
*/
class AudioEngine
{
public:
    static constexpr int maxTracks = 128;
    static constexpr int maxChannels = 32;

    AudioEngine();
    ~AudioEngine() = default;

    void prepare (double sampleRate, int maxBlockSize);
    void releaseResources();

    /** Fills the whole buffer with the mix. Called from the audio thread. */
    void process (juce::AudioBuffer<float>& buffer);

    /** Message thread: install a new snapshot. */
    void setState (std::shared_ptr<const PlaybackState> newState);
    std::shared_ptr<const PlaybackState> getState() const;

    //==============================================================================
    void play();
    void stop();
    void togglePlay();
    void setPositionSeconds (double seconds);
    double getPositionSeconds() const noexcept  { return positionSeconds.load (std::memory_order_relaxed); }
    bool isPlaying() const noexcept             { return playing.load (std::memory_order_relaxed); }

    float getTrackPeak (int trackIndex) const noexcept;

    /** Peak of an instrument channel (channel rack meters). */
    float getChannelPeak (int channelIndex) const noexcept;

    /** Master output peak; channel 0 = left, 1 = right. */
    float getMasterPeak (int channel = 0) const noexcept;
    double getSampleRate() const noexcept       { return currentSampleRate; }

    //==============================================================================
    /** Builds a playback snapshot from the project. Loads any audio it has not seen yet. */
    static std::shared_ptr<PlaybackState> buildState (const ProjectModel& project,
                                                      AudioFileCache& cache,
                                                      double sampleRate);

    /** Offline render of the whole arrangement to a 24-bit WAV. */
    static bool renderToFile (const PlaybackState& state,
                              const juce::File& outputFile,
                              int numChannels,
                              juce::String& errorMessage);

    /** Mixes one block of audio clips. Public so tests can drive it directly. */
    static void mixBlock (const PlaybackState& state,
                          double positionSeconds,
                          int numSamples,
                          juce::AudioBuffer<float>& output,
                          int outputOffset,
                          float* trackPeaks);

    /** Renders the pattern's instrument channels for one block and adds them to the output. */
    static void renderSynthBlock (const PlaybackState& state,
                                  SynthBank& bank,
                                  double positionSeconds,
                                  int numSamples,
                                  juce::AudioBuffer<float>& output,
                                  int outputOffset,
                                  juce::AudioBuffer<float>& scratch,
                                  std::vector<juce::MidiBuffer>& midiBuffers,
                                  float* channelPeaks);

private:
    void publishPeaks (const float* peaks, int numTracks, float blockPeakL, float blockPeakR, double blockSeconds);
    void syncSynthBank (const PlaybackState& state);

    // Accessed only through std::atomic_load / std::atomic_store (C++17).
    std::shared_ptr<const PlaybackState> state;
    std::vector<std::shared_ptr<const PlaybackState>> keepAlive;

    std::atomic<bool> playing { false };
    std::atomic<double> positionSeconds { 0.0 };
    std::atomic<float> masterPeakLeft { 0.0f };
    std::atomic<float> masterPeakRight { 0.0f };
    std::atomic<float> trackPeak[maxTracks];
    std::atomic<float> channelPeak[maxChannels];

    std::shared_ptr<SynthBank> synthBank;
    std::vector<std::shared_ptr<SynthBank>> bankKeepAlive;
    juce::AudioBuffer<float> synthScratch;
    std::vector<juce::MidiBuffer> midiBuffers;
    std::atomic<bool> needsAllNotesOff { false };

    double currentSampleRate = 44100.0;
    int    currentBlockSize = 512;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioEngine)
};

} // namespace lox
