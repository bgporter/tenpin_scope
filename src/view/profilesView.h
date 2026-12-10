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
 * @brief The Profiles tab: a section for each function block, with its profiles, or why it has none to show.
 *
 * Each profile has a button that asks to switch it on or off. A click only asks (ProfileInfo::requestSwitch): the
 * state shown changes when the device reports it, and a rejection or no reply is shown beside the button.
 *
 * Shows a snapshot of a DeviceInfo, taken by update (); the owner calls it when the DeviceInfo may have changed,
 * and then layoutForWidth.
 *
 * A screen reader finds each section title and profile as an AccessibleItem; a profile whose switch can be used is
 * a button that asks to switch it, as a click on the switch does.
 */
class ProfilesView : public juce::Component
{
public:
    ProfilesView ();

    /// Takes a fresh snapshot of this DeviceInfo (none: shows nothing) and repaints if it changed. \c canSend is
    /// whether the switches can be used: the endpoint can send and recording is not paused.
    void update (std::optional<DeviceInfo> info, bool canSend = true);

    /// Sizes this view to \c width wide, and as tall as its content; returns the height.
    int layoutForWidth (int width);

    void paint (juce::Graphics& g) override;
    void mouseUp (const juce::MouseEvent& event) override;

    static constexpr int kRowHeight { 20 };

private:
    /// One profile: the cells of its row, and what its switch says and does.
    struct Row
    {
        std::vector<juce::String> cells;
        /// Which profile it is, to find it again when its switch is clicked.
        int block { -1 };
        juce::String profileId;
        int address { 0 };
        bool enabled { false };
        juce::String switchLabel;
        juce::String note;
        /// How much the note says went wrong: an error when the switch was rejected, a warning otherwise.
        StatusLevel noteLevel { StatusLevel::none };
        bool switchUsable { false };
        bool operator== (const Row&) const = default;
    };

    /// One function block's part of the view.
    struct Section
    {
        juce::String title;
        /// Why there are no profiles to list, or empty.
        juce::String status;
        /// How much the status says went wrong, which decides its colour.
        StatusLevel level { StatusLevel::none };
        std::vector<Row> rows;
        bool operator== (const Section&) const = default;
    };

    /// Asks to switch this row's profile, as a click on its switch does.
    void requestSwitch (const Row& row);
    /// Makes the accessible items again, for what is shown at the current width.
    void rebuildItems ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProfilesView)
    /// Where a usable switch was drawn, for the click.
    struct Hit
    {
        juce::Rectangle<int> area;
        Row row;
    };

    std::vector<Section> sections;
    std::vector<Hit> hits;
    /// The DeviceInfo the snapshot came from (a copy shares its data), to ask for a switch in.
    std::optional<DeviceInfo> lastInfo;
    bool canSend { true };
    /// What is shown when there are no function blocks to make sections of.
    juce::String emptyMessage;
    AccessibleItems items { *this };
};
