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

class HeaderView : public juce::Component
{
public:
    HeaderView (AppContext& context);

    std::function<void (bool)> onSettingsToggled;

    void dismissSettings ();
    void sidebarWidthChanged ();

    void paint (juce::Graphics& g) override;
    void resized () override;

    static constexpr int kHeight { 32 };

private:
    /// Shows the record count while a filter is narrowing the view, and hides it otherwise.
    void updateFilterStatus ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeaderView)
    AppContext appContext;
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    juce::ImageButton clearButton;
    juce::ImageButton pauseButton;
    juce::ImageButton filterButton;
    /// Shows or hides the device panel under the event list.
    juce::TextButton devicePanelButton { "Device" };
    /// "showing N of M records" while any filter is narrowing the view.
    juce::Label filterStatusLabel;
};
