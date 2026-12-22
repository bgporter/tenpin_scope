// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "eventListView.h"
#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

class DataView : public juce::Component,
                 public juce::ScrollBar::Listener
{
public:
    DataView (AppContext& appContext);
    ~DataView () override;

    void paint (juce::Graphics& g) override;

    void resized () override;

    std::function<void ()> onDismissSettings;

    // ScrollBar::Listener
    void scrollBarMoved (juce::ScrollBar* scrollBar, double newRangeStart) override;

    // MouseListener (registered on viewport to catch event-list clicks)
    void mouseDown (const juce::MouseEvent&) override;

    /// Passed over by a screen reader, which finds the list itself (named "Event list") in its place: a group
    /// around it would be one more level to go into before the list selects a row.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

private:
    /// Hides the settings panel if it is showing: what a click on the event list does.
    void dismissSettings ();

    AppContext appContext;
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    EventListViewport viewport { eventListView };
    EventListView eventListView;
    bool wasAtBottomBeforeAdd { false };
};
