#include <juce_gui_extra/juce_gui_extra.h>

#ifndef JUCE_APPLICATION_NAME_STRING
 #define JUCE_APPLICATION_NAME_STRING "Lox Studio"
#endif

#ifndef JUCE_APPLICATION_VERSION_STRING
 #define JUCE_APPLICATION_VERSION_STRING "0.1.0"
#endif

#include "App/SelfTest.h"
#include "MainComponent.h"
#include "UI/LoxLookAndFeel.h"

//==============================================================================
class LoxStudioApplication : public juce::JUCEApplication
{
public:
    LoxStudioApplication() = default;

    const juce::String getApplicationName() override    { return "Lox Studio"; }
    const juce::String getApplicationVersion() override { return JUCE_APPLICATION_VERSION_STRING; }
    bool moreThanOneInstanceAllowed() override          { return true; }

    void initialise (const juce::String& commandLine) override
    {
        lookAndFeel = std::make_unique<lox::LoxLookAndFeel>();
        juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get());

        juce::StringArray args;
        args.addTokens (commandLine, true);
        args.trim();
        args.removeEmptyStrings();

        const auto valueAfter = [&args] (const juce::String& flag) -> juce::String
        {
            const int index = args.indexOf (flag);
            return (index >= 0 && index + 1 < args.size()) ? args[index + 1] : juce::String();
        };

        if (args.contains ("--selftest"))
        {
            const auto value = valueAfter ("--selftest");
            const auto cwd = juce::File::getCurrentWorkingDirectory();
            const auto folder = value.isEmpty() ? cwd.getChildFile ("lox-selftest")
                                                : (juce::File::isAbsolutePath (value) ? juce::File (value)
                                                                                      : cwd.getChildFile (value));

            const int failed = lox::runSelfTest (folder);
            setApplicationReturnValue (failed == 0 ? 0 : 1);
            quit();
            return;
        }

        if (args.contains ("--screenshot"))
        {
            const auto value = valueAfter ("--screenshot");
            const auto cwd = juce::File::getCurrentWorkingDirectory();
            const auto file = value.isEmpty() ? cwd.getChildFile ("lox-ui.png")
                                              : (juce::File::isAbsolutePath (value) ? juce::File (value)
                                                                                    : cwd.getChildFile (value));

            const bool ok = lox::renderUiScreenshot (file);
            setApplicationReturnValue (ok ? 0 : 1);
            quit();
            return;
        }

        mainWindow = std::make_unique<MainWindow> (getApplicationName());
    }

    void shutdown() override
    {
        mainWindow.reset();
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
        lookAndFeel.reset();
    }

    void systemRequestedQuit() override
    {
        quit();
    }

    //==============================================================================
    class MainWindow : public juce::DocumentWindow
    {
    public:
        explicit MainWindow (const juce::String& name)
            : DocumentWindow (name, lox::LoxLookAndFeel::background(), DocumentWindow::allButtons)
        {
            setUsingNativeTitleBar (true);

            auto* content = new lox::MainComponent();
            setContentOwned (content, true);

            setResizable (true, false);
            setResizeLimits (1180, 700, 5000, 3000);
            centreWithSize (getWidth(), getHeight());
            setVisible (true);

            content->startAudio();
        }

        void closeButtonPressed() override
        {
            juce::JUCEApplication::getInstance()->systemRequestedQuit();
        }
    };

private:
    std::unique_ptr<lox::LoxLookAndFeel> lookAndFeel;
    std::unique_ptr<MainWindow> mainWindow;
};

START_JUCE_APPLICATION (LoxStudioApplication)
