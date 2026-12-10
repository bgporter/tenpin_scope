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

#include "dataView.h"
#include "rowLayout.h"

#include "lookAndFeel.h"

DataView::DataView (AppContext& theAppContext)
: appContext { theAppContext }
, persistentContext { appContext }
, runtimeContext { appContext }
, eventListView { appContext }
{
    setTitle ("Event list");
    viewport.setTitle ("Records");
    addAndMakeVisible (viewport);

    viewport.setViewedComponent (&eventListView, false);

    viewport.getVerticalScrollBar ().addListener (this);
    viewport.addMouseListener (this, true);

    runtimeContext.col1Width.onPropertyChange ([this] (const juce::Identifier&) { repaint (); });
    runtimeContext.col2Width.onPropertyChange ([this] (const juce::Identifier&) { repaint (); });
    runtimeContext.col3Width.onPropertyChange ([this] (const juce::Identifier&) { repaint (); });
}

DataView::~DataView ()
{
    viewport.removeMouseListener (this);
    viewport.getVerticalScrollBar ().removeListener (this);
}

void DataView::paint (juce::Graphics& g)
{
    const auto& palette = _10PinLookAndFeel::paletteFor (*this);
    g.fillAll (palette.deepBackground.get ());

    const auto columns = rowLayout::Columns::drawn (runtimeContext, getWidth (), getLookAndFeel ());
    g.setColour (palette.divider.get ());
    g.drawVerticalLine (columns.timeDividerX (), 0.f, static_cast<float> (getHeight ()));
    g.drawVerticalLine (columns.endpointDividerX (), 0.f, static_cast<float> (getHeight ()));
    g.drawVerticalLine (columns.eventDividerX (), 0.f, static_cast<float> (getHeight ()));
}

void DataView::resized ()
{
    // The list always leaves room for the vertical scroll bar, which can appear without a resize: the rows,
    // the header and the resize handles then all fit their columns to the same width.
    eventListView.resizeViewport (getLocalBounds (), rowLayout::listWidth (getWidth (), getLookAndFeel ()));
}

void DataView::scrollBarMoved (juce::ScrollBar* scrollBar, double newRangeStart)
{
    eventListView.visibleAreaChanged (viewport.getViewArea ());
}

std::unique_ptr<juce::AccessibilityHandler> DataView::createAccessibilityHandler ()
{
    // a group, not a button, so that a screen reader still goes into the list
    return std::make_unique<juce::AccessibilityHandler> (
        *this, juce::AccessibilityRole::group,
        juce::AccessibilityActions ().addAction (juce::AccessibilityActionType::press, [this] { dismissSettings (); }));
}

void DataView::mouseDown (const juce::MouseEvent&)
{
    dismissSettings ();
}

void DataView::dismissSettings ()
{
    if (runtimeContext.settingsPos.get () > 0.f && onDismissSettings)
        onDismissSettings ();
}
