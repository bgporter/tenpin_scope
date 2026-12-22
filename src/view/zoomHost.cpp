// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "zoomHost.h"

#include "model/zoom.h"

ZoomHost::SidewaysViewport::SidewaysViewport ()
{
    setWantsKeyboardFocus (false);
    setScrollBarsShown (false, true, false, false);
}

void ZoomHost::SidewaysViewport::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (wheel.deltaX != 0.f)
        juce::Viewport::mouseWheelMove (e, wheel);
}

ZoomHost::ZoomHost (AppContext& appContext, std::unique_ptr<juce::Component> theContent, int theMinContentWidth)
: persistentContext { appContext }
, content { std::move (theContent) }
, minContentWidth { theMinContentWidth }
{
    jassert (content != nullptr);
    zoomedArea.addAndMakeVisible (*content);
    viewport.setViewedComponent (&zoomedArea, false);
    addAndMakeVisible (viewport);

    persistentContext.zoomPercent.onPropertyChange ([this] (const juce::Identifier&) { resized (); });

    setSize (content->getWidth (), content->getHeight ());
}

void ZoomHost::resized ()
{
    viewport.setBounds (getLocalBounds ());

    const int percent  = zoom::nearestStep (persistentContext.zoomPercent.get ());
    const int width    = juce::jmax (getWidth (), minContentWidth * percent / 100);
    const bool scrolls = width > getWidth ();
    const int height   = juce::jmax (0, getHeight () - (scrolls ? viewport.getScrollBarThickness () : 0));
    zoomedArea.setSize (width, height);

    // rounded up, so the content covers the whole area: at most the last part of one pixel is clipped
    const auto unzoomed = [percent] (int size) { return (size * 100 + percent - 1) / percent; };
    content->setBounds (0, 0, unzoomed (width), unzoomed (height));
    content->setTransform (juce::AffineTransform::scale ((float) percent / 100.f));
}
