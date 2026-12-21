#include "UI/PianoRollPanel.h"

#include <cmath>

namespace lox
{

namespace
{
    juce::String noteName (int pitch)
    {
        static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String (names[((pitch % 12) + 12) % 12]) + juce::String (pitch / 12 - 1);
    }

    bool isBlackKey (int pitch)
    {
        const int n = ((pitch % 12) + 12) % 12;
        return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
    }
}

//==============================================================================
PianoRollPanel::PianoRollPanel (ProjectModel& p, AudioEngine& e)
    : project (p), engine (e)
{
    setWantsKeyboardFocus (false);
}

void PianoRollPanel::setChannel (int index)
{
    channelIndex = index;
    selectedNote = -1;
    scrollSteps = 0;
    refreshFromProject();
}

void PianoRollPanel::refreshFromProject()
{
    if (channelIndex >= (int) project.data.channels.size())
        channelIndex = juce::jmax (0, (int) project.data.channels.size() - 1);

    // Keep the channel's notes in view: centre the visible pitch range on them.
    int lowest = 127;
    int highest = 0;

    if (channelIndex >= 0 && channelIndex < (int) project.data.channels.size())
    {
        for (const auto& note : project.data.channels[(size_t) channelIndex].notes)
        {
            lowest = juce::jmin (lowest, note.pitch);
            highest = juce::jmax (highest, note.pitch);
        }
    }

    const int visibleRows = juce::jmax (8, (getHeight() - headerHeight - velocityLaneHeight) / rowHeight);

    if (lowest <= highest)
        topPitch = juce::jlimit (12, 120, highest + juce::jmax (2, visibleRows / 4));
    else
        topPitch = juce::jlimit (12, 120, 72);

    repaint();
}

void PianoRollPanel::setPlayheadSeconds (double seconds)
{
    const int oldX = (int) std::round (playheadSeconds * 0.0);

    juce::ignoreUnused (oldX);
    playheadSeconds = seconds;

    const int x = keyboardWidth + (int) std::round ((seconds * project.data.bpm / 60.0
                                                      * (double) project.data.stepsPerBeat) * stepWidth) - scrollSteps * stepWidth;

    if (x >= keyboardWidth && x < getWidth())
        repaint (x - 2, headerHeight, 6, getHeight() - headerHeight - velocityLaneHeight);
}

int PianoRollPanel::pitchForY (int y) const
{
    return topPitch - (y - headerHeight) / rowHeight;
}

int PianoRollPanel::stepForX (int x) const
{
    return (x - keyboardWidth) / stepWidth + scrollSteps;
}

juce::Rectangle<int> PianoRollPanel::rectForNote (int pitch, int step, int lengthSteps) const
{
    return { keyboardWidth + (step - scrollSteps) * stepWidth,
             headerHeight + (topPitch - pitch) * rowHeight,
             juce::jmax (stepWidth / 2, lengthSteps * stepWidth),
             rowHeight };
}

int PianoRollPanel::findNoteAt (juce::Point<int> position) const
{
    if (channelIndex < 0 || channelIndex >= (int) project.data.channels.size())
        return -1;

    const auto& notes = project.data.channels[(size_t) channelIndex].notes;

    for (int i = (int) notes.size() - 1; i >= 0; --i)
        if (rectForNote (notes[(size_t) i].pitch, notes[(size_t) i].step, notes[(size_t) i].lengthSteps)
              .contains (position))
            return i;

    return -1;
}

void PianoRollPanel::addNoteAt (int pitch, int step)
{
    if (channelIndex < 0 || channelIndex >= (int) project.data.channels.size())
        return;

    Note note;
    note.step = juce::jlimit (0, project.data.patternLengthSteps - 1, step);
    note.lengthSteps = 1;
    note.pitch = juce::jlimit (24, 96, pitch);
    note.velocity = 0.8f;

    project.addNote (channelIndex, note);
}

void PianoRollPanel::deleteNote (int noteIndex)
{
    if (channelIndex < 0 || channelIndex >= (int) project.data.channels.size())
        return;

    project.removeNote (channelIndex, noteIndex);
    selectedNote = -1;
}

void PianoRollPanel::showChannelMenu()
{
    juce::PopupMenu menu;

    for (int i = 0; i < (int) project.data.channels.size(); ++i)
        menu.addItem (i + 1, project.data.channels[(size_t) i].name, true, i == channelIndex);

    menu.showMenuAsync (juce::PopupMenu::Options(),
                        [safe = juce::Component::SafePointer<PianoRollPanel> (this)] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            safe->setChannel (result - 1);
                        });
}

//==============================================================================
void PianoRollPanel::paint (juce::Graphics& g)
{
    g.fillAll (LoxLookAndFeel::panel().darker (0.12f));

    const bool validChannel = channelIndex >= 0 && channelIndex < (int) project.data.channels.size();
    const int steps = project.data.patternLengthSteps;

    // Header
    {
        auto header = getLocalBounds().removeFromTop (headerHeight);
        g.setColour (LoxLookAndFeel::panel().darker (0.2f));
        g.fillRect (header);

        g.setColour (LoxLookAndFeel::textDim());
        g.setFont (LoxLookAndFeel::labelFont (11.0f, true));
        g.drawText ("PIANO ROLL", header.reduced (10, 0).removeFromLeft (90), juce::Justification::centredLeft);

        g.setColour (LoxLookAndFeel::accent());
        g.drawText (validChannel ? project.data.channels[(size_t) channelIndex].name : juce::String ("no channel"),
                    header.reduced (100, 0).removeFromLeft (160), juce::Justification::centredLeft);

        g.setColour (LoxLookAndFeel::textDim());
        g.setFont (LoxLookAndFeel::labelFont (10.0f));
        g.drawText ("click: add note   drag: move   right-click: delete   wheel: scroll",
                    header.reduced (10, 0), juce::Justification::centredRight);

        g.setColour (LoxLookAndFeel::outline());
        g.fillRect (0, header.getBottom() - 1, getWidth(), 1);
    }

    const int gridBottom = getHeight() - velocityLaneHeight;
    const int visibleRows = juce::jmax (1, (gridBottom - headerHeight) / rowHeight);

    // Rows and keyboard
    for (int row = 0; row < visibleRows; ++row)
    {
        const int pitch = topPitch - row;
        const int y = headerHeight + row * rowHeight;

        const bool black = isBlackKey (pitch);
        g.setColour (black ? LoxLookAndFeel::background().brighter (0.02f)
                           : LoxLookAndFeel::panel().brighter (0.03f));
        g.fillRect (keyboardWidth, y, getWidth() - keyboardWidth, rowHeight);

        g.setColour (black ? juce::Colour (0xff15181c) : juce::Colour (0xffdfe4ea));
        g.fillRect (0, y, keyboardWidth, rowHeight - 1);

        if (pitch % 12 == 0)
        {
            g.setColour (juce::Colour (0xff20242a));
            g.setFont (LoxLookAndFeel::labelFont (8.5f, true));
            g.drawText (noteName (pitch), juce::Rectangle<int> (2, y, keyboardWidth - 4, rowHeight),
                        juce::Justification::centredRight);

            g.setColour (LoxLookAndFeel::outline().withAlpha (0.8f));
            g.fillRect (keyboardWidth, y, getWidth() - keyboardWidth, 1);
        }
        else
        {
            g.setColour (LoxLookAndFeel::outline().withAlpha (0.18f));
            g.fillRect (keyboardWidth, y + rowHeight - 1, getWidth() - keyboardWidth, 1);
        }
    }

    // Step grid
    for (int step = 0; step <= steps; ++step)
    {
        const int x = keyboardWidth + (step - scrollSteps) * stepWidth;

        if (x < keyboardWidth || x > getWidth())
            continue;

        const bool beat = (step % project.data.stepsPerBeat) == 0;
        g.setColour (LoxLookAndFeel::outline().withAlpha (beat ? 0.55f : 0.18f));
        g.fillRect (x, headerHeight, 1, gridBottom - headerHeight);
    }

    // Notes
    if (validChannel)
    {
        const auto& channel = project.data.channels[(size_t) channelIndex];
        const juce::Colour colour (channel.colour);

        for (int i = 0; i < (int) channel.notes.size(); ++i)
        {
            const auto& note = channel.notes[(size_t) i];
            auto rect = rectForNote (note.pitch, note.step, note.lengthSteps);

            if (rect.getRight() < keyboardWidth || rect.getX() > getWidth())
                continue;

            rect = rect.reduced (1, 1);
            g.setColour (colour.withAlpha (0.35f + 0.6f * note.velocity));
            g.fillRoundedRectangle (rect.toFloat(), 2.5f);

            if (i == selectedNote)
            {
                g.setColour (juce::Colours::white);
                g.drawRoundedRectangle (rect.toFloat(), 2.5f, 1.4f);
            }
        }
    }

    // Velocity lane
    {
        auto lane = juce::Rectangle<int> (0, gridBottom, getWidth(), velocityLaneHeight);
        g.setColour (LoxLookAndFeel::panel().darker (0.25f));
        g.fillRect (lane);
        g.setColour (LoxLookAndFeel::outline());
        g.fillRect (lane.getX(), lane.getY(), lane.getWidth(), 1);

        g.setColour (LoxLookAndFeel::textDim());
        g.setFont (LoxLookAndFeel::labelFont (9.5f, true));
        g.drawText ("VELOCITY", lane.reduced (8, 2).removeFromTop (12), juce::Justification::centredLeft);

        if (validChannel)
        {
            const auto& channel = project.data.channels[(size_t) channelIndex];
            const juce::Colour colour (channel.colour);

            for (const auto& note : channel.notes)
            {
                const int x = keyboardWidth + (note.step - scrollSteps) * stepWidth;

                if (x < keyboardWidth - stepWidth || x > getWidth())
                    continue;

                const int height = (int) std::round ((double) note.velocity * (velocityLaneHeight - 12));
                g.setColour (colour.withAlpha (0.85f));
                g.fillRect (x + 3, lane.getBottom() - 3 - height, stepWidth - 6, height);
            }
        }
    }

    // Playhead
    {
        const int x = keyboardWidth + (int) std::round ((playheadSeconds * project.data.bpm / 60.0
                                                          * (double) project.data.stepsPerBeat) * stepWidth)
                        - scrollSteps * stepWidth;

        if (x >= keyboardWidth && x < getWidth())
        {
            g.setColour (LoxLookAndFeel::playhead());
            g.fillRect (x, headerHeight, 2, getHeight() - headerHeight);
        }
    }
}

void PianoRollPanel::resized()
{
    repaint();
}

//==============================================================================
void PianoRollPanel::mouseDown (const juce::MouseEvent& e)
{
    if (e.y < headerHeight)
    {
        if (e.mods.isPopupMenu())
            showChannelMenu();

        return;
    }

    const int gridBottom = getHeight() - velocityLaneHeight;

    if (channelIndex < 0 || channelIndex >= (int) project.data.channels.size())
        return;

    const int noteIndex = findNoteAt (e.getPosition());

    if (e.y >= gridBottom)
    {
        // Velocity lane: set the velocity of the note under the pointer.
        const auto& notes = project.data.channels[(size_t) channelIndex].notes;
        const double velocity = juce::jlimit (0.05, 1.0, (double) (gridBottom + velocityLaneHeight - 3 - e.y)
                                                        / (double) (velocityLaneHeight - 12));

        for (size_t i = 0; i < notes.size(); ++i)
        {
            const int x = keyboardWidth + (notes[i].step - scrollSteps) * stepWidth;

            if (e.x >= x && e.x < x + stepWidth)
            {
                project.data.channels[(size_t) channelIndex].notes[i].velocity = (float) velocity;
                project.notifyChanged();
                draggingVelocity = true;
                selectedNote = (int) i;
                repaint();
                return;
            }
        }

        return;
    }

    if (noteIndex >= 0)
    {
        if (e.mods.isPopupMenu())
        {
            deleteNote (noteIndex);
            return;
        }

        selectedNote = noteIndex;
        draggingNote = noteIndex;
        dragStartStep = project.data.channels[(size_t) channelIndex].notes[(size_t) noteIndex].step;
        dragStartPitch = project.data.channels[(size_t) channelIndex].notes[(size_t) noteIndex].pitch;
        repaint();
        return;
    }

    if (e.x >= keyboardWidth && ! e.mods.isPopupMenu())
    {
        const int pitch = pitchForY (e.y);
        const int step = stepForX (e.x);

        if (step >= 0 && step < project.data.patternLengthSteps && pitch >= 24 && pitch <= 96)
        {
            addNoteAt (pitch, step);
            selectedNote = (int) project.data.channels[(size_t) channelIndex].notes.size() - 1;
            repaint();
        }
    }
}

void PianoRollPanel::mouseDrag (const juce::MouseEvent& e)
{
    if (channelIndex < 0 || channelIndex >= (int) project.data.channels.size())
        return;

    auto& notes = project.data.channels[(size_t) channelIndex].notes;

    if (draggingVelocity)
    {
        const int gridBottom = getHeight() - velocityLaneHeight;
        const double velocity = juce::jlimit (0.05, 1.0, (double) (gridBottom + velocityLaneHeight - 3 - e.y)
                                                        / (double) (velocityLaneHeight - 12));

        if (selectedNote >= 0 && selectedNote < (int) notes.size())
        {
            notes[(size_t) selectedNote].velocity = (float) velocity;
            project.notifyChanged();
            repaint();
        }

        return;
    }

    if (draggingNote < 0 || draggingNote >= (int) notes.size())
        return;

    const int stepDelta = (int) std::round ((double) e.getDistanceFromDragStartX() / (double) stepWidth);
    const int pitchDelta = (int) std::round ((double) e.getDistanceFromDragStartY() / (double) rowHeight);

    auto& note = notes[(size_t) draggingNote];
    const int newStep = juce::jlimit (0, project.data.patternLengthSteps - 1, dragStartStep + stepDelta);
    const int newPitch = juce::jlimit (24, 96, dragStartPitch - pitchDelta);

    if (note.step != newStep || note.pitch != newPitch)
    {
        note.step = newStep;
        note.pitch = newPitch;
        project.notifyChanged();
        repaint();
    }
}

void PianoRollPanel::mouseUp (const juce::MouseEvent&)
{
    draggingNote = -1;
    draggingVelocity = false;
}

void PianoRollPanel::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (e.mods.isShiftDown())
    {
        const int steps = project.data.patternLengthSteps;
        const int visibleSteps = juce::jmax (1, (getWidth() - keyboardWidth) / stepWidth);
        const int maxScroll = juce::jmax (0, steps - visibleSteps);

        if (wheel.deltaY < 0.0f)
            scrollSteps = juce::jmin (maxScroll, scrollSteps + 2);
        else
            scrollSteps = juce::jmax (0, scrollSteps - 2);
    }
    else
    {
        if (wheel.deltaY < 0.0f)
            topPitch = juce::jmin (120, topPitch + 2);
        else
            topPitch = juce::jmax (12, topPitch - 2);
    }

    repaint();
}

} // namespace lox
