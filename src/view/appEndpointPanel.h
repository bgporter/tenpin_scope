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

#include "panelCloseButton.h"
#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

/**
 * @brief The detail panel for the app's own endpoint: the publish switch, the name, why publishing isn't available,
 * and the identity it is published with (manufacturer, family, model, revision, Product Instance ID, MUID and its one
 * block). It reads AppEndpointSettings and AppEndpointState only.
 */
class AppEndpointPanel : public juce::Component
{
public:
    explicit AppEndpointPanel (AppContext& theAppContext);

    void paint (juce::Graphics& g) override;
    void resized () override;
    void lookAndFeelChanged () override;

private:
    /// Shows the settings and the state as they stand.
    void update ();
    /// Saves what is in the name field, as far as the settings take it, and shows what they kept.
    void commitName ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppEndpointPanel)
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    AppEndpointSettings settings;
    AppEndpointState state;
    juce::Label titleLabel;
    PanelCloseButton closeButton;
    juce::ToggleButton publishToggle { "Publish this app as a MIDI 2.0 endpoint" };
    juce::Label nameLabel { {}, "Name" };
    juce::TextEditor nameEditor;
    juce::Label reasonLabel;
    /// The identity, one field to a label pair.
    juce::OwnedArray<juce::Label> fieldLabels;
    juce::OwnedArray<juce::Label> fieldValues;
};
