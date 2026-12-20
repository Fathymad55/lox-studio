#include "UI/BrowserPanel.h"

#include "UI/LoxLookAndFeel.h"

namespace lox
{

BrowserPanel::BrowserPanel()
{
    title.setText ("BROWSER", juce::dontSendNotification);
    title.setFont (LoxLookAndFeel::labelFont (11.0f, true));
    title.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    title.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (title);

    search.setTextToShowWhenEmpty ("Search audio files", LoxLookAndFeel::textDim());
    search.setFont (LoxLookAndFeel::labelFont (12.5f));
    search.setColour (juce::TextEditor::backgroundColourId, LoxLookAndFeel::panelAlt());
    search.onTextChange = [this] { applyFilter(); };
    addAndMakeVisible (search);

    importButton.setColour (juce::TextButton::buttonColourId, LoxLookAndFeel::accentDark());
    importButton.onClick = [this] { if (onImportRequested) onImportRequested(); };
    addAndMakeVisible (importButton);

    list.setRowHeight (40);
    list.setColour (juce::ListBox::backgroundColourId, LoxLookAndFeel::panel());
    list.setMultipleSelectionEnabled (false);
    addAndMakeVisible (list);

    footer.setFont (LoxLookAndFeel::labelFont (10.5f));
    footer.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    footer.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (footer);
}

void BrowserPanel::setEntries (const std::vector<Entry>& newEntries)
{
    allEntries = newEntries;
    applyFilter();
}

void BrowserPanel::setFooterText (const juce::String& text)
{
    footer.setText (text, juce::dontSendNotification);
}

void BrowserPanel::applyFilter()
{
    const auto query = search.getText().trim().toLowerCase();
    visibleEntries.clear();

    for (const auto& e : allEntries)
        if (query.isEmpty() || e.name.toLowerCase().contains (query))
            visibleEntries.push_back (e);

    list.updateContent();
    list.repaint();
}

int BrowserPanel::getNumRows()
{
    return (int) visibleEntries.size();
}

void BrowserPanel::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool rowIsSelected)
{
    if (row < 0 || row >= (int) visibleEntries.size())
        return;

    const auto& entry = visibleEntries[(size_t) row];

    if (rowIsSelected)
    {
        g.setColour (LoxLookAndFeel::accent().withAlpha (0.18f));
        g.fillRect (0, 0, width, height);
    }

    auto bounds = juce::Rectangle<int> (0, 0, width, height).reduced (8, 4);

    // Small waveform glyph
    auto iconArea = bounds.removeFromLeft (18).withSizeKeepingCentre (16, 16);
    g.setColour (LoxLookAndFeel::accent().withAlpha (0.85f));
    juce::Path glyph;
    glyph.startNewSubPath (iconArea.getX() + 2.0f, (float) iconArea.getCentreY());
    glyph.lineTo (iconArea.getX() + 4.0f, (float) iconArea.getCentreY() - 4.0f);
    glyph.lineTo (iconArea.getX() + 7.0f, (float) iconArea.getCentreY() + 5.0f);
    glyph.lineTo (iconArea.getX() + 10.0f, (float) iconArea.getCentreY() - 6.0f);
    glyph.lineTo (iconArea.getX() + 13.0f, (float) iconArea.getCentreY() + 2.0f);
    glyph.lineTo (iconArea.getX() + 14.5f, (float) iconArea.getCentreY());
    g.strokePath (glyph, juce::PathStrokeType (1.4f));

    bounds.removeFromLeft (6);

    auto detailArea = bounds.removeFromBottom (bounds.getHeight() / 2);

    g.setColour (LoxLookAndFeel::text());
    g.setFont (LoxLookAndFeel::labelFont (12.5f, true));
    g.drawFittedText (entry.name, bounds, juce::Justification::centredLeft, 1);

    g.setColour (LoxLookAndFeel::textDim());
    g.setFont (LoxLookAndFeel::labelFont (10.5f));
    g.drawFittedText (entry.detail, detailArea, juce::Justification::centredLeft, 1);
}

juce::var BrowserPanel::getDragSourceDescription (const juce::SparseSet<int>& selectedRows)
{
    if (selectedRows.isEmpty())
        return {};

    const int row = selectedRows[0];

    if (row < 0 || row >= (int) visibleEntries.size())
        return {};

    return visibleEntries[(size_t) row].path;
}

void BrowserPanel::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    if (row >= 0 && row < (int) visibleEntries.size() && onFileActivated)
        onFileActivated (juce::File (visibleEntries[(size_t) row].path));
}

void BrowserPanel::paint (juce::Graphics& g)
{
    g.setColour (LoxLookAndFeel::panel());
    g.fillRect (getLocalBounds());
    g.setColour (LoxLookAndFeel::outline());
    g.fillRect (getWidth() - 1, 0, 1, getHeight());
}

void BrowserPanel::resized()
{
    auto bounds = getLocalBounds().reduced (10, 8);

    title.setBounds (bounds.removeFromTop (18));
    bounds.removeFromTop (4);

    search.setBounds (bounds.removeFromTop (28));
    bounds.removeFromTop (6);

    importButton.setBounds (bounds.removeFromTop (30));
    bounds.removeFromTop (8);

    footer.setBounds (bounds.removeFromBottom (16));
    bounds.removeFromBottom (4);

    list.setBounds (bounds);
}

} // namespace lox
