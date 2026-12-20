#pragma once

#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace lox
{

/** Audio device / buffer size / sample rate chooser. */
void showAudioSettingsDialog (juce::AudioDeviceManager& deviceManager);

/** Simple information dialog (used for load errors and export results). */
void showInfoMessage (const juce::String& title, const juce::String& message);

} // namespace lox
