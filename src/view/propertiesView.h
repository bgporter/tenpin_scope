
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
 * A resource that needs a resId is a row that opens to show its resIds, one row each, and says how many it has. Its
 * own row shows what its ResourceList entry allows and an Add field, to type a resId; nothing is sent for it. A resId's
 * row works like an ordinary resource, except that it is read only once it is selected.
 *
 * Shows a snapshot of a DeviceInfo, taken by update (); the owner calls it when the DeviceInfo may have changed.
 * Unlike the other tabs it fills the space it is given, with a scroll bar of its own for each side.
 */
class PropertiesView : public juce::Component,
                       private juce::ListBoxModel
{
public:
    PropertiesView ();

    /// Takes a fresh snapshot of this DeviceInfo (none: shows nothing) and updates what changed. \c canSend is
    /// false while nothing may be sent to the device (recording is paused): editing cannot start, nor Send.
    void update (std::optional<DeviceInfo> info, bool canSend = true);

    void resized () override;
    void paint (juce::Graphics& g) override;
    void lookAndFeelChanged () override;
    void parentHierarchyChanged () override;

    static constexpr int kRowHeight { 22 };
    static constexpr int kListWidth { 340 };

private:
    /// One line of the list: a function block's title, a resource of it (or a resId of a resource), or a note under
    /// the title.
    struct Row
    {
        enum class Kind
        {
            block,
            resource,
            note
        };
        Kind kind { Kind::note };
        /// The function block number, and (for a resource) its name; they say what the row stands for.
        int block { -1 };
        juce::String resource;
        /// For a resId's row, the resId.
        juce::String resId;
        /// The title, resource name or note.
        juce::String text;
        /// For a block: why there is no list. For a resource: why it has no data, if it does not.
        juce::String status;
        /// How much the status says went wrong, which decides its colour.
        StatusLevel level { StatusLevel::none };
        /// For a resource: we have a subscription to it, or had one until recording was paused.
        bool subscribed { false };
        /// For a resource: its subscription was ended for a pause in recording, to start again after it.
        bool suspended { false };
        /// For a resource that needs a resId: it opens to show its resIds, and whether it is open.
        bool expandable { false };
        bool expanded { false };
        bool operator== (const Row&) const = default;
    };

    /// What the data side shows.
    struct Detail
    {
        /// What the ResourceList entry allows.
        juce::String capabilities;
        juce::String summary;
        juce::String text;
        /// A resource is selected.
        bool resource { false };
        /// Its ResourceList entry says it can be set.
        bool settable { false };
        /// Why it cannot be edited, or empty if it can.
        juce::String editNote;
        /// Where its last Set stands, or empty.
        juce::String setStatus;
        /// A Set is on its way: another cannot be sent.
        bool setBusy { false };
        /// The device accepted the last Set.
        bool setOk { false };
        /// It takes partial Sets as well as full ones.
        bool canSetPartial { false };
        /// Why a full Set cannot be sent now (the list is partly read), or empty.
        juce::String fullSetNote;
        /// It is a list partly read, and more can be asked for now; and whether to show the button at all.
        bool readMoreUsable { false };
        bool showsReadMore { false };
        /// The encodings it takes besides ASCII.
        juce::StringArray encodings;
        /// Its ResourceList entry says it can be subscribed to.
        bool subscribable { false };
        /// We have a subscription to it.
        bool subscribed { false };
        /// Its subscription was ended for a pause in recording, to start again after it.
        bool suspended { false };
        /// A start or end can be asked for now.
        bool subscribeUsable { false };
        /// Where the subscription stands, or empty.
        juce::String subscribeStatus;
        /// How much the Set and subscription statuses say went wrong.
        StatusLevel setLevel { StatusLevel::none };
        StatusLevel subscribeLevel { StatusLevel::none };
        /// It needs a resId: the Add field is shown.
        bool showsAddResId { false };
        bool operator== (const Detail&) const = default;
    };

    /// The edit in progress: which resource, and what the user has chosen.
    struct Edit
    {
        int block { -1 };
        juce::String resource;
        juce::String resId;
        bool partial { false };
        /// A Set has been sent from this edit: when the device takes it, the edit is over.
        bool sent { false };
    };

    // ListBoxModel
    int getNumRows () override { return static_cast<int> (rows.size ()); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent& e) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent& e) override;
    /// What a screen reader says for a row: its text, and the state the row shows by colour or by a mark.
    juce::String getNameForRow (int row) override;
    /// Return, or a screen reader's press, on a resource with resIds opens or closes it, as a double-click does.
    void returnKeyPressed (int row) override;

    /// Opens or closes a resource's list of resIds; closing it moves the selection from one of them to it.
    void toggleExpanded (int row);
    /// Adds the resId typed in the Add field to the selected resource and selects it.
    void addResId ();
    /// Selects this resource (or resId), and shows it.
    void select (int block, const juce::String& resource, const juce::String& resId);
    bool isSelected (const Row& row) const
    {
        return row.block == selectedBlock && row.resource == selectedResource && row.resId == selectedResId;
    }

    void applyColours ();
    void showDetail (const Detail& detail);
    /// Shows the buttons that fit what is going on, and what the Set, the text or the resource has to say.
    void updateEditControls ();
    void startEditing ();
    void stopEditing ();
    void setPartial (bool partial);
    void send ();
    /// Asks to start the selected resource's subscription, or to end it.
    void toggleSubscription ();
    /// Asks for the next page of the selected list.
    void readMore ();
    /// The selected resource in the last snapshot, if it is still there.
    std::optional<ResourceInfo> selectedResourceInfo ();
    /// The device's value as text to edit: the decoded data as it is, "{}" if there is none.
    static juce::String editableText (ResourceInfo& resource);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PropertiesView)
    std::vector<Row> rows;
    juce::String emptyMessage;
    /// The resource whose data is shown, kept by name so it stays selected while the list is rebuilt.
    int selectedBlock { -1 };
    juce::String selectedResource;
    juce::String selectedResId;
    Detail detail;
    /// True while the list is being rebuilt: the list box may move its selection then, and that is not the user.
    bool rebuilding { false };
    /// The DeviceInfo the last snapshot came from (a copy shares its data), to redo it when the selection moves.
    std::optional<DeviceInfo> lastInfo;
    juce::ListBox list { "resources", this };
    juce::Label capabilitiesLabel;
    juce::Label summaryLabel;
    juce::TextEditor viewer;
    /// The open and closed triangles of a resource with resIds, in the palette's colour.
    juce::Image disclosureOpen;
    juce::Image disclosureClosed;

    bool canSend { true };
    std::optional<Edit> editing;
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
    /// How much what editStatusLabel shows says went wrong, which decides its colour.
    StatusLevel editStatusLevel { StatusLevel::none };
    /// Give editStatusLabel the colour of editStatusLevel.
    void colourEditStatus ();
};
