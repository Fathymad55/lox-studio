#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace lox
{

/** Left-hand browser: the audio files this project can use. Drag a row onto the playlist. */
class BrowserPanel : public juce::Component,
                     private juce::ListBoxModel
{
public:
    struct Entry
    {
        juce::String path;
        juce::String name;
        juce::String detail;
    };

    BrowserPanel();
    ~BrowserPanel() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    void setEntries (const std::vector<Entry>& newEntries);
    void setFooterText (const juce::String& text);

    std::function<void()> onImportRequested;
    std::function<void (const juce::File&)> onFileActivated;

private:
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool rowIsSelected) override;
    juce::var getDragSourceDescription (const juce::SparseSet<int>& selectedRows) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

    void applyFilter();

    juce::Label title;
    juce::TextEditor search;
    juce::TextButton importButton { "Import audio..." };
    juce::ListBox list { "browser", this };
    juce::Label footer;

    std::vector<Entry> allEntries;
    std::vector<Entry> visibleEntries;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BrowserPanel)
};

} // namespace lox
