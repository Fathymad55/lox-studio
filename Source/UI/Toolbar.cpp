#include "UI/Toolbar.h"

namespace lox
{

Toolbar::Toolbar()
{
    addAndMakeVisible (newButton);
    addAndMakeVisible (openButton);
    addAndMakeVisible (saveButton);
    addAndMakeVisible (exportButton);
    addAndMakeVisible (stopButton);
    addAndMakeVisible (playButton);
    addAndMakeVisible (loopButton);
    addAndMakeVisible (metroButton);
    addAndMakeVisible (settingsButton);

    newButton.onClick = [this] { if (onNew) onNew(); };
    openButton.onClick = [this] { if (onOpen) onOpen(); };
    saveButton.onClick = [this] { if (onSave) onSave(); };
    exportButton.onClick = [this] { if (onExport) onExport(); };
    stopButton.onClick = [this] { if (onStop) onStop(); };
    playButton.onClick = [this] { if (onPlayToggle) onPlayToggle(); };
    loopButton.onClick = [this] { if (onLoopToggle) onLoopToggle(); };
    metroButton.onClick = [this] { if (onMetronomeToggle) onMetronomeToggle(); };
    settingsButton.onClick = [this] { if (onAudioSettings) onAudioSettings(); };

    saveButton.addMouseListener (this, true);

    projectName.setText ("Untitled", juce::dontSendNotification);
    projectName.setFont (LoxLookAndFeel::labelFont (12.5f, true));
    projectName.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    projectName.setJustificationType (juce::Justification::centredLeft);
    projectName.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (projectName);

    positionLabel.setText ("001:01:000", juce::dontSendNotification);
    positionLabel.setFont (juce::Font (juce::Font::getDefaultMonospacedFontName(), 21.0f, juce::Font::bold));
    positionLabel.setColour (juce::Label::textColourId, LoxLookAndFeel::accent());
    positionLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (positionLabel);

    bpmCaption.setText ("BPM", juce::dontSendNotification);
    bpmCaption.setFont (LoxLookAndFeel::labelFont (10.5f, true));
    bpmCaption.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    bpmCaption.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (bpmCaption);

    bpmSlider.setSliderStyle (juce::Slider::IncDecButtons);
    bpmSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 56, 24);
    bpmSlider.setRange (20.0, 300.0, 1.0);
    bpmSlider.setValue (120.0, juce::dontSendNotification);
    bpmSlider.setColour (juce::Slider::textBoxTextColourId, LoxLookAndFeel::text());
    bpmSlider.onValueChange = [this]
    {
        if (onBpmChanged)
            onBpmChanged (bpmSlider.getValue());
    };
    addAndMakeVisible (bpmSlider);

    timeSigBox.addItem ("4/4", 1);
    timeSigBox.addItem ("3/4", 2);
    timeSigBox.addItem ("6/8", 3);
    timeSigBox.addItem ("5/4", 4);
    timeSigBox.addItem ("7/8", 5);
    timeSigBox.addItem ("12/8", 6);
    timeSigBox.setSelectedId (1, juce::dontSendNotification);
    timeSigBox.onChange = [this]
    {
        if (! onTimeSigChanged)
            return;

        static const int pairs[6][2] = { { 4, 4 }, { 3, 4 }, { 6, 8 }, { 5, 4 }, { 7, 8 }, { 12, 8 } };
        const int index = juce::jlimit (0, 5, timeSigBox.getSelectedId() - 1);
        onTimeSigChanged (pairs[index][0], pairs[index][1]);
    };
    addAndMakeVisible (timeSigBox);

    masterCaption.setText ("MASTER", juce::dontSendNotification);
    masterCaption.setFont (LoxLookAndFeel::labelFont (10.5f, true));
    masterCaption.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    masterCaption.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (masterCaption);

    masterSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    masterSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 46, 20);
    masterSlider.setRange (0.0, 1.0, 0.01);
    masterSlider.setValue (0.8, juce::dontSendNotification);
    masterSlider.onValueChange = [this]
    {
        if (onMasterGainChanged)
            onMasterGainChanged ((float) masterSlider.getValue());
    };
    addAndMakeVisible (masterSlider);

    addAndMakeVisible (masterMeterLeft);
    addAndMakeVisible (masterMeterRight);

    cpuLabel.setText ("CPU 0%", juce::dontSendNotification);
    cpuLabel.setFont (LoxLookAndFeel::labelFont (11.0f));
    cpuLabel.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    cpuLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (cpuLabel);
}

void Toolbar::setTransport (bool playing, bool loop, bool metronome)
{
    playButton.setActive (playing);
    loopButton.setActive (loop);
    metroButton.setActive (metronome);
}

void Toolbar::setPositionText (const juce::String& text)
{
    if (positionLabel.getText() != text)
        positionLabel.setText (text, juce::dontSendNotification);
}

void Toolbar::setCpu (double cpuProportion)
{
    const int percent = (int) std::round (juce::jlimit (0.0, 1.0, cpuProportion) * 100.0);
    const auto text = "CPU " + juce::String (percent) + "%";

    if (cpuLabel.getText() != text)
        cpuLabel.setText (text, juce::dontSendNotification);
}

void Toolbar::setBpm (double bpm)
{
    bpmSlider.setValue (bpm, juce::dontSendNotification);
}

void Toolbar::setTimeSig (int numerator, int denominator)
{
    int id = 1;

    if (numerator == 3 && denominator == 4) id = 2;
    else if (numerator == 6 && denominator == 8) id = 3;
    else if (numerator == 5 && denominator == 4) id = 4;
    else if (numerator == 7 && denominator == 8) id = 5;
    else if (numerator == 12 && denominator == 8) id = 6;

    timeSigBox.setSelectedId (id, juce::dontSendNotification);
}

void Toolbar::setMasterGain (float gain)
{
    masterSlider.setValue (gain, juce::dontSendNotification);
}

void Toolbar::setProjectName (const juce::String& name, bool modified)
{
    projectName.setText ((modified ? "* " : "") + name, juce::dontSendNotification);
}

void Toolbar::setMasterLevels (float left, float right)
{
    masterMeterLeft.setLevel (left);
    masterMeterRight.setLevel (right);
}

void Toolbar::showSaveAsMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Save As...");
    menu.addItem (2, "Export mix to WAV...");

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&saveButton),
                        [this] (int result)
                        {
                            if (result == 1 && onSaveAs)
                                onSaveAs();
                            else if (result == 2 && onExport)
                                onExport();
                        });
}

void Toolbar::mouseDown (const juce::MouseEvent& e)
{
    if (e.eventComponent == &saveButton && e.mods.isPopupMenu())
        showSaveAsMenu();
}

void Toolbar::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds();

    juce::ColourGradient gradient (LoxLookAndFeel::panel().brighter (0.05f), 0.0f, 0.0f,
                                   LoxLookAndFeel::panel().darker (0.12f), 0.0f, (float) bounds.getHeight(), false);
    g.setGradientFill (gradient);
    g.fillRect (bounds);

    g.setColour (LoxLookAndFeel::outline());
    g.fillRect (0, bounds.getHeight() - 1, bounds.getWidth(), 1);

    // Logo block
    auto logoArea = juce::Rectangle<int> (14, 0, 96, bounds.getHeight());

    g.setColour (LoxLookAndFeel::accent());
    g.setFont (juce::Font (juce::Font::getDefaultSansSerifFontName(), 23.0f, juce::Font::bold));
    g.drawText ("LOX", logoArea.removeFromTop (bounds.getHeight() / 2).withTrimmedBottom (2),
                juce::Justification::bottomLeft);

    g.setColour (LoxLookAndFeel::textDim());
    g.setFont (LoxLookAndFeel::labelFont (9.5f, true));
    g.drawText ("STUDIO", logoArea.withTrimmedTop (1), juce::Justification::topLeft);

    g.setColour (LoxLookAndFeel::outline());
    g.drawVerticalLine (114, 16.0f, (float) bounds.getHeight() - 16.0f);
}

void Toolbar::resized()
{
    auto bounds = getLocalBounds();
    const int h = bounds.getHeight();
    const int buttonSize = 34;
    const int y = (h - buttonSize) / 2;

    int x = 126;

    newButton.setBounds (x, y, buttonSize, buttonSize); x += buttonSize + 6;
    openButton.setBounds (x, y, buttonSize, buttonSize); x += buttonSize + 6;
    saveButton.setBounds (x, y, buttonSize, buttonSize); x += buttonSize + 6;
    exportButton.setBounds (x, y, buttonSize, buttonSize); x += buttonSize + 18;

    stopButton.setBounds (x, y, buttonSize, buttonSize); x += buttonSize + 6;
    playButton.setBounds (x, y - 3, buttonSize + 6, buttonSize + 6); x += buttonSize + 12;
    loopButton.setBounds (x, y, buttonSize, buttonSize); x += buttonSize + 6;
    metroButton.setBounds (x, y, buttonSize, buttonSize); x += buttonSize + 16;

    positionLabel.setBounds (x, (h - 40) / 2, 152, 40); x += 152 + 16;

    bpmCaption.setBounds (x, 16, 34, 14);
    bpmSlider.setBounds (x - 2, 30, 108, 26);
    x += 112 + 10;

    timeSigBox.setBounds (x, y + 2, 66, 28);
    x += 66 + 16;

    const int rightSide = juce::jmax (x + 260, getWidth() - 250);

    masterCaption.setBounds (x, 16, 70, 14);
    masterSlider.setBounds (x - 2, 30, 132, 26);
    masterMeterLeft.setBounds (x + 136, 24, 7, 34);
    masterMeterRight.setBounds (x + 145, 24, 7, 34);

    settingsButton.setBounds (getWidth() - 48, y, buttonSize, buttonSize);
    cpuLabel.setBounds (juce::jmax (masterMeterRight.getRight() + 12, getWidth() - 190),
                        (h - 18) / 2, 130, 18);

    projectName.setBounds (getWidth() - 300, h - 20, 240, 16);
    juce::ignoreUnused (rightSide);
}

} // namespace lox
