#pragma once

#include "Theme.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>

/** A scroll bar whose thumb has a handle at each end: drag one to zoom, with the other end of
    the view staying where it is. Double-click the thumb to see everything. Horizontal unless
    made vertical, when "left" and "right" mean top and bottom. */
class ZoomScrollBar : public juce::Component,
                      public juce::SettableTooltipClient
{
public:
    /** Where the thumb is for a view of [start, start + visible) out of [0, total). It's as
        wide as its share of the bar, but never too narrow to get hold of. */
    struct Geometry
    {
        double width = 1.0, total = 1.0, start = 0.0, visible = 1.0;

        double minThumb() const { return juce::jmin(kMinThumb, width * 0.5); }
        double thumbWidth() const { return juce::jlimit(minThumb(), width, width * visible / total); }
        double thumbX() const
        {
            const double hidden = total - visible;
            return hidden > 0.0 ? juce::jlimit(0.0, 1.0, start / hidden) * (width - thumbWidth()) : 0.0;
        }
        /** The start of the view with the thumb moved by this many pixels. */
        double startAfterMove(double pixels) const
        {
            const double room = width - thumbWidth();
            return room > 0.0 ? juce::jlimit(0.0, juce::jmax(0.0, total - visible), start + pixels / room * (total - visible)) : start;
        }
        /** How much is visible with the thumb widened by this many pixels. Once the thumb is as
            narrow as it gets, dragging on keeps zooming in, by the same ratio for every pixel. */
        double visibleAfterWidening(double pixels) const;
    };

    explicit ZoomScrollBar(bool vertical = false);

    /** Ignored during a drag, except for the view itself: the ends of the bar stay put. */
    void setRange(double total, double start, double visible);
    /** The least and most that can be visible. */
    void setVisibleLimits(double least, double most) { leastVisible = least; mostVisible = most; }

    std::function<void(double start)> onScroll;
    std::function<void(double start, double visible)> onZoom;
    std::function<void()> onFit, onDragEnd;

    enum class Part { none, thumb, leftHandle, rightHandle };
    /** The part at this distance along the bar (x, or y when vertical). */
    Part partAt(float along) const;

    void paint(juce::Graphics&) override;
    void resized() override { view.width = juce::jmax(1, vertical ? getHeight() : getWidth()); }
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int kHeight = 14;
    static constexpr double kMinThumb = 48.0;
    static constexpr double kHandle = 12.0;

private:
    const bool vertical;
    Geometry view, atStart;
    double leastVisible = 1.0, mostVisible = 1.0e12;
    Part hovered = Part::none, dragging = Part::none;

    void setHovered(Part);
    float along(const juce::MouseEvent& e) const { return vertical ? e.position.y : e.position.x; }
    float alongAtDown(const juce::MouseEvent& e) const { return vertical ? e.mouseDownPosition.y : e.mouseDownPosition.x; }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ZoomScrollBar)
};
