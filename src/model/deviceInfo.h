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

#include <functional>
#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "midi/ci/ciMessage.h"
#include "midi/ci/profile.h"
#include "request.h"
#include "statusLevel.h"
#include "utility/variantConverters.h"

/// A PE reply's status for people: "Status 404", or "Status 404: No such resource" when it gave a message.
juce::String peStatusText (int status, const juce::String& message);

/// The longest resId (and resource name) Property Exchange allows.
constexpr int kMaxResIdLength = 36;
/// True if \c resId is made only of what PE allows in one: a-z, 0-9 and _ (PE Common Rules 13.1.1).
bool isValidResId (const juce::String& resId);

/// How many entries of a list one page asks for (PE Common Rules 8.6.2).
constexpr int kPePageSize = 50;

/// The part of a list one Get asks for: the header's "offset" and "limit".
struct PageRange
{
    int offset { 0 };
    int limit { 0 };
};

/// How a function block's MIDI-CI Discovery stands.
enum class CiStatus
{
    /// The block does not claim MIDI-CI.
    none,
    /// It claims MIDI-CI and we have not asked yet.
    notAsked,
    /// We sent a Discovery Inquiry and are waiting.
    waiting,
    /// We sent one and nothing came back in time.
    noReply,
    /// Ours never reached the device (see "Not sent" in the glossary).
    notSent,
    /// A Discovery Reply arrived.
    replied,
    /// The device invalidated the MUID it answered with: it has left MIDI-CI (see the glossary), and is not asked
    /// again until it comes back or the user presses Refresh.
    left
};

/// How one MIDI-CI feature (Profiles, later Property Exchange) stands for a function block, for the tab that shows it.
enum class FeatureStatus
{
    /// The block does not do MIDI-CI.
    noCi,
    /// It claims MIDI-CI and its Discovery has not been answered yet.
    discoveryWaiting,
    /// It claims MIDI-CI and its Discovery went unanswered.
    discoveryNoReply,
    /// It claims MIDI-CI and our Discovery never reached it.
    discoveryNotSent,
    /// It answered Discovery, then left MIDI-CI.
    discoveryLeft,
    /// It answered Discovery and does not support this feature.
    notSupported,
    /// It supports the feature and we have not asked yet.
    notAsked,
    /// We asked and are waiting.
    waiting,
    /// We asked and nothing came back in time.
    noReply,
    /// Our request never reached the device.
    notSent,
    /// We have what it told us.
    data
};

/// How a profile's last request to switch on or off stands.
enum class SwitchStatus
{
    /// Nothing asked, or what was asked has been reported back.
    idle,
    /// The user asked and the request has not gone out yet.
    pending,
    /// The Set Profile message went out and the device has not reported the change.
    waiting,
    /// It went out and nothing came back in time.
    noReply,
    /// It never reached the device: it could not be sent, or did not go out in time.
    notSent,
    /// The device refused it: a NAK, or (a subscription) an error status.
    rejected
};

/**
 * @brief One profile a function block has, and whether it is on. A child of FunctionBlockInfo.
 */
class ProfileInfo : public cello::Object
{
public:
    static const inline juce::Identifier type { "ProfileInfo" };

    /// The profile address values that are not channels.
    static constexpr int addressGroup         = scope::CiDeviceId::group;
    static constexpr int addressFunctionBlock = scope::CiDeviceId::functionBlock;

    /// The kind of its request to switch on or off.
    static const inline juce::Identifier switchKind { "switch" };

    ProfileInfo (const scope::ProfileId& id, int theAddress)
    : cello::Object { type.toString (), nullptr }
    {
        profileId = toString (id);
        address   = theAddress;
        switchRequest ();
    }

    ProfileInfo (const juce::ValueTree& valueTree)
    : cello::Object { type.toString (), valueTree }
    {
    }

    ProfileInfo (const ProfileInfo& other)
    : cello::Object { type.toString (), other }
    {
    }

    /// The profile ID as ten hex digits.
    MAKE_VALUE_MEMBER (juce::String, profileId, "");
    /// The CI device ID the profile is at: 0 to 15 for a channel, 0x7E for a group, 0x7F for the function block.
    MAKE_VALUE_MEMBER (int, address, 0);
    MAKE_VALUE_MEMBER (bool, enabled, false);
    /// The number of channels the profile is enabled on, as its report said (0 if it never said).
    MAKE_VALUE_MEMBER (int, channels, 0);

    /// @name Switching on and off
    /// The user asks through requestSwitch (); the CiInitiator sends it; the enabled state above changes only when
    /// the device reports it. The request's on () is what it asked for.
    ///@{
    Request switchRequest () { return Request::of (*this, switchKind, false); }
    /// Takes this switch request (a copy of one from a profile this one replaces) as its own.
    void keepSwitch (const Request& request);
    ///@}

    /// Where the last request stands, given the current time.
    SwitchStatus switchStatus (double at);
    /// True when a new request would not collide with one still in progress.
    bool canRequestSwitch (double at);
    /// Asks to switch the profile on or off; false (and nothing changes) if a request is still in progress.
    bool requestSwitch (bool on, double at);

    scope::ProfileId id () const { return fromString (profileId.get ()); }

    static juce::String toString (const scope::ProfileId& id)
    {
        return juce::String::formatted ("%02X%02X%02X%02X%02X", id.byte1, id.byte2, id.byte3, id.byte4, id.byte5);
    }
    static scope::ProfileId fromString (const juce::String& text)
    {
        const auto byteAt = [&] (int i) { return static_cast<uint8_t> (text.substring (2 * i, 2 * i + 2).getHexValue32 ()); };
        return { byteAt (0), byteAt (1), byteAt (2), byteAt (3), byteAt (4) };
    }
};

/**
 * @brief Our subscription to one resource of one device, known by the device's MUID, the resource's name and, for a
 * resource that needs one, its resId.
 *
 * It lives on the DeviceInfo, not on the ResourceInfo, so it outlasts what forgetWhatWeKnow () drops: a Refresh
 * does not end it. The user asks through ResourceInfo::requestSubscribe (); the CiInitiator sends the "start" or
 * "end"; the DeviceInfoUpdater records the device's reply and its own Subscription messages.
 */
class SubscriptionInfo : public cello::Object
{
public:
    static const inline juce::Identifier type { "Subscription" };

    SubscriptionInfo (int theMuid, const juce::String& theResource, const juce::String& theResId = {})
    : cello::Object { type.toString (), nullptr }
    {
        muid     = theMuid;
        resource = theResource;
        resId    = theResId;
        subscribeRequest ();
    }

    /// The kind of its start or end request.
    static const inline juce::Identifier subscribeKind { "subscribe" };

    SubscriptionInfo (const juce::ValueTree& valueTree)
    : cello::Object { type.toString (), valueTree }
    {
    }

    SubscriptionInfo (const SubscriptionInfo& other)
    : cello::Object { type.toString (), other }
    {
    }

    /// The MUID of the device (the function block) the resource is on.
    MAKE_VALUE_MEMBER (int, muid, 0);
    MAKE_VALUE_MEMBER (juce::String, resource, "");
    /// The resId the start named, or empty for a resource that needs none.
    MAKE_VALUE_MEMBER (juce::String, resId, "");
    /// What the device called the subscription when it accepted the "start", or empty.
    MAKE_VALUE_MEMBER (juce::String, subscribeId, "");
    /// The device accepted the "start" and nothing has ended it since.
    MAKE_VALUE_MEMBER (bool, active, false);
    /// The device sent "end".
    MAKE_VALUE_MEMBER (bool, endedByDevice, false);
    /// The number of the function block the resource is on, to know the subscription again when the block
    /// answers Discovery with a new MUID.
    MAKE_VALUE_MEMBER (int, blockNumber, -1);
    /// The group and MIDI-CI message format the start went out on, so an end can go the same way while the
    /// block is being learned again.
    MAKE_VALUE_MEMBER (int, group, 0);
    MAKE_VALUE_MEMBER (int, format, 0);
    /// We ended it when recording was paused, and start it again when recording resumes.
    MAKE_VALUE_MEMBER (bool, suspended, false);
    /// The device came back with a new MUID: it no longer knows the subscription.
    MAKE_VALUE_MEMBER (bool, lost, false);
    /// The resource is gone or no longer subscribable: once the end goes out, the subscription is forgotten.
    MAKE_VALUE_MEMBER (bool, dropWhenEnded, false);

    /// @name Starting and ending
    ///@{
    /// The last start or end: its on () is true for a start.
    Request subscribeRequest () { return Request::of (*this, subscribeKind, true); }
    /// True if the last request was a start.
    bool isStart () { return subscribeRequest ().on (); }
    ///@}

    /// Where the last start or end stands, given the current time.
    SwitchStatus status (double at);
    /// True when a new start or end would not collide with one still in progress.
    bool canRequest (double at);
    /// Asks for a start (on) or an end, forgetting how the last request went.
    void request (bool on, double at);
    /// Records that the start or end went out now with this request ID.
    void sent (double at, int theRequestId);
    /// Records the device's reply: 200 is success, anything else is why it failed. A start's reply names the
    /// subscription.
    void answered (int status, const juce::String& message, const juce::String& theSubscribeId);
    /// Records that the device refused the request without a reply that says why (a NAK, a reply with no status).
    void failed (const juce::String& why);
    /// Records that the device ended the subscription.
    void endByDevice ();
    /// Records that we ended it for a pause in recording, to be started again when it resumes.
    void suspend ();
    /// The device answered Discovery with a new MUID (it started again): records the subscription under that MUID,
    /// off, and lost if it was on or on its way.
    void lose (int newMuid);
    /// Its resource is gone or no longer subscribable: asks for an end, after which it is forgotten.
    void endAndForget (double at);
};

/// How one resource's Get Property Data stands: from the reply it has, if any, or else from its Get.
enum class ResourceStatus
{
    /// Not asked for yet (or not gettable), or waiting its turn to be sent.
    notAsked,
    waiting,
    noReply,
    /// The Get never reached the device.
    notSent,
    /// The device answered with a status other than 200.
    error,
    data
};

/// How a resource's last Set Property Data stands.
enum class SetStatus
{
    /// Nothing asked, or the device's value has been read again since a Set went through.
    idle,
    /// The user asked and the Set has not gone out yet.
    pending,
    /// It went out and the reply has not come.
    waiting,
    /// The device answered 200; its value is being read again.
    ok,
    /// It went out and nothing came back in time.
    noReply,
    /// It never reached the device: it could not be sent, or did not go out in time.
    notSent,
    /// The device answered with an error status or a NAK.
    rejected
};

class FunctionBlockInfo;
class PeRequests;

/**
 * @brief What we keep about one listed resource across a Refresh (DeviceInfo::forgetWhatWeKnow), until a reconnect:
 * whether its row is expanded, and the resIds the user typed or selected for it. A child of DeviceInfo.
 */
class ResourceNotes : public cello::Object
{
public:
    static const inline juce::Identifier type { "ResourceNotes" };

    ResourceNotes (int theBlock, const juce::String& theResource)
    : cello::Object { type.toString (), nullptr }
    {
        blockNumber = theBlock;
        resource    = theResource;
    }

    ResourceNotes (const juce::ValueTree& valueTree)
    : cello::Object { type.toString (), valueTree }
    {
    }

    ResourceNotes (const ResourceNotes& other)
    : cello::Object { type.toString (), other }
    {
    }

    MAKE_VALUE_MEMBER (int, blockNumber, -1);
    MAKE_VALUE_MEMBER (juce::String, resource, "");
    /// Its resIds are shown in the list.
    MAKE_VALUE_MEMBER (bool, expanded, false);
    /// The resIds the user typed, in the order typed.
    MAKE_VALUE_MEMBER (juce::StringArray, typedResIds, juce::StringArray {});
    /// The resIds the user selected (ResourceInfo::want), so each is wanted again when its row comes back after a
    /// Refresh.
    MAKE_VALUE_MEMBER (juce::StringArray, wantedResIds, juce::StringArray {});
};

/**
 * @brief One Property Exchange resource a function block lists, and what its Get Property Data said. A child of
 * FunctionBlockInfo.
 *
 * A resource whose ResourceList entry says requireResId is never asked for itself (needsResId ()): each resId the
 * app knows for it is a ResourceInfo child of it (PE Common Rules 8.5), with the same ResourceList entry, that is read,
 * set and subscribed to like an ordinary resource, its requests naming the resId. A resId is found in a link in data
 * the device sent (PE 13) or typed by the user. Unlike an ordinary resource, it is read only once it is wanted (the
 * user selected it).
 */
class ResourceInfo : public cello::Object
{
public:
    static const inline juce::Identifier type { "ResourceInfo" };

    /// The kinds of its requests.
    static const inline juce::Identifier getKind { "get" };
    static const inline juce::Identifier setKind { "set" };

    ResourceInfo (const juce::String& theResource)
    : cello::Object { type.toString (), nullptr }
    {
        resource = theResource;
        getRequest ();
        setRequest ();
    }

    ResourceInfo (const juce::ValueTree& valueTree)
    : cello::Object { type.toString (), valueTree }
    {
    }

    ResourceInfo (const ResourceInfo& other)
    : cello::Object { type.toString (), other }
    {
    }

    /// The resource name, as in the ResourceList's "resource".
    MAKE_VALUE_MEMBER (juce::String, resource, "");
    /// The ResourceList's "canGet" (true if it did not say).
    MAKE_VALUE_MEMBER (bool, canGet, true);
    /// The ResourceList's "canSet": "none", "full" or "partial" (which allows full sets too).
    MAKE_VALUE_MEMBER (juce::String, canSet, "none");

    /// @name The rest of the ResourceList entry
    /// What the entry said, or the spec's default where it said nothing.
    ///@{
    MAKE_VALUE_MEMBER (bool, canSubscribe, false);
    /// Every request for it must carry a "resId": it is asked for only through its resIds.
    MAKE_VALUE_MEMBER (bool, requireResId, false);
    MAKE_VALUE_MEMBER (bool, canPaginate, false);
    /// The device wants flow control on a Get / a Set of this resource.
    MAKE_VALUE_MEMBER (bool, fcOnGet, false);
    MAKE_VALUE_MEMBER (bool, fcOnSet, false);
    MAKE_VALUE_MEMBER (juce::StringArray, mediaTypes, juce::StringArray { "application/json" });
    /// The encodings its data can be sent in: "ASCII", "Mcoded7", "zlib+Mcoded7".
    MAKE_VALUE_MEMBER (juce::StringArray, encodings, juce::StringArray { "ASCII" });
    /// Its ResourceList entry's spec problems, one a line (a StringArray property would split one at its commas).
    MAKE_VALUE_MEMBER (juce::String, entryProblems, "");
    /// How its ResourceList entry broke the spec (see "Spec problem" in the glossary), or empty.
    juce::StringArray specProblems () { return juce::StringArray::fromLines (entryProblems.get ()); }
    /// Every spec problem its line in the Properties tab shows: its ResourceList entry's (not for a resId, whose entry
    /// is its resource's and shows there), then those in the replies to its Get, its Set and its subscription.
    juce::StringArray allSpecProblems ();
    /// The entry's "schema" as JSON text, or empty.
    MAKE_VALUE_MEMBER (juce::String, schema, "");
    /// The entry's "columns" (for a list resource) as JSON text, or empty.
    MAKE_VALUE_MEMBER (juce::String, columns, "");
    ///@}

    /// @name A resId of a resource that needs one
    ///@{
    /// The resId its requests carry; empty on a resource that is not one.
    MAKE_VALUE_MEMBER (juce::String, resId, "");
    /// The "title" of the first link that named it, or empty.
    MAKE_VALUE_MEMBER (juce::String, title, "");
    /// A link in data the device sent named it.
    MAKE_VALUE_MEMBER (bool, linked, false);
    /// The user typed it.
    MAKE_VALUE_MEMBER (bool, typed, false);
    /// The user selected it, so it is to be read (and read again when it changes).
    MAKE_VALUE_MEMBER (bool, wanted, false);
    ///@}

    /// True for a resource that needs a resId and is not one: nothing is ever sent for it.
    bool needsResId () { return requireResId.get () && resId.get ().isEmpty (); }
    /// The resIds known for it, linked ones in the order found, then the rest.
    std::vector<ResourceInfo> resIds ();
    std::optional<ResourceInfo> findResId (const juce::String& id);
    /// A link names this resId: added if it is new (with the link's title), and placed after the other linked ones
    /// if it was only typed. Nothing for an empty resId or one over kMaxResIdLength.
    std::optional<ResourceInfo> addLinkedResId (const juce::String& id, const juce::String& linkTitle);
    /// The user typed this resId: added if it is new, and remembered through a Refresh while the resource still needs
    /// a resId. Nothing for an empty resId or one over kMaxResIdLength.
    std::optional<ResourceInfo> addTypedResId (const juce::String& id);
    /// This resId, added (neither linked nor typed: kept for its subscription, say) after the rest if it is new.
    /// Nothing for an empty resId or one over kMaxResIdLength.
    std::optional<ResourceInfo> addResId (const juce::String& id);
    /// Drops every resId of it.
    void removeResIds ();
    /// Whether the list shows its resIds; kept through a Refresh, until a reconnect.
    bool isExpanded ();
    void setExpanded (bool expanded);
    /// Copies the ResourceList entry (what the device allows) from another resource.
    void copyEntry (ResourceInfo& from);
    /// Asks for it to be read: a resId is read only once it is wanted, and is wanted again when its row comes back
    /// after a ResourceList rebuild, while its resource needs a resId.
    void want ();
    /// @name What Sets the ResourceList entry allows
    ///@{
    /// It can be set at all.
    bool isSettable ();
    /// It takes partial Sets (JSON Pointer to value) as well as full ones.
    bool canSetPartial ();
    /// The encodings the device lists for it that the app can send a Set in, besides ASCII, each once.
    juce::StringArray setEncodings ();
    ///@}
    /// True when it is to be read now: not asked for yet, gettable, not the ResourceList, not a resource that needs a
    /// resId, and, for a resId, wanted.
    bool wantsRead () { return wantsRead (*this); }

    /// @name Read from a resource's tree, without building a ResourceInfo
    /// Building one costs a cello::Value per member, so the walks over every resource on the tick path pick the few
    /// they act on with these (see FunctionBlockInfo::resources ()).
    ///@{
    static bool wantsRead (const juce::ValueTree& tree);
    /// A Set is asked for and not sent yet.
    static bool hasSetToSend (const juce::ValueTree& tree);
    ///@}
    /// The function block it is in, if it is in one.
    std::optional<FunctionBlockInfo> block ();

    /// @name Our Get Property Data
    ///@{
    /// Our last Get: never asked (or queued) means it is to be read.
    Request getRequest () { return Request::of (*this, getKind, true); }
    /// Records that our Get went out now with this request ID, and the part of the list it asked for (pageToRead ()).
    void ask (double at, int theRequestId);
    /// Asks for it to be read again (it changed): a list read in pages is read to the extent it was, in one Get.
    void readAgain ();
    ///@}

    /// @name Reading a list in pages
    /// A resource the ResourceList marks canPaginate is read a page at a time: the first page by itself, each next
    /// one when asked for (requestReadMore ()). The stored value is every entry read so far, in order.
    ///@{
    /// The stored value is a list read in pages (the device answered a paged Get with a list).
    MAKE_VALUE_MEMBER (bool, paged, false);
    /// The device ignored paging (it sent something that is not a list, or the whole list): read whole from now on.
    MAKE_VALUE_MEMBER (bool, readWhole, false);
    /// How many entries the stored value has.
    MAKE_VALUE_MEMBER (int, entriesRead, 0);
    /// How many the device has (its "totalCount", or what a short page showed), or -1 if unknown.
    MAKE_VALUE_MEMBER (int, totalCount, -1);
    /// The last page had as many entries as it asked for: without a totalCount, there may be more.
    MAKE_VALUE_MEMBER (bool, lastPageFull, false);
    /// The "offset" and "limit" our last Get asked for; a limit of 0 asked for the whole of it.
    MAKE_VALUE_MEMBER (int, askedOffset, 0);
    MAKE_VALUE_MEMBER (int, askedLimit, 0);
    /// The user asked for the next page and its Get has not gone out.
    MAKE_VALUE_MEMBER (bool, readMoreWanted, false);
    /// Why the last page after the first did not arrive, or empty: what was read before it stays.
    MAKE_VALUE_MEMBER (juce::String, pageError, "");
    ///@}

    /// The part of the list the next Get asks for: the first page, the next one (Read more), or as many entries as
    /// were read (a read again); nothing for a resource read whole.
    std::optional<PageRange> pageToRead ();
    /// True while some of a list read in pages is read and the device may have more.
    bool isPartlyRead ();
    /// True when Read more can be asked for now: partly read, and no Get of it waiting to go out or for its reply.
    bool canReadMore ();
    /// Asks for the next page; false (and nothing changes) if canReadMore () is not true.
    bool requestReadMore ();
    /// Why the last page after the first did not arrive (pageError, or no reply to its Get), or empty.
    juce::String readMoreError (double at);
    /// Records a page of \c count entries from the device, with its totalCount if it gave one: the first page (offset
    /// 0) replaces what was read, a later one adds to it.
    void recordPage (int count, std::optional<int> total);
    /// Records a whole list of \c count entries (a subscription's full update): every entry is read.
    void recordWholeList (int count);
    /// The device ignored paging: what it sent is the whole value, and the resource is read whole from now on.
    void readWholeFromNowOn ();
    /// What is stored is not a list read in pages (a read that failed, a value that is not a list): no count is kept,
    /// and the next read is of the first page.
    void forgetPages ();
    /// The part of the list our last Get asked for, if it asked for a page.
    std::optional<PageRange> askedPage ();
    /// True if our last Get asked for a page after the first.
    bool askedForLaterPage () { return askedOffset.get () > 0; }
    /// True while a page after the first is on its way: what was read before it is still shown.
    bool isReadingMore () { return getRequest ().isOut () && askedForLaterPage (); }

    /// @name The reply
    ///@{
    /// True once a reply arrived (with any status).
    MAKE_VALUE_MEMBER (bool, hasReply, false);
    /// The header's "status": 200 is success.
    MAKE_VALUE_MEMBER (int, status, 0);
    /// The header's "message", if it had one.
    MAKE_VALUE_MEMBER (juce::String, statusMessage, "");
    MAKE_VALUE_MEMBER (juce::String, mediaType, "");
    /// The header's "mutualEncoding": "ASCII", "Mcoded7" or "zlib+Mcoded7".
    MAKE_VALUE_MEMBER (juce::String, encoding, "");
    /// The size of the data after decoding, in bytes.
    MAKE_VALUE_MEMBER (int, dataSize, 0);
    /// The whole data with its encoding undone: what Set edits and a subscription's updates change.
    MAKE_VALUE_MEMBER (juce::MemoryBlock, body, juce::MemoryBlock {});
    /// The data as the viewer shows it (see scope::peDataView), cut off if it is very long.
    MAKE_VALUE_MEMBER (juce::String, text, "");
    MAKE_VALUE_MEMBER (bool, truncated, false);
    /// Why the data could not be decoded, or empty.
    MAKE_VALUE_MEMBER (juce::String, decodeError, "");
    /// The reply's chunks stopped arriving before its end.
    MAKE_VALUE_MEMBER (bool, incomplete, false);
    ///@}

    ResourceStatus state (double at);

    /// @name Our Set Property Data
    /// The user asks through requestSet (); the CiInitiator sends it; the device's answer is recorded by the
    /// DeviceInfoUpdater. The stored value changes only when the device is read again.
    ///@{
    Request setRequest () { return Request::of (*this, setKind, true); }
    /// The property data as the user typed it.
    MAKE_VALUE_MEMBER (juce::String, setBody, "");
    /// A partial Set: the data is an object of JSON Pointer to value, and the header says "setPartial".
    MAKE_VALUE_MEMBER (bool, setPartial, false);
    /// The encoding to send the data in: "ASCII", "Mcoded7" or "zlib+Mcoded7".
    MAKE_VALUE_MEMBER (juce::String, setEncoding, "ASCII");
    ///@}

    SetStatus setStatus (double at);
    /// True when a new Set would not collide with one still in progress.
    bool canRequestSet (double at);
    /// Asks for a Set; false (and nothing changes) if one is still in progress.
    bool requestSet (const juce::String& body, bool partial, const juce::String& encoding, double at);
    /// Records that the Set went out now with this request ID.
    void setSent (double at, int requestId);
    /// Records the device's reply to the Set: 200 is success, anything else is why it failed.
    void setAnswered (int status, const juce::String& message);
    /// Records that the Set failed without a reply that says why: a NAK, or a body the app could not send.
    void setFailed (const juce::String& why);
    /// The value has been read: a Set the device took is done with.
    void setDone ();

    /// @name Subscribing
    ///@{
    /// Our subscription to this resource, if we ever asked for one: found on the DeviceInfo by the block's MUID, the
    /// resource and the resId.
    std::optional<SubscriptionInfo> subscription ();
    /// True while the device has a subscription of ours to this resource.
    bool isSubscribed ();
    /// Asks to start (on) or end the subscription; false (and nothing changes) if a request is still in progress, it
    /// is already as asked, the resource needs a resId, or it is not in a DeviceInfo.
    bool requestSubscribe (bool on, double at);
    ///@}

private:
    /// Our notes on this resource on the DeviceInfo, added if \c add and there are none.
    std::optional<ResourceNotes> notes (bool add);
};

/**
 * @brief What an endpoint has told us about one of its function blocks (UMP Function Block Info and Name
 * notifications). A child of DeviceInfo.
 */
class FunctionBlockInfo : public cello::Object
{
public:
    static const inline juce::Identifier type { "FunctionBlockInfo" };

    /// The values of the Function Block Info "direction" field.
    enum Direction
    {
        directionUnknown       = 0,
        directionInput         = 1,
        directionOutput        = 2,
        directionBidirectional = 3
    };
    /// The values of the Function Block Info "MIDI 1.0" field.
    enum Midi1Mode
    {
        notMidi1         = 0,
        midi1Unrestricted = 1,
        midi1Restricted   = 2
    };

    /// The kinds of its requests.
    static const inline juce::Identifier discoveryKind { "discovery" };
    static const inline juce::Identifier profileInquiryKind { "profileInquiry" };
    static const inline juce::Identifier capabilitiesKind { "peCapabilities" };
    static const inline juce::Identifier listKind { "resourceList" };

    FunctionBlockInfo (int theNumber)
    : cello::Object { type.toString (), nullptr }
    {
        number = theNumber;
        discoveryRequest ();
        profileRequest ();
        capabilitiesRequest ();
        listRequest ();
    }

    FunctionBlockInfo (const juce::ValueTree& valueTree)
    : cello::Object { type.toString (), valueTree }
    {
    }

    /// A copy shares the original's data, as for MidiEndpointProperties.
    FunctionBlockInfo (const FunctionBlockInfo& other)
    : cello::Object { type.toString (), other }
    {
    }

    MAKE_VALUE_MEMBER (int, number, 0);
    MAKE_VALUE_MEMBER (juce::String, name, "");
    MAKE_VALUE_MEMBER (bool, active, false);
    MAKE_VALUE_MEMBER (int, direction, 0);
    MAKE_VALUE_MEMBER (int, midi1, 0);
    /// Zero-based first group.
    MAKE_VALUE_MEMBER (int, firstGroup, 0);
    MAKE_VALUE_MEMBER (int, numGroups, 0);
    MAKE_VALUE_MEMBER (int, maxSysex8Streams, 0);
    /// The MIDI-CI message version/format the block claims to support; 0 means none or unknown.
    MAKE_VALUE_MEMBER (int, midiCiVersion, 0);
    /// True for a block we made up (a MIDI 1.0 device has no Function Blocks): we try MIDI-CI on it anyway.
    MAKE_VALUE_MEMBER (bool, ciAssumed, false);

    /// @name MIDI-CI Discovery
    ///@{
    /// Our Discovery Inquiry.
    Request discoveryRequest () { return Request::of (*this, discoveryKind, false); }
    /// True once a Discovery Reply arrived for this block, whoever asked.
    MAKE_VALUE_MEMBER (bool, hasCiReply, false);
    /// The MUID the block answered with.
    MAKE_VALUE_MEMBER (int, ciMuid, 0);
    /// The message format its reply used.
    MAKE_VALUE_MEMBER (int, ciFormat, 0);
    /// The CiCategory bits it reported: what it supports.
    MAKE_VALUE_MEMBER (int, ciCategories, 0);
    /// The largest sysex message it said it can receive.
    MAKE_VALUE_MEMBER (int, ciMaxSysex, 0);
    /// The device invalidated the MUID the block answered with: it has left MIDI-CI. Cleared when it answers
    /// again.
    MAKE_VALUE_MEMBER (bool, leftCi, false);

    /// Records what a Discovery Reply, or the device's own Discovery, says: the block's MUID, the message format it
    /// sent, the CiCategory bits it supports and the largest sysex message it takes. Our Discovery is answered.
    void recordDiscovery (int muid, int format, int categories, int maxSysex);
    /// Forgets everything the block said through MIDI-CI, and every request of ours to it, so each is asked again:
    /// its Discovery, profiles and Property Exchange.
    void forgetCi ();
    ///@}

    /// @name Profile Configuration
    ///@{
    /// Our Profile Inquiry.
    Request profileRequest () { return Request::of (*this, profileInquiryKind, false); }
    /// True once a Profile Inquiry Reply arrived for this block, whoever asked.
    MAKE_VALUE_MEMBER (bool, hasProfileReply, false);
    ///@}

    /// @name Property Exchange
    ///@{
    /// Our PE Capabilities Inquiry.
    Request capabilitiesRequest () { return Request::of (*this, capabilitiesKind, false); }
    /// True once a PE Capabilities Reply arrived for this block, whoever asked.
    MAKE_VALUE_MEMBER (bool, hasPeReply, false);
    /// How many requests the block said it can work on at once.
    MAKE_VALUE_MEMBER (int, peSimultaneous, 1);
    /// Our Get of the ResourceList.
    Request listRequest () { return Request::of (*this, listKind, true); }
    /// The spec problems in the reply to our ResourceList Get.
    juce::StringArray listSpecProblems () { return listRequest ().specProblems (); }
    /// True once a ResourceList arrived, whoever asked.
    MAKE_VALUE_MEMBER (bool, hasResourceList, false);
    /// What a ResourceList reply that was not a list said, or empty.
    MAKE_VALUE_MEMBER (juce::String, listError, "");
    /// Where the search for the next free request ID starts (0 to 127). Kept here, with the rest of the record of
    /// the conversation with the device (see CiConversation); only PeRequests changes it.
    MAKE_VALUE_MEMBER (int, nextRequestId, 0);
    ///@}

    /// Every Property Exchange request of ours to this block, as one record.
    PeRequests peRequests ();

    /// Every resource of the block: those it lists, in the order it listed them, each followed by its resIds.
    ///
    /// Each ResourceInfo costs a cello::Value per member to build, so a walk that runs on every tick or every packet
    /// asks for just the ones it acts on (resourcesToRead (), resourcesToSet ()): those are picked by reading their
    /// trees, and only they are built.
    std::vector<ResourceInfo> resources ();
    /// Those that want a read now (ResourceInfo::wantsRead ()), in the order of resources ().
    std::vector<ResourceInfo> resourcesToRead ();
    /// Those with a Set asked for and not sent yet, in the order of resources ().
    std::vector<ResourceInfo> resourcesToSet ();
    /// Only the resources the block lists.
    std::vector<ResourceInfo> listedResources ();
    /// The listed resource with this name, or with \c resId, that resId of it.
    std::optional<ResourceInfo> findResource (const juce::String& name, const juce::String& resId = {});
    /// The resource with this name, added if it is new.
    ResourceInfo resource (const juce::String& name);
    /// Drops the resources whose names are not in \c keep, with their resIds.
    void keepResources (const juce::StringArray& keep);
    void clearResources ();
    /// Our subscriptions to this block's resources (those on the DeviceInfo with its MUID).
    std::vector<SubscriptionInfo> subscriptions ();
    /// Where Property Exchange stands for this block, given the current time.
    FeatureStatus propertiesStatus (double at);
    /// The Properties tab lists its resources: Property Exchange has data, and the ResourceList reply was a list.
    bool showsResources (double at);

    /// The profiles of this block, in the order they were learned.
    std::vector<ProfileInfo> profiles ();
    /// The profile with this ID at this address, added (off) if it is new.
    ProfileInfo profile (const scope::ProfileId& id, int address);
    /// Drops the profile with this ID at this address, if there is one.
    void removeProfile (const scope::ProfileId& id, int address);
    /// Drops every profile at this address.
    void removeProfilesAt (int address);
    /// Drops every profile.
    void clearProfiles ();
    /// Where Profile Configuration stands for this block, given the current time.
    FeatureStatus profileStatus (double at);

    /// True if the block claims MIDI-CI, or we are trying it anyway.
    bool claimsCi () { return midiCiVersion.get () > 0 || ciAssumed.get (); }
    /// Where Discovery stands for this block, given the current time.
    CiStatus ciStatus (double at);
    /// The block replied that it supports Profile Configuration / Property Exchange.
    bool supportsProfiles () { return hasCiReply.get () && (ciCategories.get () & scope::CiCategory::profileConfiguration) != 0; }
    bool supportsPropertyExchange () { return hasCiReply.get () && (ciCategories.get () & scope::CiCategory::propertyExchange) != 0; }
    /// True once a Function Block Info notification has filled in the fields above (the name can arrive first).
    MAKE_VALUE_MEMBER (bool, hasInfo, false);

private:
    /// The resources and resIds whose trees \c keep takes, in the order of resources (); each is built once.
    std::vector<ResourceInfo> resourcesWhere (const std::function<bool (const juce::ValueTree&)>& keep);
};

/**
 * @brief What we know about one endpoint's identity and function blocks, built from the Stream messages we
 * capture from it (replies to our inquiries and to anyone else's). Runtime state, never saved. A child of
 * MidiEndpointProperties.
 */
class DeviceInfo : public cello::Object
{
public:
    static const inline juce::Identifier type { "DeviceInfo" };

    /// What the panel should say about the endpoint's info.
    enum class Status
    {
        notQueried,
        waiting,
        noReply,
        stale,
        data
    };

    DeviceInfo (const cello::Object& parentOrSelf)
    : cello::Object { type.toString (), parentOrSelf }
    {
        setUndoManager (nullptr);
    }

    /// A copy shares the original's data, so the updater and the views can each hold one.
    DeviceInfo (const DeviceInfo& other)
    : cello::Object { type.toString (), other }
    {
    }

    /// @name Endpoint Info notification
    ///@{
    MAKE_VALUE_MEMBER (bool, hasEndpointInfo, false);
    MAKE_VALUE_MEMBER (int, umpVersionMajor, 0);
    MAKE_VALUE_MEMBER (int, umpVersionMinor, 0);
    MAKE_VALUE_MEMBER (bool, staticFunctionBlocks, false);
    MAKE_VALUE_MEMBER (int, numFunctionBlocks, 0);
    MAKE_VALUE_MEMBER (bool, midi1Protocol, false);
    MAKE_VALUE_MEMBER (bool, midi2Protocol, false);
    MAKE_VALUE_MEMBER (bool, rxJrTimestamp, false);
    MAKE_VALUE_MEMBER (bool, txJrTimestamp, false);
    ///@}

    /// @name Device Identity notification
    ///@{
    MAKE_VALUE_MEMBER (bool, hasDeviceIdentity, false);
    /// The three manufacturer ID bytes, first byte most significant.
    MAKE_VALUE_MEMBER (int, manufacturerId, 0);
    MAKE_VALUE_MEMBER (int, deviceFamily, 0);
    MAKE_VALUE_MEMBER (int, modelNumber, 0);
    /// The four software revision bytes, first byte most significant.
    MAKE_VALUE_MEMBER (int, softwareRevision, 0);
    ///@}

    /// @name Endpoint Name and Product Instance ID notifications
    ///@{
    MAKE_VALUE_MEMBER (juce::String, name, "");
    MAKE_VALUE_MEMBER (juce::String, productInstanceId, "");
    ///@}

    /// @name Query state
    ///@{
    /// True once our inquiries have gone out on this connection.
    MAKE_VALUE_MEMBER (bool, queried, false);
    /// True from the moment we send our inquiries until the first reply to them arrives.
    MAKE_VALUE_MEMBER (bool, awaiting, false);
    /// The device connected again since this was filled in.
    MAKE_VALUE_MEMBER (bool, stale, false);
    /// When the inquiries went out, in seconds on juce::Time::getMillisecondCounterHiRes () * 0.001.
    MAKE_VALUE_MEMBER (double, queryTime, 0.0);

    /// True once a view wants this device's info: its CiConversation sends the inquiries on its next tick if they have
    /// not gone out on this connection, and again after a reconnect or an unpause. State, set and never counted.
    MAKE_VALUE_MEMBER (bool, wanted, false);
    /// Increment to have the device asked again now (Refresh). A command: only the change means anything.
    MAKE_VALUE_MEMBER (int, refresh, 0);

    /// How many of the requests we are waiting on have passed kNoReplySeconds, as of the last
    /// recordTimeouts (). Changing it is what tells a listener that something has just timed out.
    MAKE_VALUE_MEMBER (int, timedOut, 0);
    ///@}

    /// Seconds on the clock queryTime uses.
    static double now () { return juce::Time::getMillisecondCounterHiRes () * 0.001; }

    /// Records that our inquiries went out.
    void markQueried (double at = now ());
    /// The device connected again: what is here may be out of date, and the inquiries need sending again.
    void markReconnected ();
    /// Forgets everything the device told us (not the query state, our subscriptions or what we keep about
    /// resources), so a new answer starts from nothing and a block that has gone away does not linger.
    void forgetWhatWeKnow ();

    /// @name The MIDI-CI connection
    ///@{
    /**
     * @brief An Invalidate MUID for this MUID: each block that answered with it has left MIDI-CI. Every transaction
     * with it ends (§5.9): the block forgets what it said through MIDI-CI and our requests to it, and our
     * subscriptions to it are lost, with nothing sent. It is not asked again. False if no block has this MUID.
     */
    bool leaveCi (int muid);
    /**
     * @brief The device's own Discovery, from this MUID, on this group: if it is the first group of a block we are
     * following (the device has been asked about itself, and the block claims MIDI-CI) and the block did not answer
     * with this MUID, the device has come back, or started again. The block forgets the old MUID's details and
     * records the Discovery's, as a Discovery Reply's, and is asked about its profiles and Property Exchange again.
     * False if it tells us nothing new.
     */
    bool deviceDiscovered (int group, int muid, int format, int categories, int maxSysex);
    /// Our MUID changed, which ended every transaction with us: each block forgets what it said through MIDI-CI and
    /// is asked Discovery again, and our subscriptions are lost, with nothing sent.
    void forgetCiTransactions ();
    ///@}
    /// What the panel should say, given the current time.
    Status status (double at = now ());
    /// How many requests (the endpoint inquiries, and every Request in it) have timed out at this time: those that
    /// read as no reply, and those that read as not sent because they did not go out in time.
    int countTimedOut (double at = now ());
    /**
     * @brief Every status of the device that is a warning or an error at this time, worded as the Endpoint,
     * Profiles and Properties tabs word them: no reply to endpoint discovery, a block's MIDI-CI Discovery, Profiles
     * or Property Exchange; a ResourceList error; each resource's read, Set and subscription; each profile's switch.
     * With more than one function block, each names its block: "Pads, MIDI-CI Discovery, no reply".
     */
    std::vector<StatusItem> statuses (double at = now ());
    /// How many spec problems the Properties tab shows for the device at this time: those in each block's ResourceList
    /// reply, and, for a block whose resources it lists, each resource's (ResourceInfo::allSpecProblems) and each
    /// resId's of a resource that is open, as those are the lines the tab shows.
    int specProblemCount (double at = now ());
    /// Gives up every request that has timed out (Request::releaseIfTimedOut), then writes countTimedOut () to
    /// timedOut if it changed, so listeners hear about a request timing out. Reads only trees, so it is fine to call
    /// often.
    void recordTimeouts (double at = now ());
    /// Our Property Exchange requests to the device with this MUID: its block's, if a block answered with it, and
    /// our subscriptions to it.
    PeRequests peRequests (int muid);

    /// The function block with this number, if we know of it.
    std::optional<FunctionBlockInfo> findFunctionBlock (int number);
    /// The function block with this number, added if it is new.
    FunctionBlockInfo functionBlock (int number);
    /// The block whose groups include this (zero-based) group, if we know of one.
    std::optional<FunctionBlockInfo> functionBlockForGroup (int group);
    /// The function blocks, in the order they arrived.
    std::vector<FunctionBlockInfo> functionBlocks ();

    /// A reply arrived: ends the wait, and the info is current again.
    void gotReply ();

    /// @name Subscriptions
    ///@{
    std::vector<SubscriptionInfo> subscriptions ();
    std::optional<SubscriptionInfo> findSubscription (int muid, const juce::String& resource, const juce::String& resId = {});
    /// The subscription of this device that the device calls by this ID.
    std::optional<SubscriptionInfo> findSubscriptionById (int muid, const juce::String& subscribeId);
    /// The subscription to this resource (and resId) of this device, added (off) if it is new.
    SubscriptionInfo subscription (int muid, const juce::String& resource, const juce::String& resId = {});
    /**
     * @brief Squares the block's subscriptions with the ResourceList it just sent (after a Refresh, say). One to the
     * same MUID whose resource is still listed and subscribable is kept. One whose block answered with a new MUID
     * is lost: the device has forgotten it, so nothing is sent. One whose resource is gone or no longer subscribable
     * (or, for a resId, no longer needs one) is ended and then forgotten. A resId whose subscription is kept or lost
     * gets its row back.
     */
    void matchSubscriptions (FunctionBlockInfo block, double at = now ());
    /// Starts each suspended subscription again, and reads its resource (or resId) again.
    void resumeSubscriptions (double at);
    /// Forgets the subscription, whatever state it is in.
    void removeSubscription (const SubscriptionInfo& sub);
    ///@}

    /// @name What is kept about resources through a Refresh
    ///@{
    /// The notes on this block's resource, if there are any.
    std::optional<ResourceNotes> findResourceNotes (int blockNumber, const juce::String& resource);
    /**
     * @brief Gives the block's resources that need a resId back the resIds the user typed for them, once its new
     * ResourceList has been recorded. Those of a resource that is gone or no longer needs a resId are forgotten, as
     * are the resIds the user selected. A selected one comes back wanted when its row does (a link, or typed).
     */
    void restoreResIds (FunctionBlockInfo block);
    ///@}
};

/**
 * @brief Every Property Exchange request of ours to one function block, as one record: the ResourceList Get, each
 * resource's (and resId's) Get and Set, and each subscription's start and end. A request is in it if it is a
 * numbered Request (it goes out with a request ID), so a new kind needs nothing here.
 *
 * It hands out request IDs, counts the requests in flight against the block's peSimultaneous, finds the request a
 * reply answers. (DeviceInfo::recordTimeouts gives up those that time out.) It reads trees, and builds a Request only for one it returns or
 * changes. Discovery inquiries and profile switches take no request ID and are not in it.
 */
class PeRequests
{
public:
    /// The block's tree (invalid for none: only the subscriptions), its DeviceInfo's tree and its MUID.
    PeRequests (juce::ValueTree block, juce::ValueTree info, int muid);

    /// A request ID (0 to 127) for a new request: the next one round from the last handed out that no request out
    /// holds. One that timed out and was given up holds none.
    int takeRequestId ();
    /// How many are out and not answered, not counting those that read as no reply: those must not hold up the rest.
    int inFlight (double at);
    /// The request a reply with this request ID answers: one out, or failing that one that timed out (the latest).
    std::optional<Request> find (int requestId);
    /// As find (requestId), but only if that request is of this kind: a reply answers only its own kind of request.
    std::optional<Request> find (int requestId, const juce::Identifier& kind);

private:
    void forEach (const std::function<void (const juce::ValueTree&)>& visit);

    juce::ValueTree block;
    juce::ValueTree info;
    int muid;
};
