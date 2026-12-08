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

#include "deviceInfo.h"

#include <algorithm>
#include <array>

juce::String peStatusText (int status, const juce::String& message)
{
    return "Status " + juce::String (status) + (message.isEmpty () ? "" : ": " + message);
}

bool isValidResId (const juce::String& resId)
{
    return resId.isNotEmpty () && resId.length () <= kMaxResIdLength
           && resId.containsOnly ("abcdefghijklmnopqrstuvwxyz0123456789_");
}

void DeviceInfo::markQueried (double at)
{
    queried   = true;
    awaiting  = true;
    queryTime = at;
}

void DeviceInfo::markReconnected ()
{
    queried  = false;
    awaiting = false;
    // a block may answer differently now (a new MUID, say), so each is asked again once we are
    for (auto& block : functionBlocks ())
    {
        block.ciQueried  = false;
        block.ciAwaiting = false;
        block.hasCiReply = false;
        block.profileQueried  = false;
        block.profileAwaiting = false;
        block.hasProfileReply = false;
        block.peQueried       = false;
        block.peAwaiting      = false;
        block.hasPeReply      = false;
        block.listQueried     = false;
        block.listAwaiting    = false;
        block.hasResourceList = false;
        block.listError       = "";
        block.nextRequestId   = 0;
        block.clearResources ();
        // what it had before is not to be shown as what it has now
        block.clearProfiles ();
    }
    // the device has forgotten our subscriptions, and the replies were to messages from before; what was typed and
    // opened was for the device as it was
    for (int i = getNumChildren () - 1; i >= 0; --i)
        if ((*this)[i].hasType (SubscriptionInfo::type) || (*this)[i].hasType (SubscriptionReplyInfo::type)
            || (*this)[i].hasType (ResourceNotes::type))
            remove (i);
    if (hasEndpointInfo.get () || hasDeviceIdentity.get () || !functionBlocks ().empty ())
        stale = true;
}

void DeviceInfo::forgetWhatWeKnow ()
{
    // the subscriptions, and replies still to send, are ours, not something the device told us
    for (int i = getNumChildren () - 1; i >= 0; --i)
        if ((*this)[i].hasType (FunctionBlockInfo::type))
            remove (i);
    hasEndpointInfo       = false;
    umpVersionMajor       = 0;
    umpVersionMinor       = 0;
    staticFunctionBlocks  = false;
    numFunctionBlocks     = 0;
    midi1Protocol         = false;
    midi2Protocol         = false;
    rxJrTimestamp         = false;
    txJrTimestamp         = false;
    hasDeviceIdentity     = false;
    manufacturerId        = 0;
    deviceFamily          = 0;
    modelNumber           = 0;
    softwareRevision      = 0;
    name                  = "";
    productInstanceId     = "";
}

void DeviceInfo::gotReply ()
{
    awaiting = false;
    stale    = false;
}

int DeviceInfo::countTimedOut (double at)
{
    int count = status (at) == Status::noReply ? 1 : 0;
    for (auto& block : functionBlocks ())
    {
        count += block.ciStatus (at) == CiStatus::noReply ? 1 : 0;
        count += block.profileStatus (at) == FeatureStatus::noReply ? 1 : 0;
        count += block.propertiesStatus (at) == FeatureStatus::noReply ? 1 : 0;
        for (auto& profile : block.profiles ())
            count += profile.switchStatus (at) == SwitchStatus::noReply ? 1 : 0;
        count += block.countResourcesTimedOut (at);
    }
    for (auto& sub : subscriptions ())
        count += sub.status (at) == SwitchStatus::noReply ? 1 : 0;
    return count;
}

void DeviceInfo::recordTimeouts (double at)
{
    for (auto& block : functionBlocks ())
        block.releaseTimedOut (at);
    for (auto& sub : subscriptions ())
        sub.releaseIfTimedOut (at);
    const int count = countTimedOut (at);
    if (count != timedOut.get ())
        timedOut = count;
}

DeviceInfo::Status DeviceInfo::status (double at)
{
    if (awaiting.get ())
        return at - queryTime.get () > kDeviceInfoNoReplySeconds ? Status::noReply : Status::waiting;
    if (stale.get ())
        return Status::stale;
    if (hasEndpointInfo.get () || hasDeviceIdentity.get () || !functionBlocks ().empty ())
        return Status::data;
    return Status::notQueried;
}

CiStatus FunctionBlockInfo::ciStatus (double at)
{
    if (hasCiReply.get ())
        return CiStatus::replied;
    if (!claimsCi ())
        return CiStatus::none;
    if (!ciQueried.get ())
        return CiStatus::notAsked;
    return at - ciQueryTime.get () > kDeviceInfoNoReplySeconds ? CiStatus::noReply : CiStatus::waiting;
}

std::vector<ProfileInfo> FunctionBlockInfo::profiles ()
{
    std::vector<ProfileInfo> list;
    for (const auto& child : *this)
        if (child.hasType (ProfileInfo::type))
            list.emplace_back (child);
    return list;
}

ProfileInfo FunctionBlockInfo::profile (const scope::ProfileId& id, int address)
{
    for (auto& existing : profiles ())
        if (existing.address.get () == address && existing.id () == id)
            return existing;
    ProfileInfo added { id, address };
    append (&added);
    return added;
}

void FunctionBlockInfo::removeProfile (const scope::ProfileId& id, int address)
{
    for (int i = 0; i < getNumChildren (); ++i)
    {
        const auto child = (*this)[i];
        if (!child.hasType (ProfileInfo::type))
            continue;
        ProfileInfo candidate { child };
        if (candidate.address.get () == address && candidate.id () == id)
        {
            remove (i);
            return;
        }
    }
}

void FunctionBlockInfo::removeProfilesAt (int address)
{
    for (int i = getNumChildren () - 1; i >= 0; --i)
    {
        const auto child = (*this)[i];
        if (child.hasType (ProfileInfo::type) && ProfileInfo { child }.address.get () == address)
            remove (i);
    }
}

void FunctionBlockInfo::clearProfiles ()
{
    for (int i = getNumChildren () - 1; i >= 0; --i)
        if ((*this)[i].hasType (ProfileInfo::type))
            remove (i);
}

FeatureStatus FunctionBlockInfo::profileStatus (double at)
{
    switch (ciStatus (at))
    {
        case CiStatus::none: return FeatureStatus::noCi;
        case CiStatus::notAsked:
        case CiStatus::waiting: return FeatureStatus::discoveryWaiting;
        case CiStatus::noReply: return FeatureStatus::discoveryNoReply;
        case CiStatus::replied: break;
    }
    if (!supportsProfiles ())
        return FeatureStatus::notSupported;
    if (hasProfileReply.get () || !profiles ().empty ())
        return FeatureStatus::data;
    if (!profileQueried.get ())
        return FeatureStatus::notAsked;
    return at - profileQueryTime.get () > kDeviceInfoNoReplySeconds ? FeatureStatus::noReply : FeatureStatus::waiting;
}

SwitchStatus ProfileInfo::switchStatus (double at)
{
    if (switchRequest.get () != 0)
    {
        // a request that nothing sends (the block cannot be asked now) must not hold the switch for good
        return at - switchTime.get () > kDeviceInfoNoReplySeconds ? SwitchStatus::noReply : SwitchStatus::pending;
    }
    if (switchAwaiting.get ())
        return at - switchTime.get () > kDeviceInfoNoReplySeconds ? SwitchStatus::noReply : SwitchStatus::waiting;
    if (switchRejection.get ().isNotEmpty ())
        return SwitchStatus::rejected;
    return SwitchStatus::idle;
}

bool ProfileInfo::canRequestSwitch (double at)
{
    const auto status = switchStatus (at);
    return status == SwitchStatus::idle || status == SwitchStatus::noReply || status == SwitchStatus::rejected;
}

bool ProfileInfo::requestSwitch (bool on, double at)
{
    if (!canRequestSwitch (at))
        return false;
    switchRequest   = on ? 1 : 2;
    switchTarget    = on;
    switchTime      = at;
    switchAwaiting  = false;
    switchRejection = "";
    return true;
}

void ResourceInfo::ask (double at, int theRequestId)
{
    const auto range = pageToRead ();
    askedOffset      = range ? range->offset : 0;
    askedLimit       = range ? range->limit : 0;
    readMoreWanted   = false;
    queried          = true;
    awaiting         = true;
    noReply          = false;
    queryTime        = at;
    requestId        = theRequestId;
}

void ResourceInfo::releaseIfTimedOut (double at)
{
    if (awaiting.get () && at - queryTime.get () > kDeviceInfoNoReplySeconds)
    {
        awaiting = false;
        noReply  = true;
        // a later page: what was read before it stays, and says the page did not come
        if (askedForLaterPage ())
            pageError = "No reply";
    }
    // a Set that went out, or one nothing has sent yet: either way it is given up, not sent late
    if ((setAwaiting.get () || setPending.get ()) && at - setTime.get () > kDeviceInfoNoReplySeconds)
    {
        setAwaiting = false;
        setPending  = false;
        setNoReply  = true;
    }
}

void ResourceInfo::readAgain ()
{
    queried        = false;
    readMoreWanted = false;
}

std::optional<PageRange> ResourceInfo::pageToRead ()
{
    if (!canPaginate.get () || readWhole.get ())
        return std::nullopt;
    if (readMoreWanted.get ())
        return PageRange { entriesRead.get (), kPePageSize };
    return PageRange { 0, std::max (kPePageSize, entriesRead.get ()) };
}

bool ResourceInfo::isPartlyRead ()
{
    if (!paged.get () || readWhole.get ())
        return false;
    return totalCount.get () >= 0 ? entriesRead.get () < totalCount.get () : lastPageFull.get ();
}

bool ResourceInfo::canReadMore ()
{
    return isPartlyRead () && queried.get () && !awaiting.get () && !readMoreWanted.get ();
}

bool ResourceInfo::requestReadMore ()
{
    if (!canReadMore ())
        return false;
    readMoreWanted = true;
    queried        = false;
    return true;
}

void ResourceInfo::recordPage (int count, std::optional<int> total)
{
    const bool later = askedForLaterPage ();
    paged            = true;
    entriesRead      = later ? entriesRead.get () + count : count;
    lastPageFull     = count >= askedLimit.get ();
    pageError        = "";
    if (total)
        totalCount = *total;
    else
        // a short page is the end, so it says how many there are
        totalCount = lastPageFull.get () ? -1 : entriesRead.get ();
}

void ResourceInfo::recordWholeList (int count)
{
    paged        = canPaginate.get () && !readWhole.get ();
    entriesRead  = count;
    totalCount   = count;
    lastPageFull = false;
    pageError    = "";
}

void ResourceInfo::forgetPages ()
{
    paged          = false;
    entriesRead    = 0;
    totalCount     = -1;
    lastPageFull   = false;
    readMoreWanted = false;
    pageError      = "";
}

std::optional<PageRange> ResourceInfo::askedPage ()
{
    if (askedLimit.get () <= 0)
        return std::nullopt;
    return PageRange { askedOffset.get (), askedLimit.get () };
}

void ResourceInfo::readWholeFromNowOn ()
{
    readWhole      = true;
    paged          = false;
    readMoreWanted = false;
    pageError      = "";
}

SetStatus ResourceInfo::setStatus (double at)
{
    // a request that nothing sends (the block cannot be asked now) must not hold the resource for good
    if (setPending.get ())
        return at - setTime.get () > kDeviceInfoNoReplySeconds ? SetStatus::noReply : SetStatus::pending;
    if (setAwaiting.get ())
        return at - setTime.get () > kDeviceInfoNoReplySeconds ? SetStatus::noReply : SetStatus::waiting;
    if (setNoReply.get ())
        return SetStatus::noReply;
    if (setRejection.get ().isNotEmpty ())
        return SetStatus::rejected;
    if (setOk.get ())
        return SetStatus::ok;
    return SetStatus::idle;
}

bool ResourceInfo::canRequestSet (double at)
{
    const auto status = setStatus (at);
    return status != SetStatus::pending && status != SetStatus::waiting;
}

bool ResourceInfo::requestSet (const juce::String& body, bool partial, const juce::String& encoding, double at)
{
    if (!canRequestSet (at))
        return false;
    setPending   = true;
    setBody      = body;
    setPartial   = partial;
    setEncoding  = encoding;
    setTime      = at;
    setAwaiting  = false;
    setNoReply   = false;
    setOk        = false;
    setRejection = "";
    return true;
}

void ResourceInfo::setSent (double at, int requestId)
{
    setPending   = false;
    setAwaiting  = true;
    setTime      = at;
    setRequestId = requestId;
}

void ResourceInfo::setAnswered (int status, const juce::String& message)
{
    setAwaiting = false;
    if (status == 200)
    {
        setOk = true;
        return;
    }
    setRejection = peStatusText (status, message);
}

void ResourceInfo::setFailed (const juce::String& why)
{
    setPending   = false;
    setAwaiting  = false;
    setRejection = why;
}

ResourceStatus ResourceInfo::state (double at)
{
    if (hasReply.get ())
        return status.get () == 200 ? ResourceStatus::data : ResourceStatus::error;
    if (noReply.get ())
        return ResourceStatus::noReply;
    if (awaiting.get ())
        return at - queryTime.get () > kDeviceInfoNoReplySeconds ? ResourceStatus::noReply : ResourceStatus::waiting;
    return ResourceStatus::notAsked;
}

std::vector<ResourceInfo> FunctionBlockInfo::resourcesWhere (const std::function<bool (const juce::ValueTree&)>& keep)
{
    // the trees first, so the vector is the right size before any ResourceInfo goes in: growing it would copy them
    std::vector<juce::ValueTree> trees;
    for (const auto& listed : *this)
    {
        if (!listed.hasType (ResourceInfo::type))
            continue;
        if (keep (listed))
            trees.push_back (listed);
        for (const auto& child : listed)
            if (child.hasType (ResourceInfo::type) && keep (child))
                trees.push_back (child);
    }
    std::vector<ResourceInfo> list;
    list.reserve (trees.size ());
    for (const auto& tree : trees)
        list.emplace_back (tree);
    return list;
}

std::vector<ResourceInfo> FunctionBlockInfo::resources ()
{
    return resourcesWhere ([] (const juce::ValueTree&) { return true; });
}

std::vector<ResourceInfo> FunctionBlockInfo::resourcesToRead ()
{
    return resourcesWhere ([] (const juce::ValueTree& t) { return ResourceInfo::wantsRead (t); });
}

std::vector<ResourceInfo> FunctionBlockInfo::resourcesToSet ()
{
    return resourcesWhere ([] (const juce::ValueTree& t) { return ResourceInfo::hasSetToSend (t); });
}

std::vector<ResourceInfo> FunctionBlockInfo::resourcesWithRequestsOut ()
{
    return resourcesWhere ([] (const juce::ValueTree& t) { return ResourceInfo::hasRequestOut (t); });
}

int FunctionBlockInfo::countResourcesTimedOut (double at)
{
    int count = 0;
    for (auto& resource : resourcesWhere ([] (const juce::ValueTree& t) { return ResourceInfo::mayReadNoReply (t); }))
    {
        count += resource.state (at) == ResourceStatus::noReply ? 1 : 0;
        count += resource.setStatus (at) == SetStatus::noReply ? 1 : 0;
    }
    return count;
}

std::vector<ResourceInfo> FunctionBlockInfo::listedResources ()
{
    std::vector<ResourceInfo> list;
    for (const auto& child : *this)
        if (child.hasType (ResourceInfo::type))
            list.emplace_back (child);
    return list;
}

std::optional<ResourceInfo> FunctionBlockInfo::findResource (const juce::String& name, const juce::String& resId)
{
    for (const auto& child : *this)
    {
        if (!child.hasType (ResourceInfo::type) || ResourceInfo { child }.resource.get () != name)
            continue;
        ResourceInfo found { child };
        if (resId.isEmpty ())
            return found;
        return found.findResId (resId);
    }
    return std::nullopt;
}

ResourceInfo FunctionBlockInfo::resource (const juce::String& name)
{
    if (auto existing = findResource (name))
        return *existing;
    ResourceInfo added { name };
    append (&added);
    return added;
}

void FunctionBlockInfo::keepResources (const juce::StringArray& keep)
{
    for (int i = getNumChildren () - 1; i >= 0; --i)
    {
        const auto child = (*this)[i];
        if (child.hasType (ResourceInfo::type) && !keep.contains (ResourceInfo { child }.resource.get ()))
            remove (i);
    }
}

void FunctionBlockInfo::clearResources ()
{
    for (int i = getNumChildren () - 1; i >= 0; --i)
        if ((*this)[i].hasType (ResourceInfo::type))
            remove (i);
}

std::vector<SubscriptionInfo> FunctionBlockInfo::subscriptions ()
{
    std::vector<SubscriptionInfo> list;
    const auto infoTree = static_cast<juce::ValueTree> (*this).getParent ();
    if (!infoTree.hasType (DeviceInfo::type))
        return list;
    for (const auto& child : infoTree)
        if (child.hasType (SubscriptionInfo::type) && SubscriptionInfo { child }.muid.get () == ciMuid.get ())
            list.emplace_back (child);
    return list;
}

int FunctionBlockInfo::requestsInFlight (double at)
{
    int count = listAwaiting.get () && at - listQueryTime.get () <= kDeviceInfoNoReplySeconds ? 1 : 0;
    for (auto& r : resourcesWithRequestsOut ())
    {
        // a Get of one that has data (a later page, a read again) is out as much as a first one
        if (r.awaiting.get () && at - r.queryTime.get () <= kDeviceInfoNoReplySeconds)
            ++count;
        if (r.setStatus (at) == SetStatus::waiting)
            ++count;
    }
    for (auto& sub : subscriptions ())
        if (sub.status (at) == SwitchStatus::waiting)
            ++count;
    return count;
}

int FunctionBlockInfo::takeRequestId ()
{
    constexpr int count = 128;
    std::array<bool, count> held {};
    if (listAwaiting.get () && listRequestId.get () >= 0)
        held[static_cast<size_t> (listRequestId.get () & 0x7F)] = true;
    for (auto& r : resourcesWithRequestsOut ())
    {
        if (r.awaiting.get () && r.requestId.get () >= 0)
            held[static_cast<size_t> (r.requestId.get () & 0x7F)] = true;
        if (r.setAwaiting.get () && r.setRequestId.get () >= 0)
            held[static_cast<size_t> (r.setRequestId.get () & 0x7F)] = true;
    }
    for (auto& sub : subscriptions ())
        if (sub.awaiting.get () && sub.requestId.get () >= 0)
            held[static_cast<size_t> (sub.requestId.get () & 0x7F)] = true;

    const int start = nextRequestId.get () & 0x7F;
    for (int i = 0; i < count; ++i)
    {
        const int id = (start + i) % count;
        if (!held[static_cast<size_t> (id)])
        {
            nextRequestId = (id + 1) % count;
            return id;
        }
    }
    // more requests out than there are IDs: no device takes that many at once
    jassertfalse;
    nextRequestId = (start + 1) % count;
    return start;
}

void FunctionBlockInfo::releaseTimedOut (double at)
{
    // the list's status reads from listQueryTime, so it goes on saying "no reply" once the wait is over
    if (listAwaiting.get () && at - listQueryTime.get () > kDeviceInfoNoReplySeconds)
        listAwaiting = false;
    for (auto& r : resourcesWhere ([] (const juce::ValueTree& t) { return ResourceInfo::canTimeOut (t); }))
        r.releaseIfTimedOut (at);
}

FeatureStatus FunctionBlockInfo::propertiesStatus (double at)
{
    switch (ciStatus (at))
    {
        case CiStatus::none: return FeatureStatus::noCi;
        case CiStatus::notAsked:
        case CiStatus::waiting: return FeatureStatus::discoveryWaiting;
        case CiStatus::noReply: return FeatureStatus::discoveryNoReply;
        case CiStatus::replied: break;
    }
    if (!supportsPropertyExchange ())
        return FeatureStatus::notSupported;
    // what it told us, even an error, is the answer
    if (hasResourceList.get () || listError.get ().isNotEmpty ())
        return FeatureStatus::data;
    if (hasPeReply.get ())
    {
        if (!listQueried.get ())
            return FeatureStatus::notAsked;
        return at - listQueryTime.get () > kDeviceInfoNoReplySeconds ? FeatureStatus::noReply : FeatureStatus::waiting;
    }
    if (!peQueried.get ())
        return FeatureStatus::notAsked;
    return at - peQueryTime.get () > kDeviceInfoNoReplySeconds ? FeatureStatus::noReply : FeatureStatus::waiting;
}

std::optional<FunctionBlockInfo> DeviceInfo::findFunctionBlock (int number)
{
    for (const auto& child : *this)
        if (child.hasType (FunctionBlockInfo::type)
            && static_cast<int> (child.getProperty (FunctionBlockInfo::numberId)) == number)
            return FunctionBlockInfo { child };
    return std::nullopt;
}

FunctionBlockInfo DeviceInfo::functionBlock (int number)
{
    if (auto existing = findFunctionBlock (number))
        return *existing;
    FunctionBlockInfo added { number };
    append (&added);
    return added;
}

std::optional<FunctionBlockInfo> DeviceInfo::functionBlockForGroup (int group)
{
    for (auto& block : functionBlocks ())
        if (block.hasInfo.get () && group >= block.firstGroup.get ()
            && group < block.firstGroup.get () + block.numGroups.get ())
            return block;
    return std::nullopt;
}

std::vector<FunctionBlockInfo> DeviceInfo::functionBlocks ()
{
    std::vector<FunctionBlockInfo> blocks;
    for (const auto& child : *this)
        if (child.hasType (FunctionBlockInfo::type))
            blocks.emplace_back (child);
    return blocks;
}

namespace
{
/// The block a resource (or a resId of one) is in, if it is in one.
juce::ValueTree blockTreeOf (const juce::ValueTree& resourceTree)
{
    auto parent = resourceTree.getParent ();
    if (parent.hasType (ResourceInfo::type))
        parent = parent.getParent ();
    return parent.hasType (FunctionBlockInfo::type) ? parent : juce::ValueTree {};
}

/// The DeviceInfo a resource's block is in, if it is in one.
std::optional<DeviceInfo> deviceInfoOf (const juce::ValueTree& resourceTree)
{
    const auto blockTree = blockTreeOf (resourceTree);
    const auto infoTree  = blockTree.getParent ();
    if (!blockTree.isValid () || !infoTree.hasType (DeviceInfo::type))
        return std::nullopt;
    return DeviceInfo { cello::Object { DeviceInfo::type.toString (), infoTree } };
}
} // namespace

std::optional<FunctionBlockInfo> ResourceInfo::block ()
{
    const auto tree = blockTreeOf (*this);
    if (!tree.isValid ())
        return std::nullopt;
    return FunctionBlockInfo { tree };
}

std::vector<ResourceInfo> ResourceInfo::resIds ()
{
    std::vector<ResourceInfo> list;
    for (const auto& child : *this)
        if (child.hasType (ResourceInfo::type))
            list.emplace_back (child);
    return list;
}

std::optional<ResourceInfo> ResourceInfo::findResId (const juce::String& id)
{
    for (auto& child : resIds ())
        if (child.resId.get () == id)
            return child;
    return std::nullopt;
}

std::optional<ResourceInfo> ResourceInfo::addLinkedResId (const juce::String& id, const juce::String& linkTitle)
{
    auto child = addResId (id);
    if (!child || child->linked.get ())
        return child;
    // the linked ones come first, in the order found: it goes after the last of them
    int linkedCount = 0;
    int index       = -1;
    auto tree       = static_cast<juce::ValueTree> (*this);
    for (int i = 0; i < tree.getNumChildren (); ++i)
    {
        if (tree.getChild (i) == static_cast<juce::ValueTree> (*child))
            index = i;
        else if (ResourceInfo { tree.getChild (i) }.linked.get ())
            ++linkedCount;
    }
    if (index != linkedCount)
        tree.moveChild (index, linkedCount, nullptr);
    child->linked = true;
    if (child->title.get ().isEmpty ())
        child->title = linkTitle;
    return child;
}

std::optional<ResourceInfo> ResourceInfo::addTypedResId (const juce::String& id)
{
    // one that is there already is that one; it is only remembered as typed if nothing else would keep it
    auto existing = findResId (id);
    if (existing && (existing->linked.get () || existing->typed.get ()))
        return existing;
    auto child = existing ? existing : addResId (id);
    if (!child)
        return child;
    child->typed = true;
    if (auto kept = notes (true))
    {
        auto typedIds = kept->typedResIds.get ();
        typedIds.addIfNotAlreadyThere (id);
        kept->typedResIds = typedIds;
    }
    return child;
}

std::optional<ResourceInfo> ResourceInfo::addResId (const juce::String& id)
{
    if (id.isEmpty () || id.length () > kMaxResIdLength || resId.get ().isNotEmpty ())
        return std::nullopt;
    if (auto existing = findResId (id))
        return existing;
    ResourceInfo added { resource.get () };
    added.copyEntry (*this);
    added.resId = id;
    append (&added);
    return added;
}

void ResourceInfo::removeResIds ()
{
    for (int i = getNumChildren () - 1; i >= 0; --i)
        if ((*this)[i].hasType (ResourceInfo::type))
            remove (i);
}

void ResourceInfo::copyEntry (ResourceInfo& from)
{
    canGet       = from.canGet.get ();
    canSet       = from.canSet.get ();
    canSubscribe = from.canSubscribe.get ();
    requireResId = from.requireResId.get ();
    canPaginate  = from.canPaginate.get ();
    fcOnGet      = from.fcOnGet.get ();
    fcOnSet      = from.fcOnSet.get ();
    mediaTypes   = from.mediaTypes.get ();
    encodings    = from.encodings.get ();
    schema       = from.schema.get ();
    columns      = from.columns.get ();
}

namespace
{
/// A flag of a resource, read from its tree. Its constructor stores every member's starting value, so each is there.
bool flag (const juce::ValueTree& tree, const juce::Identifier& id)
{
    return static_cast<bool> (tree.getProperty (id));
}
} // namespace

bool ResourceInfo::wantsRead (const juce::ValueTree& tree)
{
    // the list is itself a resource some devices list; it is read by itself, before everything else
    const auto theResId = tree.getProperty (resIdId).toString ();
    if (flag (tree, queriedId) || !flag (tree, canGetId) || (flag (tree, requireResIdId) && theResId.isEmpty ())
        || tree.getProperty (resourceId).toString () == "ResourceList")
        return false;
    return theResId.isEmpty () || flag (tree, wantedId);
}

bool ResourceInfo::hasRequestOut (const juce::ValueTree& tree)
{
    return flag (tree, awaitingId) || flag (tree, setAwaitingId);
}

bool ResourceInfo::hasSetToSend (const juce::ValueTree& tree)
{
    return flag (tree, setPendingId);
}

bool ResourceInfo::canTimeOut (const juce::ValueTree& tree)
{
    return hasRequestOut (tree) || hasSetToSend (tree);
}

bool ResourceInfo::mayReadNoReply (const juce::ValueTree& tree)
{
    return canTimeOut (tree) || flag (tree, noReplyId) || flag (tree, setNoReplyId);
}

std::optional<ResourceNotes> ResourceInfo::notes (bool add)
{
    auto info       = deviceInfoOf (*this);
    auto blockInfo  = block ();
    if (!info || !blockInfo || resId.get ().isNotEmpty ())
        return std::nullopt;
    if (auto existing = info->findResourceNotes (blockInfo->number.get (), resource.get ()))
        return existing;
    if (!add)
        return std::nullopt;
    ResourceNotes added { blockInfo->number.get (), resource.get () };
    info->append (&added);
    return added;
}

bool ResourceInfo::isExpanded ()
{
    auto kept = notes (false);
    return kept && kept->expanded.get ();
}

void ResourceInfo::setExpanded (bool expanded)
{
    if (expanded == isExpanded ())
        return;
    if (auto kept = notes (true))
        kept->expanded = expanded;
}

SwitchStatus SubscriptionInfo::status (double at)
{
    // a request that nothing sends (the block cannot be asked now) must not hold the switch for good
    if (asked.get () != 0)
        return at - time.get () > kDeviceInfoNoReplySeconds ? SwitchStatus::noReply : SwitchStatus::pending;
    if (awaiting.get ())
        return at - time.get () > kDeviceInfoNoReplySeconds ? SwitchStatus::noReply : SwitchStatus::waiting;
    if (noReply.get ())
        return SwitchStatus::noReply;
    if (rejection.get ().isNotEmpty ())
        return SwitchStatus::rejected;
    return SwitchStatus::idle;
}

bool SubscriptionInfo::canRequest (double at)
{
    const auto now = status (at);
    return now != SwitchStatus::pending && now != SwitchStatus::waiting;
}

void SubscriptionInfo::request (bool on, double at)
{
    asked         = on ? 1 : 2;
    starting      = on;
    time          = at;
    awaiting      = false;
    noReply       = false;
    rejection     = "";
    endedByDevice = false;
    suspended     = false;
    lost          = false;
    dropWhenEnded = false;
}

void SubscriptionInfo::sent (double at, int theRequestId)
{
    asked     = 0;
    awaiting  = true;
    time      = at;
    requestId = theRequestId;
}

void SubscriptionInfo::answered (int status, const juce::String& message, const juce::String& theSubscribeId)
{
    awaiting = false;
    // a reply that comes after we stopped waiting is still the device's answer
    noReply = false;
    if (status != 200)
    {
        rejection = peStatusText (status, message);
        return;
    }
    if (!starting.get ())
    {
        active = false;
        return;
    }
    // without the name the device gives it, the subscription could never be ended, nor its updates known
    if (theSubscribeId.isEmpty ())
    {
        rejection = "The device gave no subscribeId";
        return;
    }
    active      = true;
    subscribeId = theSubscribeId;
}

void SubscriptionInfo::failed (const juce::String& why)
{
    asked     = 0;
    awaiting  = false;
    rejection = why;
}

void SubscriptionInfo::endByDevice ()
{
    active        = false;
    endedByDevice = true;
    // the device has the last word: a request of ours, sent or not, and how the last one went no longer matter
    asked     = 0;
    awaiting  = false;
    noReply   = false;
    rejection = "";
}

void SubscriptionInfo::suspend ()
{
    active    = false;
    suspended = true;
    asked     = 0;
    awaiting  = false;
}

void SubscriptionInfo::lose (int newMuid)
{
    // a new MUID is a device that started again and knows nothing of it: there is nothing to end
    const bool wasOn = active.get () || awaiting.get () || asked.get () != 0 || suspended.get ();
    muid          = newMuid;
    active        = false;
    asked         = 0;
    awaiting      = false;
    suspended     = false;
    dropWhenEnded = false;
    subscribeId   = "";
    lost          = wasOn;
}

void SubscriptionInfo::endAndForget (double at)
{
    asked         = 2;
    starting      = false;
    time          = at;
    dropWhenEnded = true;
}

void SubscriptionInfo::releaseIfTimedOut (double at)
{
    // one that went out, or one nothing has sent yet: either way it is given up, not sent late
    if ((awaiting.get () || asked.get () != 0) && at - time.get () > kDeviceInfoNoReplySeconds)
    {
        awaiting = false;
        asked    = 0;
        noReply  = true;
    }
}

std::optional<SubscriptionInfo> ResourceInfo::subscription ()
{
    auto info      = deviceInfoOf (*this);
    auto blockInfo = block ();
    if (!info || !blockInfo)
        return std::nullopt;
    return info->findSubscription (blockInfo->ciMuid.get (), resource.get (), resId.get ());
}

bool ResourceInfo::isSubscribed ()
{
    const auto sub = subscription ();
    return sub && sub->active.get ();
}

bool ResourceInfo::requestSubscribe (bool on, double at)
{
    auto info      = deviceInfoOf (*this);
    auto blockInfo = block ();
    // the resource itself is not something the device can be asked about; its resIds are
    if (!info || !blockInfo || needsResId ())
        return false;
    const int muid = blockInfo->ciMuid.get ();
    auto existing  = info->findSubscription (muid, resource.get (), resId.get ());
    const bool active = existing && existing->active.get ();
    if (on == active || (existing && !existing->canRequest (at)))
        return false;

    auto sub        = existing ? *existing : info->subscription (muid, resource.get (), resId.get ());
    sub.blockNumber = blockInfo->number.get ();
    sub.request (on, at);
    return true;
}

std::vector<SubscriptionInfo> DeviceInfo::subscriptions ()
{
    std::vector<SubscriptionInfo> list;
    for (const auto& child : *this)
        if (child.hasType (SubscriptionInfo::type))
            list.emplace_back (child);
    return list;
}

std::optional<SubscriptionInfo> DeviceInfo::findSubscription (int muid, const juce::String& resource,
                                                             const juce::String& resId)
{
    for (auto& sub : subscriptions ())
        if (sub.muid.get () == muid && sub.resource.get () == resource && sub.resId.get () == resId)
            return sub;
    return std::nullopt;
}

std::optional<SubscriptionInfo> DeviceInfo::findSubscriptionById (int muid, const juce::String& subscribeId)
{
    if (subscribeId.isEmpty ())
        return std::nullopt;
    for (auto& sub : subscriptions ())
        if (sub.active.get () && sub.muid.get () == muid && sub.subscribeId.get () == subscribeId)
            return sub;
    return std::nullopt;
}

SubscriptionInfo DeviceInfo::subscription (int muid, const juce::String& resource, const juce::String& resId)
{
    if (auto existing = findSubscription (muid, resource, resId))
        return *existing;
    SubscriptionInfo added { muid, resource, resId };
    append (&added);
    return added;
}

void DeviceInfo::matchSubscriptions (FunctionBlockInfo block, double at)
{
    for (auto& sub : subscriptions ())
    {
        if (sub.blockNumber.get () != block.number.get ())
            continue;
        auto resource = block.findResource (sub.resource.get ());
        // a resId is only asked about while its resource needs one; its row stays while the subscription does
        const bool hasResId = sub.resId.get ().isNotEmpty ();
        const bool resIdOk  = !hasResId || (resource && resource->requireResId.get ());
        // one that stays (kept, lost, or waiting for its answer) keeps its row, to show where it stands
        const auto keepRow = [&]
        {
            if (hasResId && resIdOk)
                resource->addResId (sub.resId.get ());
        };
        if (sub.muid.get () != block.ciMuid.get ())
        {
            sub.lose (block.ciMuid.get ());
            keepRow ();
            continue;
        }
        // one waiting for the device's answer is left until it comes: the device may have taken it
        if (sub.awaiting.get () || (resource && resource->canSubscribe.get () && resIdOk))
        {
            keepRow ();
            continue;
        }
        if (!sub.active.get ())
        {
            removeSubscription (sub);
            continue;
        }
        sub.endAndForget (at);
    }
}

void DeviceInfo::resumeSubscriptions (double at)
{
    for (auto& sub : subscriptions ())
    {
        if (!sub.suspended.get ())
            continue;
        sub.request (true, at);
        // what changed while recording was paused went unheard
        for (auto& block : functionBlocks ())
            if (block.number.get () == sub.blockNumber.get () && block.ciMuid.get () == sub.muid.get ())
                if (auto resource = block.findResource (sub.resource.get (), sub.resId.get ()))
                    resource->readAgain ();
    }
}

std::optional<ResourceNotes> DeviceInfo::findResourceNotes (int blockNumber, const juce::String& resource)
{
    for (const auto& child : *this)
    {
        if (!child.hasType (ResourceNotes::type))
            continue;
        ResourceNotes kept { child };
        if (kept.blockNumber.get () == blockNumber && kept.resource.get () == resource)
            return kept;
    }
    return std::nullopt;
}

void DeviceInfo::restoreResIds (FunctionBlockInfo block)
{
    for (const auto& child : *this)
    {
        if (!child.hasType (ResourceNotes::type))
            continue;
        ResourceNotes kept { child };
        if (kept.blockNumber.get () != block.number.get ())
            continue;
        auto resource = block.findResource (kept.resource.get ());
        if (!resource || !resource->requireResId.get ())
        {
            kept.typedResIds = juce::StringArray {};
            continue;
        }
        // after the rest, in the order typed, even one already back for its subscription
        auto tree = static_cast<juce::ValueTree> (*resource);
        for (const auto& id : kept.typedResIds.get ())
        {
            auto row = resource->addResId (id);
            if (!row)
                continue;
            row->typed = true;
            if (!row->linked.get ())
                tree.moveChild (tree.indexOf (*row), tree.getNumChildren () - 1, nullptr);
        }
    }
}

void DeviceInfo::removeSubscription (const SubscriptionInfo& sub)
{
    const auto tree = static_cast<juce::ValueTree> (sub);
    for (int i = getNumChildren () - 1; i >= 0; --i)
        if ((*this)[i] == tree)
            remove (i);
}

void DeviceInfo::queueSubscriptionReply (const SubscriptionReply& reply)
{
    SubscriptionReplyInfo added { reply };
    append (&added);
}

std::vector<SubscriptionReply> DeviceInfo::takeSubscriptionReplies ()
{
    std::vector<SubscriptionReply> replies;
    for (int i = 0; i < getNumChildren ();)
    {
        const auto child = (*this)[i];
        if (!child.hasType (SubscriptionReplyInfo::type))
        {
            ++i;
            continue;
        }
        replies.push_back (SubscriptionReplyInfo { child }.reply ());
        remove (i);
    }
    return replies;
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "model/treeChangeWatcher.h"
#include "test/test_DeviceInfo.inl"
#endif
