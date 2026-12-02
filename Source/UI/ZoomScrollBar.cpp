#include "ZoomScrollBar.h"
#include <cmath>

double ZoomScrollBar::Geometry::visibleAfterWidening(double pixels) const
{
    const double least = minThumb();
    const double perPixel = total / width;
    const double proportional = visible / perPixel;
    const double from = proportional >= least ? proportional : least + least * std::log(juce::jmax(1.0e-9, proportional / least));
    const double to = from + pixels;
    return perPixel * (to >= least ? to : least * std::exp((to - least) / least));
}

ZoomScrollBar::ZoomScrollBar(bool isVertical) : vertical(isVertical)
{
    setTooltip(vertical ? "Drag to scroll. Drag either end to make the tracks taller or shorter. Double-click to fit them all."
                        : "Drag to scroll. Drag either end to zoom. Double-click to see the whole song.");
    setWantsKeyboardFocus(false);
}

void ZoomScrollBar::setRange(double total, double start, double visible)
{
    if (dragging == Part::none)
        view.total = juce::jmax(1.0, total);
    view.start = start;
    view.visible = juce::jlimit(1.0, juce::jmax(1.0, view.total), visible);
    repaint();
}

ZoomScrollBar::Part ZoomScrollBar::partAt(float x) const   // x: along the bar
{
    const double from = view.thumbX(), to = from + view.thumbWidth();
    if (x < from || x >= to)
        return Part::none;
    if (x < from + kHandle)
        return Part::leftHandle;
    return x >= to - kHandle ? Part::rightHandle : Part::thumb;
}

void ZoomScrollBar::setHovered(Part part)
{
    if (part == hovered)
        return;
    hovered = part;
    const auto resize = vertical ? juce::MouseCursor::UpDownResizeCursor : juce::MouseCursor::LeftRightResizeCursor;
    setMouseCursor(part == Part::leftHandle || part == Part::rightHandle ? resize : juce::MouseCursor::NormalCursor);
    repaint();
}

void ZoomScrollBar::paint(juce::Graphics& g)
{
    g.fillAll(Theme::bg);
    const auto active = dragging != Part::none ? dragging : hovered;
    // Drawn as if horizontal; a vertical bar swaps the axes.
    const auto flip = [this](juce::Rectangle<float> r) { return vertical ? juce::Rectangle<float>(r.getY(), r.getX(), r.getHeight(), r.getWidth()) : r; };
    const float across = (float) (vertical ? getWidth() : getHeight());
    const auto thumb = juce::Rectangle<double>(view.thumbX(), 0.0, view.thumbWidth(), across).toFloat().reduced(1.0f, 2.0f);
    g.setColour(active == Part::thumb ? Theme::outline.brighter(0.15f) : Theme::outline);
    g.fillRoundedRectangle(flip(thumb), 4.0f);

    const auto handle = [&](Part part, float centre)
    {
        g.setColour(active == part ? Theme::accent : Theme::textDim);
        for (const float offset : { -1.5f, 1.5f })
            g.fillRect(flip(juce::Rectangle<float>(1.0f, thumb.getHeight() - 4.0f).withCentre({ centre + offset, thumb.getCentreY() })));
    };
    handle(Part::leftHandle, thumb.getX() + 6.0f);
    handle(Part::rightHandle, thumb.getRight() - 6.0f);
}

void ZoomScrollBar::mouseMove(const juce::MouseEvent& e) { setHovered(partAt(along(e))); }
void ZoomScrollBar::mouseExit(const juce::MouseEvent&) { setHovered(Part::none); }

void ZoomScrollBar::mouseDown(const juce::MouseEvent& e)
{
    const auto part = partAt(along(e));
    if (part == Part::none)
    {
        // Beside the thumb: a page that way.
        const double page = view.visible * (along(e) < view.thumbX() ? -0.9 : 0.9);
        if (onScroll)
            onScroll(juce::jlimit(0.0, juce::jmax(0.0, view.total - view.visible), view.start + page));
        return;
    }
    dragging = part;
    atStart = view;
    repaint();
}

void ZoomScrollBar::mouseDrag(const juce::MouseEvent& e)
{
    const double moved = along(e) - alongAtDown(e);
    const double end = atStart.start + atStart.visible;
    if (dragging == Part::thumb && onScroll)
        onScroll(atStart.startAfterMove(moved));
    else if (dragging == Part::rightHandle && onZoom)
    {
        const double most = juce::jmin(mostVisible, atStart.total - atStart.start);
        onZoom(atStart.start, juce::jmax(leastVisible, juce::jmin(most, atStart.visibleAfterWidening(moved))));
    }
    else if (dragging == Part::leftHandle && onZoom)
    {
        const double most = juce::jmin(mostVisible, end);
        const double visible = juce::jmax(leastVisible, juce::jmin(most, atStart.visibleAfterWidening(-moved)));
        onZoom(juce::jmax(0.0, end - visible), visible);
    }
}

void ZoomScrollBar::mouseUp(const juce::MouseEvent& e)
{
    if (dragging == Part::none)
        return;
    dragging = Part::none;
    if (onDragEnd)
        onDragEnd();
    setHovered(isMouseOver() ? partAt(along(e)) : Part::none);
    repaint();
}

void ZoomScrollBar::mouseDoubleClick(const juce::MouseEvent& e)
{
    if (partAt(along(e)) != Part::none && onFit)
        onFit();
}

void ZoomScrollBar::mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails& wheel)
{
    const double delta = vertical ? wheel.deltaY : (wheel.deltaX != 0.0f ? wheel.deltaX : wheel.deltaY);
    if (onScroll)
        onScroll(juce::jlimit(0.0, juce::jmax(0.0, view.total - view.visible), view.start - delta * view.visible * 0.3));
}
