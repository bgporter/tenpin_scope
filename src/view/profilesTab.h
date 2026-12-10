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

#include <vector>

#include <JuceHeader.h>

#include "model/device.h"
#include "model/deviceInfo.h"
#include "model/statusLevel.h"

/**
 * @brief What the Profiles tab shows, without its widgets: a section for each function block, with its profiles or
 * why it has none to show. ProfilesView puts it into widgets; it writes nothing.
 */
struct ProfilesSnapshot
{
    /// One profile: the cells of its line, and what its switch says and does.
    struct Profile
    {
        std::vector<juce::String> cells;
        /// Which profile it is, to find it again when its switch is pressed.
        int block { -1 };
        juce::String profileId;
        int address { 0 };
        /// What the switch would do ("Turn on"), or where its request stands ("Sending...").
        juce::String switchLabel;
        /// What the last request came to, if it did not take: an error when rejected, a warning otherwise.
        StatusLine note;
        /// The switch can be pressed now.
        bool switchUsable { false };
        /// Why the switch is disabled when it is because nothing can be sent to the device; empty otherwise.
        juce::String disabledReason;
        /// What the switch says of itself after its label, to a screen reader and as its tooltip: why nothing can be
        /// sent, or else its note, so pressing "Retry" says what went wrong; empty when there is nothing to add.
        juce::String switchDescription;
        bool operator== (const Profile&) const = default;
    };

    /// One function block's part of the tab.
    struct Section
    {
        /// "Function block N: name", or "MIDI 1.0 device".
        juce::String title;
        /// Why there are no profiles to list ("No profiles" when it answered with none), or empty when it has some.
        StatusLine status;
        std::vector<Profile> profiles;
        bool operator== (const Section&) const = default;
    };

    std::vector<Section> sections;
    /// What is shown when there are no function blocks to make sections of.
    juce::String emptyMessage;
};

/// The Profiles tab for this DeviceInfo now; \c sendReason is why nothing can be sent to the device, if it can't.
ProfilesSnapshot profilesSnapshot (DeviceInfo& info, SendReason sendReason, double now);

/**
 * @brief Asks to switch a profile to the opposite of what the device reports, as a press on its switch does. Only
 * asks: the profile's state changes when the device reports it. Checks again that it can be asked, since a screen
 * reader's press can come after the switch stopped being usable.
 *
 * @return false if nothing was asked: no such profile, its request is out, or the device can't be sent to.
 */
bool requestProfileSwitch (DeviceInfo& info, int block, const juce::String& profileId, int address,
                           SendReason sendReason, double now);
