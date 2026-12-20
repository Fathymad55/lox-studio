#include "UI/MixerPanel.h"

#include "UI/LoxLookAndFeel.h"

namespace lox
{

//==============================================================================
class MixerPanel::ChannelStrip : public juce::Component
{
public:
    ChannelStrip (ProjectModel& p, AudioEngine& e, int trackIndex)
        : project (p), engine (e), index (trackIndex)
    {
        name.setFont (LoxLookAndFeel::labelFont (11.5f, true));
        name.setColour (juce::Label::textColourId, LoxLookAndFeel::text());
        name.setJustificationType (juce::Justification::centred);
        name.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (name);

        pan.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        pan.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        pan.setRange (-1.0, 1.0, 0.01);
        pan.setTooltip ("Pan");
        pan.onValueChange = [this]
        {
            if (index < project.getNumTracks())
            {
                project.getTrack (index).pan = (float) pan.getValue();
                project.notifyChanged();
            }
        };
        addAndMakeVisible (pan);

        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 18);
        fader.setRange (-60.0, 6.0, 0.1);
        fader.setSkewFactor (0.6);
        fader.setTooltip ("Track volume");
        fader.onValueChange = [this]
        {
            if (index < project.getNumTracks())
            {
                project.getTrack (index).gainDb = (float) fader.getValue();
                project.notifyChanged();
            }
        };
        addAndMakeVisible (fader);

        addAndMakeVisible (meter);

        mute.setButtonText ("M");
        mute.setColour (juce::TextButton::buttonColourId, LoxLookAndFeel::panelRaised());
        mute.setColour (juce::TextButton::buttonOnColourId, LoxLookAndFeel::recordRed());
        mute.setClickingTogglesState (true);
        mute.setWantsKeyboardFocus (false);
        mute.onClick = [this]
        {
            if (index < project.getNumTracks())
            {
                project.getTrack (index).muted = mute.getToggleState();
                project.notifyChanged();
            }
        };
        addAndMakeVisible (mute);

        solo.setButtonText ("S");
        solo.setColour (juce::TextButton::buttonColourId, LoxLookAndFeel::panelRaised());
        solo.setColour (juce::TextButton::buttonOnColourId, LoxLookAndFeel::playhead());
        solo.setClickingTogglesState (true);
        solo.setWantsKeyboardFocus (false);
        solo.onClick = [this]
        {
            if (index < project.getNumTracks())
            {
                project.getTrack (index).soloed = solo.getToggleState();
                project.notifyChanged();
            }
        };
        addAndMakeVisible (solo);
    }

    void setTrackIndex (int newIndex)
    {
        index = newIndex;
        refresh();
    }

    void refresh()
    {
        if (index < 0 || index >= project.getNumTracks())
            return;

        const auto& track = project.getTrack (index);

        if (name.getText() != track.name)
            name.setText (track.name, juce::dontSendNotification);

        fader.setValue (track.gainDb, juce::dontSendNotification);
        pan.setValue (track.pan, juce::dontSendNotification);
        mute.setToggleState (track.muted, juce::dontSendNotification);
        solo.setToggleState (track.soloed, juce::dontSendNotification);
        meter.setBarColour (juce::Colour (track.colour));
        repaint();
    }

    void updateMeter()
    {
        meter.setLevel (engine.getTrackPeak (index));
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (LoxLookAndFeel::panelAlt());
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 5.0f);

        if (index >= 0 && index < project.getNumTracks())
        {
            g.setColour (juce::Colour (project.getTrack (index).colour));
            g.fillRoundedRectangle (juce::Rectangle<float> (6.0f, 4.0f, (float) getWidth() - 12.0f, 3.0f), 1.5f);
        }
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced (4, 6);

        bounds.removeFromTop (4);
        name.setBounds (bounds.removeFromTop (16));
        bounds.removeFromTop (2);

        auto panArea = bounds.removeFromTop (44).withSizeKeepingCentre (44, 44);
        pan.setBounds (panArea);

        bounds.removeFromTop (2);

        auto buttons = bounds.removeFromBottom (22);
        mute.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (2, 0));
        solo.setBounds (buttons.reduced (2, 0));

        bounds.removeFromBottom (4);

        meter.setBounds (bounds.removeFromRight (10).reduced (1, 4));
        bounds.removeFromRight (4);
        fader.setBounds (bounds);
    }

    ProjectModel& project;
    AudioEngine& engine;
    int index;

    juce::Label name;
    juce::Slider fader, pan;
    juce::TextButton mute { "M" }, solo { "S" };
    MeterComponent meter { true };
};

//==============================================================================
class MixerPanel::MasterStrip : public juce::Component
{
public:
    MasterStrip (ProjectModel& p, AudioEngine& e) : project (p), engine (e)
    {
        name.setText ("MASTER", juce::dontSendNotification);
        name.setFont (LoxLookAndFeel::labelFont (11.5f, true));
        name.setColour (juce::Label::textColourId, LoxLookAndFeel::accent());
        name.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (name);

        fader.setSliderStyle (juce::Slider::LinearVertical);
        fader.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 18);
        fader.setRange (0.0, 1.0, 0.01);
        fader.setTooltip ("Master volume");
        fader.onValueChange = [this]
        {
            project.data.masterGain = (float) fader.getValue();
            project.notifyChanged();
        };
        addAndMakeVisible (fader);

        addAndMakeVisible (meterLeft);
        addAndMakeVisible (meterRight);
    }

    void refresh()
    {
        fader.setValue (project.data.masterGain, juce::dontSendNotification);
    }

    void updateMeters()
    {
        meterLeft.setLevel (engine.getMasterPeak (0));
        meterRight.setLevel (engine.getMasterPeak (1));
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (LoxLookAndFeel::panelRaised());
        g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 5.0f);

        g.setColour (LoxLookAndFeel::accent());
        g.fillRoundedRectangle (juce::Rectangle<float> (6.0f, 4.0f, (float) getWidth() - 12.0f, 3.0f), 1.5f);
    }

    void resized() override
    {
        auto bounds = getLocalBounds().reduced (4, 6);
        bounds.removeFromTop (4);
        name.setBounds (bounds.removeFromTop (16));
        bounds.removeFromTop (48);   // keeps the master fader aligned with the track faders

        auto meterArea = bounds.removeFromRight (22);
        meterLeft.setBounds (meterArea.removeFromLeft (8).reduced (1, 4));
        meterRight.setBounds (meterArea.reduced (1, 4));

        fader.setBounds (bounds);
    }

    ProjectModel& project;
    AudioEngine& engine;
    juce::Label name;
    juce::Slider fader;
    MeterComponent meterLeft { true }, meterRight { true };
};

//==============================================================================
MixerPanel::MixerPanel (ProjectModel& p, AudioEngine& e)
    : project (p), engine (e)
{
    title.setText ("MIXER", juce::dontSendNotification);
    title.setFont (LoxLookAndFeel::labelFont (11.0f, true));
    title.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    addAndMakeVisible (title);

    viewport.setViewedComponent (&stripHolder, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);

    masterStrip = std::make_unique<MasterStrip> (project, engine);
    addAndMakeVisible (masterStrip.get());

    refreshFromProject();
}

MixerPanel::~MixerPanel()
{
    viewport.setViewedComponent (nullptr, false);
}

void MixerPanel::refreshFromProject()
{
    const int numTracks = project.getNumTracks();

    if ((int) strips.size() != numTracks)
    {
        strips.clear();

        for (int i = 0; i < numTracks; ++i)
        {
            auto strip = std::make_unique<ChannelStrip> (project, engine, i);
            stripHolder.addAndMakeVisible (strip.get());
            strips.push_back (std::move (strip));
        }
    }

    for (int i = 0; i < (int) strips.size(); ++i)
    {
        strips[(size_t) i]->setTrackIndex (i);
        strips[(size_t) i]->refresh();
    }

    masterStrip->refresh();
    resized();
    repaint();
}

void MixerPanel::updateMeters()
{
    for (auto& strip : strips)
        strip->updateMeter();

    masterStrip->updateMeters();
}

void MixerPanel::paint (juce::Graphics& g)
{
    g.setColour (LoxLookAndFeel::panel().darker (0.1f));
    g.fillRect (getLocalBounds());

    g.setColour (LoxLookAndFeel::outline());
    g.fillRect (0, 0, getWidth(), 1);
}

void MixerPanel::resized()
{
    auto bounds = getLocalBounds();
    title.setBounds (bounds.removeFromTop (20).reduced (12, 0));

    auto masterArea = bounds.removeFromRight (104);
    masterStrip->setBounds (masterArea.reduced (4, 4));

    viewport.setBounds (bounds);
    stripHolder.setSize (juce::jmax (viewport.getWidth(), (int) strips.size() * 96), bounds.getHeight());

    auto stripArea = stripHolder.getLocalBounds();

    for (auto& strip : strips)
        strip->setBounds (stripArea.removeFromLeft (96).reduced (2, 2));
}

} // namespace lox
