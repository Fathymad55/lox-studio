#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace lox
{

/** Lox Studio's own dark look: flat panels, soft gradients, one cyan accent. */
class LoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    // Palette
    static juce::Colour background()   { return juce::Colour (0xff101215); }
    static juce::Colour panel()        { return juce::Colour (0xff181b20); }
    static juce::Colour panelAlt()     { return juce::Colour (0xff1f232a); }
    static juce::Colour panelRaised()  { return juce::Colour (0xff262b33); }
    static juce::Colour outline()      { return juce::Colour (0xff2c323c); }
    static juce::Colour text()         { return juce::Colour (0xffe6e9ee); }
    static juce::Colour textDim()      { return juce::Colour (0xff8b93a1); }
    static juce::Colour accent()       { return juce::Colour (0xff4cc2ff); }
    static juce::Colour accentDark()   { return juce::Colour (0xff1d6d92); }
    static juce::Colour playhead()     { return juce::Colour (0xffffb020); }
    static juce::Colour meterLow()     { return juce::Colour (0xff43d39e); }
    static juce::Colour meterHigh()    { return juce::Colour (0xffff6b6b); }
    static juce::Colour recordRed()    { return juce::Colour (0xffff5c5c); }

    static juce::Font labelFont (float height, bool bold = false);

    LoxLookAndFeel();

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawButtonText (juce::Graphics&, juce::TextButton&,
                         bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;

    void drawLinearSlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPos, float minSliderPos, float maxSliderPos,
                           const juce::Slider::SliderStyle, juce::Slider&) override;

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool isButtonDown,
                       int buttonX, int buttonY, int buttonW, int buttonH, juce::ComboBox&) override;

    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int x, int y, int width, int height,
                        bool isScrollbarVertical, int thumbStartPosition, int thumbSize,
                        bool isMouseOver, bool isMouseDown) override;
};

/** Small icon button drawn from vector paths (no image assets). */
class IconButton : public juce::Button
{
public:
    enum class Icon
    {
        play, stop, loop, metronome, newProject, openProject, saveProject,
        exportMix, settings, plus, minus, search, waveform
    };

    IconButton (Icon iconToDraw, const juce::String& tooltipText);

    void setActive (bool shouldBeActive);
    bool isActive() const noexcept { return active; }

    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    void buildPath();

    Icon icon;
    juce::Path path;
    bool active = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IconButton)
};

} // namespace lox
