// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "accessibleItem.h"
#include "endpointView.h"
#include "model/appContext.h"
#include "model/midiProperties.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

/**
 * @brief The sidebar: one EndpointView for each endpoint, stacked in a list that scrolls, each row as tall as its
 * lines need in the current text size.
 *
 * To a screen reader this component, the size of what shows, is the group titled Endpoints that holds the rows; the
 * viewport and the full-height content inside it are passed over, since VoiceOver won't go into an element that
 * reaches far off the screen. The list scrolls by itself only to show a row that is selected or takes the keyboard
 * focus, never because endpoints come, go or change.
 *
 * A card that is condensed or expanded slides to its new height, and those below move with it. Any other change, such
 * as an endpoint arriving, is laid out at once.
 */
class DeviceView : public juce::Component,
                   public juce::FocusChangeListener
{
public:
    DeviceView (AppContext& theAppContext);
    ~DeviceView () override;
    void paint (juce::Graphics& g) override;
    /// Measures the rows again and keeps the selected row in view, if it was.
    void resized () override;
    /// A new text size: measures the rows again, as resized () does.
    void lookAndFeelChanged () override;

    /**
     * @brief Create a child component for each endpoint that we've
     * known about, whether it's active now or not.
     */
    void rebuild ();

    /// The keyboard focus moving onto an endpoint's view, or onto one of its buttons, scrolls that view into view.
    /// JUCE also calls this when the window becomes active again, with the focus where it was: that moves nothing.
    void globalFocusChanged (juce::Component* focused) override;

#if RUN_UNIT_TESTS
    /// Has \c controller time the cards' changes of height, though the view is not on screen.
    void animateWith (std::unique_ptr<friz::Controller> controller)
    {
        animator.setController (std::move (controller));
        animateOffScreen = true;
    }
#endif

private:
    /// Moves every card from the height it has now to the one it needs, or lays them out at once when off screen.
    void slideToNewHeights ();
    /// Ends any slide, leaving the cards to be laid out at the heights they need.
    void endSlide ();
    /// Measures the endpoint views and stacks them in the content, which is as tall as they are together; part
    /// way through a slide, at the heights they have reached. The selected endpoint's view, if it showed even in part (or the list had no size yet), is scrolled fully into view.
    void layoutRows ();
    /// Scrolls the list just enough to show the whole of an endpoint's view, or its top if it is taller than the list.
    void scrollToShow (const EndpointView& endpointView);
    /// The selected endpoint's view, if it has one.
    EndpointView* selectedEndpointView () const;
    /// The endpoint view this component is, or is in, if any.
    EndpointView* endpointViewContaining (juce::Component* component) const;
    /// Selects the endpoint that was selected when the app last ran, if it is one of ours.
    void restoreSelection ();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DeviceView)
    AppContext appContext;
    RuntimeContext runtimeContext;
    PersistentContext persistentContext;
    MidiProperties midiProperties;
    std::vector<std::unique_ptr<EndpointView>> endpointViews;
    /// What had the keyboard focus when JUCE last said, so only a move of the focus scrolls the list.
    juce::Component::SafePointer<juce::Component> lastFocused;
    /// What the viewport scrolls: the rows, stacked.
    PassThrough<juce::Component> content;
    PassThrough<juce::Viewport> viewport;
    /// The height each card is sliding from, in the order of endpointViews; empty when none is.
    std::vector<int> slideFrom;
    /// How far the slide has got, 0 to 1.
    float slideProgress { 1.f };
#if RUN_UNIT_TESTS
    bool animateOffScreen { false };
#endif
    /// Last, so that it stops before what it moves is gone.
    friz::Animator animator;
};