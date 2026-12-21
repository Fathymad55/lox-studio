#include "Core/ProjectModel.h"

namespace lox
{

namespace
{
    const juce::uint32 trackPalette[] =
    {
        0xff4cc2ff, 0xffffa53d, 0xff9d7bff, 0xff43d39e,
        0xffff6b6b, 0xff4ecdc4, 0xfff7c948, 0xffe05c9c
    };

    double asDouble (const juce::var& v, double fallback)  { return v.isVoid() ? fallback : (double) v; }
    int    asInt    (const juce::var& v, int fallback)     { return v.isVoid() ? fallback : (int) v; }
    bool   asBool   (const juce::var& v, bool fallback)    { return v.isVoid() ? fallback : (bool) v; }

    juce::String colourToString (juce::uint32 argb)
    {
        return juce::String::toHexString ((juce::int64) argb).paddedLeft ('0', 8);
    }

    juce::uint32 colourFromString (const juce::String& s, juce::uint32 fallback)
    {
        if (s.isEmpty())
            return fallback;

        auto value = (juce::uint32) s.getHexValue64();
        return value == 0 ? fallback : value;
    }
}

//==============================================================================
ProjectModel::ProjectModel()
{
    createEmpty();
    modified = false;
}

void ProjectModel::createEmpty (const juce::String& projectName)
{
    data = Project();
    data.name = projectName;
    addTrack ("Track 1", defaultTrackColour (0));
    addTrack ("Track 2", defaultTrackColour (1));
    addChannel ("Bass", defaultTrackColour (2));
    addChannel ("Lead", defaultTrackColour (3));
    projectFile = juce::File();
    modified = false;
    sendChangeMessage();
}

juce::uint32 ProjectModel::defaultTrackColour (int index)
{
    const int n = (int) (sizeof (trackPalette) / sizeof (trackPalette[0]));
    return trackPalette[((index % n) + n) % n];
}

void ProjectModel::notifyChanged()
{
    modified = true;
    sendChangeMessage();
}

int ProjectModel::addTrack (const juce::String& name, juce::uint32 colour)
{
    Track t;
    t.name = name;
    t.colour = colour;
    data.tracks.push_back (t);
    return (int) data.tracks.size() - 1;
}

void ProjectModel::removeTrack (int index)
{
    if (index >= 0 && index < getNumTracks())
    {
        data.tracks.erase (data.tracks.begin() + index);
        notifyChanged();
    }
}

int ProjectModel::addClip (int trackIndex, const juce::File& audioFile, double startBeats, double lengthBeats)
{
    if (trackIndex < 0 || trackIndex >= getNumTracks())
        return -1;

    Clip c;
    c.file = pathForSaving (audioFile);
    c.startBeats = juce::jmax (0.0, startBeats);
    c.lengthBeats = juce::jmax (0.05, lengthBeats);
    c.offsetBeats = 0.0;

    auto& track = getTrack (trackIndex);
    track.clips.push_back (c);
    notifyChanged();
    return (int) track.clips.size() - 1;
}

void ProjectModel::removeClip (int trackIndex, int clipIndex)
{
    if (trackIndex < 0 || trackIndex >= getNumTracks())
        return;

    auto& clips = getTrack (trackIndex).clips;

    if (clipIndex >= 0 && clipIndex < (int) clips.size())
    {
        clips.erase (clips.begin() + clipIndex);
        notifyChanged();
    }
}

int ProjectModel::addChannel (const juce::String& name, juce::uint32 colour)
{
    Channel c;
    c.name = name;
    c.colour = colour;
    data.channels.push_back (c);
    return (int) data.channels.size() - 1;
}

void ProjectModel::removeChannel (int index)
{
    if (index >= 0 && index < (int) data.channels.size())
    {
        data.channels.erase (data.channels.begin() + index);
        notifyChanged();
    }
}

int ProjectModel::addNote (int channelIndex, const Note& note)
{
    if (channelIndex < 0 || channelIndex >= (int) data.channels.size())
        return -1;

    Note n = note;
    n.step = juce::jlimit (0, juce::jmax (0, data.patternLengthSteps - 1), n.step);
    n.lengthSteps = juce::jlimit (1, juce::jmax (1, data.patternLengthSteps - n.step), n.lengthSteps);
    n.pitch = juce::jlimit (0, 127, n.pitch);
    n.velocity = juce::jlimit (0.01f, 1.0f, n.velocity);

    auto& notes = data.channels[(size_t) channelIndex].notes;
    notes.push_back (n);
    notifyChanged();
    return (int) notes.size() - 1;
}

void ProjectModel::removeNote (int channelIndex, int noteIndex)
{
    if (channelIndex < 0 || channelIndex >= (int) data.channels.size())
        return;

    auto& notes = data.channels[(size_t) channelIndex].notes;

    if (noteIndex >= 0 && noteIndex < (int) notes.size())
    {
        notes.erase (notes.begin() + noteIndex);
        notifyChanged();
    }
}

double ProjectModel::getLengthBeats() const
{
    double end = 0.0;

    for (const auto& t : data.tracks)
        for (const auto& c : t.clips)
            end = juce::jmax (end, c.startBeats + c.lengthBeats);

    return juce::jmax (64.0, std::ceil ((end + 8.0) / 4.0) * 4.0);
}

juce::File ProjectModel::resolveFile (const juce::String& storedPath) const
{
    juce::File f (storedPath);

    if (juce::File::isAbsolutePath (storedPath) || f.existsAsFile())
        return f;

    if (projectFile != juce::File())
        return projectFile.getParentDirectory().getChildFile (storedPath);

    return f;
}

juce::StringArray ProjectModel::findMissingFiles() const
{
    juce::StringArray missing;

    for (const auto& t : data.tracks)
        for (const auto& c : t.clips)
            if (! resolveFile (c.file).existsAsFile())
                missing.addIfNotAlreadyThere (c.file);

    return missing;
}

juce::String ProjectModel::pathForSaving (const juce::File& file) const
{
    if (projectFile != juce::File())
    {
        auto projectDir = projectFile.getParentDirectory();

        if (file.isAChildOf (projectDir))
            return file.getRelativePathFrom (projectDir).replaceCharacter ('\\', '/');
    }

    return file.getFullPathName();
}

//==============================================================================
bool ProjectModel::save (const juce::File& file, juce::String& errorMessage)
{
    juce::var root (new juce::DynamicObject());
    auto* obj = root.getDynamicObject();

    obj->setProperty ("app", "Lox Studio");
    obj->setProperty ("version", projectFormatVersion);
    obj->setProperty ("name", data.name);
    obj->setProperty ("bpm", data.bpm);
    obj->setProperty ("timeSigNum", data.timeSigNum);
    obj->setProperty ("timeSigDen", data.timeSigDen);
    obj->setProperty ("loopEnabled", data.loopEnabled);
    obj->setProperty ("loopStartBeats", data.loopStartBeats);
    obj->setProperty ("loopEndBeats", data.loopEndBeats);
    obj->setProperty ("metronome", data.metronome);
    obj->setProperty ("masterGain", (double) data.masterGain);

    juce::Array<juce::var> tracksArray;

    for (const auto& t : data.tracks)
    {
        juce::var trackVar (new juce::DynamicObject());
        auto* to = trackVar.getDynamicObject();

        to->setProperty ("name", t.name);
        to->setProperty ("colour", colourToString (t.colour));
        to->setProperty ("gainDb", (double) t.gainDb);
        to->setProperty ("pan", (double) t.pan);
        to->setProperty ("muted", t.muted);
        to->setProperty ("soloed", t.soloed);

        juce::Array<juce::var> clipsArray;

        for (const auto& c : t.clips)
        {
            juce::var clipVar (new juce::DynamicObject());
            auto* co = clipVar.getDynamicObject();

            co->setProperty ("file", pathForSaving (resolveFile (c.file)));
            co->setProperty ("startBeats", c.startBeats);
            co->setProperty ("lengthBeats", c.lengthBeats);
            co->setProperty ("offsetBeats", c.offsetBeats);
            co->setProperty ("gainDb", (double) c.gainDb);
            clipsArray.add (clipVar);
        }

        to->setProperty ("clips", clipsArray);
        tracksArray.add (trackVar);
    }

    obj->setProperty ("tracks", tracksArray);
    obj->setProperty ("stepsPerBeat", data.stepsPerBeat);
    obj->setProperty ("patternLengthSteps", data.patternLengthSteps);

    juce::Array<juce::var> channelsArray;

    for (const auto& c : data.channels)
    {
        juce::var channelVar (new juce::DynamicObject());
        auto* co = channelVar.getDynamicObject();

        co->setProperty ("name", c.name);
        co->setProperty ("colour", colourToString (c.colour));
        co->setProperty ("gainDb", (double) c.gainDb);
        co->setProperty ("pan", (double) c.pan);
        co->setProperty ("muted", c.muted);
        co->setProperty ("soloed", c.soloed);

        juce::var patchVar (new juce::DynamicObject());
        auto* po = patchVar.getDynamicObject();
        po->setProperty ("waveform", c.patch.waveform);
        po->setProperty ("cutoff", (double) c.patch.cutoff);
        po->setProperty ("resonance", (double) c.patch.resonance);
        po->setProperty ("attack", (double) c.patch.attack);
        po->setProperty ("decay", (double) c.patch.decay);
        po->setProperty ("sustain", (double) c.patch.sustain);
        po->setProperty ("release", (double) c.patch.release);
        po->setProperty ("levelDb", (double) c.patch.levelDb);
        co->setProperty ("patch", patchVar);

        juce::Array<juce::var> notesArray;

        for (const auto& n : c.notes)
        {
            juce::var noteVar (new juce::DynamicObject());
            auto* no = noteVar.getDynamicObject();
            no->setProperty ("step", n.step);
            no->setProperty ("lengthSteps", n.lengthSteps);
            no->setProperty ("pitch", n.pitch);
            no->setProperty ("velocity", (double) n.velocity);
            notesArray.add (noteVar);
        }

        co->setProperty ("notes", notesArray);
        channelsArray.add (channelVar);
    }

    obj->setProperty ("channels", channelsArray);

    auto text = juce::JSON::toString (root, false);

    if (! file.getParentDirectory().createDirectory())
    {
        errorMessage = "Could not create the folder: " + file.getParentDirectory().getFullPathName();
        return false;
    }

    if (! file.replaceWithText (text))
    {
        errorMessage = "Could not write the project file: " + file.getFullPathName();
        return false;
    }

    projectFile = file;
    modified = false;
    return true;
}

bool ProjectModel::load (const juce::File& file, juce::String& errorMessage)
{
    if (! file.existsAsFile())
    {
        errorMessage = "The project file does not exist.";
        return false;
    }

    auto parsed = juce::JSON::parse (file.loadFileAsString());

    if (! parsed.isObject())
    {
        errorMessage = "This file is not a Lox Studio project (unreadable JSON).";
        return false;
    }

    auto* obj = parsed.getDynamicObject();
    const int version = asInt (obj->getProperty ("version"), 0);

    if (version <= 0 || version > projectFormatVersion)
    {
        errorMessage = "Unsupported project version (" + juce::String (version) + ").";
        return false;
    }

    Project loaded;
    loaded.name          = obj->getProperty ("name").toString();
    loaded.bpm           = juce::jlimit (20.0, 300.0, asDouble (obj->getProperty ("bpm"), 120.0));
    loaded.timeSigNum    = juce::jlimit (1, 16, asInt (obj->getProperty ("timeSigNum"), 4));
    loaded.timeSigDen    = asInt (obj->getProperty ("timeSigDen"), 4);
    loaded.loopEnabled   = asBool (obj->getProperty ("loopEnabled"), false);
    loaded.loopStartBeats = juce::jmax (0.0, asDouble (obj->getProperty ("loopStartBeats"), 0.0));
    loaded.loopEndBeats  = juce::jmax (loaded.loopStartBeats + 1.0, asDouble (obj->getProperty ("loopEndBeats"), 16.0));
    loaded.metronome     = asBool (obj->getProperty ("metronome"), false);
    loaded.masterGain    = juce::jlimit (0.0f, 1.5f, (float) asDouble (obj->getProperty ("masterGain"), 0.8));

    if (loaded.name.isEmpty())
        loaded.name = file.getFileNameWithoutExtension();

    if (auto* tracksArray = obj->getProperty ("tracks").getArray())
    {
        int trackIndex = 0;

        for (const auto& trackVar : *tracksArray)
        {
            auto* to = trackVar.getDynamicObject();

            if (to == nullptr)
                continue;

            Track t;
            t.name   = to->getProperty ("name").toString();
            t.colour = colourFromString (to->getProperty ("colour").toString(), defaultTrackColour (trackIndex));
            t.gainDb = juce::jlimit (-60.0f, 12.0f, (float) asDouble (to->getProperty ("gainDb"), 0.0));
            t.pan    = juce::jlimit (-1.0f, 1.0f, (float) asDouble (to->getProperty ("pan"), 0.0));
            t.muted  = asBool (to->getProperty ("muted"), false);
            t.soloed = asBool (to->getProperty ("soloed"), false);

            if (t.name.isEmpty())
                t.name = "Track " + juce::String (trackIndex + 1);

            if (auto* clipsArray = to->getProperty ("clips").getArray())
            {
                for (const auto& clipVar : *clipsArray)
                {
                    auto* co = clipVar.getDynamicObject();

                    if (co == nullptr)
                        continue;

                    Clip c;
                    c.file        = co->getProperty ("file").toString();
                    c.startBeats  = juce::jmax (0.0, asDouble (co->getProperty ("startBeats"), 0.0));
                    c.lengthBeats = juce::jmax (0.05, asDouble (co->getProperty ("lengthBeats"), 4.0));
                    c.offsetBeats = juce::jmax (0.0, asDouble (co->getProperty ("offsetBeats"), 0.0));
                    c.gainDb      = juce::jlimit (-60.0f, 12.0f, (float) asDouble (co->getProperty ("gainDb"), 0.0));

                    if (c.file.isNotEmpty())
                        t.clips.push_back (c);
                }
            }

            loaded.tracks.push_back (t);
            ++trackIndex;
        }
    }

    if (loaded.tracks.empty())
        loaded.tracks.push_back (Track { "Track 1", defaultTrackColour (0) });

    loaded.stepsPerBeat = juce::jlimit (1, 8, asInt (obj->getProperty ("stepsPerBeat"), 4));
    loaded.patternLengthSteps = juce::jlimit (1, 64, asInt (obj->getProperty ("patternLengthSteps"), 16));

    if (auto* channelsArray = obj->getProperty ("channels").getArray())
    {
        int channelIndex = 0;

        for (const auto& channelVar : *channelsArray)
        {
            auto* co = channelVar.getDynamicObject();

            if (co == nullptr)
                continue;

            Channel c;
            c.name   = co->getProperty ("name").toString();
            c.colour = colourFromString (co->getProperty ("colour").toString(), defaultTrackColour (channelIndex + 2));
            c.gainDb = juce::jlimit (-60.0f, 12.0f, (float) asDouble (co->getProperty ("gainDb"), 0.0));
            c.pan    = juce::jlimit (-1.0f, 1.0f, (float) asDouble (co->getProperty ("pan"), 0.0));
            c.muted  = asBool (co->getProperty ("muted"), false);
            c.soloed = asBool (co->getProperty ("soloed"), false);

            if (c.name.isEmpty())
                c.name = "Channel " + juce::String (channelIndex + 1);

            if (auto* po = co->getProperty ("patch").getDynamicObject())
            {
                c.patch.waveform  = juce::jlimit (0, 3, asInt (po->getProperty ("waveform"), 1));
                c.patch.cutoff    = juce::jlimit (40.0f, 18000.0f, (float) asDouble (po->getProperty ("cutoff"), 3200.0));
                c.patch.resonance = juce::jlimit (0.0f, 1.0f, (float) asDouble (po->getProperty ("resonance"), 0.22));
                c.patch.attack    = juce::jlimit (0.0005f, 5.0f, (float) asDouble (po->getProperty ("attack"), 0.004));
                c.patch.decay     = juce::jlimit (0.001f, 5.0f, (float) asDouble (po->getProperty ("decay"), 0.16));
                c.patch.sustain   = juce::jlimit (0.0f, 1.0f, (float) asDouble (po->getProperty ("sustain"), 0.65));
                c.patch.release   = juce::jlimit (0.001f, 8.0f, (float) asDouble (po->getProperty ("release"), 0.25));
                c.patch.levelDb   = juce::jlimit (-60.0f, 6.0f, (float) asDouble (po->getProperty ("levelDb"), -6.0));
            }

            if (auto* notesArray = co->getProperty ("notes").getArray())
            {
                for (const auto& noteVar : *notesArray)
                {
                    auto* no = noteVar.getDynamicObject();

                    if (no == nullptr)
                        continue;

                    Note n;
                    n.step        = juce::jlimit (0, 63, asInt (no->getProperty ("step"), 0));
                    n.lengthSteps = juce::jlimit (1, 64, asInt (no->getProperty ("lengthSteps"), 1));
                    n.pitch       = juce::jlimit (0, 127, asInt (no->getProperty ("pitch"), 60));
                    n.velocity    = juce::jlimit (0.01f, 1.0f, (float) asDouble (no->getProperty ("velocity"), 0.8));
                    c.notes.push_back (n);
                }
            }

            loaded.channels.push_back (c);
            ++channelIndex;
        }
    }

    data = loaded;
    projectFile = file;
    modified = false;
    sendChangeMessage();
    return true;
}

} // namespace lox
