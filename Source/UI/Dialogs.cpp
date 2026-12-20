#include "UI/Dialogs.h"

#include <juce_audio_utils/juce_audio_utils.h>

#include "UI/LoxLookAndFeel.h"

namespace lox
{

void showAudioSettingsDialog (juce::AudioDeviceManager& deviceManager)
{
    juce::DialogWindow::LaunchOptions options;

    auto* selector = new juce::AudioDeviceSelectorComponent (deviceManager,
                                                             0, 2,   // inputs
                                                             1, 2,   // outputs
                                                             false, false, true, false);
    selector->setSize (560, 460);

    options.content.setOwned (selector);
    options.dialogTitle = "Audio device settings";
    options.dialogBackgroundColour = LoxLookAndFeel::panel();
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = false;

    options.launchAsync();
}

void showInfoMessage (const juce::String& title, const juce::String& message)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, title, message, "OK");
}

} // namespace lox
