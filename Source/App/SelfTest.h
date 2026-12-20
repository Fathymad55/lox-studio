#pragma once

#include <juce_core/juce_core.h>

namespace lox
{

/** Runs the app-level self test (project, export, save/reopen, UI render).
    Returns the number of failed checks; writes report.txt into outputFolder. */
int runSelfTest (const juce::File& outputFolder);

/** Renders the main window layout to a PNG without opening a window. */
bool renderUiScreenshot (const juce::File& outputFile);

} // namespace lox
