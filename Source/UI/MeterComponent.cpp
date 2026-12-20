#include "UI/MeterComponent.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include "UI/LoxLookAndFeel.h"

namespace lox
{

MeterComponent::MeterComponent (bool isVertical)
    : vertical (isVertical), barColour (LoxLookAndFeel::accent())
{
    setInterceptsMouseClicks (false, false);
}

void MeterComponent::setVertical (bool shouldBeVertical)
{
    vertical = shouldBeVertical;
    repaint();
}

void MeterComponent::setLevel (float linearLevel)
{
    level = juce::jmax (0.0f, linearLevel);

    if (level >= peakHold)
    {
        peakHold = level;
        peakHoldFrames = 30;
    }
    else if (peakHoldFrames > 0)
    {
        --peakHoldFrames;
    }
    else
    {
        peakHold = juce::jmax (level, peakHold * 0.92f);
    }

    repaint();
}

float MeterComponent::levelToProportion (float linearLevel)
{
    const float db = juce::Decibels::gainToDecibels (juce::jmax (1.0e-5f, linearLevel), -60.0f);
    return juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
}

void MeterComponent::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    g.setColour (LoxLookAndFeel::panel().darker (0.35f));
    g.fillRoundedRectangle (bounds, 2.0f);

    // Smooth fall so the meter looks like a meter, not a strobe.
    displayed = juce::jmax (level, displayed * 0.88f);

    const float proportion = levelToProportion (displayed);

    if (proportion <= 0.001f)
        return;

    juce::Rectangle<float> bar;

    if (vertical)
        bar = bounds.withTop (bounds.getBottom() - bounds.getHeight() * proportion).reduced (1.0f, 0.0f);
    else
        bar = bounds.withWidth (bounds.getWidth() * proportion).reduced (0.0f, 1.0f);

    juce::ColourGradient gradient (LoxLookAndFeel::meterLow(), bounds.getBottomLeft().x, bounds.getBottom(),
                                   LoxLookAndFeel::meterHigh(), bounds.getBottomLeft().x, bounds.getY(), false);
    gradient.addColour (0.65, LoxLookAndFeel::meterLow().interpolatedWith (juce::Colour (0xffffd166), 0.6f));

    if (! vertical)
        gradient = juce::ColourGradient (LoxLookAndFeel::meterLow(), bounds.getX(), bounds.getBottomLeft().y,
                                         LoxLookAndFeel::meterHigh(), bounds.getRight(), bounds.getY(), false);

    g.setGradientFill (gradient);
    g.fillRoundedRectangle (bar, 1.5f);

    if (peakHold > 0.0f)
    {
        const float peakProportion = levelToProportion (peakHold);

        g.setColour (juce::Colours::white.withAlpha (0.65f));

        if (vertical)
        {
            const float y = bounds.getBottom() - bounds.getHeight() * peakProportion;
            g.fillRect (bounds.getX() + 1.0f, y - 1.0f, bounds.getWidth() - 2.0f, 1.5f);
        }
        else
        {
            const float x = bounds.getX() + bounds.getWidth() * peakProportion;
            g.fillRect (x - 1.0f, bounds.getY() + 1.0f, 1.5f, bounds.getHeight() - 2.0f);
        }
    }
}

} // namespace lox
