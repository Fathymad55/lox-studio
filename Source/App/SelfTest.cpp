#include "App/SelfTest.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_graphics/juce_graphics.h>

#include <cstdio>

#include "MainComponent.h"

namespace lox
{

namespace
{
    juce::StringArray reportLines;
    int checks = 0;
    int failures = 0;

    void check (bool condition, const juce::String& name, const juce::String& detail = {})
    {
        ++checks;

        auto line = (condition ? juce::String ("PASS  ") : juce::String ("FAIL  ")) + name;

        if (! condition)
        {
            ++failures;

            if (detail.isNotEmpty())
                line << "  ->  " << detail;
        }

        reportLines.add (line);
        std::printf ("%s\n", line.toRawUTF8());
    }

    void info (const juce::String& text)
    {
        reportLines.add ("INFO  " + text);
        std::printf ("INFO  %s\n", text.toRawUTF8());
    }

    struct ReadBack
    {
        juce::AudioBuffer<float> buffer;
        double sampleRate = 0.0;
        bool ok = false;
    };

    ReadBack readAudioFile (const juce::File& file)
    {
        ReadBack result;

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();

        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (file));

        if (reader == nullptr)
            return result;

        const int numSamples = (int) reader->lengthInSamples;

        if (numSamples <= 0 || reader->numChannels == 0)
            return result;

        result.buffer.setSize ((int) reader->numChannels, numSamples);
        result.buffer.clear();
        reader->read (&result.buffer, 0, numSamples, 0, true, true);
        result.sampleRate = reader->sampleRate;
        result.ok = true;
        return result;
    }
}

//==============================================================================
int runSelfTest (const juce::File& outputFolder)
{
    reportLines.clear();
    checks = 0;
    failures = 0;

    outputFolder.createDirectory();

    info ("Lox Studio self test");
    info ("Output folder: " + outputFolder.getFullPathName());

    //--------------------------------------------------------------------------
    MainComponent component;
    component.setSize (1440, 900);

    check (component.getNumTracks() > 0, "app builds a default project");
    check (! component.hasAudioDevice(), "headless mode does not open an audio device");

    component.loadDemoContent (outputFolder.getChildFile ("media"));
    check (component.getNumTracks() == 4, "demo project has four tracks",
           juce::String (component.getNumTracks()));
    check (component.getTotalClips() == 6, "demo project has six clips",
           juce::String (component.getTotalClips()));
    check (component.getNumInstrumentChannels() == 2, "demo project has two instrument channels",
           juce::String (component.getNumInstrumentChannels()));
    check (component.getTotalNotes() == 12, "demo pattern has twelve notes",
           juce::String (component.getTotalNotes()));

    //--------------------------------------------------------------------------
    juce::String error;
    const auto mixFile = outputFolder.getChildFile ("mix.wav");
    const bool exported = component.exportMixTo (mixFile, error);
    check (exported, "app exports the mix to WAV", error);

    auto audio = readAudioFile (mixFile);
    check (audio.ok, "exported WAV is readable");

    if (audio.ok)
    {
        const double seconds = (double) audio.buffer.getNumSamples() / juce::jmax (1.0, audio.sampleRate);
        check (seconds > 4.0 && seconds < 30.0, "export length matches the arrangement",
               juce::String (seconds, 2) + " s");
        check (audio.buffer.getMagnitude (0, 0, audio.buffer.getNumSamples()) > 0.05f,
               "export is not silent",
               "peak " + juce::String (audio.buffer.getMagnitude (0, 0, audio.buffer.getNumSamples()), 3));
        check (audio.buffer.getNumChannels() == 2, "export is stereo");
    }

    //--------------------------------------------------------------------------
    const auto projectFile = outputFolder.getChildFile ("selftest.lox");
    const bool saved = component.saveProjectTo (projectFile, error);
    check (saved, "app saves the project", error);
    check (projectFile.existsAsFile() && projectFile.getSize() > 200, "project file written",
           juce::String (projectFile.getSize()) + " bytes");

    MainComponent reopened;
    reopened.setSize (1200, 760);
    juce::String reopenError;
    const bool opened = reopened.loadProject (projectFile, reopenError);
    check (opened, "app reopens the saved project", reopenError);
    check (reopened.getTotalClips() == component.getTotalClips(), "clip count survives save and reopen",
           juce::String (reopened.getTotalClips()) + " vs " + juce::String (component.getTotalClips()));
    check (reopened.getNumTracks() == component.getNumTracks(), "track count survives save and reopen");

    //--------------------------------------------------------------------------
    const auto snapshot = component.createUiSnapshot();
    check (snapshot.isValid() && snapshot.getWidth() == 1440 && snapshot.getHeight() == 900,
           "UI renders to an image",
           juce::String (snapshot.getWidth()) + "x" + juce::String (snapshot.getHeight()));

    const auto pngFile = outputFolder.getChildFile ("ui.png");
    pngFile.deleteFile();
    bool pngWritten = false;

    if (auto stream = std::unique_ptr<juce::FileOutputStream> (pngFile.createOutputStream()))
    {
        juce::PNGImageFormat png;
        pngWritten = png.writeImageToStream (snapshot, *stream);
    }

    check (pngWritten && pngFile.existsAsFile() && pngFile.getSize() > 20000,
           "UI snapshot written as PNG", juce::String (pngFile.getSize()) + " bytes");

    // Channel rack and piano roll snapshots, so the release shows all three panels.
    const char* extraPanels[2] = { "ui-rack.png", "ui-piano.png" };

    for (int panel = 1; panel <= 2; ++panel)
    {
        component.showPanel (panel);
        const auto image = component.createUiSnapshot();
        const auto file = outputFolder.getChildFile (extraPanels[panel - 1]);
        file.deleteFile();
        bool written = false;

        if (auto stream = std::unique_ptr<juce::FileOutputStream> (file.createOutputStream()))
        {
            juce::PNGImageFormat format;
            written = format.writeImageToStream (image, *stream);
        }

        check (written && file.existsAsFile() && file.getSize() > 15000,
               juce::String ("UI snapshot for panel ") + juce::String (panel) + " written",
               juce::String (file.getSize()) + " bytes");
    }

    component.showPanel (0);

    //--------------------------------------------------------------------------
    // Audio device layer: on a build machine there may be no sound card, so this
    // is reported, not failed. It must open or fail cleanly - never crash.
    {
        juce::AudioDeviceManager deviceManager;
        const auto deviceError = deviceManager.initialise (0, 2, nullptr, true);

        if (deviceError.isEmpty())
            info ("audio device opened: " + deviceManager.getCurrentAudioDeviceType());
        else
            info ("audio device not available on this machine: " + deviceError);
    }

    //--------------------------------------------------------------------------
    info ("");
    info (juce::String (checks) + " checks, " + juce::String (failures) + " failed");

    juce::String text;

    for (const auto& line : reportLines)
        text << line << "\n";

    outputFolder.getChildFile ("report.txt").replaceWithText (text);

    return failures;
}

bool renderUiScreenshot (const juce::File& outputFile)
{
    MainComponent component;
    component.setSize (1440, 900);
    component.loadDemoContent (outputFile.getParentDirectory().getChildFile ("screenshot-media"));
    component.resized();

    const auto image = component.createUiSnapshot();

    if (! image.isValid())
        return false;

    outputFile.deleteFile();

    auto stream = std::unique_ptr<juce::FileOutputStream> (outputFile.createOutputStream());

    if (stream == nullptr)
        return false;

    juce::PNGImageFormat png;
    return png.writeImageToStream (image, *stream);
}

} // namespace lox
