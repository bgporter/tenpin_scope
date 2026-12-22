// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
