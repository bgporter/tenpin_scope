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

#include "deviceInfoText.h"
#include "model/deviceInfo.h"

/**
 * @brief The Profiles tab: a section for each function block, with its profiles, or why it has none to show.
 *
 * Shows a snapshot of a DeviceInfo, taken by update (); the owner calls it when the DeviceInfo may have changed,
 * and then layoutForWidth.
 */
class ProfilesView : public juce::Component
{
public:
    ProfilesView () = default;

    /// Takes a fresh snapshot of this DeviceInfo (none: shows nothing) and repaints if it changed.
    void update (std::optional<DeviceInfo> info);

    /// Sizes this view to \c width wide, and as tall as its content; returns the height.
    int layoutForWidth (int width);

    void paint (juce::Graphics& g) override;

    static constexpr int kRowHeight { 20 };

private:
    /// One function block's part of the view.
    struct Section
    {
        juce::String title;
        /// Why there are no profiles to list, or empty.
        juce::String status;
        /// True when the status is worth a warning colour.
        bool warn { false };
        std::vector<std::vector<juce::String>> rows;
        bool operator== (const Section&) const = default;
    };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProfilesView)
    std::vector<Section> sections;
    /// What is shown when there are no function blocks to make sections of.
    juce::String emptyMessage;
};
