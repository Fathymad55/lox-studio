#include "UI/LoxLookAndFeel.h"

namespace lox
{

juce::Font LoxLookAndFeel::labelFont (float height, bool bold)
{
    return juce::Font (juce::Font::getDefaultSansSerifFontName(), height,
                       bold ? juce::Font::bold : juce::Font::plain);
}

LoxLookAndFeel::LoxLookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, background());
    setColour (juce::Label::textColourId, text());
    setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::TextEditor::backgroundColourId, panelAlt());
    setColour (juce::TextEditor::textColourId, text());
    setColour (juce::TextEditor::highlightColourId, accent().withAlpha (0.35f));
    setColour (juce::TextEditor::outlineColourId, outline());
    setColour (juce::TextEditor::focusedOutlineColourId, accent());
    setColour (juce::TextEditor::highlightedTextColourId, text());
    setColour (juce::CaretComponent::caretColourId, accent());
    setColour (juce::ComboBox::backgroundColourId, panelAlt());
    setColour (juce::ComboBox::textColourId, text());
    setColour (juce::ComboBox::outlineColourId, outline());
    setColour (juce::ComboBox::arrowColourId, textDim());
    setColour (juce::PopupMenu::backgroundColourId, panelAlt());
    setColour (juce::PopupMenu::textColourId, text());
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent().withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, text());
    setColour (juce::ListBox::backgroundColourId, panel());
    setColour (juce::ListBox::outlineColourId, outline());
    setColour (juce::ScrollBar::thumbColourId, juce::Colour (0xff39414d));
    setColour (juce::TooltipWindow::backgroundColourId, panelRaised());
    setColour (juce::TooltipWindow::textColourId, text());
    setColour (juce::TooltipWindow::outlineColourId, outline());
    setColour (juce::Slider::textBoxTextColourId, text());
    setColour (juce::Slider::textBoxBackgroundColourId, panelAlt());
    setColour (juce::Slider::textBoxOutlineColourId, outline());
    setColour (juce::Slider::thumbColourId, accent());
    setColour (juce::Slider::trackColourId, accentDark());
    setColour (juce::Slider::backgroundColourId, panelRaised());
    setColour (juce::ToggleButton::textColourId, text());
    setColour (juce::ToggleButton::tickColourId, accent());
    setColour (juce::AlertWindow::backgroundColourId, panelAlt());
    setColour (juce::AlertWindow::textColourId, text());
    setColour (juce::AlertWindow::outlineColourId, outline());
}

void LoxLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                           const juce::Colour& backgroundColour,
                                           bool shouldDrawButtonAsHighlighted,
                                           bool shouldDrawButtonAsDown)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (1.0f);
    const float corner = 6.0f;

    auto base = backgroundColour;
    base = base.brighter (shouldDrawButtonAsHighlighted ? 0.08f : 0.0f);

    if (shouldDrawButtonAsDown)
        base = base.darker (0.15f);

    juce::ColourGradient gradient (base.brighter (0.06f), bounds.getX(), bounds.getY(),
                                   base.darker (0.10f), bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bounds, corner);

    g.setColour (outline());
    g.drawRoundedRectangle (bounds.reduced (0.5f), corner, 1.0f);
}

void LoxLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button,
                                     bool, bool)
{
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.setColour (button.findColour (juce::TextButton::textColourOffId)
                     .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f));

    g.drawFittedText (button.getButtonText(), button.getLocalBounds().reduced (6, 0),
                      juce::Justification::centred, 1);
}

void LoxLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPos, float minSliderPos, float maxSliderPos,
                                       const juce::Slider::SliderStyle style, juce::Slider& slider)
{
    juce::ignoreUnused (minSliderPos, maxSliderPos);

    const bool vertical = style == juce::Slider::LinearVertical
                          || style == juce::Slider::LinearBarVertical;

    if (vertical)
    {
        const float centreX = (float) x + (float) width * 0.5f;
        const float trackWidth = 4.0f;
        juce::Rectangle<float> track (centreX - trackWidth * 0.5f, (float) y, trackWidth, (float) height);

        g.setColour (panelRaised());
        g.fillRoundedRectangle (track, 2.0f);

        juce::Rectangle<float> filled (track.getX(), sliderPos, trackWidth, track.getBottom() - sliderPos);
        g.setColour (slider.findColour (juce::Slider::thumbColourId).withAlpha (0.85f));
        g.fillRoundedRectangle (filled, 2.0f);

        juce::Rectangle<float> thumb (centreX - 7.0f, sliderPos - 5.0f, 14.0f, 10.0f);
        g.setColour (slider.findColour (juce::Slider::thumbColourId));
        g.fillRoundedRectangle (thumb, 3.0f);
    }
    else
    {
        const float centreY = (float) y + (float) height * 0.5f;
        const float trackHeight = 4.0f;
        juce::Rectangle<float> track ((float) x, centreY - trackHeight * 0.5f, (float) width, trackHeight);

        g.setColour (panelRaised());
        g.fillRoundedRectangle (track, 2.0f);

        juce::Rectangle<float> filled ((float) x, track.getY(), sliderPos - (float) x, trackHeight);
        g.setColour (slider.findColour (juce::Slider::thumbColourId).withAlpha (0.85f));
        g.fillRoundedRectangle (filled, 2.0f);

        juce::Rectangle<float> thumb (sliderPos - 5.0f, centreY - 7.0f, 10.0f, 14.0f);
        g.setColour (slider.findColour (juce::Slider::thumbColourId));
        g.fillRoundedRectangle (thumb, 3.0f);
    }
}

void LoxLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                                       float sliderPosProportional, float rotaryStartAngle,
                                       float rotaryEndAngle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) width, (float) height).reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    juce::Path background;
    background.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                              rotaryStartAngle, rotaryEndAngle, true);
    g.setColour (panelRaised());
    g.strokePath (background, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                                    juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                         rotaryStartAngle, angle, true);
    g.setColour (slider.findColour (juce::Slider::thumbColourId));
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));

    const juce::Point<float> pointer (centre.x + radius * 0.72f * std::sin (angle),
                                      centre.y - radius * 0.72f * std::cos (angle));
    g.setColour (text());
    g.drawLine (juce::Line<float> (centre, pointer), 2.0f);
}

void LoxLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool,
                                   int, int, int, int, juce::ComboBox& box)
{
    auto bounds = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height).reduced (0.5f);

    g.setColour (panelAlt());
    g.fillRoundedRectangle (bounds, 5.0f);
    g.setColour (box.hasKeyboardFocus (false) ? accent() : outline());
    g.drawRoundedRectangle (bounds, 5.0f, 1.0f);

    juce::Path arrow;
    const float cx = (float) width - 13.0f;
    const float cy = (float) height * 0.5f;
    arrow.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (textDim());
    g.fillPath (arrow);
}

juce::Font LoxLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return labelFont (13.0f);
}

juce::Font LoxLookAndFeel::getPopupMenuFont()
{
    return labelFont (13.5f);
}

juce::Font LoxLookAndFeel::getTextButtonFont (juce::TextButton&, int buttonHeight)
{
    return labelFont (juce::jmin (14.0f, (float) buttonHeight * 0.55f), true);
}

void LoxLookAndFeel::drawScrollbar (juce::Graphics& g, juce::ScrollBar&, int x, int y,
                                    int width, int height, bool isScrollbarVertical,
                                    int thumbStartPosition, int thumbSize,
                                    bool isMouseOver, bool isMouseDown)
{
    g.setColour (panel().darker (0.25f));
    g.fillRect (x, y, width, height);

    if (thumbSize <= 0)
        return;

    juce::Rectangle<int> thumb;

    if (isScrollbarVertical)
        thumb = { x + 3, thumbStartPosition, width - 6, thumbSize };
    else
        thumb = { thumbStartPosition, y + 3, thumbSize, height - 6 };

    auto colour = juce::Colour (0xff39414d);

    if (isMouseDown)
        colour = accent().withAlpha (0.8f);
    else if (isMouseOver)
        colour = colour.brighter (0.25f);

    g.setColour (colour);
    g.fillRoundedRectangle (thumb.toFloat(), (float) juce::jmin (thumb.getWidth(), thumb.getHeight()) * 0.5f);
}

//==============================================================================
IconButton::IconButton (Icon iconToDraw, const juce::String& tooltipText)
    : juce::Button (tooltipText), icon (iconToDraw)
{
    setTooltip (tooltipText);
    buildPath();
}

void IconButton::setActive (bool shouldBeActive)
{
    if (active != shouldBeActive)
    {
        active = shouldBeActive;
        repaint();
    }
}

void IconButton::buildPath()
{
    path.clear();

    // Icons are drawn as filled shapes. Anything made of thin lines is stroked into a
    // filled outline first, otherwise a zero-area path would paint nothing.
    juce::Path strokes;
    const juce::PathStrokeType stroke (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);

    switch (icon)
    {
        case Icon::play:
            path.addTriangle (6.0f, 4.0f, 6.0f, 20.0f, 20.0f, 12.0f);
            break;

        case Icon::stop:
            path.addRoundedRectangle (6.0f, 6.0f, 12.0f, 12.0f, 2.0f);
            break;

        case Icon::loop:
        {
            juce::Path arc;
            arc.addCentredArc (12.0f, 12.0f, 7.5f, 7.5f, 0.0f, 0.6f,
                               juce::MathConstants<float>::twoPi - 0.9f, true);
            stroke.createStrokedPath (path, arc);
            path.addTriangle (17.5f, 3.5f, 21.0f, 8.5f, 14.0f, 8.5f);
            break;
        }

        case Icon::metronome:
            path.startNewSubPath (8.0f, 20.0f);
            path.lineTo (10.5f, 5.0f);
            path.lineTo (13.5f, 5.0f);
            path.lineTo (16.0f, 20.0f);
            path.closeSubPath();
            strokes.startNewSubPath (12.0f, 15.0f);
            strokes.lineTo (17.5f, 7.0f);
            stroke.createStrokedPath (path, strokes);
            break;

        case Icon::newProject:
            path.addRoundedRectangle (5.0f, 3.5f, 11.0f, 17.0f, 2.0f);
            path.addRectangle (17.0f, 12.5f, 1.8f, 9.0f);
            path.addRectangle (13.4f, 16.1f, 9.0f, 1.8f);
            break;

        case Icon::openProject:
            path.startNewSubPath (3.5f, 19.0f);
            path.lineTo (3.5f, 6.5f);
            path.lineTo (10.0f, 6.5f);
            path.lineTo (12.0f, 9.0f);
            path.lineTo (20.5f, 9.0f);
            path.lineTo (20.5f, 19.0f);
            path.closeSubPath();
            break;

        case Icon::saveProject:
            path.addRoundedRectangle (4.5f, 4.5f, 15.0f, 15.0f, 2.0f);
            path.addRectangle (8.0f, 4.5f, 8.0f, 6.0f);
            path.addRectangle (7.5f, 13.0f, 9.0f, 6.5f);
            break;

        case Icon::exportMix:
            strokes.startNewSubPath (12.0f, 4.0f);
            strokes.lineTo (12.0f, 13.5f);
            strokes.startNewSubPath (7.5f, 9.5f);
            strokes.lineTo (12.0f, 14.0f);
            strokes.lineTo (16.5f, 9.5f);
            strokes.startNewSubPath (4.5f, 19.5f);
            strokes.lineTo (19.5f, 19.5f);
            stroke.createStrokedPath (path, strokes);
            break;

        case Icon::settings:
            strokes.startNewSubPath (4.0f, 8.0f);
            strokes.lineTo (20.0f, 8.0f);
            strokes.startNewSubPath (4.0f, 16.0f);
            strokes.lineTo (20.0f, 16.0f);
            stroke.createStrokedPath (path, strokes);
            path.addEllipse (7.5f, 5.5f, 5.0f, 5.0f);
            path.addEllipse (12.5f, 13.5f, 5.0f, 5.0f);
            break;

        case Icon::plus:
            path.addRectangle (11.1f, 5.0f, 1.8f, 14.0f);
            path.addRectangle (5.0f, 11.1f, 14.0f, 1.8f);
            break;

        case Icon::minus:
            path.addRectangle (5.0f, 11.1f, 14.0f, 1.8f);
            break;

        case Icon::search:
            path.addEllipse (5.0f, 5.0f, 10.0f, 10.0f);
            strokes.startNewSubPath (13.6f, 13.6f);
            strokes.lineTo (19.0f, 19.0f);
            stroke.createStrokedPath (path, strokes);
            break;

        case Icon::waveform:
            for (int i = 0; i < 6; ++i)
            {
                const float x = 4.0f + (float) i * 3.0f;
                const float half = (i % 2 == 0) ? 3.0f : 6.0f;
                path.addRectangle (x, 12.0f - half, 1.6f, half * 2.0f);
            }
            break;
    }
}

void IconButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    auto bounds = getLocalBounds().toFloat().reduced (1.5f);

    juce::Colour base = active ? LoxLookAndFeel::accent().withAlpha (0.16f) : LoxLookAndFeel::panelRaised();

    if (down)
        base = base.brighter (0.18f);
    else if (highlighted)
        base = base.brighter (0.09f);

    g.setColour (base);
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setColour (active ? LoxLookAndFeel::accent().withAlpha (0.75f) : LoxLookAndFeel::outline());
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    auto iconArea = bounds.reduced (bounds.getWidth() * 0.26f, bounds.getHeight() * 0.26f);
    auto transform = path.getTransformToScaleToFit (iconArea, true);

    g.setColour (active ? LoxLookAndFeel::accent() : LoxLookAndFeel::text().withAlpha (0.92f));
    g.fillPath (path, transform);
}

} // namespace lox
