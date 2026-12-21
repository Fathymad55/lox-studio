#include "MainComponent.h"

#include <cmath>

#include "UI/Dialogs.h"
#include "UI/LoxLookAndFeel.h"

namespace lox
{

namespace
{
    constexpr double demoSampleRate = 48000.0;

    void writeWavFile (const juce::File& file, const juce::AudioBuffer<float>& buffer, double sampleRate)
    {
        file.deleteFile();

        juce::WavAudioFormat wav;
        std::unique_ptr<juce::FileOutputStream> stream (file.createOutputStream());

        if (stream == nullptr)
            return;

        std::unique_ptr<juce::AudioFormatWriter> writer (wav.createWriterFor (stream.get(), sampleRate,
                                                                             (unsigned int) buffer.getNumChannels(),
                                                                             24, {}, 0));

        if (writer == nullptr)
            return;

        stream.release();
        writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        writer->flush();
        writer.reset();
    }

    void addSineBurst (juce::AudioBuffer<float>& buffer, double sampleRate, double startSeconds,
                       double lengthSeconds, double frequency, float amplitude, double decay)
    {
        const int start = (int) std::round (startSeconds * sampleRate);
        const int length = (int) std::round (lengthSeconds * sampleRate);

        for (int i = 0; i < length; ++i)
        {
            const int index = start + i;

            if (index < 0 || index >= buffer.getNumSamples())
                continue;

            const double t = (double) i / sampleRate;
            const float envelope = (float) std::exp (-t * decay);
            const float s = amplitude * envelope
                              * (float) std::sin (2.0 * juce::MathConstants<double>::pi * frequency * t);

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.addSample (ch, index, s);
        }
    }

    void addKick (juce::AudioBuffer<float>& buffer, double sampleRate, double startSeconds, float amplitude)
    {
        const int start = (int) std::round (startSeconds * sampleRate);
        const int length = (int) std::round (0.30 * sampleRate);

        for (int i = 0; i < length; ++i)
        {
            const int index = start + i;

            if (index < 0 || index >= buffer.getNumSamples())
                continue;

            const double t = (double) i / sampleRate;
            const float envelope = (float) std::exp (-t * 16.0);
            const double frequency = 45.0 + 95.0 * std::exp (-t * 26.0);
            const float s = amplitude * envelope
                              * (float) std::sin (2.0 * juce::MathConstants<double>::pi * frequency * t);

            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.addSample (ch, index, s);
        }
    }

    juce::AudioBuffer<float> makeDrumPattern (double sampleRate, double bpm)
    {
        const int numSamples = (int) std::round (5.0 * sampleRate);
        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();

        const double beat = 60.0 / bpm;

        for (int b = 0; b < 8; ++b)
        {
            if (b % 2 == 0)
                addKick (buffer, sampleRate, b * beat, 0.75f);

            // Hi-hat: short filtered noise burst.
            const int start = (int) std::round (b * beat * sampleRate);
            const int length = (int) std::round (0.05 * sampleRate);
            juce::Random random (1234 + b);

            for (int i = 0; i < length; ++i)
            {
                const int index = start + i;

                if (index < 0 || index >= numSamples)
                    continue;

                const double t = (double) i / sampleRate;
                const float s = 0.12f * (float) std::exp (-t * 90.0) * (random.nextFloat() * 2.0f - 1.0f);

                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                    buffer.addSample (ch, index, s);
            }
        }

        return buffer;
    }

    juce::AudioBuffer<float> makeBassLine (double sampleRate, double bpm)
    {
        const int numSamples = (int) std::round (5.0 * sampleRate);
        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();

        const double beat = 60.0 / bpm;
        const double notes[4] = { 55.0, 55.0, 73.42, 82.41 };

        for (int b = 0; b < 8; ++b)
            addSineBurst (buffer, sampleRate, b * beat, beat * 0.9, notes[b % 4], 0.35f, 3.0);

        return buffer;
    }

    juce::AudioBuffer<float> makePad (double sampleRate, double bpm)
    {
        const int numSamples = (int) std::round (5.0 * sampleRate);
        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();

        const double beat = 60.0 / bpm;
        const double chord[3] = { 220.0, 277.18, 329.63 };

        for (int b = 0; b < 8; b += 4)
        {
            const int start = (int) std::round (b * beat * sampleRate);
            const int length = (int) std::round (beat * 4.0 * sampleRate);

            for (int i = 0; i < length; ++i)
            {
                const int index = start + i;

                if (index < 0 || index >= numSamples)
                    continue;

                const double t = (double) i / sampleRate;
                const float attack = (float) juce::jmin (1.0, t / 0.4);
                const float release = (float) juce::jmin (1.0, (double) (length - i) / (sampleRate * 0.5));
                const float envelope = 0.12f * attack * release;

                float s = 0.0f;

                for (double frequency : chord)
                    s += envelope * (float) std::sin (2.0 * juce::MathConstants<double>::pi * frequency * t);

                for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                    buffer.addSample (ch, index, s / 3.0f);
            }
        }

        return buffer;
    }

    juce::AudioBuffer<float> makeLead (double sampleRate, double bpm)
    {
        const int numSamples = (int) std::round (5.0 * sampleRate);
        juce::AudioBuffer<float> buffer (2, numSamples);
        buffer.clear();

        const double beat = 60.0 / bpm;
        const double melody[8] = { 440.0, 523.25, 587.33, 493.88, 440.0, 392.0, 440.0, 523.25 };

        for (int b = 0; b < 8; ++b)
            addSineBurst (buffer, sampleRate, b * beat, beat * 0.8, melody[b], 0.22f, 6.0);

        return buffer;
    }
}

//==============================================================================
MainComponent::MainComponent()
    : playlist (project, cache, engine),
      mixer (project, engine),
      channelRack (project, engine),
      pianoRoll (project, engine)
{
    setOpaque (true);

    addAndMakeVisible (toolbar);
    addAndMakeVisible (browser);
    addAndMakeVisible (playlist);
    addAndMakeVisible (mixer);
    addAndMakeVisible (channelRack);
    addAndMakeVisible (pianoRoll);

    for (auto* tab : { &mixerTab, &rackTab, &pianoTab })
    {
        tab->setColour (juce::TextButton::buttonColourId, LoxLookAndFeel::panelRaised());
        tab->setClickingTogglesState (false);
        tab->setWantsKeyboardFocus (false);
        addAndMakeVisible (tab);
    }

    mixerTab.onClick = [this] { setBottomPanel (0); };
    rackTab.onClick  = [this] { setBottomPanel (1); };
    pianoTab.onClick = [this] { setBottomPanel (2); };

    channelRack.onChannelSelected = [this] (int index)
    {
        pianoRoll.setChannel (index);
    };

    statusLabel.setFont (LoxLookAndFeel::labelFont (11.0f));
    statusLabel.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);

    // Toolbar -> commands
    toolbar.onNew = [this] { newProject(); };
    toolbar.onOpen = [this] { openProjectDialog(); };
    toolbar.onSave = [this] { saveProject (false); };
    toolbar.onSaveAs = [this] { saveProject (true); };
    toolbar.onExport = [this] { exportMix(); };
    toolbar.onAudioSettings = [this] { showAudioSettingsDialog (deviceManager); };
    toolbar.onStop = [this] { engine.stop(); };
    toolbar.onPlayToggle = [this] { engine.togglePlay(); };
    toolbar.onLoopToggle = [this]
    {
        project.data.loopEnabled = ! project.data.loopEnabled;
        project.notifyChanged();
    };
    toolbar.onMetronomeToggle = [this]
    {
        project.data.metronome = ! project.data.metronome;
        project.notifyChanged();
    };
    toolbar.onBpmChanged = [this] (double bpm)
    {
        project.data.bpm = juce::jlimit (20.0, 300.0, bpm);
        project.notifyChanged();
    };
    toolbar.onTimeSigChanged = [this] (int numerator, int denominator)
    {
        project.data.timeSigNum = numerator;
        project.data.timeSigDen = denominator;
        project.notifyChanged();
    };
    toolbar.onMasterGainChanged = [this] (float gain)
    {
        project.data.masterGain = juce::jlimit (0.0f, 1.5f, gain);
        project.notifyChanged();
    };

    // Playlist
    playlist.onClipDropped = [this] (const juce::File& file, int trackIndex, double startBeats)
    {
        addClipFromFile (file, trackIndex, startBeats);
    };
    playlist.onSeekSeconds = [this] (double seconds) { engine.setPositionSeconds (seconds); };
    playlist.onTrackSelected = [this] (int) { mixer.refreshFromProject(); };

    // Browser
    browser.onImportRequested = [this] { importAudioFiles(); };
    browser.onFileActivated = [this] (const juce::File& file)
    {
        const double beats = playlist.getSelectedTrack() >= 0 ? 0.0 : 0.0;
        addClipFromFile (file, playlist.getSelectedTrack(), beats);
    };

    project.addChangeListener (this);

    setSize (1440, 900);
    setWantsKeyboardFocus (true);

    lastUsedFolder = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);

    setBottomPanel (0);

    setStatus ("Ready");
    refreshUi();
    rebuildEngineState();

    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    project.removeChangeListener (this);
    engine.stop();
}

void MainComponent::startAudio()
{
    if (! audioStarted)
    {
        setAudioChannels (0, 2);
        audioStarted = true;
    }
}

void MainComponent::prepareToPlay (int samplesPerBlockExpected, double sampleRate)
{
    deviceSampleRate = sampleRate > 0 ? sampleRate : 48000.0;
    engine.prepare (sampleRate, samplesPerBlockExpected);

    juce::Component::SafePointer<MainComponent> safe (this);
    juce::MessageManager::callAsync ([safe]
    {
        if (safe != nullptr)
            safe->rebuildEngineState();
    });
}

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& bufferToFill)
{
    bufferToFill.clearActiveBufferRegion();

    if (bufferToFill.buffer == nullptr || bufferToFill.numSamples <= 0)
        return;

    juce::AudioBuffer<float> view (bufferToFill.buffer->getArrayOfWritePointers(),
                                   bufferToFill.buffer->getNumChannels(),
                                   bufferToFill.startSample,
                                   bufferToFill.numSamples);

    engine.process (view);
}

void MainComponent::releaseResources()
{
    engine.releaseResources();
}

//==============================================================================
void MainComponent::changeListenerCallback (juce::ChangeBroadcaster*)
{
    rebuildEngineState();
    refreshUi();
}

void MainComponent::rebuildEngineState()
{
    engine.setState (AudioEngine::buildState (project, cache, deviceSampleRate));
}

void MainComponent::refreshUi()
{
    toolbar.setBpm (project.data.bpm);
    toolbar.setTimeSig (project.data.timeSigNum, project.data.timeSigDen);
    toolbar.setMasterGain (project.data.masterGain);
    toolbar.setProjectName (project.getProjectName(), project.isModified());
    toolbar.setTransport (engine.isPlaying(), project.data.loopEnabled, project.data.metronome);

    playlist.refreshFromProject();
    mixer.refreshFromProject();
    channelRack.refreshFromProject();
    pianoRoll.refreshFromProject();
    updateBrowser();

    juce::String title = "Lox Studio - " + project.getProjectName();

    if (project.isModified())
        title << " *";

    if (auto* window = findParentComponentOfClass<juce::DocumentWindow>())
        window->setName (title);
}

void MainComponent::updateBrowser()
{
    std::vector<BrowserPanel::Entry> entries;
    juce::StringArray seen;

    for (const auto& track : project.data.tracks)
    {
        for (const auto& clip : track.clips)
        {
            if (seen.contains (clip.file))
                continue;

            seen.add (clip.file);

            const auto file = project.resolveFile (clip.file);
            auto audio = cache.get (file);

            BrowserPanel::Entry entry;
            entry.path = file.getFullPathName();
            entry.name = file.getFileName();
            entry.detail = audio->ok
                             ? juce::String (audio->lengthSeconds, 2) + " s  -  "
                                   + juce::String (audio->sampleRate / 1000.0, 1) + " kHz  -  "
                                   + juce::String (audio->buffer.getNumChannels()) + " ch"
                             : juce::String ("missing file");
            entries.push_back (entry);
        }
    }

    browser.setEntries (entries);
    browser.setFooterText (juce::String ((int) entries.size()) + " files  -  "
                           + juce::String (cache.getTotalMemoryBytes() / (1024.0 * 1024.0), 1) + " MB loaded");
}

void MainComponent::timerCallback()
{
    const double position = engine.getPositionSeconds();

    toolbar.setPositionText (formatPosition (position));
    toolbar.setTransport (engine.isPlaying(), project.data.loopEnabled, project.data.metronome);
    toolbar.setCpu (audioStarted ? deviceManager.getCpuUsage() : 0.0);  // 0% until a device is open
    toolbar.setMasterLevels (engine.getMasterPeak (0), engine.getMasterPeak (1));

    playlist.updatePlayhead (position);
    mixer.updateMeters();
    channelRack.updateMeters();
    pianoRoll.setPlayheadSeconds (position);
}

void MainComponent::setStatus (const juce::String& message)
{
    statusMessage = message;
    statusLabel.setText (message, juce::dontSendNotification);
}

juce::String MainComponent::formatPosition (double seconds) const
{
    const double secondsPerBeat = 60.0 / juce::jmax (20.0, project.data.bpm);
    const double totalBeats = juce::jmax (0.0, seconds) / secondsPerBeat;
    const int beatsPerBar = juce::jmax (1, project.data.timeSigNum);

    const int bar = (int) (totalBeats / beatsPerBar) + 1;
    const double beatInBar = std::fmod (totalBeats, (double) beatsPerBar);
    const int beat = (int) beatInBar + 1;
    const int ticks = (int) ((beatInBar - std::floor (beatInBar)) * 960.0);

    return juce::String::formatted ("%03d:%02d:%03d", bar, beat, ticks);
}

int MainComponent::getNumTracks() const
{
    return project.getNumTracks();
}

int MainComponent::getNumInstrumentChannels() const
{
    return (int) project.data.channels.size();
}

int MainComponent::getTotalNotes() const
{
    int total = 0;

    for (const auto& channel : project.data.channels)
        total += (int) channel.notes.size();

    return total;
}

int MainComponent::getTotalClips() const
{
    int total = 0;

    for (const auto& track : project.data.tracks)
        total += (int) track.clips.size();

    return total;
}

//==============================================================================
void MainComponent::addClipFromFile (const juce::File& file, int trackIndex, double startBeats)
{
    auto audio = cache.get (file);

    if (! audio->ok)
    {
        showInfoMessage ("Could not load audio", audio->error);
        setStatus ("Could not load " + file.getFileName());
        return;
    }

    const double secondsPerBeat = 60.0 / juce::jmax (20.0, project.data.bpm);
    const double lengthBeats = juce::jmax (0.25, audio->lengthSeconds / secondsPerBeat);

    if (trackIndex < 0 || trackIndex >= project.getNumTracks())
        trackIndex = 0;

    project.addClip (trackIndex, file, startBeats, lengthBeats);
    setStatus ("Added " + file.getFileName() + " to " + project.getTrack (trackIndex).name);
}

void MainComponent::importAudioFiles()
{
    auto chooser = std::make_shared<juce::FileChooser> ("Import audio files",
                                                        juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                        "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg;*.m4a");

    juce::Component::SafePointer<MainComponent> safe (this);

    chooser->launchAsync (juce::FileBrowserComponent::openMode
                            | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::canSelectMultipleItems,
                          [safe, chooser] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;

                              const auto results = fc.getResults();

                              for (const auto& file : results)
                                  safe->addClipFromFile (file, safe->playlist.getSelectedTrack(), 0.0);

                              if (! results.isEmpty())
                                  safe->lastUsedFolder = results.getFirst().getParentDirectory();
                          });
}

//==============================================================================
void MainComponent::newProject()
{
    if (project.isModified())
    {
        juce::Component::SafePointer<MainComponent> safe (this);

        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon,
                                            "New project",
                                            "The current project has unsaved changes. Discard them?",
                                            "Discard", "Cancel", this,
                                            juce::ModalCallbackFunction::create ([safe] (int result)
                                            {
                                                if (safe != nullptr && result == 1)
                                                    safe->createNewProjectNow();
                                            }));
        return;
    }

    createNewProjectNow();
}

void MainComponent::createNewProjectNow()
{
    engine.stop();
    engine.setPositionSeconds (0.0);
    project.createEmpty ("Untitled");
    project.setFile (juce::File());
    project.setModified (false);
    project.sendChangeMessage();
    setStatus ("New project");
}

void MainComponent::openProjectDialog()
{
    auto chooser = std::make_shared<juce::FileChooser> ("Open project",
                                                        lastUsedFolder.getChildFile ("project" + juce::String (ProjectModel::fileExtension)),
                                                        "*" + juce::String (ProjectModel::fileExtension));

    juce::Component::SafePointer<MainComponent> safe (this);

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe, chooser] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;

                              const auto file = fc.getResult();

                              if (file == juce::File())
                                  return;

                              juce::String error;

                              if (! safe->loadProject (file, error))
                                  showInfoMessage ("Could not open project", error);
                          });
}

bool MainComponent::loadProject (const juce::File& file, juce::String& errorMessage)
{
    if (! project.load (file, errorMessage))
        return false;

    engine.stop();
    engine.setPositionSeconds (0.0);
    cache.clear();
    lastUsedFolder = file.getParentDirectory();
    rebuildEngineState();
    refreshUi();

    const auto missing = project.findMissingFiles();

    if (! missing.isEmpty())
        setStatus ("Opened " + file.getFileName() + " - " + juce::String (missing.size()) + " missing audio file(s)");
    else
        setStatus ("Opened " + file.getFileName());

    return true;
}

void MainComponent::saveProject (bool saveAs)
{
    if (! saveAs && project.getFile() != juce::File())
    {
        juce::String error;

        if (! saveProjectTo (project.getFile(), error))
            showInfoMessage ("Could not save project", error);

        return;
    }

    chooseFileAndSave();
}

void MainComponent::chooseFileAndSave()
{
    auto chooser = std::make_shared<juce::FileChooser> ("Save project as",
                                                        lastUsedFolder.getChildFile (project.getProjectName() + juce::String (ProjectModel::fileExtension)),
                                                        "*" + juce::String (ProjectModel::fileExtension));

    juce::Component::SafePointer<MainComponent> safe (this);

    chooser->launchAsync (juce::FileBrowserComponent::saveMode
                            | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe, chooser] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;

                              auto file = fc.getResult();

                              if (file == juce::File())
                                  return;

                              if (! file.hasFileExtension (ProjectModel::fileExtension))
                                  file = file.withFileExtension (ProjectModel::fileExtension);

                              safe->project.data.name = file.getFileNameWithoutExtension();

                              juce::String error;

                              if (! safe->saveProjectTo (file, error))
                                  showInfoMessage ("Could not save project", error);
                          });
}

bool MainComponent::saveProjectTo (const juce::File& file, juce::String& errorMessage)
{
    if (! project.save (file, errorMessage))
        return false;

    lastUsedFolder = file.getParentDirectory();
    refreshUi();
    setStatus ("Saved " + file.getFileName());
    return true;
}

void MainComponent::exportMix()
{
    chooseExportFile();
}

void MainComponent::chooseExportFile()
{
    auto chooser = std::make_shared<juce::FileChooser> ("Export mix to WAV",
                                                        lastUsedFolder.getChildFile (project.getProjectName() + "-mix.wav"),
                                                        "*.wav");

    juce::Component::SafePointer<MainComponent> safe (this);

    chooser->launchAsync (juce::FileBrowserComponent::saveMode
                            | juce::FileBrowserComponent::canSelectFiles
                            | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safe, chooser] (const juce::FileChooser& fc)
                          {
                              if (safe == nullptr)
                                  return;

                              auto file = fc.getResult();

                              if (file == juce::File())
                                  return;

                              if (! file.hasFileExtension ("wav"))
                                  file = file.withFileExtension ("wav");

                              juce::String error;

                              if (safe->exportMixTo (file, error))
                                  showInfoMessage ("Export finished",
                                                   "Saved the mix to:\n" + file.getFullPathName());
                              else
                                  showInfoMessage ("Export failed", error);
                          });
}

bool MainComponent::exportMixTo (const juce::File& file, juce::String& errorMessage)
{
    auto state = AudioEngine::buildState (project, cache, deviceSampleRate);

    if (! AudioEngine::renderToFile (*state, file, 2, errorMessage))
        return false;

    setStatus ("Exported " + file.getFileName());
    return true;
}

//==============================================================================
juce::Image MainComponent::createUiSnapshot()
{
    return createComponentSnapshot (getLocalBounds(), false, 1.0f);
}

void MainComponent::loadDemoContent (const juce::File& folder)
{
    folder.createDirectory();

    const double bpm = 96.0;
    const auto drums = folder.getChildFile ("drums-96bpm.wav");
    const auto bass = folder.getChildFile ("bass-line.wav");
    const auto pad = folder.getChildFile ("pad-chords.wav");
    const auto lead = folder.getChildFile ("lead-melody.wav");

    writeWavFile (drums, makeDrumPattern (demoSampleRate, bpm), demoSampleRate);
    writeWavFile (bass, makeBassLine (demoSampleRate, bpm), demoSampleRate);
    writeWavFile (pad, makePad (demoSampleRate, bpm), demoSampleRate);
    writeWavFile (lead, makeLead (demoSampleRate, bpm), demoSampleRate);

    project.createEmpty ("Maqam Sketch 01");
    project.data.bpm = bpm;
    project.data.loopEnabled = true;
    project.data.loopStartBeats = 0.0;
    project.data.loopEndBeats = 16.0;
    project.data.masterGain = 0.8f;

    project.data.tracks.clear();

    auto addTrack = [this] (const juce::String& name, juce::uint32 colour, float gainDb, float pan)
    {
        Track track;
        track.name = name;
        track.colour = colour;
        track.gainDb = gainDb;
        track.pan = pan;
        project.data.tracks.push_back (track);
        return (int) project.data.tracks.size() - 1;
    };

    const int drumsTrack = addTrack ("Drums",  0xff4cc2ff, -2.0f,  0.0f);
    const int bassTrack  = addTrack ("Bass",   0xffffa53d, -4.5f,  0.0f);
    const int padTrack   = addTrack ("Pad",    0xff9d7bff, -8.0f, -0.25f);
    const int leadTrack  = addTrack ("Lead",   0xff43d39e, -6.0f,  0.2f);

    auto addClip = [this] (int trackIndex, const juce::File& file, double startBeats, double lengthBeats)
    {
        Clip clip;
        clip.file = file.getFullPathName();
        clip.startBeats = startBeats;
        clip.lengthBeats = lengthBeats;
        project.data.tracks[(size_t) trackIndex].clips.push_back (clip);
    };

    addClip (drumsTrack, drums, 0.0, 8.0);
    addClip (drumsTrack, drums, 8.0, 8.0);
    addClip (bassTrack,  bass,  0.0, 8.0);
    addClip (bassTrack,  bass,  8.0, 8.0);
    addClip (padTrack,   pad,   4.0, 12.0);
    addClip (leadTrack,  lead,  8.0, 8.0);

    // Instrument channels with a pattern, so the channel rack and piano roll are alive.
    project.data.channels.clear();
    project.data.patternLengthSteps = 16;

    auto addChannel = [this] (const juce::String& name, juce::uint32 colour,
                              int waveform, float cutoff, float release)
    {
        Channel channel;
        channel.name = name;
        channel.colour = colour;
        channel.gainDb = -6.0f;
        channel.patch.waveform = waveform;
        channel.patch.cutoff = cutoff;
        channel.patch.release = release;
        channel.patch.levelDb = -9.0f;
        project.data.channels.push_back (channel);
        return (int) project.data.channels.size() - 1;
    };

    const int bassChannel = addChannel ("Bass Synth", 0xff9d7bff, (int) Waveform::saw, 900.0f, 0.15f);
    const int leadChannel = addChannel ("Lead Synth", 0xfff7c948, (int) Waveform::square, 4200.0f, 0.3f);

    const int bassSteps[4] = { 0, 6, 8, 14 };
    const int bassPitches[4] = { 33, 33, 40, 36 };

    for (int i = 0; i < 4; ++i)
    {
        Note note;
        note.step = bassSteps[i];
        note.lengthSteps = 2;
        note.pitch = bassPitches[i];
        note.velocity = 0.9f;
        project.data.channels[(size_t) bassChannel].notes.push_back (note);
    }

    const int leadSteps[8] = { 0, 2, 4, 7, 8, 10, 12, 14 };
    const int leadPitches[8] = { 69, 72, 76, 72, 69, 76, 74, 72 };

    for (int i = 0; i < 8; ++i)
    {
        Note note;
        note.step = leadSteps[i];
        note.lengthSteps = 1;
        note.pitch = leadPitches[i];
        note.velocity = 0.75f;
        project.data.channels[(size_t) leadChannel].notes.push_back (note);
    }

    project.notifyChanged();
    rebuildEngineState();
    refreshUi();
    setStatus ("Demo project loaded for the UI snapshot");
}

//==============================================================================
void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (LoxLookAndFeel::background());

    auto statusArea = getLocalBounds().removeFromBottom (24);
    g.setColour (LoxLookAndFeel::panel().darker (0.2f));
    g.fillRect (statusArea);
    g.setColour (LoxLookAndFeel::outline());
    g.fillRect (statusArea.getX(), statusArea.getY(), statusArea.getWidth(), 1);
}

void MainComponent::resized()
{
    auto bounds = getLocalBounds();

    toolbar.setBounds (bounds.removeFromTop (76));

    auto statusArea = bounds.removeFromBottom (24);
    statusLabel.setBounds (statusArea.reduced (12, 0));

    browser.setBounds (bounds.removeFromLeft (260));

    const int bottomHeight = juce::jlimit (220, 340, bounds.getHeight() / 2);
    auto bottom = bounds.removeFromBottom (bottomHeight);
    auto tabBar = bottom.removeFromTop (28);

    const int tabWidth = 108;

    mixerTab.setBounds (tabBar.removeFromLeft (tabWidth).reduced (2, 3));
    rackTab.setBounds (tabBar.removeFromLeft (tabWidth + 20).reduced (2, 3));
    pianoTab.setBounds (tabBar.removeFromLeft (tabWidth + 20).reduced (2, 3));

    mixer.setBounds (bottom);
    channelRack.setBounds (bottom);
    pianoRoll.setBounds (bottom);

    playlist.setBounds (bounds);
}

void MainComponent::showPanel (int index)
{
    setBottomPanel (index);
}

void MainComponent::setBottomPanel (int index)
{
    activeBottomPanel = juce::jlimit (0, 2, index);

    mixer.setVisible (activeBottomPanel == 0);
    channelRack.setVisible (activeBottomPanel == 1);
    pianoRoll.setVisible (activeBottomPanel == 2);

    mixerTab.setColour (juce::TextButton::buttonColourId,
                        activeBottomPanel == 0 ? LoxLookAndFeel::accentDark() : LoxLookAndFeel::panelRaised());
    rackTab.setColour (juce::TextButton::buttonColourId,
                       activeBottomPanel == 1 ? LoxLookAndFeel::accentDark() : LoxLookAndFeel::panelRaised());
    pianoTab.setColour (juce::TextButton::buttonColourId,
                        activeBottomPanel == 2 ? LoxLookAndFeel::accentDark() : LoxLookAndFeel::panelRaised());
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    const bool cmd = key.getModifiers().isCommandDown();

    if (key == juce::KeyPress::spaceKey)
    {
        engine.togglePlay();
        return true;
    }

    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        playlist.deleteSelection();
        return true;
    }

    if (cmd && key.getKeyCode() == 'S')
    {
        saveProject (key.getModifiers().isShiftDown());
        return true;
    }

    if (cmd && key.getKeyCode() == 'O')   { openProjectDialog(); return true; }
    if (cmd && key.getKeyCode() == 'N')   { newProject(); return true; }
    if (cmd && key.getKeyCode() == 'E')   { exportMix(); return true; }
    if (cmd && key.getKeyCode() == 'D')   { playlist.duplicateSelection(); return true; }
    if (cmd && key.getKeyCode() == 'I')   { importAudioFiles(); return true; }

    return false;
}

} // namespace lox
