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

#include "model/device.h"
#include "model/deviceInfo.h"
#include "model/statusLevel.h"

/**
 * @brief What the Properties tab shows and does, without its widgets: the resources each function block lists, the
 * one selected, its edit, and the resId being typed. PropertiesView puts its snapshot into widgets and forwards what
 * the user does as commands.
 *
 * The tab's own state (selection, edit, typed resId) lives here. Model changes reach it only through sync (), which
 * the view calls when the DeviceInfo may have changed and before snapshot (). snapshot () reads the DeviceInfo and
 * writes nothing. With nothing selected, sync () selects the first resource listed. The commands write only what
 * they say (a Set, a subscription, a page, a resId, a line opened), and selecting a resId line (or adding one) is
 * what wants it read.
 *
 * The edit is the raw JSON text, sent exactly as typed (ADR 0004); Send works only while scope::jsonError passes.
 */
class PropertiesTab
{
public:
    /// One line of the list: a function block's title, a resource of it (or a resId of a resource), or a note under
    /// the title. (Not a Row, which in the glossary is the event list's.)
    struct Line
    {
        enum class Kind
        {
            block,
            resource,
            note
        };
        Kind kind { Kind::note };
        /// The function block number, and (for a resource) its name; they say what the line stands for.
        int block { -1 };
        juce::String resource;
        /// For a resId's line, the resId.
        juce::String resId;
        /// The title, resource name or note.
        juce::String text;
        /// For a block: why there is no list. For a resource: why it has no data, if it does not.
        juce::String status;
        /// How much the status says went wrong, which decides its colour.
        StatusLevel level { StatusLevel::none };
        /// The spec problems shown beside the status, as a warning that never replaces it: a block's are in its
        /// ResourceList reply, a resource's are ResourceInfo::allSpecProblems ().
        juce::StringArray specProblems;
        /// For a resource: we have a subscription to it, or had one until recording was paused.
        bool subscribed { false };
        /// For a resource: its subscription was ended for a pause in recording, to start again after it.
        bool suspended { false };
        /// For a resource that needs a resId: it opens to show its resIds, and whether it is open.
        bool expandable { false };
        bool expanded { false };
        bool operator== (const Line&) const = default;

        /// The warning beside the status: how many spec problems the line has ("1 spec problem"), or empty.
        juce::String specProblemWarning () const;
        /// What a screen reader says for the line: its text, whether it is open, its subscription, its status and its
        /// warning, in that order.
        juce::String accessibleText () const;
    };

    /// The selected resource (or resId), kept by name so it stays selected while the list is rebuilt; none for none.
    struct Selection
    {
        int block { -1 };
        juce::String resource;
        juce::String resId;
        bool isEmpty () const { return block < 0; }
        bool operator== (const Selection&) const = default;
    };

    /// What one control shows.
    struct Control
    {
        bool visible { false };
        bool enabled { false };
        /// A button lit, as Subscribe while subscribed, or Full / Partial for the kind of Set.
        bool toggled { false };
        /// A button's label, the encoding chosen, or a text field's text.
        juce::String text;
        bool operator== (const Control&) const = default;
    };

    /// Everything the tab shows, as it stands.
    struct Snapshot
    {
        std::vector<Line> lines;
        /// With no lines, why.
        juce::String emptyMessage;
        /// The line of the selection, or -1.
        int selectedLine { -1 };
        /// What the selected resource's ResourceList entry allows, and what its data is.
        juce::String capabilities;
        juce::String summary;
        /// The selected resource's spec problems (its line's), each written out as the parser words it.
        juce::StringArray specProblems;
        /// The data shown: the device's, or while editing, the edit's text.
        juce::String text;
        /// The text is the user's to change.
        bool editing { false };
        Control edit;
        Control full;
        Control partial;
        /// The encoding chosen, among \c encodings (ASCII first).
        Control encoding;
        juce::StringArray encodings;
        Control send;
        Control revert;
        Control subscribe;
        Control readMore;
        /// The field a resId is typed in, and its Add button.
        Control resIdField;
        Control add;
        /// The Set's state, what is wrong with the text, or why nothing can be sent; then the subscription's.
        StatusLine editStatus;
        bool showsEditStatus { false };
    };

    /// Brings the tab's state up to the model: a selection whose resource is gone is cleared; the edit ends when its
    /// resource is no longer selected or the device took its Set; a full edit turns partial when the list is only
    /// partly read. \c info none: there is no device.
    void sync (DeviceInfo* info, double now);
    /// The "Check for spec problems" setting: while it is off, no line or detail has any.
    bool checkSpecProblems { false };

    /// What the tab shows now. \c sendReason is why nothing can be sent to the device, if it can't. Writes nothing.
    Snapshot snapshot (DeviceInfo* info, SendReason sendReason, double now) const;

    /// @name Commands
    ///@{
    /// Selects a resource or resId line; a resId line is wanted (read) from now on.
    void select (DeviceInfo& info, const Selection& selection);
    /// Opens or closes a resource's resIds; closing it moves a selection on one of them to the resource.
    void toggleExpanded (DeviceInfo& info, int block, const juce::String& resource);
    /// Starts editing the selected resource, if it can be edited and sent now. A partly read list starts partial.
    bool startEdit (DeviceInfo& info, SendReason sendReason, double now);
    /// The text typed in the edit.
    void editText (const juce::String& text);
    /// The encoding to send the Set in.
    void chooseEncoding (const juce::String& name);
    /// A partial Set (JSON Pointer to value, starting from "{}") or a full one (starting from the device's value).
    void setPartial (DeviceInfo& info, bool partial);
    /// Asks for the edit to be sent as a Set; false if it can't be now, or the text is not JSON.
    bool send (DeviceInfo& info, SendReason sendReason, double now);
    /// Ends the edit; the device's value shows again.
    void revert ();
    /// Asks to start the selected resource's subscription, or to end it.
    void toggleSubscribe (DeviceInfo& info, SendReason sendReason, double now);
    /// Asks for the next page of the selected list.
    void readMore (DeviceInfo& info, SendReason sendReason);
    /// The text in the Add resId field.
    void typeResId (const juce::String& text);
    /// Adds the typed resId to the selected resource, opens it, and selects (so wants) the new line.
    void addResId (DeviceInfo& info);
    ///@}

    /// What is selected; empty for nothing.
    const Selection& selection () const { return selected; }
#if RUN_UNIT_TESTS
    /// True while an edit is in progress.
    bool isEditing () const { return edit.has_value (); }
#endif

private:
    /// The edit in progress: which resource, and what the user has typed and chosen.
    struct Edit
    {
        Selection of;
        juce::String text;
        bool partial { false };
        juce::String encoding { "ASCII" };
        /// A Set has been sent from this edit: when the device takes it, the edit is over.
        bool sent { false };
    };

    /// True if an edit of this resource can start now: the device takes Sets of it, as JSON, and can be sent to.
    static bool canStartEdit (ResourceInfo& resource, SendReason sendReason, double now);
    /// The first resource listed, or none.
    static Selection firstResource (DeviceInfo& info, double now);
    /// The selected resource in this DeviceInfo, if it is there.
    std::optional<ResourceInfo> selectedResource (DeviceInfo& info) const;
    /// The encoding the edit sends in: the one chosen while the resource still offers it, else ASCII.
    static juce::String encodingFor (const Edit& edit, ResourceInfo& resource);

    Selection selected;
    /// The edit in progress, if there is one.
    std::optional<Edit> edit;
    /// What is typed in the Add resId field.
    juce::String typedResId;
};
