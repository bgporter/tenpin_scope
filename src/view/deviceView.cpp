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

#include "deviceView.h"

#include "model/midiEndpointProperties.h"
#include "lookAndFeel.h"

#include <numeric>

///===========================================================================

DeviceView::DeviceView (AppContext& theAppContext)
: appContext { theAppContext }
, runtimeContext { appContext }
, persistentContext { appContext }
, midiProperties { runtimeContext }
{
    // the sidebar, as a screen reader names it
    setTitle ("Endpoints");
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    // the rows and their buttons are the Tab stops, not the viewport round them
    viewport.setWantsKeyboardFocus (false);
    addAndMakeVisible (viewport);
    rebuild ();

    // set up the callbacks....
    midiProperties.endpoints.onChildAdded   = [this] (juce::ValueTree&, int, int) { rebuild (); };
    midiProperties.endpoints.onChildRemoved = [this] (juce::ValueTree&, int, int) { rebuild (); };
    midiProperties.endpoints.onChildMoved   = [this] (juce::ValueTree&, int, int) { rebuild (); };

    // however an endpoint is selected, its row is brought into view
    runtimeContext.selectedEndpoint.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            if (auto* endpointView = selectedEndpointView ())
                scrollToShow (*endpointView);
        });
    juce::Desktop::getInstance ().addFocusChangeListener (this);
}

DeviceView::~DeviceView ()
{
    juce::Desktop::getInstance ().removeFocusChangeListener (this);
}

void DeviceView::globalFocusChanged (juce::Component* focused)
{
    if (focused == lastFocused.getComponent ())
        return;
    lastFocused = focused;
    if (auto* endpointView = endpointViewContaining (focused))
        scrollToShow (*endpointView);
}

void DeviceView::paint (juce::Graphics& g)
{
    const auto& palette = _10PinLookAndFeel::paletteFor (*this);
    g.fillAll (palette.windowBackground.get ());
}

void DeviceView::resized ()
{
    layoutRows ();
}

void DeviceView::lookAndFeelChanged ()
{
    layoutRows ();
}

void DeviceView::layoutRows ()
{
    auto* selected          = selectedEndpointView ();
    const bool hadNoSize    = viewport.getHeight () == 0;
    const bool keepSelected = selected != nullptr
                              && (hadNoSize || viewport.getViewArea ().intersects (selected->getBounds ()));
    viewport.setBounds (getLocalBounds ());

    std::vector<int> heights;
    for (auto& endpointView : endpointViews)
        heights.push_back (endpointView->getIdealHeight ());
    const int height = std::accumulate (heights.begin (), heights.end (), 0);
    // the rows are as wide as what the scroll bar leaves, when there is one
    const bool scrolls = height > viewport.getHeight ();
    const int width    = viewport.getWidth () - (scrolls ? viewport.getScrollBarThickness () : 0);
    content.setSize (width, height);

    int y = 0;
    for (size_t i = 0; i < endpointViews.size (); ++i)
    {
        endpointViews[i]->setBounds (0, y, width, heights[i]);
        y += heights[i];
    }
    if (keepSelected)
        scrollToShow (*selected);
}

void DeviceView::scrollToShow (const EndpointView& endpointView)
{
    const auto view = viewport.getViewArea ();
    int top         = view.getY ();
    if (endpointView.getBottom () > view.getBottom ())
        top = endpointView.getBottom () - view.getHeight ();
    if (endpointView.getY () < top)
        top = endpointView.getY ();
    viewport.setViewPosition (view.getX (), top);
}

EndpointView* DeviceView::selectedEndpointView () const
{
    const int selected = runtimeContext.selectedEndpoint.get ();
    for (const auto& endpointView : endpointViews)
        if (endpointView->endpointIndex () == selected)
            return endpointView.get ();
    return nullptr;
}

EndpointView* DeviceView::endpointViewContaining (juce::Component* component) const
{
    for (const auto& endpointView : endpointViews)
        if (component == endpointView.get () || endpointView->isParentOf (component))
            return endpointView.get ();
    return nullptr;
}

void DeviceView::rebuild ()
{
    endpointViews.clear ();
#if 0
    for (auto i { 0 }; i < midiProperties.getNumChildren (); ++i)
    {
        endpointViews.push_back (std::make_unique<EndpointView> (appContext, midiProperties[i]));
        addAndMakeVisible (endpointViews.back ().get ());
    }
#else
    for (const auto& endpoint : midiProperties.endpoints)
    {
        endpointViews.push_back (std::make_unique<EndpointView> (appContext, endpoint));
        content.addAndMakeVisible (endpointViews.back ().get ());
        endpointViews.back ()->onCondensedChange = [this] { layoutRows (); };
    }
#endif
    layoutRows ();
    restoreSelection ();
}

void DeviceView::restoreSelection ()
{
    // an endpoint that was selected last time is selected again when it shows up; one that is gone selects nothing
    const int current = runtimeContext.selectedEndpoint.get ();
    for (const auto& tree : midiProperties.endpoints)
        if (MidiEndpointProperties { tree }.endpointIndex.get () == current)
            return;
    const auto savedId = persistentContext.selectedEndpointId.get ();
    if (savedId.isEmpty ())
        return;
    for (const auto& tree : midiProperties.endpoints)
    {
        MidiEndpointProperties props { tree };
        if (props.endpointIdString.get () == savedId)
        {
            runtimeContext.selectedEndpoint = props.endpointIndex.get ();
            return;
        }
    }
}

#if RUN_UNIT_TESTS
#include "test/test_DeviceView.inl"
#endif
