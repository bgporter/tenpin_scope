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
