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

#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

class DataViewHeader : public juce::Component
{
public:
    DataViewHeader (AppContext& context);

    void paint (juce::Graphics& g) override;
    void resized () override;
    /// Only holds the column titles, which a screen reader finds as text.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

    static constexpr int kHeaderHeight { 32 };

private:
    void updateSourceTitle ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DataViewHeader)
    AppContext appContext;
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    juce::Label endpointsLabel;
    /// A column title whose tooltip is asked for as it is shown.
    struct Title : public juce::Label
    {
        std::function<juce::String ()> describe;
        /// What a screen reader calls it, when that isn't its text.
        juce::String spokenName;
        juce::String getTooltip () override { return describe ? describe () : juce::Label::getTooltip (); }
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override;
    };

    Title timeLabel;
    Title endpointLabel;
    juce::Label eventLabel;
    juce::Label dataLabel;
};
