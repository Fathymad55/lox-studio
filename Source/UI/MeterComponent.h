#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace lox
{

/** Peak meter with a dB scale and a short peak hold. */
class MeterComponent : public juce::Component
{
public:
    explicit MeterComponent (bool isVertical = true);

    /** @param linearLevel peak level, 0..1 (1 = 0 dBFS) */
    void setLevel (float linearLevel);

    void setVertical (bool shouldBeVertical);
    void setBarColour (juce::Colour newColour) { barColour = newColour; repaint(); }
    void paint (juce::Graphics&) override;

    static float levelToProportion (float linearLevel);

private:
    bool vertical;
    float level = 0.0f;
    float displayed = 0.0f;
    float peakHold = 0.0f;
    int peakHoldFrames = 0;
    juce::Colour barColour;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MeterComponent)
};

} // namespace lox
