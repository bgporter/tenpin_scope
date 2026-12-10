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

#include <memory>
#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "accessibleItem.h"
#include "profilesTab.h"
#include "model/deviceInfo.h"

/**
 * @brief The Profiles tab: a section for each function block, with its profiles, or why it has none to show.
 *
 * Each profile has a juce::TextButton that asks to switch it on or off, disabled while it can't be used. Its tooltip
 * and accessible description say why nothing can be sent to the device, if that is why, or else what its last request
 * came to ("Rejected: ..."). A click only asks
 * (requestProfileSwitch): the state shown changes when the device reports it, and a rejection or no reply is shown
 * beside the button.
 *
 * What it shows is profilesSnapshot () of a DeviceInfo, taken by update (); the owner calls it when the DeviceInfo
 * may have changed, and then layoutForWidth. This view keeps only the widgets, their focus, layout and painting.
 *
 * A switch with the keyboard focus keeps it while it waits: this view holds the focus until it can be used again.
 *
 * A screen reader finds each section title and profile row as text (an AccessibleItem), and each profile's switch,
 * just after its row, as the button it is.
 */
class ProfilesView : public juce::Component
{
public:
    ProfilesView ();

    /// Takes a fresh snapshot of this DeviceInfo (none: shows nothing) and repaints if it changed. \c sendReason is
    /// why nothing can be sent to the device, if it can't: then no switch can be used.
    void update (std::optional<DeviceInfo> info, SendReason sendReason = SendReason::canSend);

    /// Sizes this view to \c width wide, and as tall as its content; returns the height.
    int layoutForWidth (int width);

    void paint (juce::Graphics& g) override;
    void focusLost (FocusChangeType cause) override;

    static constexpr int kRowHeight { 20 };

private:
    using Profile = ProfilesSnapshot::Profile;
    using Section = ProfilesSnapshot::Section;

    /// Asks to switch this profile, as a click on its switch does.
    void requestSwitch (const Profile& profile);
    /// Makes the accessible items again, and places the switches, for what is shown at the current width.
    void rebuildItems ();
    /// Gives each profile a switch, saying what its switch says; one profile's button is kept while the profiles
    /// change, so a click that changes its own profile is safe.
    void updateSwitches ();
    /// The profile with this index, counting through all the sections; nullptr when there is none.
    const Profile* profileAt (size_t index) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProfilesView)

    std::vector<Section> sections;
    /// One per profile, in the order of the sections and their profiles.
    std::vector<std::unique_ptr<juce::TextButton>> switches;
    /// The switch whose keyboard focus this view holds while it can't be used ("Sending...").
    std::optional<size_t> heldSwitch;
    /// The DeviceInfo the snapshot came from (a copy shares its data), to ask for a switch in.
    std::optional<DeviceInfo> lastInfo;
    SendReason sendReason { SendReason::canSend };
    /// What is shown when there are no function blocks to make sections of.
    juce::String emptyMessage;
    AccessibleItems items { *this };
};
