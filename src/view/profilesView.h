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
#include "columnSet.h"
#include "profilesTab.h"
#include "model/deviceInfo.h"

class SectionView;

/**
 * @brief The Profiles tab: a section for each function block, with its profiles, or why it has none to show.
 *
 * A section is a title and status line over a DetailTable, whose columns are the same for every section and are
 * dragged like the event list's (see ColumnSet). Each profile has a juce::TextButton in its row that asks to switch
 * it on or off, disabled while it can't be used. Its tooltip and accessible description say why nothing can be sent
 * to the device, if that is why, or else what its last request came to ("Rejected: ..."). A click only asks
 * (requestProfileSwitch): the state shown changes when the device reports it, and a rejection or no reply is shown
 * after the switch, in the same cell.
 *
 * What it shows is profilesSnapshot () of a DeviceInfo, taken by update (); the owner calls it when the DeviceInfo
 * may have changed, and then layoutForWidth. This view keeps only the widgets, their focus and layout.
 *
 * A switch with the keyboard focus keeps it while it waits: this view holds the focus until it can be used again.
 *
 * A screen reader finds each section title and profile row as text (an AccessibleItem), and each profile's switch,
 * just after its row, as the button it is.
 */
class ProfilesView : public juce::Component,
                     private juce::ChangeListener
{
public:
    /// \c theColumns are the widths the owner keeps for this table; a view made without any has its own.
    explicit ProfilesView (std::shared_ptr<ColumnSet> theColumns = std::make_shared<ColumnSet> (columnSpecs ()));
    ~ProfilesView () override;

    /// The Profiles table's columns: ID, name, target, and state, which holds the switch and the note after it.
    static std::vector<ColumnSet::Spec> columnSpecs ();

    /// Takes a fresh snapshot of this DeviceInfo (none: shows nothing). \c sendReason is why nothing can be sent to
    /// the device, if it can't: then no switch can be used.
    void update (std::optional<DeviceInfo> info, SendReason sendReason = SendReason::canSend);

    /// Sizes this view to \c width wide (or the least the columns need), and as tall as its content; returns the
    /// height.
    int layoutForWidth (int width);

    /// Called when a column is dragged, which can change how wide the view needs to be: the owner lays it out again.
    std::function<void ()> onColumnsChanged;

    void focusLost (FocusChangeType cause) override;
    void lookAndFeelChanged () override;
    void parentHierarchyChanged () override;

    static constexpr int kRowHeight { 20 };

private:
    using Profile = ProfilesSnapshot::Profile;
    using Section = ProfilesSnapshot::Section;

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    /// Asks to switch this profile, as a click on its switch does.
    void requestSwitch (const Profile& profile);
    /// Makes a SectionView for each section, with its rows and the switches in them.
    void rebuildSections ();
    /// Gives each profile a switch, saying what its switch says; one profile's button is kept while the profiles
    /// change, so a click that changes its own profile is safe.
    void updateSwitches ();
    /// The profile with this index, counting through all the sections; nullptr when there is none.
    const Profile* profileAt (size_t index) const;
    void styleEmptyLabel ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProfilesView)

    std::shared_ptr<ColumnSet> columns;
    std::vector<Section> sections;
    std::vector<std::unique_ptr<SectionView>> sectionViews;
    /// One per profile, in the order of the sections and their profiles.
    std::vector<std::unique_ptr<juce::TextButton>> switches;
    /// The switch whose keyboard focus this view holds while it can't be used ("Sending...").
    std::optional<size_t> heldSwitch;
    /// The DeviceInfo the snapshot came from (a copy shares its data), to ask for a switch in.
    std::optional<DeviceInfo> lastInfo;
    SendReason sendReason { SendReason::canSend };
    /// What is shown when there are no function blocks to make sections of.
    juce::String emptyMessage;
    juce::Label emptyLabel;
    AccessibleItems items { *this };
};
