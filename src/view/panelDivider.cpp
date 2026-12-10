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

#include "panelDivider.h"

#include "lookAndFeel.h"

PanelDivider::PanelDivider (cello::Value<int>& theRuntimeHeight, cello::Value<int>& theSavedHeight,
                            cello::Value<bool>& theDragging)
: runtimeHeight { theRuntimeHeight }
, savedHeight { theSavedHeight }
, dragging { theDragging }
{
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    // a mouse-only drag handle, drawn as a line: nothing for a screen reader
    setAccessible (false);
}

void PanelDivider::paint (juce::Graphics& g)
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
    g.setColour (palette.divider.get ());
    g.drawHorizontalLine (getHeight () / 2, 0.0f, static_cast<float> (getWidth ()));
}

void PanelDivider::mouseDown (const juce::MouseEvent&)
{
    dragging       = true;
    isBeingDragged = true;
    dragStartHeight = runtimeHeight.get ();
    dragMaxHeight   = onDragStart ? onDragStart () : std::numeric_limits<int>::max ();
    repaint ();
}

void PanelDivider::mouseDrag (const juce::MouseEvent& e)
{
    runtimeHeight = juce::jmin (dragStartHeight - e.getDistanceFromDragStartY (), dragMaxHeight);
}

void PanelDivider::mouseUp (const juce::MouseEvent&)
{
    savedHeight    = runtimeHeight.get ();
    dragging       = false;
    isBeingDragged = false;
    isHovered      = isMouseOver ();
    repaint ();
}

void PanelDivider::mouseEnter (const juce::MouseEvent&)
{
    isHovered = true;
    repaint ();
}

void PanelDivider::mouseExit (const juce::MouseEvent&)
{
    isHovered = false;
    repaint ();
}
