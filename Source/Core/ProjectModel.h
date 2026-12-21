#pragma once

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <vector>

#include "Audio/Synth.h"

namespace lox
{

/** One audio clip on a track. Positions are musical (beats), so they follow tempo. */
struct Clip
{
    juce::String file;              // absolute path, or relative to the project file
    double startBeats  = 0.0;       // where the clip starts on the timeline
    double lengthBeats = 4.0;       // how much of the file is played
    double offsetBeats = 0.0;       // where playback starts inside the file
    float  gainDb      = 0.0f;
};

struct Track
{
    juce::String name;
    juce::uint32 colour = 0xff4cc2ff;
    float  gainDb = 0.0f;
    float  pan    = 0.0f;           // -1 = left, +1 = right
    bool   muted  = false;
    bool   soloed = false;
    std::vector<Clip> clips;
};

/** One note in a channel's pattern. Times are 16th-note steps inside the pattern. */
struct Note
{
    int   step = 0;
    int   lengthSteps = 1;
    int   pitch = 60;
    float velocity = 0.8f;
};

/** An instrument channel: a synth patch plus its pattern notes. */
struct Channel
{
    juce::String name;
    juce::uint32 colour = 0xff4cc2ff;
    float gainDb = 0.0f;
    float pan    = 0.0f;
    bool  muted  = false;
    bool  soloed = false;
    PatchValues patch;
    std::vector<Note> notes;
};

struct Project
{
    juce::String name = "Untitled";
    double bpm       = 120.0;
    int    timeSigNum = 4;
    int    timeSigDen = 4;
    bool   loopEnabled = false;
    double loopStartBeats = 0.0;
    double loopEndBeats   = 16.0;
    bool   metronome = false;
    float  masterGain = 0.8f;
    int    stepsPerBeat = 4;         // 16th notes
    int    patternLengthSteps = 16;
    std::vector<Track> tracks;
    std::vector<Channel> channels;
};

/**
    The single source of truth for project data.

    The UI edits it on the message thread and calls notifyChanged(); the audio engine
    then rebuilds an immutable playback snapshot. The model itself is never touched by
    the audio thread.
*/
class ProjectModel : public juce::ChangeBroadcaster
{
public:
    static constexpr int projectFormatVersion = 1;
    static constexpr const char* fileExtension = ".lox";

    ProjectModel();

    void createEmpty (const juce::String& projectName = "Untitled");

    bool load (const juce::File& file, juce::String& errorMessage);
    bool save (const juce::File& file, juce::String& errorMessage);

    juce::File getFile() const noexcept          { return projectFile; }
    void setFile (const juce::File& f)           { projectFile = f; }
    juce::String getProjectName() const          { return data.name; }

    bool isModified() const noexcept             { return modified; }
    void setModified (bool m)                    { modified = m; }

    /** Call after any edit. Marks the project dirty and tells listeners to refresh. */
    void notifyChanged();

    //==============================================================================
    int getNumTracks() const noexcept            { return (int) data.tracks.size(); }
    Track& getTrack (int index)                  { return data.tracks[(size_t) index]; }
    const Track& getTrack (int index) const      { return data.tracks[(size_t) index]; }

    int addTrack (const juce::String& name, juce::uint32 colour);
    void removeTrack (int index);
    int findTrackIndexForClip (int trackIndex, int clipIndex) const { return trackIndex; }

    /** Adds a clip and returns its index inside the track (or -1). */
    int addClip (int trackIndex, const juce::File& audioFile, double startBeats, double lengthBeats);
    void removeClip (int trackIndex, int clipIndex);

    int addChannel (const juce::String& name, juce::uint32 colour);
    void removeChannel (int index);
    int addNote (int channelIndex, const Note& note);
    void removeNote (int channelIndex, int noteIndex);

    double getLengthBeats() const;
    juce::StringArray findMissingFiles() const;

    /** Absolute path for a clip, resolving relative paths against the project folder. */
    juce::File resolveFile (const juce::String& storedPath) const;

    static juce::uint32 defaultTrackColour (int index);

    Project data;

private:
    juce::String pathForSaving (const juce::File& file) const;

    juce::File projectFile;
    bool modified = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProjectModel)
};

} // namespace lox
