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

#include "deviceInfoUpdater.h"

#include <algorithm>
#include <map>

#include "ciInitiator.h"
#include "midi/ci/jsonPointer.h"
#include "midi/ci/peDisplay.h"

namespace
{
using Result = Handler::Result;

/// Packs bytes, first byte most significant.
int pack (std::initializer_list<int> bytes)
{
    int value = 0;
    for (const auto b : bytes)
        value = (value << 8) | (b & 0xFF);
    return value;
}

/**
 * The block a MIDI-CI message belongs to. A block's MIDI-CI is on its first group, which is where the inquiries go,
 * so what one block says is not mixed up with what the other groups it spans say. Once the block has told us its
 * MUID, only that MUID's messages are its.
 */
std::optional<FunctionBlockInfo> ciBlock (DeviceInfo& info, int group, int sourceMuid)
{
    auto block = info.functionBlockForGroup (group);
    if (!block || block->firstGroup.get () != group)
        return std::nullopt;
    if (block->hasCiReply.get () && block->ciMuid.get () != sourceMuid)
        return std::nullopt;
    return block;
}

/// Why a NAK refused something: its text, or its status code if it has none.
juce::String nakReason (const scope::CiNak& nak)
{
    const auto text = juce::String (nak.messageText ()).trim ();
    return text.isNotEmpty () ? text : "Status " + juce::String (nak.statusCode ());
}

/// What the Stream packets tell us.
class PacketUpdater : public scope::PacketHandler
{
public:
    explicit PacketUpdater (DeviceInfo theInfo)
    : info { theInfo }
    {
    }

protected:
    Result onEndpointInfoNotification (const scope::EndpointInfoNotification& n) override
    {
        info.hasEndpointInfo     = true;
        info.umpVersionMajor     = n.umpVersionMajor ();
        info.umpVersionMinor     = n.umpVersionMinor ();
        info.staticFunctionBlocks = n.staticFunctionBlocks ();
        info.numFunctionBlocks   = n.numFunctionBlocks ();
        info.midi1Protocol       = n.midi1Protocol ();
        info.midi2Protocol       = n.midi2Protocol ();
        info.rxJrTimestamp       = n.rxJrTimestamp ();
        info.txJrTimestamp       = n.txJrTimestamp ();
        info.gotReply ();
        return Result::ok;
    }

    Result onDeviceIdentityNotification (const scope::DeviceIdentityNotification& n) override
    {
        info.hasDeviceIdentity = true;
        info.manufacturerId    = pack ({ n.mfrId1 (), n.mfrId2 (), n.mfrId3 () });
        info.deviceFamily      = n.deviceFamily ();
        info.modelNumber       = n.modelNumber ();
        info.softwareRevision  = pack ({ n.swRev1 (), n.swRev2 (), n.swRev3 (), n.swRev4 () });
        info.gotReply ();
        return Result::ok;
    }

    Result onFunctionBlockInfoNotification (const scope::FunctionBlockInfoNotification& n) override
    {
        auto block              = info.functionBlock (n.functionBlockNumber ());
        block.hasInfo           = true;
        block.active            = n.active ();
        block.direction         = n.direction ();
        block.midi1             = n.midi1 ();
        block.firstGroup        = n.firstGroup ();
        block.numGroups         = n.numGroups ();
        block.maxSysex8Streams  = n.maxSysex8Streams ();
        block.midiCiVersion     = n.midiCiVersion ();
        info.gotReply ();
        return Result::ok;
    }

private:
    DeviceInfo info;
};

/// What the Stream text messages (names and the product instance ID) tell us.
class MessageUpdater : public scope::MessageHandler
{
public:
    explicit MessageUpdater (DeviceInfo theInfo)
    : info { theInfo }
    {
    }

protected:
    Result onStreamTextMessage (const scope::TextMessage& m) override
    {
        const auto text = juce::String::fromUTF8 (m.text ().data (), static_cast<int> (m.text ().size ()));
        switch (m.status ())
        {
            case StreamStatus::endpointNameNotification: info.name = text; break;
            case StreamStatus::productInstanceId: info.productInstanceId = text; break;
            case StreamStatus::functionBlockNameNotification:
                info.functionBlock (m.functionBlockNumber ()).name = text;
                break;
            default: return Result::notHandled;
        }
        info.gotReply ();
        return Result::ok;
    }

    Result onPeMessage (const scope::PeMessage& message) override
    {
        if (message.ciType () == scope::CiType::peSetPropertyDataReply)
            return onSetReply (message);
        if (message.ciType () == scope::CiType::peSubscriptionReply)
            return onSubscriptionReply (message);
        if (message.ciType () == scope::CiType::peSubscriptionInquiry)
            return onSubscriptionMessage (message);
        if (message.ciType () != scope::CiType::peGetPropertyDataReply)
            return Result::notHandled;
        auto block = ciBlock (info, message.group, message.sourceMuid ());
        if (!block)
            return Result::notHandled;

        const auto header = message.header ();
        const int status  = header.getProperty ("status", 200);
        const int id      = message.requestId ();

        // The replies to our own requests are known by their request ID, which is only ours when the reply is to us:
        // another initiator's request may use the same one.
        const bool toUs = message.destMuid () == appMuid ();
        if (toUs && block->listAwaiting.get () && block->listRequestId.get () == id)
        {
            block->listAwaiting = false;
            return recordList (*block, message, status);
        }
        for (auto& resource : block->resourcesWithRequestsOut ())
        {
            if (toUs && resource.awaiting.get () && resource.requestId.get () == id)
            {
                resource.awaiting = false;
                if (resource.askedPage ())
                    return recordPage (resource, message, header, status);
                return recordResource (resource, message, header, status);
            }
        }

        // A reply to someone else's request names no resource, but a ResourceList is recognisable by its shape.
        if (status == 200 && looksLikeResourceList (message.body ()))
            return recordList (*block, message, status);
        return Result::notHandled;
    }

private:
    /// The answer to one of our Sets, known by its request ID: OK means the value changed, so it is read again.
    Result onSetReply (const scope::PeMessage& message)
    {
        auto block = ciBlock (info, message.group, message.sourceMuid ());
        if (!block || message.destMuid () != appMuid ())
            return Result::notHandled;
        const auto header = message.header ();
        for (auto& resource : block->resourcesWithRequestsOut ())
        {
            if (!resource.setAwaiting.get () || resource.setRequestId.get () != message.requestId ())
                continue;
            const int status = header.getProperty ("status", 200);
            resource.setAnswered (status, header.getProperty ("message", {}).toString ());
            if (status == 200)
                resource.readAgain ();
            return Result::ok;
        }
        return Result::notHandled;
    }

    /// The answer to one of our subscriptions' start or end, known by its request ID.
    Result onSubscriptionReply (const scope::PeMessage& message)
    {
        if (message.destMuid () != appMuid ())
            return Result::notHandled;
        for (auto& sub : info.subscriptions ())
        {
            // one we stopped waiting for still counts: a start the device took must not be lost
            if (sub.muid.get () != message.sourceMuid () || !(sub.awaiting.get () || sub.noReply.get ())
                || sub.requestId.get () != message.requestId ())
                continue;
            const auto header = message.header ();
            sub.answered (header.getProperty ("status", 200), header.getProperty ("message", {}).toString (),
                          header.getProperty ("subscribeId", {}).toString ());
            return Result::ok;
        }
        return Result::notHandled;
    }

    /**
     * The device's own Subscription message (PE 11): an update, a notify or an end. Every one addressed to us is
     * answered, by a reply queued on the model for the CiInitiator to send. It is found by the device's MUID and the
     * subscribeId, not by its block, so one that comes while the blocks are being read again is still answered.
     */
    Result onSubscriptionMessage (const scope::PeMessage& message)
    {
        if (message.destMuid () != appMuid ())
            return Result::notHandled;
        const auto header  = message.header ();
        const auto command = header.getProperty ("command", {}).toString ();
        const auto id      = header.getProperty ("subscribeId", {}).toString ();
        SubscriptionReply reply { message.group, message.messageFormat (), message.sourceMuid (), message.requestId (),
                                  200, {}, id };

        auto sub = info.findSubscriptionById (message.sourceMuid (), id);
        if (!sub)
        {
            reply.status  = 400;
            reply.message = "Unknown subscribeId";
            info.queueSubscriptionReply (reply);
            return Result::ok;
        }

        auto resource = resourceOf (*sub);
        if (command == "full")
        {
            if (resource)
            {
                recordResource (*resource, message, header, 200);
                // all there is: a list read in pages is all read
                const auto body = message.body ();
                if (const auto* entries = body.getArray ())
                    resource->recordWholeList (entries->size ());
                else
                    resource->forgetPages ();
            }
        }
        else if (command == "partial")
        {
            // one we cannot apply is still taken (PE 11.2): reading the resource again catches us up. In a list read
            // partly read, a pointer past the entries read leads nowhere, so it is read again to the same extent.
            if (resource && !applyPartial (*resource, message.body ()))
                resource->readAgain ();
            else if (resource)
                gatherLinks (*resource);
        }
        else if (command == "notify")
        {
            if (resource)
                resource->readAgain ();
        }
        else if (command == "end")
            sub->endByDevice ();
        else
        {
            reply.status  = 400;
            reply.message = "Unknown command";
        }
        info.queueSubscriptionReply (reply);
        return Result::ok;
    }

    /// The resource a subscription is to, if the block it is on is known now.
    std::optional<ResourceInfo> resourceOf (SubscriptionInfo& sub)
    {
        for (auto& block : info.functionBlocks ())
            if (block.hasCiReply.get () && block.ciMuid.get () == sub.muid.get ())
                return block.findResource (sub.resource.get (), sub.resId.get ());
        return std::nullopt;
    }

    /// Applies a partial update (JSON Pointer to value) to the stored data; false if it is not JSON or a pointer
    /// leads nowhere.
    static bool applyPartial (ResourceInfo& resource, const juce::var& update)
    {
        const auto mediaType = resource.mediaType.get ();
        if (mediaType.isNotEmpty () && mediaType != "application/json")
            return false;
        juce::var document;
        if (!resource.hasReply.get () || juce::JSON::parse (resource.body.get ().toString (), document).failed ())
            return false;
        const auto updated = scope::applyJsonPointers (document, update);
        if (!updated)
            return false;

        storeJson (resource, *updated);
        return true;
    }

    /// Stores a JSON value as the resource's data, and its text for the viewer.
    static void storeJson (ResourceInfo& resource, const juce::var& value)
    {
        const auto compact = juce::JSON::toString (value, true);
        auto view = scope::peDataView ({ compact.toRawUTF8 (), compact.toRawUTF8 () + compact.getNumBytesAsUTF8 () },
                                       "application/json");
        resource.dataSize    = static_cast<int> (view.decodedSize);
        resource.body        = juce::MemoryBlock (view.bytes.data (), view.bytes.size ());
        resource.text        = view.text;
        resource.truncated   = view.truncated;
        resource.decodeError = "";
    }

    static bool looksLikeResourceList (const juce::var& body)
    {
        if (!body.isArray () || body.size () == 0)
            return false;
        for (const auto& entry : *body.getArray ())
            if (!entry.isObject () || !entry.hasProperty ("resource"))
                return false;
        return true;
    }

    /// A true/false property, or \c otherwise when the entry does not have it.
    static bool flag (const juce::var& entry, const juce::Identifier& key, bool otherwise)
    {
        return entry.hasProperty (key) ? static_cast<bool> (entry[key]) : otherwise;
    }

    /// A list of strings, or the one the spec gives when the entry has none.
    static juce::StringArray strings (const juce::var& entry, const juce::Identifier& key, const juce::String& otherwise)
    {
        const auto value = entry.getProperty (key, {});
        if (!value.isArray ())
            return { otherwise };
        juce::StringArray list;
        for (const auto& item : *value.getArray ())
            list.add (item.toString ());
        return list;
    }

    /// A property as compact JSON text, or empty if the entry has none.
    static juce::String jsonText (const juce::var& entry, const juce::Identifier& key)
    {
        return entry.hasProperty (key) ? juce::JSON::toString (entry[key], true) : juce::String ();
    }

    Result recordList (FunctionBlockInfo& block, const scope::PeMessage& message, int status)
    {
        const auto body = message.body ();
        if (status != 200 || !body.isArray ())
        {
            // what the device said instead of a list
            const auto note = message.header ().getProperty ("message", {}).toString ();
            block.listError = status != 200 ? peStatusText (status, note)
                                            : juce::String ("The ResourceList was not a list");
            info.gotReply ();
            return Result::ok;
        }

        juce::StringArray names;
        for (const auto& entry : *body.getArray ())
        {
            const auto name = entry.getProperty ("resource", {}).toString ();
            if (name.isEmpty () || names.contains (name))
                continue;
            names.add (name);
            auto resource         = block.resource (name);
            resource.canGet       = flag (entry, "canGet", true);
            resource.canSet       = entry.getProperty ("canSet", "none").toString ();
            resource.canSubscribe = flag (entry, "canSubscribe", false);
            resource.requireResId = flag (entry, "requireResId", false);
            resource.canPaginate  = flag (entry, "canPaginate", false);
            resource.fcOnGet      = flag (entry, "fcOnGet", false);
            resource.fcOnSet      = flag (entry, "fcOnSet", false);
            resource.mediaTypes   = strings (entry, "mediaTypes", "application/json");
            resource.encodings    = strings (entry, "encodings", "ASCII");
            resource.schema       = jsonText (entry, "schema");
            resource.columns      = jsonText (entry, "columns");
            // its resIds have the entry it has, as long as it still needs them
            if (!resource.requireResId.get ())
                resource.removeResIds ();
            for (auto& child : resource.resIds ())
                child.copyEntry (resource);
        }
        block.keepResources (names);
        // typed resIds go after the rest
        info.matchSubscriptions (block);
        info.restoreResIds (block);
        block.hasResourceList = true;
        block.listError       = "";
        info.gotReply ();
        return Result::ok;
    }

    Result recordResource (ResourceInfo& resource, const scope::PeMessage& message, const juce::var& header, int status)
    {
        auto view = scope::peDataView (message);
        resource.hasReply      = true;
        resource.status        = status;
        resource.statusMessage = header.getProperty ("message", {}).toString ();
        resource.mediaType     = message.mediaType ();
        resource.encoding      = message.encodingName ();
        resource.dataSize      = static_cast<int> (view.decodedSize);
        resource.body          = juce::MemoryBlock (view.bytes.data (), view.bytes.size ());
        resource.text          = view.text;
        resource.truncated     = view.truncated;
        resource.decodeError   = view.error;
        resource.incomplete    = message.incomplete;
        // the value a Set changed has been read: the Set is done with
        resource.setOk         = false;
        if (status == 200)
            gatherLinks (resource);
        info.gotReply ();
        return Result::ok;
    }

    /**
     * The reply to a Get that asked for a page of a list (PE Common Rules 8.6.2). The first page (offset 0, which is
     * also what a read again asks for) is recorded like any reply; a later one adds its entries to what was read. A
     * later page that fails leaves what was read as it was and says why; a first page that fails is recorded as any
     * failed read, with no count of pages left. A reply that is not a list, or has more entries than were asked for
     * (the device ignored the offset), is the whole value: the resource is read whole from then on. So is a later
     * page that starts as the list does (the device ignored the offset and honoured the limit): it is not added, and
     * the list is read again, whole.
     */
    Result recordPage (ResourceInfo& resource, const scope::PeMessage& message, const juce::var& header, int status)
    {
        const bool later = resource.askedForLaterPage ();
        const auto body  = message.body ();
        const bool ok    = status == 200 && !message.incomplete;
        if (later && !ok)
        {
            resource.pageError = status != 200 ? peStatusText (status, header.getProperty ("message", {}).toString ())
                                               : juce::String ("Incomplete reply");
            info.gotReply ();
            return Result::ok;
        }
        const auto* entries = body.getArray ();
        if (ok && (entries == nullptr || entries->size () > resource.askedLimit.get ()))
        {
            resource.readWholeFromNowOn ();
            if (entries != nullptr)
                resource.recordWholeList (entries->size ());
            return recordResource (resource, message, header, status);
        }
        if (!ok)
        {
            resource.forgetPages ();
            return recordResource (resource, message, header, status);
        }

        std::optional<int> total;
        if (header.hasProperty ("totalCount"))
            total = static_cast<int> (header["totalCount"]);
        if (!later)
        {
            resource.recordPage (entries->size (), total);
            return recordResource (resource, message, header, status);
        }

        // what was read, then this page
        juce::var joined;
        if (juce::JSON::parse (resource.body.get ().toString (), joined).failed () || !joined.isArray ())
            joined = juce::Array<juce::var> {};
        if (!entries->isEmpty () && joined.size () > 0
            && juce::JSON::toString (entries->getReference (0), true) == juce::JSON::toString (joined[0], true))
        {
            resource.readWholeFromNowOn ();
            resource.readAgain ();
            info.gotReply ();
            return Result::ok;
        }
        for (const auto& entry : *entries)
            joined.append (entry);
        resource.recordPage (entries->size (), total);
        storeJson (resource, joined);
        resource.incomplete = false;
        gatherLinks (resource);
        info.gotReply ();
        return Result::ok;
    }

    /**
     * The resIds the links in a resource's data name (PE 13): every "link" or "links" (an array of links, or one
     * link), at any depth. A link that names a resource of the same block that needs a resId, and gives one, adds it
     * to that resource; any other adds nothing.
     */
    static void gatherLinks (ResourceInfo& resource)
    {
        const auto mediaType = resource.mediaType.get ();
        if (mediaType.isNotEmpty () && mediaType != "application/json")
            return;
        auto block = resource.block ();
        juce::var document;
        if (!block || juce::JSON::parse (resource.body.get ().toString (), document).failed ())
            return;
        gatherLinks (*block, document);
    }

    static void gatherLinks (FunctionBlockInfo& block, const juce::var& value)
    {
        if (const auto* array = value.getArray ())
        {
            for (const auto& item : *array)
                gatherLinks (block, item);
            return;
        }
        const auto* object = value.getDynamicObject ();
        if (object == nullptr)
            return;
        for (const auto& property : object->getProperties ())
        {
            if (property.name == juce::Identifier ("link") || property.name == juce::Identifier ("links"))
            {
                if (const auto* links = property.value.getArray ())
                    for (const auto& link : *links)
                        addLink (block, link);
                else
                    addLink (block, property.value);
            }
            gatherLinks (block, property.value);
        }
    }

    static void addLink (FunctionBlockInfo& block, const juce::var& link)
    {
        if (!link.isObject ())
            return;
        const auto id = link.getProperty ("resId", {}).toString ();
        auto target   = block.findResource (link.getProperty ("resource", {}).toString ());
        if (id.isEmpty () || !target || !target->needsResId ())
            return;
        target->addLinkedResId (id, link.getProperty ("title", {}).toString ());
    }

    DeviceInfo info;
};

/// What MIDI-CI Discovery Replies tell us about a function block.
class CiUpdater : public scope::CiHandler
{
public:
    explicit CiUpdater (DeviceInfo theInfo)
    : info { theInfo }
    {
    }

protected:
    Result onCiDiscoveryReply (const scope::CiDiscoveryReply& reply) override
    {
        // A reply is addressed to whoever asked, which is not necessarily us, and still tells us about the block.
        // The block is the one that has the group the reply came on.
        auto block = info.functionBlockForGroup (reply.group);
        if (!block)
            return Result::notHandled;
        block->hasCiReply   = true;
        block->ciAwaiting   = false;
        block->ciMuid       = reply.sourceMuid ();
        block->ciFormat     = reply.messageFormat ();
        block->ciCategories = reply.ciCategories ();
        block->ciMaxSysex   = reply.maxSysexSize ();
        info.gotReply ();
        return Result::ok;
    }

    Result onCiProfileInquiryReply (const scope::CiProfileInquiryReply& reply) override
    {
        auto block = profileBlock (reply);
        if (!block)
            return Result::notHandled;

        // The counts must fit in the message: the two lists, each after its 14-bit count, follow the header. One
        // that does not is damaged, and nothing in it can be trusted.
        constexpr size_t headerSize = 13;
        const size_t enabledCount   = static_cast<size_t> (reply.enabledCount ());
        const size_t disabledCount  = static_cast<size_t> (reply.disabledCount ());
        if (headerSize + 2 + 5 * enabledCount + 2 + 5 * disabledCount > reply.size ())
            return Result::notHandled;

        // The header's device ID is where these profiles are; what it lists is everything there, so it replaces what
        // we had, except that a profile that stays on keeps the channel count its report gave.
        const int address = reply.deviceId ();
        std::map<juce::String, int> channelsBefore;
        struct Switch
        {
            int request;
            bool awaiting, target;
            double time;
            juce::String rejection;
        };
        std::map<juce::String, Switch> switchesBefore;
        for (auto& old : block->profiles ())
        {
            if (old.address.get () != address)
                continue;
            if (old.enabled.get ())
                channelsBefore[old.profileId.get ()] = old.channels.get ();
            // a request in progress is not something the list says anything about
            switchesBefore[old.profileId.get ()] = { old.switchRequest.get (), old.switchAwaiting.get (), old.switchTarget.get (),
                                                     old.switchTime.get (), old.switchRejection.get () };
        }
        block->removeProfilesAt (address);
        for (int i = 0; i < static_cast<int> (enabledCount); ++i)
        {
            auto profile    = block->profile (reply.enabled (i), address);
            profile.enabled = true;
            if (const auto before = channelsBefore.find (profile.profileId.get ()); before != channelsBefore.end ())
                profile.channels = before->second;
        }
        for (int i = 0; i < static_cast<int> (disabledCount); ++i)
            block->profile (reply.disabled (i), address).enabled = false;
        for (auto& profile : block->profiles ())
        {
            const auto before = switchesBefore.find (profile.profileId.get ());
            if (profile.address.get () != address || before == switchesBefore.end ())
                continue;
            profile.switchRequest   = before->second.request;
            profile.switchAwaiting  = before->second.awaiting;
            profile.switchTarget    = before->second.target;
            profile.switchTime      = before->second.time;
            profile.switchRejection = before->second.rejection;
            // the list says the profile is where the request wanted it: that is the report we were waiting for
            if (profile.switchAwaiting.get () && profile.enabled.get () == profile.switchTarget.get ())
            {
                profile.switchAwaiting  = false;
                profile.switchRejection = "";
            }
        }

        block->hasProfileReply = true;
        block->profileAwaiting = false;
        info.gotReply ();
        return Result::ok;
    }

    Result onCiPeCapabilitiesReply (const scope::CiPeCapabilitiesReply& reply) override
    {
        auto block = ciBlock (info, reply.group, reply.sourceMuid ());
        if (!block)
            return Result::notHandled;
        block->hasPeReply     = true;
        block->peAwaiting     = false;
        block->peSimultaneous = std::max (1, reply.simultaneousRequests ());
        info.gotReply ();
        return Result::ok;
    }

    Result onCiNak (const scope::CiNak& nak) override
    {
        if (nak.originalSubId () == scope::CiType::peSetPropertyDataInquiry)
            return setRefused (nak);
        if (nak.originalSubId () == scope::CiType::peSubscriptionInquiry)
            return subscriptionRefused (nak);
        // a refusal of one of our Set Profile messages: the NAK names the message, not the profile, so it is every
        // profile of the block that is waiting for that message
        const int original = nak.originalSubId ();
        if (original != scope::CiType::profileSetOn && original != scope::CiType::profileSetOff)
            return Result::notHandled;
        if (nak.destMuid () != appMuid ())
            return Result::notHandled;
        auto block = profileBlock (nak);
        if (!block)
            return Result::notHandled;

        // the NAK names the message, not the profile: it is for the one that has waited longest
        const bool wasOn = original == scope::CiType::profileSetOn;
        std::optional<ProfileInfo> oldest;
        for (auto& profile : block->profiles ())
            if (profile.switchAwaiting.get () && profile.switchTarget.get () == wasOn
                && (!oldest || profile.switchTime.get () < oldest->switchTime.get ()))
                oldest.emplace (profile);
        if (!oldest)
            return Result::notHandled;

        oldest->switchAwaiting  = false;
        oldest->switchRejection = nakReason (nak);
        return Result::ok;
    }

    Result onCiProfileEnabled (const scope::CiProfileEnabled& report) override
    {
        return setEnabled (report, true, report.numChannels ());
    }

    Result onCiProfileDisabled (const scope::CiProfileDisabled& report) override
    {
        return setEnabled (report, false, report.numChannels ());
    }

    Result onCiProfileAdded (const scope::CiProfileAdded& report) override
    {
        auto block = profileBlock (report);
        if (!block)
            return Result::notHandled;
        block->profile (report.profile (), report.deviceId ()); // new ones are off
        return Result::ok;
    }

    Result onCiProfileRemoved (const scope::CiProfileRemoved& report) override
    {
        auto block = profileBlock (report);
        if (!block)
            return Result::notHandled;
        block->removeProfile (report.profile (), report.deviceId ());
        return Result::ok;
    }

private:
    /// A NAK to one of our Sets: for Property Exchange its first detail byte is the request ID.
    Result setRefused (const scope::CiNak& nak)
    {
        if (nak.destMuid () != appMuid ())
            return Result::notHandled;
        auto block = ciBlock (info, nak.group, nak.sourceMuid ());
        if (!block)
            return Result::notHandled;
        for (auto& resource : block->resourcesWithRequestsOut ())
        {
            if (!resource.setAwaiting.get () || resource.setRequestId.get () != nak.detail (0))
                continue;
            resource.setFailed (nakReason (nak));
            return Result::ok;
        }
        return Result::notHandled;
    }

    /// A NAK to one of our subscriptions' start or end: its first detail byte is the request ID.
    Result subscriptionRefused (const scope::CiNak& nak)
    {
        if (nak.destMuid () != appMuid ())
            return Result::notHandled;
        for (auto& sub : info.subscriptions ())
        {
            if (sub.muid.get () != nak.sourceMuid () || !sub.awaiting.get () || sub.requestId.get () != nak.detail (0))
                continue;
            sub.failed (nakReason (nak));
            return Result::ok;
        }
        return Result::notHandled;
    }

    std::optional<FunctionBlockInfo> profileBlock (const scope::CiMessage& message)
    {
        return ciBlock (info, message.group, message.sourceMuid ());
    }

    Result setEnabled (const scope::CiProfileMessage& report, bool enabled, int channels)
    {
        auto block = profileBlock (report);
        if (!block)
            return Result::notHandled;
        auto profile     = block->profile (report.profile (), report.deviceId ());
        profile.enabled  = enabled;
        profile.channels = channels;
        if (!profile.switchAwaiting.get ())
            return Result::ok;
        // the report is what we were waiting for, whoever asked for the change; the opposite report, from where the
        // profile is, is the device refusing it
        profile.switchAwaiting  = false;
        profile.switchRejection = profile.switchTarget.get () == enabled
                                      ? juce::String ()
                                      : juce::String ("the device kept it ") + (enabled ? "on" : "off");
        return Result::ok;
    }

    DeviceInfo info;
};
} // namespace

DeviceInfoUpdater::DeviceInfoUpdater (DeviceInfo theInfo, int theEndpointIndex)
: info { theInfo }
, endpointIndex { theEndpointIndex }
, dispatcher { std::make_unique<PacketUpdater> (theInfo), std::make_unique<MessageUpdater> (theInfo), std::make_unique<CiUpdater> (theInfo) }
{
}

void DeviceInfoUpdater::update (const scope::CaptureLog& log)
{
    next = std::max (next, log.firstSequence ());
    for (; next < log.endSequence (); ++next)
    {
        if (log.kind (next) == scope::RecordKind::packet)
            apply (log.packet (next));
        else
            apply (log.message (next));
    }
}

bool DeviceInfoUpdater::apply (const scope::Packet& packet)
{
    if (packet.endpointIndex != endpointIndex || packet.direction != scope::Direction::rx)
        return false;
    return dispatcher.dispatch (packet) == Handler::Result::ok;
}

bool DeviceInfoUpdater::apply (const scope::Message& message)
{
    if (message.endpointIndex != endpointIndex || message.direction != scope::Direction::rx)
        return false;
    return dispatcher.dispatch (message) == Handler::Result::ok;
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_DeviceInfoUpdater.inl"
#endif
