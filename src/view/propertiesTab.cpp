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

/// Joins two parts of the status line.
juce::String joined (const juce::String& first, const juce::String& second)
{
    if (second.isEmpty ())
        return first;
    return first.isEmpty () ? second : first + ";  " + second;
}
} // namespace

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

juce::String PropertiesTab::encodingFor (const Edit& theEdit, ResourceInfo& resource)
{
    return resource.setEncodings ().contains (theEdit.encoding) ? theEdit.encoding : juce::String ("ASCII");
}

void PropertiesTab::sync (DeviceInfo* info, double now)
{
    auto resource = info != nullptr ? selectedResource (*info) : std::nullopt;
    // the resource went away (a reconnect, a new list): nothing is selected now, even if it comes back
    if (!resource)
        selected = {};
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
    snap.capabilities  = "Select a resource";
    const bool canSend = sendReason == SendReason::canSend;
    if (info == nullptr)
        return snap;

    // what the selected resource says, gathered as its row goes by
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
        Row title;
        title.kind  = Row::Kind::block;
        title.block = block.number.get ();
        title.text  = block.ciAssumed.get () ? juce::String ("MIDI 1.0 device")
                                             : "Function block " + juce::String (block.number.get ());
        if (block.name.get ().isNotEmpty ())
            title.text += ": " + block.name.get ();
        const auto status = block.propertiesStatus (now);
        title.status      = deviceInfoText::propertiesStatusText (status);
        title.level       = deviceInfoText::featureStatusLevel (status);
        snap.rows.push_back (title);

        if (status != FeatureStatus::data)
            continue;
        if (block.listError.get ().isNotEmpty () && !block.hasResourceList.get ())
        {
            snap.rows.push_back ({ Row::Kind::note, block.number.get (), {}, {}, "ResourceList: " + block.listError.get (),
                                   {}, StatusLevel::error });
            continue;
        }
        if (block.listedResources ().empty ())
        {
            snap.rows.push_back ({ Row::Kind::note, block.number.get (), {}, {}, "No resources", {}, StatusLevel::none });
            continue;
        }
        const auto addRow = [&] (ResourceInfo resource, Row row)
        {
            row.kind        = Row::Kind::resource;
            row.block       = block.number.get ();
            row.resource    = resource.resource.get ();
            row.resId       = resource.resId.get ();
            row.text        = deviceInfoText::resourceRowText (resource);
            const auto read = requestStatus::read (resource, now);
            row.status      = read.text;
            row.level       = read.level;
            row.subscribed  = resource.isSubscribed ();
            auto sub        = resource.subscription ();
            if (sub)
                row.suspended = sub->suspended.get ();
            snap.rows.push_back (row);
            if (Selection { row.block, row.resource, row.resId } != selected)
                return;

            snap.selectedRow   = static_cast<int> (snap.rows.size ()) - 1;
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
                snap.summary = row.status.isNotEmpty () ? row.status
                               : resource.canGet.get () ? juce::String ("Not asked for yet")
                                                        : juce::String ("This resource cannot be read");
            snap.text   = resource.text.get ();
            settable    = resource.isSettable ();
            editable    = canStartEdit (resource, sendReason, now);
            editNote    = deviceInfoText::editUnavailableText (resource);
            setLine     = requestStatus::set (resource, now);
            setBusy     = !resource.canRequestSet (now);
            fullSetNote = deviceInfoText::fullSetUnavailableText (resource);

            snap.readMore = { resource.isPartlyRead (), canSend && resource.canReadMore (), false, "Read more" };

            const bool subscribable = resource.canSubscribe.get ();
            snap.subscribe          = { subscribable, subscribable && canSend && (!sub || sub->canRequest (now)),
                                        row.subscribed || row.suspended,
                                        row.suspended ? "Suspended" : row.subscribed ? "Unsubscribe" : "Subscribe" };
            subscribeLine = requestStatus::subscribe (resource, now);

            if (edit)
            {
                snap.editing   = true;
                snap.text      = edit->text;
                const bool partialToo = resource.canSetPartial ();
                snap.full      = { partialToo, fullSetNote.isEmpty (), !edit->partial, "Full" };
                snap.partial   = { partialToo, true, edit->partial, "Partial" };
                snap.encodings = juce::StringArray { "ASCII" };
                snap.encodings.addArray (resource.setEncodings ());
                snap.encoding  = { true, true, false, encodingFor (*edit, resource) };
                snap.revert    = { true, true, false, "Revert" };
            }
        };
        for (auto resource : block.listedResources ())
        {
            Row row;
            row.expandable = resource.needsResId ();
            row.expanded   = row.expandable && resource.isExpanded ();
            addRow (resource, row);
            if (row.expanded)
                for (auto& child : resource.resIds ())
                    addRow (child, {});
        }
    }
    if (snap.rows.empty ())
        snap.emptyMessage = "No function blocks reported yet.";

    snap.edit = { settable && !edit, editable, false, "Edit" };

    // the status line: the Set (or the edit, or why there is none), then the full-Set note, then the subscription
    StatusLine status;
    if (edit && snap.editing)
    {
        const auto jsonProblem = scope::jsonError (edit->text);
        snap.send              = { true, jsonProblem.isEmpty () && canSend && !setBusy, false, "Send" };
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
