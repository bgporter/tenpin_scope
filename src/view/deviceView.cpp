// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "deviceView.h"

#include "model/midiEndpointProperties.h"
#include "lookAndFeel.h"

#include <numeric>

namespace
{
constexpr int slideAnimationId = 1;
constexpr int slideMs          = 150;
} // namespace

///===========================================================================

DeviceView::DeviceView (AppContext& theAppContext)
: appContext { theAppContext }
, runtimeContext { appContext }
, persistentContext { appContext }
, midiProperties { runtimeContext }
, animator { std::make_unique<friz::DisplaySyncController> (this) }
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

void DeviceView::slideToNewHeights ()
{
    bool animate = isShowing ();
#if RUN_UNIT_TESTS
    animate = animate || animateOffScreen;
#endif
    if (!animate)
    {
        endSlide ();
        layoutRows ();
        return;
    }

    // from where each card is now, which may be part way through an earlier slide
    animator.cancelAnimation (slideAnimationId, false);
    slideFrom.clear ();
    for (auto& endpointView : endpointViews)
    {
        slideFrom.push_back (endpointView->getHeight ());
        endpointView->setClosing (endpointView->getHeight () > endpointView->getIdealHeight ());
    }
    slideProgress = 0.f;

    // quick to start, so that it answers the click at once
    auto slide = friz::makeAnimation<friz::Parametric> (slideAnimationId, 0.f, 1.f, slideMs,
                                                        friz::Parametric::CurveType::kEaseOutCubic);
    slide->onUpdate (
        [this] (int, const std::array<float, 1>& values)
        {
            slideProgress = values[0];
            if (slideProgress >= 1.f)
                endSlide ();
            layoutRows ();
        });
    animator.addAnimation (std::move (slide));
}

void DeviceView::endSlide ()
{
    // one that has just reached its end is left for the animator to clear away
    if (slideProgress < 1.f)
        animator.cancelAnimation (slideAnimationId, false);
    slideProgress = 1.f;
    slideFrom.clear ();
    for (auto& endpointView : endpointViews)
        endpointView->setClosing (false);
}

void DeviceView::layoutRows ()
{
    auto* selected          = selectedEndpointView ();
    const bool hadNoSize    = viewport.getHeight () == 0;
    const bool keepSelected = selected != nullptr
                              && (hadNoSize || viewport.getViewArea ().intersects (selected->getBounds ()));
    viewport.setBounds (getLocalBounds ());

    std::vector<int> heights;
    for (size_t i = 0; i < endpointViews.size (); ++i)
    {
        const int ideal = endpointViews[i]->getIdealHeight ();
        const int from  = i < slideFrom.size () ? slideFrom[i] : ideal;
        heights.push_back (from + juce::roundToInt (slideProgress * static_cast<float> (ideal - from)));
    }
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
    endSlide ();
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
        endpointViews.back ()->onCondensedChange = [this] { slideToNewHeights (); };
    }
#endif
    layoutRows ();
    restoreSelection ();
}

void DeviceView::restoreSelection ()
{
    // what is remembered is a real endpoint, and a saved one may have its index
    if (midiProperties.isViewing ())
        return;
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
#include "controller/captureViewer.h"
#include "model/savedEndpoints.h"
#include "test/test_DeviceView.inl"
#endif
