#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "Audio/AudioEngine.h"
#include "Core/ProjectModel.h"
#include "UI/LoxLookAndFeel.h"
#include "UI/MeterComponent.h"

namespace lox
{

/** Channel Rack: one row per instrument channel with a 16/32/64 step sequencer. */
class ChannelRackPanel : public juce::Component
{
public:
    ChannelRackPanel (ProjectModel& project, AudioEngine& engine);
    ~ChannelRackPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

    void refreshFromProject();
    void updateMeters();

    int getSelectedChannel() const noexcept { return selectedChannel; }
    void setSelectedChannel (int index);

    std::function<void (int)> onChannelSelected;
    std::function<void()> onProjectEdited;

    static constexpr int rowHeight = 44;
    static constexpr int headerWidth = 214;
    static constexpr int stepWidth = 26;
    static constexpr int topBarHeight = 30;

private:
    class InstrumentPanel;

    void drawChannelRow (juce::Graphics&, int index, juce::Rectangle<int> row);
    juce::Rectangle<int> stepRectFor (int channelIndex, int step) const;
    void toggleStep (int channelIndex, int step);
    int getChannelAt (juce::Point<int> position) const;
    int getStepAt (juce::Point<int> position) const;
    void showChannelMenu (int channelIndex);
    void addChannel();

    ProjectModel& project;
    AudioEngine& engine;

    juce::Label title;
    juce::TextButton addButton { "+ CHANNEL" };
    juce::ComboBox lengthBox;
    juce::Label lengthLabel;
    std::unique_ptr<InstrumentPanel> instrumentPanel;

    int selectedChannel = 0;
    int scrollRow = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChannelRackPanel)
};

} // namespace lox
