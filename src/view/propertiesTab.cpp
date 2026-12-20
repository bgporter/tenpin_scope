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


#include "propertiesTab.h"

#include "deviceInfoText.h"
#include "midi/ci/peSet.h"
#include "model/requestStatus.h"

namespace
{
/// The device's value as text to edit: the bytes as the device sent them, so sending them unchanged sends the same
/// value back; "{}" if there are none.
juce::String editableText (ResourceInfo& resource)
{
    const auto bytes = resource.body.get ();
    return bytes.isEmpty () ? juce::String ("{}") : bytes.toString ();
}

/// A note under a block's title, such as why it has no resources.
PropertiesTab::Line note (int block, const juce::String& text, StatusLevel level)
{
    PropertiesTab::Line line;
    line.kind  = PropertiesTab::Line::Kind::note;
    line.block = block;
    line.text  = text;
    line.level = level;
    return line;
}

/// Joins two parts of the status line.
juce::String joined (const juce::String& first, const juce::String& second)
{
    if (second.isEmpty ())
        return first;
    return first.isEmpty () ? second : first + ";  " + second;
}
} // namespace

juce::String PropertiesTab::Line::specProblemWarning () const
{
    return deviceInfoText::specProblemCountText (specProblems.size ());
}

juce::String PropertiesTab::Line::accessibleText () const
{
    juce::StringArray parts { text };
    if (expandable)
        parts.add (expanded ? "open" : "closed");
    if (subscribed)
        parts.add ("subscribed");
    else if (suspended)
        parts.add ("subscription suspended");
    parts.add (status);
    parts.add (specProblemWarning ());
    parts.removeEmptyStrings ();
    return parts.joinIntoString (", ");
}

bool PropertiesTab::canStartEdit (ResourceInfo& resource, SendReason sendReason, double now)
{
    return sendReason == SendReason::canSend && resource.isSettable ()
           && deviceInfoText::editUnavailableText (resource).isEmpty () && resource.canRequestSet (now);
}

std::optional<ResourceInfo> PropertiesTab::selectedResource (DeviceInfo& info) const
{
    if (selected.isEmpty ())
        return std::nullopt;
    auto block = info.findFunctionBlock (selected.block);
    return block ? block->findResource (selected.resource, selected.resId) : std::nullopt;
}

PropertiesTab::Selection PropertiesTab::firstResource (DeviceInfo& info, double now)
{
    for (auto& block : info.functionBlocks ())
    {
        if (!block.hasInfo.get () || block.propertiesStatus (now) != FeatureStatus::data || !block.showsResources (now))
            continue;
        const auto listed = block.listedResources ();
        if (!listed.empty ())
        {
            auto first = listed.front ();
            return { block.number.get (), first.resource.get (), first.resId.get () };
        }
    }
    return {};
}

juce::String PropertiesTab::encodingFor (const Edit& theEdit, ResourceInfo& resource)
{
    return resource.setEncodings ().contains (theEdit.encoding) ? theEdit.encoding : juce::String ("ASCII");
}

void PropertiesTab::sync (DeviceInfo* info, double now)
{
    auto resource = info != nullptr ? selectedResource (*info) : std::nullopt;
    // the resource went away (a reconnect, a new list): nothing is selected now, even if it comes back
    if (!resource)
    {
        selected = {};
        if (info != nullptr)
        {
            selected = firstResource (*info, now);
            if (auto first = selectedResource (*info))
                resource.emplace (*first);
        }
    }
    if (!edit)
        return;
    // the edit is of the selected resource; it ends when that goes, and when the device takes the Set
    if (!resource || edit->of != selected || (edit->sent && resource->setStatus (now) == SetStatus::ok))
    {
        edit.reset ();
        return;
    }
    // a full Set of a list partly read would drop the entries not read
    if (!edit->partial && deviceInfoText::fullSetUnavailableText (*resource).isNotEmpty ())
    {
        edit->partial = true;
        edit->text    = "{}";
    }
}

PropertiesTab::Snapshot PropertiesTab::snapshot (DeviceInfo* info, SendReason sendReason, double now) const
{
    Snapshot snap;
    const bool canSend = sendReason == SendReason::canSend;
    if (info == nullptr)
        return snap;

    // what the selected resource says, gathered as its line goes by
    juce::String editNote;
    juce::String fullSetNote;
    StatusLine setLine;
    StatusLine subscribeLine;
    bool settable = false;
    bool editable = false;
    bool setBusy  = false;

    for (auto& block : info->functionBlocks ())
    {
        // a block only known by name has no groups and nothing to say yet
        if (!block.hasInfo.get ())
            continue;
        Line title;
        title.kind  = Line::Kind::block;
        title.block = block.number.get ();
        title.text  = block.ciAssumed.get () ? juce::String ("MIDI 1.0 device")
                                             : "Function block " + juce::String (block.number.get ());
        if (block.name.get ().isNotEmpty ())
            title.text += ": " + block.name.get ();
        const auto status = block.propertiesStatus (now);
        title.status      = deviceInfoText::propertiesStatusText (status);
        title.level       = deviceInfoText::featureStatusLevel (status);
        if (checkSpecProblems)
            title.specProblems = block.listSpecProblems ();
        snap.lines.push_back (title);

        if (status != FeatureStatus::data)
            continue;
        if (!block.showsResources (now))
        {
            snap.lines.push_back (note (block.number.get (), "ResourceList: " + block.listError.get (), StatusLevel::error));
            continue;
        }
        if (block.listedResources ().empty ())
        {
            snap.lines.push_back (note (block.number.get (), "No resources", StatusLevel::none));
            continue;
        }
        const auto addLine = [&] (ResourceInfo resource, Line line)
        {
            line.kind        = Line::Kind::resource;
            line.block       = block.number.get ();
            line.resource    = resource.resource.get ();
            line.resId       = resource.resId.get ();
            line.text        = deviceInfoText::resourceRowText (resource);
            const auto read = requestStatus::readLine (resource, now);
            line.status      = read.text;
            line.level       = read.level;
            if (checkSpecProblems)
                line.specProblems = resource.allSpecProblems ();
            line.subscribed  = resource.isSubscribed ();
            auto sub        = resource.subscription ();
            if (sub)
                line.suspended = sub->suspended.get ();
            snap.lines.push_back (line);
            if (Selection { line.block, line.resource, line.resId } != selected)
                return;

            snap.selectedLine   = static_cast<int> (snap.lines.size ()) - 1;
            snap.specProblems  = line.specProblems;
            snap.capabilities  = deviceInfoText::resourceCapabilitiesText (resource);
            snap.summary       = deviceInfoText::resourceSummaryText (resource);
            snap.showsEditStatus = true;
            if (resource.needsResId ())
            {
                snap.summary            = deviceInfoText::resIdCountText (resource);
                snap.text               = deviceInfoText::resourceSchemaText (resource);
                snap.resIdField.visible = true;
                snap.resIdField.enabled = true;
                snap.resIdField.text    = typedResId;
                snap.add.visible        = true;
                snap.add.enabled        = typedResId.trim ().isNotEmpty ();
                return;
            }
            if (snap.summary.isEmpty ())
                snap.summary = line.status.isNotEmpty () ? line.status
                               : resource.canGet.get () ? juce::String ("Not asked for yet")
                                                        : juce::String ("This resource cannot be read");
            snap.text   = resource.text.get ();
            settable    = resource.isSettable ();
            editable    = canStartEdit (resource, sendReason, now);
            editNote    = deviceInfoText::editUnavailableText (resource);
            setLine     = requestStatus::setLine (resource, now);
            setBusy     = !resource.canRequestSet (now);
            fullSetNote = deviceInfoText::fullSetUnavailableText (resource);

            snap.readMore = { .visible = resource.isPartlyRead (), .enabled = canSend && resource.canReadMore () };

            const bool subscribable = resource.canSubscribe.get ();
            snap.subscribe          = { .visible = subscribable,
                                        .enabled = subscribable && canSend && (!sub || sub->canRequest (now)),
                                        .toggled = line.subscribed || line.suspended,
                                        .text    = line.suspended    ? "Suspended"
                                                   : line.subscribed ? "Unsubscribe"
                                                                     : "Subscribe" };
            subscribeLine = requestStatus::subscribeLine (resource, now);

            if (edit)
            {
                snap.editing   = true;
                snap.text      = edit->text;
                const bool partialToo = resource.canSetPartial ();
                snap.full      = { .visible = partialToo, .enabled = fullSetNote.isEmpty (), .toggled = !edit->partial };
                snap.partial   = { .visible = partialToo, .enabled = true, .toggled = edit->partial };
                snap.encodings = juce::StringArray { "ASCII" };
                snap.encodings.addArray (resource.setEncodings ());
                snap.encoding  = { .visible = true, .enabled = true, .text = encodingFor (*edit, resource) };
                snap.revert    = { .visible = true, .enabled = true };
            }
        };
        for (auto resource : block.listedResources ())
        {
            Line line;
            line.expandable = resource.needsResId ();
            line.expanded   = line.expandable && resource.isExpanded ();
            addLine (resource, line);
            if (line.expanded)
                for (auto& child : resource.resIds ())
                    addLine (child, {});
        }
    }
    if (snap.lines.empty ())
        snap.emptyMessage = "No function blocks reported yet.";

    snap.edit = { .visible = settable && !edit, .enabled = editable };

    // the status line: the Set (or the edit, or why there is none), then the full-Set note, then the subscription
    StatusLine status;
    if (edit && snap.editing)
    {
        const auto jsonProblem = scope::jsonError (edit->text);
        snap.send              = { .visible = true, .enabled = jsonProblem.isEmpty () && canSend && !setBusy };
        if (jsonProblem.isNotEmpty ())
            status.text = "Not JSON: " + jsonProblem;
        else
            status = setLine;
        status.text = joined (status.text, fullSetNote);
        // nothing else matters while nothing can be sent
        if (!canSend)
            status = { sendReasonText (sendReason), StatusLevel::none };
    }
    else if (snap.resIdField.visible)
    {
        const auto typed = typedResId.trim ();
        if (typed.isNotEmpty () && !isValidResId (typed))
            status.text = requestStatus::invalidResIdText () + ": it is added anyway";
    }
    else if (settable && editNote.isNotEmpty ())
        status.text = editNote;
    else
        status = setLine;
    status.text = joined (status.text, subscribeLine.text);
    if (subscribeLine.text.isNotEmpty ())
        status.level = std::max (status.level, subscribeLine.level);
    snap.editStatus = status;
    return snap;
}

void PropertiesTab::select (DeviceInfo& info, const Selection& selection)
{
    selected = selection;
    // a resId is read once it is selected; selecting it is what wanting it is
    if (auto resource = selectedResource (info); resource && selection.resId.isNotEmpty () && !resource->wanted.get ())
        resource->want ();
}

void PropertiesTab::toggleExpanded (DeviceInfo& info, int block, const juce::String& resource)
{
    auto blockInfo = info.findFunctionBlock (block);
    auto found     = blockInfo ? blockInfo->findResource (resource) : std::nullopt;
    if (!found || !found->needsResId ())
        return;
    const bool closing = found->isExpanded ();
    found->setExpanded (!closing);
    // a resId that is no longer shown cannot stay selected: its resource is
    if (closing && selected.block == block && selected.resource == resource && selected.resId.isNotEmpty ())
        select (info, { block, resource, {} });
}

bool PropertiesTab::startEdit (DeviceInfo& info, SendReason sendReason, double now)
{
    auto resource = selectedResource (info);
    if (!resource || edit || !canStartEdit (*resource, sendReason, now))
        return false;
    edit.emplace ();
    edit->of = selected;
    // only partial Sets while the list is partly read
    edit->partial = deviceInfoText::fullSetUnavailableText (*resource).isNotEmpty ();
    edit->text    = edit->partial ? juce::String ("{}") : editableText (*resource);
    return true;
}

void PropertiesTab::editText (const juce::String& text)
{
    if (edit)
        edit->text = text;
}

void PropertiesTab::chooseEncoding (const juce::String& name)
{
    if (edit)
        edit->encoding = name;
}

void PropertiesTab::setPartial (DeviceInfo& info, bool partial)
{
    auto resource = selectedResource (info);
    if (!edit || !resource || edit->partial == partial)
        return;
    if (!partial && deviceInfoText::fullSetUnavailableText (*resource).isNotEmpty ())
        return;
    edit->partial = partial;
    // a partial Set is an object of JSON Pointer to value: it starts from nothing; Full starts again from the
    // device's value, and what was typed under Partial is dropped
    edit->text = partial ? juce::String ("{}") : editableText (*resource);
}

bool PropertiesTab::send (DeviceInfo& info, SendReason sendReason, double now)
{
    auto resource = selectedResource (info);
    if (!edit || !resource || sendReason != SendReason::canSend || scope::jsonError (edit->text).isNotEmpty ())
        return false;
    if (!resource->requestSet (edit->text, edit->partial, encodingFor (*edit, *resource), now))
        return false;
    edit->sent = true;
    return true;
}

void PropertiesTab::revert ()
{
    edit.reset ();
}

void PropertiesTab::toggleSubscribe (DeviceInfo& info, SendReason sendReason, double now)
{
    auto resource = selectedResource (info);
    if (resource && sendReason == SendReason::canSend)
        resource->requestSubscribe (!resource->isSubscribed (), now);
}

void PropertiesTab::readMore (DeviceInfo& info, SendReason sendReason)
{
    auto resource = selectedResource (info);
    if (resource && sendReason == SendReason::canSend)
        resource->requestReadMore ();
}

void PropertiesTab::typeResId (const juce::String& text)
{
    typedResId = text;
}

void PropertiesTab::addResId (DeviceInfo& info)
{
    auto resource    = selectedResource (info);
    const auto typed = typedResId.trim ();
    if (!resource || !resource->needsResId () || typed.isEmpty ())
        return;
    // one that is there already is selected
    auto child = resource->addTypedResId (typed);
    if (!child)
        return;
    typedResId.clear ();
    resource->setExpanded (true);
    select (info, { selected.block, selected.resource, child->resId.get () });
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_PropertiesTab.inl"
#endif
