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

private:
    /// Measures the endpoint views and stacks them in the content, which is as tall as they are together. The selected
    /// endpoint's view, if it showed even in part (or the list had no size yet), is scrolled fully into view.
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
};