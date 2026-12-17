/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

#include "resizeHandle.h"

#include "lookAndFeel.h"

ResizeHandle::ResizeHandle (Binding theBinding, LinePosition linePosition_)
: binding { std::move (theBinding) }
, linePosition { linePosition_ }
{
    // a mouse-only drag handle, drawn as a line: nothing for a screen reader
    setAccessible (false);
}

ResizeHandle::ResizeHandle (cello::Value<int>& rcValue, cello::Value<int>& pcValue, cello::Value<bool>& dragging,
                            LinePosition theLinePosition)
: ResizeHandle (Binding { [&rcValue] { return rcValue.get (); },
                          [&rcValue] (int v) { rcValue = v; },
                          [&rcValue, &pcValue] { pcValue = rcValue.get (); },
                          [&dragging] (bool d) { dragging = d; } },
                theLinePosition)
{
}

void ResizeHandle::paint (juce::Graphics& g)
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette = laf->getPalette ();

    if (isHovered || isBeingDragged)
    {
        g.fillAll (palette.highlightedFill.get ());
        return;
    }

    int lineX { 0 };
    switch (linePosition)
    {
        case LinePosition::left:   lineX = 0;                break;
        case LinePosition::centre: lineX = getWidth () / 2;  break;
        case LinePosition::right:  lineX = getWidth () - 1;  break;
    }

    const float totalH  = static_cast<float> (getHeight ());
    const float splitY  = static_cast<float> (headerHeight);

    if (headerHeight > 0)
    {
        g.setColour (palette.deepBackground.get ());
        g.drawVerticalLine (lineX, 0.f, splitY);
        g.setColour (palette.divider.get ());
        g.drawVerticalLine (lineX, splitY, totalH);
    }
    else
    {
        g.setColour (palette.divider.get ());
        g.drawVerticalLine (lineX, 0.f, totalH);
    }
}

void ResizeHandle::mouseDown (const juce::MouseEvent&)
{
    stopTimer ();
    hasMoved       = false;
    if (binding.dragging)
        binding.dragging (true);
    isBeingDragged = true;
    repaint ();
}

void ResizeHandle::mouseUp (const juce::MouseEvent&)
{
    if (binding.commit)
        binding.commit ();
    if (binding.dragging)
        binding.dragging (false);
    isBeingDragged = false;
    isHovered      = isMouseOver ();
    setMouseCursor (juce::MouseCursor::NormalCursor);
    repaint ();
}

void ResizeHandle::mouseDrag (const juce::MouseEvent& e)
{
    // a click that never moves starts no drag
    if (!hasMoved)
    {
        hasMoved       = true;
        dragMaxValue   = onDragStart ? onDragStart () : std::numeric_limits<int>::max ();
        dragStartValue = binding.get ();
    }
    binding.set (juce::jmin (dragStartValue + e.getDistanceFromDragStartX (), dragMaxValue));
}

void ResizeHandle::mouseEnter (const juce::MouseEvent&)
{
    startTimer (100);
    setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
}

void ResizeHandle::mouseExit (const juce::MouseEvent&)
{
    stopTimer ();
    isHovered = false;
    if (!isBeingDragged)
        setMouseCursor (juce::MouseCursor::NormalCursor);
    repaint ();
}

void ResizeHandle::timerCallback ()
{
    stopTimer ();
    if (isMouseOver ())
    {
        isHovered = true;
        repaint ();
    }
}
