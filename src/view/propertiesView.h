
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

#include "propertiesTab.h"
#include "model/device.h"
#include "model/deviceInfo.h"

/**
 * @brief The Properties tab: the resources each function block lists on the left, grouped by function block, and
 * the data of the selected resource on the right.
 *
 * A block with no resource list to show says why instead (a device without Property Exchange reads as "not
 * supported"). The data is the decoded property data: JSON pretty-printed, other text as it is, anything else as a
 * hex dump, cut off at scope::kPeViewMaxChars.
 *
 * A resource the device lets us set has an Edit button: the data becomes an editable JSON text, sent as typed with
 * Send (a full Set, or a partial one of JSON Pointer to value where the device allows it, in the encoding chosen),
 * and Revert puts back what the device last said. The view only asks for the Set (ResourceInfo::requestSet); the
 * CiInitiator sends it. Editing ends when the device accepts the Set, which reads the value again.
 *
 * A resource the device lets us subscribe to has a Subscribe button beside Edit, lit while the subscription is on;
 * the list marks each resource we are subscribed to (a hollow mark while it is suspended for a pause). The button
 * only asks (ResourceInfo::requestSubscribe); the CiInitiator sends the start or end, and the device's updates
 * change the data shown.
 *
 * A list the device lets us read in pages shows its first page; while it is partly read, a Read more button beside
 * Edit and Subscribe asks for the next page (ResourceInfo::requestReadMore ()), and only partial Sets can be sent.
 *
 * A line's spec problems show as a warning after its status ("1 spec problem"), and the selected resource's are
 * written out under its summary, one a line.
 *
 * A resource that needs a resId is a row that opens to show its resIds, one row each, and says how many it has. Its
 * own row shows what its ResourceList entry allows and an Add field, to type a resId; nothing is sent for it. A resId's
 * row works like an ordinary resource, except that it is read only once it is selected.
 *
 * What it shows and what each control does is decided by a PropertiesTab; this view only forwards what the user does
 * to it as commands and puts its snapshot into the widgets. The owner calls update () when the DeviceInfo may have
 * changed. Unlike the other tabs it fills the space it is given, with a scroll bar of its own for each side.
 */
class PropertiesView : public juce::Component,
                       private juce::ListBoxModel
{
public:
    PropertiesView ();

    /// Takes a fresh snapshot of this DeviceInfo (none: shows nothing) and updates what changed. \c sendReason is why
    /// nothing may be sent to the device now, if it can't be: editing cannot start, nor Send, and the edit says why.
    void update (std::optional<DeviceInfo> info, SendReason sendReason = SendReason::canSend);

    /// Whether spec problems are shown (PropertiesTab::checkSpecProblems), from the next update () on.
    void setCheckSpecProblems (bool check) { tab.checkSpecProblems = check; }

    void resized () override;
    void paint (juce::Graphics& g) override;
    void lookAndFeelChanged () override;
    void parentHierarchyChanged () override;

    static constexpr int kRowHeight { 22 };
    static constexpr int kListWidth { 340 };

private:
    using Line = PropertiesTab::Line;

    // ListBoxModel
    int getNumRows () override { return static_cast<int> (shown.lines.size ()); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent& e) override;
    /// What a screen reader says for a row: its text, and the state the row shows by colour or by a mark.
    juce::String getNameForRow (int row) override;
    /// Return, or a screen reader's press, on a resource with resIds opens or closes it, as a double-click does.
    void returnKeyPressed (int row) override;

    /// Opens or closes a resource's list of resIds.
    void toggleExpanded (int row);
    /// Runs a command on the tab with the DeviceInfo shown (nothing without one), then shows what it changed.
    template <typename Command> void command (Command&& run);
    /// Brings the tab up to the DeviceInfo shown, and shows its snapshot.
    void refresh ();
    /// Puts a snapshot into the list and the widgets, changing only what differs.
    void show (const PropertiesTab::Snapshot& snapshot);
    /// Draws a line's status from \c x, then its spec problem warning after it in warningText, in the current font.
    void drawStatus (juce::Graphics& g, const Line& line, int x, int width, int height, bool selected = false);
    bool isSelected (int row) const { return row >= 0 && row == shown.selectedLine; }
    void applyColours ();
    static void showControl (juce::Component& component, const PropertiesTab::Control& control);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PropertiesView)
    PropertiesTab tab;
    /// The snapshot on screen.
    PropertiesTab::Snapshot shown;
    /// True while the list is being rebuilt: the list box may move its selection then, and that is not the user.
    bool rebuilding { false };
    /// The DeviceInfo shown (a copy shares its data), and why nothing can be sent to it, if it can't.
    std::optional<DeviceInfo> lastInfo;
    SendReason sendReason { SendReason::canSend };
    juce::ListBox list { "resources", this };
    juce::Label capabilitiesLabel;
    juce::Label summaryLabel;
    /// The selected resource's spec problems, one a line, in warningText; hidden when it has none.
    juce::Label specProblemsLabel;
    juce::TextEditor viewer;
    /// The open and closed triangles of a resource with resIds, in the palette's colour.
    juce::Image disclosureOpen;
    juce::Image disclosureClosed;

    juce::TextButton editButton { "Edit" };
    juce::TextButton fullButton { "Full" };
    juce::TextButton partialButton { "Partial" };
    juce::ComboBox encodingBox;
    juce::TextButton sendButton { "Send" };
    juce::TextButton revertButton { "Revert" };
    juce::TextButton subscribeButton { "Subscribe" };
    juce::TextButton readMoreButton { "Read more" };
    juce::TextEditor resIdEditor;
    juce::TextButton addButton { "Add" };
    /// The Set's state, what is wrong with the text, or why the resource cannot be edited.
    juce::Label editStatusLabel;
    /// Gives editStatusLabel the colour of the level of what it shows.
    void colourEditStatus ();
};
