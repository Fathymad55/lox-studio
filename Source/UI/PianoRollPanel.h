#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

#include "Audio/AudioEngine.h"
#include "Core/ProjectModel.h"
#include "UI/LoxLookAndFeel.h"

namespace lox
{

/** Piano Roll: notes of the selected instrument channel, drawn on a pitch x step grid. */
class PianoRollPanel : public juce::Component
{
public:
    PianoRollPanel (ProjectModel& project, AudioEngine& engine);
    ~PianoRollPanel() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    void refreshFromProject();
    void setChannel (int index);
    void setPlayheadSeconds (double seconds);

    std::function<void()> onProjectEdited;

    static constexpr int headerHeight = 28;
    static constexpr int keyboardWidth = 56;
    static constexpr int rowHeight = 12;
    static constexpr int stepWidth = 26;
    static constexpr int velocityLaneHeight = 40;
    static constexpr int highestPitch = 84;   // C6 at the top

private:
    int pitchForY (int y) const;
    int stepForX (int x) const;
    juce::Rectangle<int> rectForNote (int pitch, int step, int lengthSteps) const;
    int findNoteAt (juce::Point<int> position) const;
    void addNoteAt (int pitch, int step);
    void deleteNote (int noteIndex);
    void showChannelMenu();

    ProjectModel& project;
    AudioEngine& engine;

    int channelIndex = 0;
    int topPitch = 84;
    int scrollSteps = 0;
    int selectedNote = -1;
    int draggingNote = -1;
    int dragStartStep = 0;
    int dragStartPitch = 0;
    bool draggingVelocity = false;
    double playheadSeconds = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PianoRollPanel)
};

} // namespace lox
