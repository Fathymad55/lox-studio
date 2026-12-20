#include "UI/PlaylistPanel.h"

#include <cmath>

namespace lox
{

//==============================================================================
class PlaylistPanel::LanesViewport : public juce::Viewport
{
public:
    explicit LanesViewport (PlaylistPanel& o) : owner (o) {}

    void visibleAreaChanged (const juce::Rectangle<int>&) override;

    PlaylistPanel& owner;
};

//==============================================================================
class PlaylistPanel::ClipView : public juce::Component
{
public:
    ClipView (PlaylistPanel& o, int trackIndex, int clipIndex,
              std::shared_ptr<const ClipAudio> audioFile, juce::Colour clipColour)
        : owner (o), track (trackIndex), clip (clipIndex),
          audio (std::move (audioFile)), colour (clipColour)
    {
        setRepaintsOnMouseActivity (true);
    }

    void setSelected (bool shouldBeSelected)
    {
        if (selected != shouldBeSelected)
        {
            selected = shouldBeSelected;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        auto bounds = getLocalBounds().toFloat().reduced (1.0f);
        const float corner = 4.0f;

        juce::ColourGradient gradient (colour.withAlpha (0.34f), bounds.getX(), bounds.getY(),
                                       colour.withAlpha (0.16f), bounds.getX(), bounds.getBottom(), false);
        g.setGradientFill (gradient);
        g.fillRoundedRectangle (bounds, corner);

        if (audio != nullptr && audio->ok && ! audio->peakMax.empty())
        {
            auto waveArea = bounds.reduced (2.0f, 5.0f);
            const float mid = waveArea.getCentreY();
            const float halfHeight = waveArea.getHeight() * 0.5f;
            const int width = juce::jmax (1, (int) waveArea.getWidth());
            const int numPeaks = (int) audio->peakMax.size();

            g.setColour (colour.brighter (0.55f).withAlpha (0.95f));

            for (int x = 0; x < width; ++x)
            {
                const int p0 = (int) ((double) x / (double) width * (double) numPeaks);
                const int p1 = juce::jmax (p0 + 1, (int) ((double) (x + 1) / (double) width * (double) numPeaks));
                float lo = 0.0f, hi = 0.0f;

                for (int i = p0; i < p1 && i < numPeaks; ++i)
                {
                    lo = juce::jmin (lo, audio->peakMin[(size_t) i]);
                    hi = juce::jmax (hi, audio->peakMax[(size_t) i]);
                }

                const float top = mid - hi * halfHeight;
                const float bottom = mid - lo * halfHeight;
                g.drawVerticalLine ((int) waveArea.getX() + x, top, juce::jmax (top + 1.0f, bottom));
            }
        }
        else
        {
            g.setColour (LoxLookAndFeel::recordRed().withAlpha (0.85f));
            g.setFont (LoxLookAndFeel::labelFont (11.0f, true));
            g.drawFittedText ("MISSING AUDIO", getLocalBounds().reduced (8, 0),
                              juce::Justification::centredLeft, 1);
        }

        g.setColour (colour.brighter (0.9f));
        g.setFont (LoxLookAndFeel::labelFont (11.0f, true));
        auto textArea = getLocalBounds().reduced (7, 3).removeFromTop (13);
        g.drawFittedText (audio != nullptr ? audio->getFileName() : juce::String ("(missing)"),
                          textArea, juce::Justification::topLeft, 1);

        g.setColour (selected ? juce::Colours::white : colour.withAlpha (0.9f));
        g.drawRoundedRectangle (bounds, corner, selected ? 2.0f : 1.0f);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        owner.selectClip (track, clip);

        if (e.mods.isPopupMenu())
        {
            owner.showClipMenu (track, clip);
            return;
        }

        dragging = true;
        dragStartX = e.getMouseDownX();
        dragStartBeats = owner.project.getTrack (track).clips[(size_t) clip].startBeats;
        currentStartBeats = dragStartBeats;
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! dragging)
            return;

        const double deltaBeats = (double) e.getDistanceFromDragStartX() / owner.pixelsPerBeat;
        currentStartBeats = owner.snapBeats (juce::jmax (0.0, dragStartBeats + deltaBeats));
        setTopLeftPosition ((int) std::round (currentStartBeats * owner.pixelsPerBeat), getY());
    }

    void mouseUp (const juce::MouseEvent&) override
    {
        if (! dragging)
            return;

        dragging = false;

        if (std::abs (currentStartBeats - dragStartBeats) > 1.0e-6)
            owner.commitClipPosition (track, clip, currentStartBeats);
    }

private:
    PlaylistPanel& owner;
    int track, clip;
    std::shared_ptr<const ClipAudio> audio;
    juce::Colour colour;
    bool selected = false;
    bool dragging = false;
    int dragStartX = 0;
    double dragStartBeats = 0.0;
    double currentStartBeats = 0.0;
};

//==============================================================================
class PlaylistPanel::LaneCanvas : public juce::Component
{
public:
    explicit LaneCanvas (PlaylistPanel& o) : owner (o)
    {
        addAndMakeVisible (playhead);
    }

    struct PlayheadLine : juce::Component
    {
        void paint (juce::Graphics& g) override
        {
            g.setColour (LoxLookAndFeel::playhead());
            g.fillRect (getLocalBounds());
        }
    };

    void paint (juce::Graphics& g) override
    {
        const auto& data = owner.project.data;
        const double pixelsPerBeat = owner.pixelsPerBeat;
        const int numTracks = owner.project.getNumTracks();

        g.fillAll (LoxLookAndFeel::background());

        // Track lanes
        for (int i = 0; i < numTracks; ++i)
        {
            auto lane = juce::Rectangle<int> (0, i * rowHeight, getWidth(), rowHeight);

            if (i == owner.selectedTrack)
                g.setColour (LoxLookAndFeel::panelRaised());
            else
                g.setColour (i % 2 == 0 ? LoxLookAndFeel::panel() : LoxLookAndFeel::panel().brighter (0.02f));

            g.fillRect (lane);
            g.setColour (LoxLookAndFeel::outline().withAlpha (0.6f));
            g.fillRect (lane.removeFromBottom (1));
        }

        // Loop region
        if (data.loopEnabled)
        {
            const int x1 = (int) std::round (data.loopStartBeats * pixelsPerBeat);
            const int x2 = (int) std::round (data.loopEndBeats * pixelsPerBeat);
            g.setColour (LoxLookAndFeel::accent().withAlpha (0.07f));
            g.fillRect (x1, 0, juce::jmax (1, x2 - x1), getHeight());
            g.setColour (LoxLookAndFeel::accent().withAlpha (0.55f));
            g.fillRect (x1, 0, 1, getHeight());
            g.fillRect (x2 - 1, 0, 1, getHeight());
        }

        // Grid
        const int beatsPerBar = juce::jmax (1, data.timeSigNum);
        const double totalBeats = (double) getWidth() / pixelsPerBeat;

        for (int beat = 0; beat <= (int) std::ceil (totalBeats); ++beat)
        {
            const int x = (int) std::round (beat * pixelsPerBeat);
            const bool isBar = (beat % beatsPerBar) == 0;

            g.setColour (LoxLookAndFeel::outline().withAlpha (isBar ? 0.9f : 0.35f));
            g.fillRect (x, 0, 1, getHeight());
        }

        if (pixelsPerBeat >= 42.0)
        {
            g.setColour (LoxLookAndFeel::outline().withAlpha (0.15f));

            for (double beat = 0.0; beat < totalBeats; beat += 1.0)
                for (int sub = 1; sub < 4; ++sub)
                {
                    const int x = (int) std::round ((beat + sub * 0.25) * pixelsPerBeat);
                    g.fillRect (x, 0, 1, getHeight());
                }
        }
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int trackIndex = e.y / rowHeight;

        if (trackIndex >= 0 && trackIndex < owner.project.getNumTracks())
        {
            owner.selectClip (-1, -1);
            owner.setSelectedTrack (trackIndex);
        }
    }

    PlaylistPanel& owner;
    PlayheadLine playhead;
};

//==============================================================================
class PlaylistPanel::HeaderList : public juce::Component
{
public:
    explicit HeaderList (PlaylistPanel& o) : owner (o) {}

    juce::Rectangle<int> muteRectFor (int index) const
    {
        auto row = juce::Rectangle<int> (0, index * rowHeight - scrollY, getWidth(), rowHeight).reduced (10, 0);
        auto buttons = row.removeFromRight (60);
        return buttons.removeFromLeft (28).withSizeKeepingCentre (24, 20);
    }

    juce::Rectangle<int> soloRectFor (int index) const
    {
        auto row = juce::Rectangle<int> (0, index * rowHeight - scrollY, getWidth(), rowHeight).reduced (10, 0);
        auto buttons = row.removeFromRight (60);
        buttons.removeFromLeft (28);
        return buttons.withSizeKeepingCentre (24, 20);
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (LoxLookAndFeel::panel());

        const int numTracks = owner.project.getNumTracks();

        for (int i = 0; i < numTracks; ++i)
        {
            const int y = i * rowHeight - scrollY;

            if (y + rowHeight < 0 || y > getHeight())
                continue;

            auto row = juce::Rectangle<int> (0, y, getWidth(), rowHeight);
            const auto& track = owner.project.getTrack (i);

            g.setColour (i == owner.selectedTrack ? LoxLookAndFeel::panelRaised() : LoxLookAndFeel::panelAlt());
            g.fillRect (row);

            g.setColour (juce::Colour (track.colour));
            g.fillRect (row.removeFromLeft (4).reduced (0, 6));

            g.setColour (i == owner.selectedTrack ? LoxLookAndFeel::text() : LoxLookAndFeel::text().withAlpha (0.85f));
            g.setFont (LoxLookAndFeel::labelFont (12.5f, true));
            g.drawFittedText (track.name, row.reduced (12, 0).removeFromTop (rowHeight / 2),
                              juce::Justification::centredLeft, 1);

            g.setColour (LoxLookAndFeel::textDim());
            g.setFont (LoxLookAndFeel::labelFont (10.5f));
            g.drawFittedText (juce::String ((int) track.clips.size()) + " clip"
                                  + ((track.clips.size() == 1) ? "" : "s"),
                              row.reduced (12, 0).removeFromBottom (rowHeight / 2 - 4),
                              juce::Justification::centredLeft, 1);

            // Mute / solo
            auto muteRect = muteRectFor (i);
            auto soloRect = soloRectFor (i);

            g.setColour (track.muted ? LoxLookAndFeel::recordRed() : LoxLookAndFeel::panel().darker (0.2f));
            g.fillRoundedRectangle (muteRect.toFloat(), 3.0f);
            g.setColour (track.muted ? juce::Colours::white : LoxLookAndFeel::textDim());
            g.setFont (LoxLookAndFeel::labelFont (10.0f, true));
            g.drawText ("M", muteRect, juce::Justification::centred);

            g.setColour (track.soloed ? LoxLookAndFeel::playhead() : LoxLookAndFeel::panel().darker (0.2f));
            g.fillRoundedRectangle (soloRect.toFloat(), 3.0f);
            g.setColour (track.soloed ? juce::Colours::black : LoxLookAndFeel::textDim());
            g.drawText ("S", soloRect, juce::Justification::centred);

            g.setColour (LoxLookAndFeel::outline().withAlpha (0.7f));
            g.fillRect (0, y + rowHeight - 1, getWidth(), 1);
        }

        g.setColour (LoxLookAndFeel::outline());
        g.fillRect (getWidth() - 1, 0, 1, getHeight());
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int index = (int) std::floor ((e.y + scrollY) / (double) rowHeight);

        if (index < 0 || index >= owner.project.getNumTracks())
            return;

        auto& track = owner.project.getTrack (index);

        if (muteRectFor (index).contains (e.getPosition()))
        {
            track.muted = ! track.muted;
            owner.project.notifyChanged();
            repaint();
            return;
        }

        if (soloRectFor (index).contains (e.getPosition()))
        {
            track.soloed = ! track.soloed;
            owner.project.notifyChanged();
            repaint();
            return;
        }

        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu menu;
            menu.addItem (1, "Rename track...");
            menu.addItem (2, "Add empty track");
            menu.addSeparator();
            menu.addItem (3, "Delete track", owner.project.getNumTracks() > 1);

            menu.showMenuAsync (juce::PopupMenu::Options(),
                                [safe = juce::Component::SafePointer<PlaylistPanel> (&owner), index] (int result)
                                {
                                    if (safe == nullptr)
                                        return;

                                    if (result == 1)
                                    {
                                        safe->showRenameTrack (index);
                                    }
                                    else if (result == 2)
                                    {
                                        safe->project.addTrack ("Track " + juce::String (safe->project.getNumTracks() + 1),
                                                                ProjectModel::defaultTrackColour (safe->project.getNumTracks()));
                                        safe->project.notifyChanged();
                                    }
                                    else if (result == 3)
                                    {
                                        safe->project.removeTrack (index);
                                        safe->setSelectedTrack (juce::jlimit (0, juce::jmax (0, safe->project.getNumTracks() - 1),
                                                                             safe->selectedTrack));
                                    }
                                });
            return;
        }

        owner.setSelectedTrack (index);
    }

    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int index = (int) std::floor ((e.y + scrollY) / (double) rowHeight);

        if (index >= 0 && index < owner.project.getNumTracks())
            owner.showRenameTrack (index);
    }

    PlaylistPanel& owner;
    int scrollY = 0;
};

//==============================================================================
class PlaylistPanel::RulerComponent : public juce::Component
{
public:
    explicit RulerComponent (PlaylistPanel& o) : owner (o) {}

    void paint (juce::Graphics& g) override
    {
        g.fillAll (LoxLookAndFeel::panel().darker (0.15f));

        const auto& data = owner.project.data;
        const double pixelsPerBeat = owner.pixelsPerBeat;
        const int beatsPerBar = juce::jmax (1, data.timeSigNum);
        const double firstBeat = scrollX / pixelsPerBeat;
        const double lastBeat = (scrollX + getWidth()) / pixelsPerBeat;

        g.setFont (LoxLookAndFeel::labelFont (10.5f, true));

        for (int bar = (int) std::floor (firstBeat / beatsPerBar); bar <= (int) std::ceil (lastBeat / beatsPerBar); ++bar)
        {
            const double beat = (double) bar * beatsPerBar;
            const int x = (int) std::round (beat * pixelsPerBeat - scrollX);

            g.setColour (LoxLookAndFeel::textDim());
            g.fillRect (x, getHeight() - 8, 1, 8);

            g.setColour (LoxLookAndFeel::text().withAlpha (0.7f));
            g.drawText (juce::String (bar + 1), x + 4, 1, 40, getHeight() - 9,
                        juce::Justification::centredLeft, false);
        }

        if (data.loopEnabled)
        {
            const int x1 = (int) std::round (data.loopStartBeats * pixelsPerBeat - scrollX);
            const int x2 = (int) std::round (data.loopEndBeats * pixelsPerBeat - scrollX);
            g.setColour (LoxLookAndFeel::accent());
            g.fillRect (x1, getHeight() - 4, juce::jmax (1, x2 - x1), 3);
        }

        g.setColour (LoxLookAndFeel::outline());
        g.fillRect (0, getHeight() - 1, getWidth(), 1);
    }

    void mouseDown (const juce::MouseEvent& e) override   { seek (e); }
    void mouseDrag (const juce::MouseEvent& e) override   { seek (e); }

    void seek (const juce::MouseEvent& e)
    {
        const double beat = juce::jmax (0.0, (double) (e.x + scrollX) / owner.pixelsPerBeat);

        if (owner.onSeekSeconds)
            owner.onSeekSeconds (owner.secondsFromBeats (beat));
    }

    PlaylistPanel& owner;
    int scrollX = 0;
};

//==============================================================================
void PlaylistPanel::LanesViewport::visibleAreaChanged (const juce::Rectangle<int>&)
{
    if (owner.ruler != nullptr)
    {
        owner.ruler->scrollX = getViewPositionX();
        owner.ruler->repaint();
    }

    if (owner.headers != nullptr)
    {
        owner.headers->scrollY = getViewPositionY();
        owner.headers->repaint();
    }
}

//==============================================================================
PlaylistPanel::PlaylistPanel (ProjectModel& p, AudioFileCache& c, AudioEngine& e)
    : project (p), cache (c), engine (e)
{
    title.setText ("PLAYLIST", juce::dontSendNotification);
    title.setFont (LoxLookAndFeel::labelFont (11.0f, true));
    title.setColour (juce::Label::textColourId, LoxLookAndFeel::textDim());
    addAndMakeVisible (title);

    snapButton.setClickingTogglesState (true);
    snapButton.setToggleState (true, juce::dontSendNotification);
    snapButton.setColour (juce::TextButton::buttonColourId, LoxLookAndFeel::panelRaised());
    snapButton.setColour (juce::TextButton::buttonOnColourId, LoxLookAndFeel::accentDark());
    snapButton.setTooltip ("Snap clip moves to 1/4 beat");
    addAndMakeVisible (snapButton);

    addTrackButton.setColour (juce::TextButton::buttonColourId, LoxLookAndFeel::panelRaised());
    addTrackButton.onClick = [this]
    {
        project.addTrack ("Track " + juce::String (project.getNumTracks() + 1),
                          ProjectModel::defaultTrackColour (project.getNumTracks()));
        project.notifyChanged();
    };
    addAndMakeVisible (addTrackButton);

    zoomOutButton.onClick = [this] { setZoom (pixelsPerBeat / 1.25); };
    zoomInButton.onClick = [this] { setZoom (pixelsPerBeat * 1.25); };
    addAndMakeVisible (zoomOutButton);
    addAndMakeVisible (zoomInButton);

    viewport = std::make_unique<LanesViewport> (*this);
    canvas = std::make_unique<LaneCanvas> (*this);
    headers = std::make_unique<HeaderList> (*this);
    ruler = std::make_unique<RulerComponent> (*this);

    viewport->setViewedComponent (canvas.get(), false);
    viewport->setScrollBarsShown (true, true);
    viewport->setScrollBarThickness (10);
    addAndMakeVisible (viewport.get());
    addAndMakeVisible (headers.get());
    addAndMakeVisible (ruler.get());

    refreshFromProject();
}

PlaylistPanel::~PlaylistPanel()
{
    viewport->setViewedComponent (nullptr, false);
}

void PlaylistPanel::setSelectedTrack (int index)
{
    if (selectedTrack == index)
        return;

    selectedTrack = juce::jlimit (0, juce::jmax (0, project.getNumTracks() - 1), index);

    if (onTrackSelected)
        onTrackSelected (selectedTrack);

    if (headers != nullptr) headers->repaint();
    if (canvas != nullptr)  canvas->repaint();
}

void PlaylistPanel::selectClip (int trackIndex, int clipIndex)
{
    selectedClipTrack = trackIndex;
    selectedClipIndex = clipIndex;

    if (canvas != nullptr)
        for (auto* child : canvas->getChildren())
            if (auto* clipView = dynamic_cast<ClipView*> (child))
                clipView->repaint();

    if (trackIndex >= 0)
        setSelectedTrack (trackIndex);
}

void PlaylistPanel::deleteSelection()
{
    if (selectedClipTrack < 0 || selectedClipIndex < 0)
        return;

    project.removeClip (selectedClipTrack, selectedClipIndex);
    selectedClipTrack = -1;
    selectedClipIndex = -1;

    if (onProjectEdited)
        onProjectEdited();
}

void PlaylistPanel::duplicateSelection()
{
    if (selectedClipTrack < 0 || selectedClipIndex < 0)
        return;

    auto& track = project.getTrack (selectedClipTrack);

    if (selectedClipIndex >= (int) track.clips.size())
        return;

    auto copy = track.clips[(size_t) selectedClipIndex];
    copy.startBeats += copy.lengthBeats;
    track.clips.push_back (copy);
    project.notifyChanged();

    if (onProjectEdited)
        onProjectEdited();
}

void PlaylistPanel::commitClipPosition (int trackIndex, int clipIndex, double newStartBeats)
{
    if (trackIndex < 0 || trackIndex >= project.getNumTracks())
        return;

    auto& clips = project.getTrack (trackIndex).clips;

    if (clipIndex < 0 || clipIndex >= (int) clips.size())
        return;

    clips[(size_t) clipIndex].startBeats = juce::jmax (0.0, newStartBeats);
    project.notifyChanged();
}

void PlaylistPanel::showClipMenu (int trackIndex, int clipIndex)
{
    juce::PopupMenu menu;
    menu.addItem (1, "Duplicate clip");
    menu.addItem (2, "Delete clip");

    menu.showMenuAsync (juce::PopupMenu::Options(),
                        [safe = juce::Component::SafePointer<PlaylistPanel> (this), trackIndex, clipIndex] (int result)
                        {
                            if (safe == nullptr || result == 0)
                                return;

                            safe->selectClip (trackIndex, clipIndex);

                            if (result == 1)
                                safe->duplicateSelection();
                            else if (result == 2)
                                safe->deleteSelection();
                        });
}

void PlaylistPanel::showRenameTrack (int trackIndex)
{
    if (trackIndex < 0 || trackIndex >= project.getNumTracks())
        return;

    auto* window = new juce::AlertWindow ("Rename track", "New name for this track:",
                                          juce::MessageBoxIconType::NoIcon);
    window->addTextEditor ("name", project.getTrack (trackIndex).name, {});
    window->addButton ("Rename", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    window->enterModalState (true, juce::ModalCallbackFunction::create (
        [safe = juce::Component::SafePointer<PlaylistPanel> (this), trackIndex, window] (int result)
        {
            const auto name = (result == 1) ? window->getTextEditorContents ("name").trim() : juce::String();
            delete window;

            if (safe == nullptr || name.isEmpty())
                return;

            if (trackIndex < safe->project.getNumTracks())
            {
                safe->project.getTrack (trackIndex).name = name;
                safe->project.notifyChanged();
            }
        }), false);
}

void PlaylistPanel::setZoom (double newPixelsPerBeat)
{
    pixelsPerBeat = juce::jlimit (6.0, 220.0, newPixelsPerBeat);
    updateCanvasSize();
    rebuildClips();

    if (ruler != nullptr) ruler->repaint();
}

void PlaylistPanel::updateCanvasSize()
{
    const int width = juce::jmax (viewport->getMaximumVisibleWidth(),
                                  (int) std::ceil (project.getLengthBeats() * pixelsPerBeat) + 240);
    const int height = juce::jmax (viewport->getMaximumVisibleHeight(),
                                   juce::jmax (1, project.getNumTracks()) * rowHeight);

    canvas->setSize (width, height);
}

void PlaylistPanel::rebuildClips()
{
    if (canvas == nullptr)
        return;

    // Rebuild while the mouse is down would delete the component being dragged.
    if (juce::ModifierKeys::getCurrentModifiers().isAnyMouseButtonDown())
    {
        juce::Component::SafePointer<PlaylistPanel> safe (this);
        juce::MessageManager::callAsync ([safe]
        {
            if (safe != nullptr)
                safe->refreshFromProject();
        });
        return;
    }

    auto oldChildren = canvas->getChildren();

    for (auto* child : oldChildren)
        if (dynamic_cast<ClipView*> (child) != nullptr)
            delete child;

    canvas->removeAllChildren();
    canvas->addAndMakeVisible (canvas->playhead);

    for (int t = 0; t < project.getNumTracks(); ++t)
    {
        const auto& track = project.getTrack (t);

        for (int c = 0; c < (int) track.clips.size(); ++c)
        {
            const auto& clip = track.clips[(size_t) c];
            auto audio = cache.get (project.resolveFile (clip.file));

            auto* view = new ClipView (*this, t, c, audio, juce::Colour (track.colour));
            const int x = (int) std::round (clip.startBeats * pixelsPerBeat);
            const int w = juce::jmax (14, (int) std::round (clip.lengthBeats * pixelsPerBeat));
            view->setBounds (x, t * rowHeight + 3, w, rowHeight - 7);
            view->setSelected (t == selectedClipTrack && c == selectedClipIndex);
            canvas->addAndMakeVisible (view);
        }
    }

    canvas->playhead.toFront (false);
}

void PlaylistPanel::refreshFromProject()
{
    if (canvas == nullptr)
        return;

    updateCanvasSize();
    rebuildClips();
    headers->repaint();
    ruler->repaint();
    repaint();
}

void PlaylistPanel::updatePlayhead (double seconds)
{
    playheadSeconds = seconds;

    if (canvas == nullptr)
        return;

    const int x = juce::jmax (0, (int) std::round (beatsFromSeconds (seconds) * pixelsPerBeat));

    canvas->playhead.setBounds (x, 0, 2, canvas->getHeight());

    // Keep the playhead on screen while playing.
    if (engine.isPlaying() && viewport != nullptr)
    {
        auto visible = viewport->getViewArea();

        if (x < visible.getX() || x > visible.getRight() - 40)
            viewport->setViewPosition (juce::jmax (0, x - 80), viewport->getViewPositionY());
    }
}

double PlaylistPanel::beatsFromSeconds (double seconds) const
{
    return seconds / (project.data.bpm > 0 ? 60.0 / project.data.bpm : 0.5);
}

double PlaylistPanel::secondsFromBeats (double beats) const
{
    return beats * (project.data.bpm > 0 ? 60.0 / project.data.bpm : 0.5);
}

double PlaylistPanel::snapBeats (double beats) const
{
    if (! snapButton.getToggleState())
        return beats;

    return std::round (beats * 4.0) / 4.0;
}

bool PlaylistPanel::isInterestedInDragSource (const SourceDetails& details)
{
    const auto path = details.description.toString();
    return path.isNotEmpty() && juce::File (path).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg;m4a");
}

void PlaylistPanel::itemDropped (const SourceDetails& details)
{
    if (! onClipDropped)
        return;

    const juce::File file (details.description.toString());

    if (! file.existsAsFile())
        return;

    const int x = details.localPosition.x - headerWidth + viewport->getViewPositionX();
    const int y = details.localPosition.y - rulerHeight + viewport->getViewPositionY();

    int trackIndex = juce::jlimit (0, juce::jmax (0, project.getNumTracks() - 1), y / rowHeight);
    const double beats = snapBeats (juce::jmax (0.0, (double) x / pixelsPerBeat));

    onClipDropped (file, trackIndex, beats);
}

void PlaylistPanel::paint (juce::Graphics& g)
{
    g.fillAll (LoxLookAndFeel::panel().darker (0.1f));

    // Corner above the track headers
    g.setColour (LoxLookAndFeel::panel().darker (0.15f));
    g.fillRect (0, topBarHeight, headerWidth, rulerHeight);

    g.setColour (LoxLookAndFeel::outline());
    g.fillRect (0, topBarHeight + rulerHeight - 1, headerWidth, 1);
    g.fillRect (headerWidth - 1, topBarHeight, 1, getHeight() - topBarHeight);

    g.setColour (LoxLookAndFeel::outline());
    g.fillRect (0, topBarHeight - 1, getWidth(), 1);
}

void PlaylistPanel::resized()
{
    auto bounds = getLocalBounds();
    auto top = bounds.removeFromTop (topBarHeight);

    title.setBounds (top.removeFromLeft (86).reduced (10, 0));
    zoomOutButton.setBounds (top.removeFromRight (28).reduced (0, 4));
    zoomInButton.setBounds (top.removeFromRight (28).reduced (0, 4));
    top.removeFromRight (6);
    snapButton.setBounds (top.removeFromRight (74).reduced (0, 5));
    top.removeFromRight (6);
    addTrackButton.setBounds (top.removeFromRight (72).reduced (0, 5));

    auto rulerRow = bounds.removeFromTop (rulerHeight);
    ruler->setBounds (rulerRow.withTrimmedLeft (headerWidth));

    headers->setBounds (bounds.removeFromLeft (headerWidth));
    viewport->setBounds (bounds);

    updateCanvasSize();
}

} // namespace lox
