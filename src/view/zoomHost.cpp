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
