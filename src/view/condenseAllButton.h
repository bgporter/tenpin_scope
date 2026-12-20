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

#include "panelIconButton.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "model/runtimeContext.h"

/**
 * @brief The button in the "Endpoints" header: condenses every card if any is full size, and otherwise expands them
 * all. Its icon and title say which the next press will do, worked out from the endpoints' own condensed values.
 */
class CondenseAllButton : public PanelIconButton,
                          private juce::ValueTree::Listener
{
public:
    explicit CondenseAllButton (AppContext& theAppContext);
    ~CondenseAllButton () override;

private:
    bool anyFullSize () const;
    /// The icon, title and tooltip for what a press would do now.
    void update ();

    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved (juce::ValueTree& parent, juce::ValueTree& child, int index) override;

    RuntimeContext runtimeContext;
    MidiProperties midiProperties;
    /// The endpoints' tree, listened to for cards changing size and endpoints coming and going.
    juce::ValueTree endpoints;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CondenseAllButton)
};
