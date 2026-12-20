#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>

#include "Audio/AudioEngine.h"
#include "Audio/AudioFileCache.h"
#include "Core/ProjectModel.h"
#include "UI/LoxLookAndFeel.h"

namespace lox
{

/** The arrangement: track headers on the left, a scrolling lane area with real waveforms. */
class PlaylistPanel : public juce::Component,
                      public juce::DragAndDropTarget
{
public:
    PlaylistPanel (ProjectModel& project, AudioFileCache& cache, AudioEngine& engine);
    ~PlaylistPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    void refreshFromProject();
    void updatePlayhead (double seconds);

    int getSelectedTrack() const noexcept { return selectedTrack; }
    void setSelectedTrack (int index);

    /** Delete / duplicate the selected clip (keyboard shortcuts). */
    void deleteSelection();
    void duplicateSelection();

    std::function<void (const juce::File&, int trackIndex, double startBeats)> onClipDropped;
    std::function<void()> onProjectEdited;
    std::function<void (double)> onSeekSeconds;
    std::function<void (int)> onTrackSelected;

    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;

    static constexpr int rowHeight = 62;
    static constexpr int headerWidth = 196;
    static constexpr int rulerHeight = 24;
    static constexpr int topBarHeight = 34;

private:
    class LanesViewport;
    class LaneCanvas;
    class HeaderList;
    class RulerComponent;
    class ClipView;

    friend class LanesViewport;
    friend class LaneCanvas;
    friend class HeaderList;
    friend class RulerComponent;
    friend class ClipView;

    void rebuildClips();
    void updateCanvasSize();
    void setZoom (double newPixelsPerBeat);
    void selectClip (int trackIndex, int clipIndex);
    void commitClipPosition (int trackIndex, int clipIndex, double newStartBeats);
    void showRenameTrack (int trackIndex);
    void showClipMenu (int trackIndex, int clipIndex);
    double beatsFromSeconds (double seconds) const;
    double secondsFromBeats (double beats) const;
    double snapBeats (double beats) const;

    ProjectModel& project;
    AudioFileCache& cache;
    AudioEngine& engine;

    juce::Label title;
    juce::TextButton snapButton { "SNAP 1/4" };
    juce::TextButton addTrackButton { "+ TRACK" };
    IconButton zoomOutButton { IconButton::Icon::minus, "Zoom out" };
    IconButton zoomInButton { IconButton::Icon::plus, "Zoom in" };

    std::unique_ptr<LanesViewport> viewport;
    std::unique_ptr<LaneCanvas> canvas;
    std::unique_ptr<HeaderList> headers;
    std::unique_ptr<RulerComponent> ruler;

    double pixelsPerBeat = 26.0;
    int selectedTrack = 0;
    int selectedClipTrack = -1;
    int selectedClipIndex = -1;
    double playheadSeconds = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaylistPanel)
};

} // namespace lox
