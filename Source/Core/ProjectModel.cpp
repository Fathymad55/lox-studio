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

    data = loaded;
    projectFile = file;
    modified = false;
    sendChangeMessage();
    return true;
}

} // namespace lox
