#include "UI/ChannelRackPanel.h"

#include <cmath>

namespace lox
{

//==============================================================================
class ChannelRackPanel::InstrumentPanel : public juce::Component
{
public:
    InstrumentPanel (ProjectModel& p) : project (p)
    {
        addAndMakeVisible (waveformBox);
        waveformBox.addItem ("Saw", 1);
        waveformBox.addItem ("Square", 2);
        waveformBox.addItem ("Sine", 3);
        waveformBox.addItem ("Triangle", 4);
        waveformBox.onChange = [this] { applyPatch(); };

        auto setupSlider = [this] (juce::Slider& slider, double min, double max, double interval,
                                   const juce::String& suffix, const juce::String& tooltip)
        {
            slider.setSliderStyle (juce::Slider::LinearHorizontal);
            slider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 18);
            slider.setRange (min, max, interval);
            slider.setTextValueSuffix (suffix);
            slider.setTooltip (tooltip);
            slider.onValueChange = [this] { applyPatch(); };
            addAndMakeVisible (slider);
        };

        auto addCaption = [this] (juce::Label& label, const juce::String& text)
        {
            label.setText (text, juce::dontSendNotification);
            label.setFont (LoxLookAndFeel::labelFont (9.0f, true));
            label.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
            label.setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (label);
        };

        addCaption (cutoffCaption, "CUTOFF");
        addCaption (resonanceCaption, "RES");
        addCaption (attackCaption, "ATTACK");
        addCaption (decayCaption, "DECAY");
        addCaption (sustainCaption, "SUSTAIN");
        addCaption (releaseCaption, "RELEASE");
        addCaption (levelCaption, "LEVEL");

        setupSlider (cutoffSlider, 60.0, 14000.0, 1.0, " Hz", "Filter cutoff");
        cutoffSlider.setSkewFactor (0.35);
        setupSlider (resonanceSlider, 0.0, 1.0, 0.01, "", "Filter resonance");
        setupSlider (attackSlider, 0.001, 2.0, 0.001, " s", "Attack");
        setupSlider (decaySlider, 0.001, 2.0, 0.001, " s", "Decay");
        setupSlider (sustainSlider, 0.0, 1.0, 0.01, "", "Sustain");
        setupSlider (releaseSlider, 0.001, 4.0, 0.001, " s", "Release");
        setupSlider (levelSlider, -30.0, 0.0, 0.5, " dB", "Instrument level");

        caption.setText ("INSTRUMENT", juce::dontSendNotification);
        caption.setFont (LoxLookAndFeel::labelFont (10.0f, true));
        caption.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
        addAndMakeVisible (caption);
    }

    void setChannel (int index)
    {
        channelIndex = index;
        refresh();
    }

    void refresh()
    {
        const bool valid = channelIndex >= 0 && channelIndex < (int) project.data.channels.size();
        setEnabled (valid);

        if (! valid)
            return;

        const auto& patch = project.data.channels[(size_t) channelIndex].patch;
        waveformBox.setSelectedId (patch.waveform + 1, juce::dontSendNotification);
        cutoffSlider.setValue (patch.cutoff, juce::dontSendNotification);
        resonanceSlider.setValue (patch.resonance, juce::dontSendNotification);
        attackSlider.setValue (patch.attack, juce::dontSendNotification);
        decaySlider.setValue (patch.decay, juce::dontSendNotification);
        sustainSlider.setValue (patch.sustain, juce::dontSendNotification);
        releaseSlider.setValue (patch.release, juce::dontSendNotification);
        levelSlider.setValue (patch.levelDb, juce::dontSendNotification);
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (LoxLookAndFeel::panelAlt());
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 5.0f);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced (8, 6);
        caption.setBounds (bounds.removeFromTop (14));
        bounds.removeFromTop (2);

        waveformBox.setBounds (bounds.removeFromTop (24));
        bounds.removeFromTop (4);

        const int sliderHeight = 23;
        auto placeRow = [&bounds, sliderHeight] (juce::Label& caption, juce::Slider& slider)
        {
            auto row = bounds.removeFromTop (sliderHeight);
            caption.setBounds (row.removeFromLeft (52));
            slider.setBounds (row);
        };

        placeRow (cutoffCaption, cutoffSlider);
        placeRow (resonanceCaption, resonanceSlider);
        bounds.removeFromTop (2);
        placeRow (attackCaption, attackSlider);
        placeRow (decayCaption, decaySlider);
        placeRow (sustainCaption, sustainSlider);
        placeRow (releaseCaption, releaseSlider);
        placeRow (levelCaption, levelSlider);
    }

    void applyPatch()
    {
        if (channelIndex < 0 || channelIndex >= (int) project.data.channels.size())
            return;

        auto& patch = project.data.channels[(size_t) channelIndex].patch;
        patch.waveform = juce::jmax (0, waveformBox.getSelectedId() - 1);
        patch.cutoff = (float) cutoffSlider.getValue();
        patch.resonance = (float) resonanceSlider.getValue();
        patch.attack = (float) attackSlider.getValue();
        patch.decay = (float) decaySlider.getValue();
        patch.sustain = (float) sustainSlider.getValue();
        patch.release = (float) releaseSlider.getValue();
        patch.levelDb = (float) levelSlider.getValue();

        project.notifyChanged();
    }

private:
    ProjectModel& project;
    juce::Label caption;
    juce::Label cutoffCaption, resonanceCaption, attackCaption, decayCaption,
                sustainCaption, releaseCaption, levelCaption;
    juce::ComboBox waveformBox;
    juce::Slider cutoffSlider, resonanceSlider, attackSlider, decaySlider,
                 sustainSlider, releaseSlider, levelSlider;
    int channelIndex = -1;
};

//==============================================================================
ChannelRackPanel::ChannelRackPanel (ProjectModel& p, AudioEngine& e)
    : project (p), engine (e)
{
    title.setText ("CHANNEL RACK", juce::dontSendNotification);
    title.setFont (LoxLookAndFeel::labelFont (11.0f, true));
    title.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    addAndMakeVisible (title);

    addButton.setColour (juce::TextButton::buttonColourId, LoxLookAndFeel::panelRaised());
    addButton.onClick = [this] { addChannel(); };
    addAndMakeVisible (addButton);

    lengthLabel.setText ("STEPS", juce::dontSendNotification);
    lengthLabel.setFont (LoxLookAndFeel::labelFont (10.0f, true));
    lengthLabel.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    addAndMakeVisible (lengthLabel);

    lengthBox.addItem ("16", 1);
    lengthBox.addItem ("32", 2);
    lengthBox.addItem ("64", 3);
    lengthBox.onChange = [this]
    {
        static const int lengths[3] = { 16, 32, 64 };
        project.data.patternLengthSteps = lengths[juce::jlimit (0, 2, lengthBox.getSelectedId() - 1)];
        project.notifyChanged();
    };
    addAndMakeVisible (lengthBox);

    instrumentPanel = std::make_unique<InstrumentPanel> (project);
    addAndMakeVisible (instrumentPanel.get());

    refreshFromProject();
}

ChannelRackPanel::~ChannelRackPanel() = default;

void ChannelRackPanel::setSelectedChannel (int index)
{
    if (selectedChannel == index)
        return;

    selectedChannel = juce::jlimit (0, juce::jmax (0, (int) project.data.channels.size() - 1), index);

    if (instrumentPanel != nullptr)
        instrumentPanel->setChannel (selectedChannel);

    if (onChannelSelected)
        onChannelSelected (selectedChannel);

    repaint();
}

void ChannelRackPanel::refreshFromProject()
{
    const int length = project.data.patternLengthSteps;
    lengthBox.setSelectedId (length == 32 ? 2 : (length == 64 ? 3 : 1), juce::dontSendNotification);

    if (selectedChannel >= (int) project.data.channels.size())
        selectedChannel = juce::jmax (0, (int) project.data.channels.size() - 1);

    if (instrumentPanel != nullptr)
        instrumentPanel->setChannel (selectedChannel);

    resized();
    repaint();
}

void ChannelRackPanel::updateMeters()
{
    repaint();
}

void ChannelRackPanel::addChannel()
{
    const int index = project.addChannel ("Channel " + juce::String ((int) project.data.channels.size() + 1),
                                          ProjectModel::defaultTrackColour ((int) project.data.channels.size() + 2));
    project.notifyChanged();
    setSelectedChannel (index);
}

void ChannelRackPanel::showChannelMenu (int channelIndex)
{
    if (channelIndex < 0 || channelIndex >= (int) project.data.channels.size())
        return;

    juce::PopupMenu menu;
    menu.addItem (1, "Rename channel...");
    menu.addItem (2, "Clear all notes");
    menu.addSeparator();
    menu.addItem (3, "Delete channel", (int) project.data.channels.size() > 1);

    menu.showMenuAsync (juce::PopupMenu::Options(),
                        [safe = juce::Component::SafePointer<ChannelRackPanel> (this), channelIndex] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            if (result == 1)
                            {
                                auto* window = new juce::AlertWindow ("Rename channel", "New name:",
                                                                      juce::MessageBoxIconType::NoIcon);
                                window->addTextEditor ("name", safe->project.data.channels[(size_t) channelIndex].name, {});
                                window->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
                                window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

                                window->enterModalState (true, juce::ModalCallbackFunction::create (
                                    [safe, channelIndex, window] (int dialogResult)
                                    {
                                        const auto name = dialogResult == 1 ? window->getTextEditorContents ("name").trim()
                                                                            : juce::String();
                                        delete window;

                                        if (safe == nullptr || name.isEmpty())
                                            return;

                                        if (channelIndex < (int) safe->project.data.channels.size())
                                        {
                                            safe->project.data.channels[(size_t) channelIndex].name = name;
                                            safe->project.notifyChanged();
                                        }
                                    }), false);
                            }
                            else if (result == 2)
                            {
                                if (channelIndex < (int) safe->project.data.channels.size())
                                {
                                    safe->project.data.channels[(size_t) channelIndex].notes.clear();
                                    safe->project.notifyChanged();
                                }
                            }
                            else if (result == 3)
                            {
                                safe->project.removeChannel (channelIndex);
                                safe->setSelectedChannel (juce::jmax (0, channelIndex - 1));
                            }
                        });
}

int ChannelRackPanel::getChannelAt (juce::Point<int> position) const
{
    if (position.y < topBarHeight)
        return -1;

    const int index = (position.y - topBarHeight) / rowHeight;
    return (index >= 0 && index < (int) project.data.channels.size()) ? index : -1;
}

int ChannelRackPanel::getStepAt (juce::Point<int> position) const
{
    const int steps = project.data.patternLengthSteps;
    const int x = position.x - headerWidth;

    if (x < 0)
        return -1;

    const int step = x / stepWidth;
    return (step >= 0 && step < steps) ? step : -1;
}

juce::Rectangle<int> ChannelRackPanel::stepRectFor (int channelIndex, int step) const
{
    return { headerWidth + step * stepWidth + 2,
             topBarHeight + channelIndex * rowHeight + 10,
             stepWidth - 4, rowHeight - 20 };
}

void ChannelRackPanel::toggleStep (int channelIndex, int step)
{
    if (channelIndex < 0 || channelIndex >= (int) project.data.channels.size())
        return;

    auto& notes = project.data.channels[(size_t) channelIndex].notes;

    // A step that already holds notes clears them; an empty step gets one note.
    bool hadNotes = false;

    for (int i = (int) notes.size() - 1; i >= 0; --i)
    {
        if (notes[(size_t) i].step == step)
        {
            notes.erase (notes.begin() + i);
            hadNotes = true;
        }
    }

    if (hadNotes)
    {
        project.notifyChanged();
        repaint();
        return;
    }

    Note note;
    note.step = step;
    note.lengthSteps = 1;
    note.pitch = 60;
    note.velocity = 0.8f;
    project.addNote (channelIndex, note);
    repaint();
}

void ChannelRackPanel::drawChannelRow (juce::Graphics& g, int index, juce::Rectangle<int> row)
{
    const auto& channel = project.data.channels[(size_t) index];

    g.setColour (index == selectedChannel ? LoxLookAndFeel::panelRaised() : LoxLookAndFeel::panelAlt());
    g.fillRect (row);

    g.setColour (juce::Colour (channel.colour));
    g.fillRect (row.removeFromLeft (4).reduced (0, 6));

    auto info = row.removeFromLeft (headerWidth - 4).reduced (8, 4);

    g.setColour (index == selectedChannel ? LoxLookAndFeel::text() : LoxLookAndFeel::text().withAlpha (0.85f));
    g.setFont (LoxLookAndFeel::labelFont (12.0f, true));
    g.drawFittedText (channel.name, info.removeFromTop (16), juce::Justification::centredLeft, 1);

    // Mute / solo
    auto buttons = info.removeFromTop (18);
    auto muteRect = buttons.removeFromLeft (22).reduced (1);
    auto soloRect = buttons.removeFromLeft (22).reduced (1);

    g.setColour (channel.muted ? LoxLookAndFeel::recordRed() : LoxLookAndFeel::panel().darker (0.2f));
    g.fillRoundedRectangle (muteRect.toFloat(), 3.0f);
    g.setColour (channel.muted ? juce::Colours::white : LoxLookAndFeel::textDim());
    g.setFont (LoxLookAndFeel::labelFont (9.5f, true));
    g.drawText ("M", muteRect, juce::Justification::centred);

    g.setColour (channel.soloed ? LoxLookAndFeel::playhead() : LoxLookAndFeel::panel().darker (0.2f));
    g.fillRoundedRectangle (soloRect.toFloat(), 3.0f);
    g.setColour (channel.soloed ? juce::Colours::black : LoxLookAndFeel::textDim());
    g.drawText ("S", soloRect, juce::Justification::centred);

    // Level meter
    auto meterRect = info.removeFromLeft (juce::jmax (0, info.getWidth() - 4)).reduced (2, 6);
    const float level = engine.getChannelPeak (index);
    g.setColour (LoxLookAndFeel::panel().darker (0.35f));
    g.fillRoundedRectangle (meterRect.toFloat(), 2.0f);
    const float proportion = MeterComponent::levelToProportion (level);

    if (proportion > 0.001f)
    {
        auto filled = meterRect.toFloat().withWidth (meterRect.getWidth() * proportion);
        g.setColour (juce::Colour (channel.colour).withAlpha (0.9f));
        g.fillRoundedRectangle (filled, 2.0f);
    }

    // Steps
    const int steps = project.data.patternLengthSteps;

    for (int step = 0; step < steps; ++step)
    {
        auto rect = stepRectFor (index, step);

        bool active = false;
        float velocity = 0.0f;

        for (const auto& note : channel.notes)
        {
            if (note.step == step)
            {
                active = true;
                velocity = juce::jmax (velocity, note.velocity);
            }
        }

        const bool beatStart = (step % 4) == 0;

        g.setColour (active ? juce::Colour (channel.colour).withAlpha (0.35f + 0.65f * velocity)
                            : (beatStart ? LoxLookAndFeel::panel().darker (0.1f)
                                         : LoxLookAndFeel::panel().darker (0.25f)));
        g.fillRoundedRectangle (rect.toFloat(), 3.0f);

        if (active)
        {
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.drawRoundedRectangle (rect.toFloat().reduced (0.5f), 3.0f, 1.0f);
        }
    }

    g.setColour (LoxLookAndFeel::outline().withAlpha (0.6f));
    g.fillRect (row.getX() - (headerWidth - 4), row.getBottom(), getWidth(), 1);
}

void ChannelRackPanel::paint (juce::Graphics& g)
{
    g.setColour (LoxLookAndFeel::panel().darker (0.1f));
    g.fillRect (getLocalBounds());

    auto content = getLocalBounds().withTrimmedTop (topBarHeight);

    const int numChannels = (int) project.data.channels.size();

    for (int i = 0; i < numChannels; ++i)
    {
        auto row = juce::Rectangle<int> (0, topBarHeight + i * rowHeight, getWidth() - 236, rowHeight);
        drawChannelRow (g, i, row);
    }

    if (numChannels == 0)
    {
        g.setColour (LoxLookAndFeel::textDim());
        g.setFont (LoxLookAndFeel::labelFont (12.0f));
        g.drawText ("No instrument channels yet - press + CHANNEL", content.reduced (16),
                    juce::Justification::centredLeft, false);
    }

    g.setColour (LoxLookAndFeel::outline());
    g.fillRect (0, topBarHeight - 1, getWidth(), 1);
}

void ChannelRackPanel::resized()
{
    auto bounds = getLocalBounds();
    auto top = bounds.removeFromTop (topBarHeight);

    title.setBounds (top.removeFromLeft (120).reduced (10, 0));
    addButton.setBounds (top.removeFromLeft (96).reduced (0, 3));
    top.removeFromLeft (10);
    lengthLabel.setBounds (top.removeFromLeft (40));
    lengthBox.setBounds (top.removeFromLeft (62).reduced (0, 3));

    if (instrumentPanel != nullptr)
        instrumentPanel->setBounds (getWidth() - 232, topBarHeight, 228, getHeight() - topBarHeight - 4);
}

void ChannelRackPanel::mouseDown (const juce::MouseEvent& e)
{
    const int channelIndex = getChannelAt (e.getPosition());

    if (channelIndex < 0)
        return;

    const int step = getStepAt (e.getPosition());

    if (step >= 0)
    {
        toggleStep (channelIndex, step);
        return;
    }

    if (e.x < headerWidth)
    {
        setSelectedChannel (channelIndex);

        auto rowTop = topBarHeight + channelIndex * rowHeight;
        auto buttons = juce::Rectangle<int> (8, rowTop + 20, 44, 18);

        if (buttons.withWidth (22).contains (e.getPosition()))
        {
            auto& channel = project.data.channels[(size_t) channelIndex];
            channel.muted = ! channel.muted;
            project.notifyChanged();
            return;
        }

        if (buttons.withTrimmedLeft (22).contains (e.getPosition()))
        {
            auto& channel = project.data.channels[(size_t) channelIndex];
            channel.soloed = ! channel.soloed;
            project.notifyChanged();
            return;
        }

        if (e.mods.isPopupMenu())
            showChannelMenu (channelIndex);
    }
}

} // namespace lox
