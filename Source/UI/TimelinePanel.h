#pragma once
#include "Theme.h"
#include "../PluginProcessor.h"

namespace sp::ui
{
//==============================================================================
/** The arrangement grid: one track per device (pattern clips) plus the parameter lanes
    the user has opened under it. Device names and lane names stay on the left, the
    bar ruler stays on top; the rest scrolls. */
class TimelineView : public juce::Component,
                     public juce::SettableTooltipClient
{
public:
    explicit TimelineView (SuperPatternProcessor&);

    static constexpr int headerWidth = 176;
    static constexpr int rulerHeight = 36;
    static constexpr int markerHeight = 15;   // top of the ruler: loop band and end flag
    static constexpr int trackHeight = 38;
    static constexpr int laneHeight  = 28;

    void refresh();                      // 30 Hz from the editor
    int  getContentWidth() const;        // grid only, in pixels
    int  getContentHeight() const;       // all rows
    void setScroll (int x, int y);
    int  getScrollX() const { return scrollX; }
    int  getScrollY() const { return scrollY; }
    void setZoom (float pixelsPerBeat, int anchorX = -1);
    float getZoom() const { return proc.timelineZoom; }
    void zoomToFit();
    bool followPlayhead = true;

    std::function<void()> onScrollChanged;   // also called when the content size changes

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    struct Row
    {
        Device* device = nullptr;
        int lane = -1;            // -1: the pattern track, otherwise an index into device->getParams()
        int y = 0, h = 0;         // content coordinates (before scrolling)
    };

    enum class Part { none, header, headerAdd, headerClose, ruler, loopStart, loopEnd, loopBand, endMarker,
                      clip, clipEdge, ghost, empty };
    struct Hit
    {
        int row = -1;
        int clip = -1;
        Part part = Part::none;
    };

    // Layout
    void buildRows();
    Hit hitAt (juce::Point<int>) const;
    double beatAt (int x) const;
    int xOf (double beat) const;
    int rowTop (const Row& r) const { return rulerHeight + r.y - scrollY; }
    std::vector<double> clipStarts (const Device&) const;   // n + 1 entries: starts, then the end
    double bar() const { return proc.barBeats(); }

    // Painting
    void paintRuler (juce::Graphics&, double songLen);
    void paintTrack (juce::Graphics&, const Row&, int playingClip);
    void paintLane (juce::Graphics&, const Row&, int playingClip);
    void paintHeaders (juce::Graphics&);
    int  playingClipOf (const Device&) const;

    // Editing
    void edit (Device&, const std::function<void (std::vector<timeline::Clip>&)>&);
    void appendCurrent (Device&);
    void setValueFromMouse (const Row&, int clip, int y);
    void showClipMenu (Device&, int clip);
    void showPatternMenu (Device&, int clip);
    void showTrackMenu (Device&);
    void showLaneMenu (const Row&, int clip);
    void showAddLaneMenu (Device&);
    void selectOnDevice (Device&, int pattern);

    SuperPatternProcessor& proc;
    std::vector<Row> rows;
    int seenRackVersion = -1;
    int contentHeight = 0;
    int scrollX = 0, scrollY = 0;
    int lastContentWidth = -1;

    // Selection and dragging
    Device* selDevice = nullptr;
    int selClip = -1;
    enum class Drag { none, resize, move, value, marker, playhead } drag = Drag::none;
    double dragCue = 0.0;                            // where the dragged playhead is
    void movePlayhead (double beat);                 // play from there (jumps now when playing)
    Part dragMarker = Part::none;
    double dragLoopStart = 0.0, dragLoopEnd = 0.0, dragBeat = 0.0;
    double snap (double beat, bool fine) const;      // to bars, or beats when fine
    void showRulerMenu();
    int dragRow = -1, dragClip = -1, dragTarget = -1;
    bool dragMoved = false;
    Hit hover;
};

//==============================================================================
/** The panel at the bottom of the editor: a resize grip, a small toolbar and the view. */
class TimelinePanel : public juce::Component,
                      private juce::ScrollBar::Listener
{
public:
    explicit TimelinePanel (SuperPatternProcessor&);

    static constexpr int gripHeight = 8;
    static constexpr int barHeight  = 30;

    void refresh();
    std::function<void (int)> onHeightDragged;   // the height the user wants

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void updateScrollBars();
    void scrollBarMoved (juce::ScrollBar*, double) override;

    SuperPatternProcessor& proc;
    TimelineView view;
    juce::ScrollBar hbar { false }, vbar { true };
    juce::TextButton loopBtn { "LOOP" }, hostBtn { "HOST" }, endBtn { "END" }, followBtn { "FOLLOW" }, zoomOutBtn, zoomInBtn, fitBtn { "FIT" };
    juce::Slider repeatSlider;   // passes of the loop, 0 = forever
    juce::Label infoLbl;
    int dragStartHeight = 0, dragStartScreenY = 0;
    bool draggingGrip = false;
};
} // namespace sp::ui
