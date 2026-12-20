#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

#include "Audio/AudioEngine.h"
#include "Core/ProjectModel.h"
#include "UI/MeterComponent.h"

namespace lox
{

/** Bottom mixer: one strip per track plus a master strip. */
class MixerPanel : public juce::Component
{
public:
    MixerPanel (ProjectModel& project, AudioEngine& engine);
    ~MixerPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refreshFromProject();
    void updateMeters();

private:
    class ChannelStrip;
    class MasterStrip;

    ProjectModel& project;
    AudioEngine& engine;

    juce::Label title;
    juce::Viewport viewport;
    juce::Component stripHolder;
    std::unique_ptr<MasterStrip> masterStrip;
    std::vector<std::unique_ptr<ChannelStrip>> strips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerPanel)
};

} // namespace lox
