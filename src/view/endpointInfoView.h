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

#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "accessibleItem.h"
#include "deviceInfoText.h"
#include "model/deviceInfo.h"

/**
 * @brief The Endpoint tab: the endpoint's fields, then a table with a row for each of its function blocks.
 *
 * Shows a snapshot of a DeviceInfo, taken by update (); the owner calls it when the DeviceInfo may have changed.
 * A screen reader finds each field and each function block's row as an AccessibleItem.
 */
class EndpointInfoView : public juce::Component
{
public:
    EndpointInfoView () { setTitle ("Endpoint info"); }

    /// Takes a fresh snapshot of this DeviceInfo (none: shows nothing) and repaints if it changed. The owner then
    /// calls layoutForWidth, since the height depends on what is shown. A MIDI 1.0 device has no endpoint fields
    /// to show, only its function block, so \c showEndpointFields is false for it.
    void update (std::optional<DeviceInfo> info, bool showEndpointFields = true);

    /// Sizes this view to \c width wide, and as tall as its content; returns the height.
    int layoutForWidth (int width);

    void paint (juce::Graphics& g) override;

    static constexpr int kRowHeight { 20 };

private:
    int fieldColumns (int width) const;
    int tableWidth () const;
    /// Makes the accessible items again, for what is shown at the current width.
    void rebuildItems ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EndpointInfoView)
    std::vector<deviceInfoText::Field> fields;
    std::vector<std::vector<juce::String>> rows;
    AccessibleItems items { *this };
};
