#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

#include "UI/LoxLookAndFeel.h"
#include "UI/MeterComponent.h"

namespace lox
{

/** Top bar: project actions, transport, tempo, master section. */
class Toolbar : public juce::Component
{
public:
    Toolbar();
    ~Toolbar() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void()> onNew, onOpen, onSave, onSaveAs, onExport, onAudioSettings;
    std::function<void()> onPlayToggle, onStop, onLoopToggle, onMetronomeToggle;
    std::function<void (double)> onBpmChanged;
    std::function<void (int, int)> onTimeSigChanged;
    std::function<void (float)> onMasterGainChanged;

    void setTransport (bool playing, bool loop, bool metronome);
    void setPositionText (const juce::String& text);
    void setCpu (double cpuProportion);
    void setBpm (double bpm);
    void setTimeSig (int numerator, int denominator);
    void setMasterGain (float gain);
    void setProjectName (const juce::String& name, bool modified);
    void setMasterLevels (float left, float right);

private:
    void showSaveAsMenu();

    juce::Label projectName, positionLabel, cpuLabel, bpmCaption, masterCaption;
    IconButton newButton { IconButton::Icon::newProject, "New project (Ctrl+N)" };
    IconButton openButton { IconButton::Icon::openProject, "Open project (Ctrl+O)" };
    IconButton saveButton { IconButton::Icon::saveProject, "Save project (Ctrl+S) - right-click for Save As" };
    IconButton exportButton { IconButton::Icon::exportMix, "Export the mix to a WAV file (Ctrl+E)" };
    IconButton stopButton { IconButton::Icon::stop, "Stop (Space)" };
    IconButton playButton { IconButton::Icon::play, "Play / pause (Space)" };
    IconButton loopButton { IconButton::Icon::loop, "Loop the loop region" };
    IconButton metroButton { IconButton::Icon::metronome, "Metronome click" };
    IconButton settingsButton { IconButton::Icon::settings, "Audio device settings" };

    juce::Slider bpmSlider;
    juce::ComboBox timeSigBox;
    juce::Slider masterSlider;
    MeterComponent masterMeterLeft { true };
    MeterComponent masterMeterRight { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Toolbar)
};

} // namespace lox
