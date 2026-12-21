#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "Audio/AudioEngine.h"
#include "Audio/AudioFileCache.h"
#include "Core/ProjectModel.h"
#include "UI/BrowserPanel.h"
#include "UI/ChannelRackPanel.h"
#include "UI/MixerPanel.h"
#include "UI/PianoRollPanel.h"
#include "UI/PlaylistPanel.h"
#include "UI/Toolbar.h"

namespace lox
{

class MainComponent : public juce::AudioAppComponent,
                      public juce::DragAndDropContainer,
                      private juce::ChangeListener,
                      private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    /** Opens the audio device. Skipped by the headless screenshot / self test modes. */
    void startAudio();

    void prepareToPlay (int samplesPerBlockExpected, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo&) override;
    void releaseResources() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    //==============================================================================
    // Project commands (also used by the toolbar and by tests)
    void newProject();
    void openProjectDialog();
    void saveProject (bool saveAs);
    void exportMix();
    void importAudioFiles();
    void addClipFromFile (const juce::File& file, int trackIndex, double startBeats);
    bool loadProject (const juce::File& file, juce::String& errorMessage);
    bool saveProjectTo (const juce::File& file, juce::String& errorMessage);
    bool exportMixTo (const juce::File& file, juce::String& errorMessage);

    //==============================================================================
    // Headless helpers (CI screenshot + self test)
    void loadDemoContent (const juce::File& folder);
    juce::Image createUiSnapshot();

    /** 0 = mixer, 1 = channel rack, 2 = piano roll (used by the screenshots). */
    void showPanel (int index);
    int getNumTracks() const;
    int getTotalClips() const;
    int getNumInstrumentChannels() const;
    int getTotalNotes() const;
    juce::String getStatusMessage() const { return statusMessage; }
    bool hasAudioDevice() const { return audioStarted; }

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    void refreshUi();
    void rebuildEngineState();
    void setStatus (const juce::String& message);
    void updateBrowser();
    juce::String formatPosition (double seconds) const;
    void createNewProjectNow();
    void chooseFileAndOpen();
    void chooseFileAndSave();
    void chooseExportFile();
    void setBottomPanel (int index);

    ProjectModel project;
    AudioFileCache cache;
    AudioEngine engine;

    Toolbar toolbar;
    BrowserPanel browser;
    PlaylistPanel playlist;
    MixerPanel mixer;
    ChannelRackPanel channelRack;
    PianoRollPanel pianoRoll;

    juce::TextButton mixerTab { "MIXER" };
    juce::TextButton rackTab { "CHANNEL RACK" };
    juce::TextButton pianoTab { "PIANO ROLL" };
    int activeBottomPanel = 0;
    juce::TooltipWindow tooltips { this, 700 };
    juce::Label statusLabel;

    double deviceSampleRate = 48000.0;
    bool audioStarted = false;
    juce::String statusMessage;
    juce::File lastUsedFolder;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};

} // namespace lox
