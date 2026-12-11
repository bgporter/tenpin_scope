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

#include "midi/ci/peMessage.h"
#include "requestStatus.h"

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
        block.forgetCi ();
    // the device has forgotten our subscriptions; what was typed and opened was for the device as it was
    for (int i = getNumChildren () - 1; i >= 0; --i)
        if ((*this)[i].hasType (SubscriptionInfo::type) || (*this)[i].hasType (ResourceNotes::type))
            remove (i);
    if (hasEndpointInfo.get () || hasDeviceIdentity.get () || !functionBlocks ().empty ())
        stale = true;
}

void FunctionBlockInfo::recordDiscovery (int muid, int format, int categories, int maxSysex)
{
    hasCiReply   = true;
    leftCi       = false;
    ciMuid       = muid;
    ciFormat     = format;
    ciCategories = categories;
    ciMaxSysex   = maxSysex;
    // whoever asked, the block has answered: ours has nothing more to wait for
    discoveryRequest ().answered ();
}

void FunctionBlockInfo::forgetCi ()
{
    discoveryRequest ().reset ();
    profileRequest ().reset ();
    capabilitiesRequest ().reset ();
    listRequest ().reset ();
    hasCiReply      = false;
    leftCi          = false;
    hasProfileReply = false;
    hasPeReply      = false;
    hasResourceList = false;
    listError       = "";
    nextRequestId   = 0;
    clearResources ();
    // what it had before is not to be shown as what it has now
    clearProfiles ();
}

bool DeviceInfo::leaveCi (int muid)
{
    bool left = false;
    for (auto& block : functionBlocks ())
    {
        if (!block.hasCiReply.get () || block.ciMuid.get () != muid)
            continue;
        block.forgetCi ();
        // kept, so its subscriptions are still known by it, and it reads as gone
        block.ciMuid = muid;
        block.leftCi = true;
        left         = true;
    }
    // the device has forgotten them: nothing is sent to end them
    for (auto& sub : subscriptions ())
        if (sub.muid.get () == muid)
            sub.lose (muid);
    return left;
}

bool DeviceInfo::deviceDiscovered (int group, int muid, int format, int categories, int maxSysex)
{
    if (!queried.get ())
        return false;
    auto block = functionBlockForGroup (group);
    if (!block || block->firstGroup.get () != group || !block->claimsCi () || !block->active.get ())
        return false;
    if (block->hasCiReply.get () && block->ciMuid.get () == muid)
        return false;
    // a device that started again without saying so has forgotten what we held under its old MUID
    if (block->hasCiReply.get () || block->leftCi.get ())
        for (auto& sub : subscriptions ())
            if (sub.muid.get () == block->ciMuid.get ())
                sub.lose (sub.muid.get ());
    block->forgetCi ();
    block->recordDiscovery (muid, format, categories, maxSysex);
    gotReply ();
    return true;
}

void DeviceInfo::forgetCiTransactions ()
{
    for (auto& block : functionBlocks ())
        block.forgetCi ();
    for (auto& sub : subscriptions ())
        sub.lose (sub.muid.get ());
}

void DeviceInfo::forgetWhatWeKnow ()
{
    // the subscriptions are ours, not something the device told us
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

namespace
{
/// Every Request in the tree, at any depth.
void forEachRequest (const juce::ValueTree& tree, const std::function<void (const juce::ValueTree&)>& visit)
{
    for (const auto& child : tree)
    {
        if (child.hasType (Request::type))
            visit (child);
        else
            forEachRequest (child, visit);
    }
}
} // namespace

int DeviceInfo::specProblemCount (double at)
{
    int count = 0;
    for (auto& block : functionBlocks ())
    {
        // the tab shows a block only once it knows about it
        if (!block.hasInfo.get ())
            continue;
        count += block.listSpecProblems ().size ();
        if (!block.showsResources (at))
            continue;
        for (auto& resource : block.listedResources ())
        {
            count += resource.allSpecProblems ().size ();
            // a resId's line is shown only while its resource is open
            if (resource.needsResId () && resource.isExpanded ())
                for (auto& child : resource.resIds ())
                    count += child.allSpecProblems ().size ();
        }
    }
    return count;
}

int DeviceInfo::countTimedOut (double at)
{
    int count = status (at) == Status::noReply ? 1 : 0;
    forEachRequest (*this, [&] (const juce::ValueTree& r) { count += Request::readsTimedOut (r, at) ? 1 : 0; });
    return count;
}

void DeviceInfo::recordTimeouts (double at)
{
    // picked from the trees first: releasing changes them
    std::vector<juce::ValueTree> due;
    forEachRequest (*this,
                    [&] (const juce::ValueTree& r)
                    {
                        if (Request::canTimeOut (r) && Request::readsTimedOut (r, at))
                            due.push_back (r);
                    });
    for (const auto& r : due)
        Request { r }.releaseIfTimedOut (at);
    const int count = countTimedOut (at);
    if (count != timedOut.get ())
        timedOut = count;
}

PeRequests DeviceInfo::peRequests (int muid)
{
    for (auto& block : functionBlocks ())
        if (block.hasCiReply.get () && block.ciMuid.get () == muid)
            return block.peRequests ();
    return { {}, *this, muid };
}

DeviceInfo::Status DeviceInfo::status (double at)
{
    if (awaiting.get ())
        return Request::hasTimedOut (queryTime.get (), at) ? Status::noReply : Status::waiting;
    if (stale.get ())
        return Status::stale;
    if (hasEndpointInfo.get () || hasDeviceIdentity.get () || !functionBlocks ().empty ())
        return Status::data;
    return Status::notQueried;
}

namespace
{
/// Where a feature stands from our request for it, once the block has said it has the feature.
FeatureStatus featureStatusOf (Request request, double at)
{
    switch (request.status (at))
    {
        case RequestStatus::none: return FeatureStatus::notAsked;
        case RequestStatus::pending:
        case RequestStatus::waiting: return FeatureStatus::waiting;
        case RequestStatus::noReply:
        case RequestStatus::failed: return FeatureStatus::noReply;
        case RequestStatus::notSent: return FeatureStatus::notSent;
        case RequestStatus::answered: break;
    }
    return FeatureStatus::data;
}
} // namespace

CiStatus FunctionBlockInfo::ciStatus (double at)
{
    if (hasCiReply.get ())
        return CiStatus::replied;
    if (leftCi.get ())
        return CiStatus::left;
    if (!claimsCi ())
        return CiStatus::none;
    switch (discoveryRequest ().status (at))
    {
        case RequestStatus::none: return CiStatus::notAsked;
        case RequestStatus::pending:
        case RequestStatus::waiting: return CiStatus::waiting;
        case RequestStatus::notSent: return CiStatus::notSent;
        case RequestStatus::noReply:
        case RequestStatus::failed:
        case RequestStatus::answered: break;
    }
    return CiStatus::noReply;
}

PeRequests FunctionBlockInfo::peRequests ()
{
    return { *this, static_cast<juce::ValueTree> (*this).getParent (), ciMuid.get () };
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
        case CiStatus::notSent: return FeatureStatus::discoveryNotSent;
        case CiStatus::left: return FeatureStatus::discoveryLeft;
        case CiStatus::replied: break;
    }
    if (!supportsProfiles ())
        return FeatureStatus::notSupported;
    if (hasProfileReply.get () || !profiles ().empty ())
        return FeatureStatus::data;
    return featureStatusOf (profileRequest (), at);
}

namespace
{
/// Where a request to turn something on or off stands; an answer leaves nothing to say.
SwitchStatus switchStatusOf (Request request, double at)
{
    switch (request.status (at))
    {
        case RequestStatus::pending: return SwitchStatus::pending;
        case RequestStatus::waiting: return SwitchStatus::waiting;
        case RequestStatus::noReply: return SwitchStatus::noReply;
        case RequestStatus::notSent: return SwitchStatus::notSent;
        case RequestStatus::failed: return SwitchStatus::rejected;
        case RequestStatus::none:
        case RequestStatus::answered: break;
    }
    return SwitchStatus::idle;
}
} // namespace

SwitchStatus ProfileInfo::switchStatus (double at)
{
    return switchStatusOf (switchRequest (), at);
}

void ProfileInfo::keepSwitch (const Request& request)
{
    auto tree = static_cast<juce::ValueTree> (*this);
    tree.removeChild (switchRequest (), nullptr);
    tree.appendChild (static_cast<juce::ValueTree> (request), nullptr);
}

bool ProfileInfo::canRequestSwitch (double at)
{
    const auto status = switchStatus (at);
    return status == SwitchStatus::idle || status == SwitchStatus::noReply || status == SwitchStatus::notSent
           || status == SwitchStatus::rejected;
}

bool ProfileInfo::requestSwitch (bool on, double at)
{
    if (!canRequestSwitch (at))
        return false;
    switchRequest ().ask (at, on);
    return true;
}

void ResourceInfo::ask (double at, int theRequestId)
{
    const auto range = pageToRead ();
    askedOffset      = range ? range->offset : 0;
    askedLimit       = range ? range->limit : 0;
    readMoreWanted   = false;
    getRequest ().sent (at, theRequestId);
}

void ResourceInfo::readAgain ()
{
    getRequest ().queue ();
    readMoreWanted = false;
}

juce::String ResourceInfo::readMoreError (double at)
{
    if (pageError.get ().isNotEmpty ())
        return pageError.get ();
    // a later page that did not come: what was read before it stays
    if (askedForLaterPage ())
    {
        const auto get = getRequest ().status (at);
        if (get == RequestStatus::noReply)
            return "No reply";
        if (get == RequestStatus::notSent)
            return "Not sent";
    }
    return {};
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
    auto get = getRequest ();
    // one whose Get could not be sent can be asked again: a Get is not given up on until it is asked
    return isPartlyRead () && !Request::isNotAsked (get) && !get.isOpen () && !readMoreWanted.get ();
}

bool ResourceInfo::requestReadMore ()
{
    if (!canReadMore ())
        return false;
    getRequest ().queue ();
    readMoreWanted = true;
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
    // a request that nothing sends (the block cannot be asked now) reads as not sent: it must not hold the resource
    switch (setRequest ().status (at))
    {
        case RequestStatus::none: return SetStatus::idle;
        case RequestStatus::pending: return SetStatus::pending;
        case RequestStatus::waiting: return SetStatus::waiting;
        case RequestStatus::noReply: return SetStatus::noReply;
        case RequestStatus::notSent: return SetStatus::notSent;
        case RequestStatus::answered: return SetStatus::ok;
        case RequestStatus::failed: break;
    }
    return SetStatus::rejected;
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
    setBody     = body;
    setPartial  = partial;
    setEncoding = encoding;
    setRequest ().ask (at);
    return true;
}

void ResourceInfo::setSent (double at, int requestId)
{
    setRequest ().sent (at, requestId);
}

void ResourceInfo::setAnswered (int status, const juce::String& message)
{
    if (status == 200)
        setRequest ().answered ();
    else
        setRequest ().failed (peStatusText (status, message));
}

void ResourceInfo::setFailed (const juce::String& why)
{
    setRequest ().failed (why);
}

void ResourceInfo::setDone ()
{
    auto set = setRequest ();
    if (set.wasAnswered ())
        set.reset ();
}

ResourceStatus ResourceInfo::state (double at)
{
    if (hasReply.get ())
        return status.get () == 200 ? ResourceStatus::data : ResourceStatus::error;
    switch (getRequest ().status (at))
    {
        case RequestStatus::waiting: return ResourceStatus::waiting;
        case RequestStatus::noReply: return ResourceStatus::noReply;
        case RequestStatus::notSent: return ResourceStatus::notSent;
        case RequestStatus::none:
        case RequestStatus::pending:
        case RequestStatus::answered:
        case RequestStatus::failed: break;
    }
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

PeRequests::PeRequests (juce::ValueTree theBlock, juce::ValueTree theInfo, int theMuid)
: block { std::move (theBlock) }
, info { std::move (theInfo) }
, muid { theMuid }
{
}

void PeRequests::forEach (const std::function<void (const juce::ValueTree&)>& visit)
{
    const auto numbered = [&] (const juce::ValueTree& r)
    {
        if (Request::isNumbered (r))
            visit (r);
    };
    if (block.isValid ())
        forEachRequest (block, numbered);
    // our subscriptions are kept on the DeviceInfo, not the block, so they outlast a Refresh
    for (const auto& child : info)
        if (child.hasType (SubscriptionInfo::type)
            && static_cast<int> (child.getProperty (SubscriptionInfo::muidId)) == muid)
            forEachRequest (child, numbered);
}

int PeRequests::takeRequestId ()
{
    constexpr int count = 128;
    std::array<bool, count> held {};
    forEach (
        [&] (const juce::ValueTree& r)
        {
            if (Request::holdsId (r))
                held[static_cast<size_t> (Request::requestIdOf (r) & 0x7F)] = true;
        });

    const int start = static_cast<int> (block.getProperty (FunctionBlockInfo::nextRequestIdId, 0)) & 0x7F;
    int id          = start;
    for (int i = 0; i < count; ++i)
    {
        if (!held[static_cast<size_t> ((start + i) % count)])
        {
            id = (start + i) % count;
            break;
        }
        // more requests out than there are IDs: no device takes that many at once
        jassert (i < count - 1);
    }
    block.setProperty (FunctionBlockInfo::nextRequestIdId, (id + 1) % count, nullptr);
    return id;
}

int PeRequests::inFlight (double at)
{
    int count = 0;
    forEach (
        [&] (const juce::ValueTree& r)
        {
            count += Request::holdsId (r) && !Request::hasTimedOut (Request::timeOf (r), at) ? 1 : 0;
        });
    return count;
}

std::optional<Request> PeRequests::find (int requestId)
{
    juce::ValueTree out;
    juce::ValueTree timedOut;
    // the last time any request went out with this ID, answered or not: a timed-out one is answered only if none
    // has used its ID since
    double lastUse = -1.0;
    forEach (
        [&] (const juce::ValueTree& r)
        {
            if (Request::requestIdOf (r) != requestId || requestId < 0)
                return;
            lastUse = std::max (lastUse, Request::timeOf (r));
            if (!Request::mayBeAnsweredBy (r, requestId))
                return;
            if (Request::isOut (r))
                out = r;
            else if (!timedOut.isValid () || Request::timeOf (r) > Request::timeOf (timedOut))
                timedOut = r;
        });
    if (out.isValid ())
        return Request { out };
    if (timedOut.isValid () && Request::timeOf (timedOut) >= lastUse)
        return Request { timedOut };
    return std::nullopt;
}

std::optional<Request> PeRequests::find (int requestId, const juce::Identifier& kind)
{
    auto request = find (requestId);
    if (request && request->kind () == kind)
        return request;
    return std::nullopt;
}

bool FunctionBlockInfo::showsResources (double at)
{
    return propertiesStatus (at) == FeatureStatus::data && (listError.get ().isEmpty () || hasResourceList.get ());
}

FeatureStatus FunctionBlockInfo::propertiesStatus (double at)
{
    switch (ciStatus (at))
    {
        case CiStatus::none: return FeatureStatus::noCi;
        case CiStatus::notAsked:
        case CiStatus::waiting: return FeatureStatus::discoveryWaiting;
        case CiStatus::noReply: return FeatureStatus::discoveryNoReply;
        case CiStatus::notSent: return FeatureStatus::discoveryNotSent;
        case CiStatus::left: return FeatureStatus::discoveryLeft;
        case CiStatus::replied: break;
    }
    if (!supportsPropertyExchange ())
        return FeatureStatus::notSupported;
    // what it told us, even an error, is the answer
    if (hasResourceList.get () || listError.get ().isNotEmpty ())
        return FeatureStatus::data;
    if (hasPeReply.get ())
        return featureStatusOf (listRequest (), at);
    return featureStatusOf (capabilitiesRequest (), at);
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
    // (its requests are children too: only the resIds are counted)
    int index  = -1;
    int target = -1;
    auto tree  = static_cast<juce::ValueTree> (*this);
    for (int i = 0; i < tree.getNumChildren (); ++i)
    {
        const auto other = tree.getChild (i);
        if (other == static_cast<juce::ValueTree> (*child))
            index = i;
        else if (other.hasType (ResourceInfo::type) && target < 0 && !static_cast<bool> (other.getProperty (linkedId)))
            target = i;
    }
    // before the first resId that is not linked; moving it from below that one shifts nothing above it
    if (target >= 0 && target < index)
        tree.moveChild (index, target, nullptr);
    child->linked = true;
    if (child->title.get ().isEmpty ())
        child->title = linkTitle;
    return child;
}

void ResourceInfo::want ()
{
    wanted = true;
    // a resId is remembered on its resource's notes, so a Refresh does not make it wait to be selected again
    if (resId.get ().isEmpty ())
        return;
    const auto parentTree = static_cast<juce::ValueTree> (*this).getParent ();
    if (!parentTree.hasType (type))
        return;
    ResourceInfo parent { parentTree };
    if (auto kept = parent.notes (true))
    {
        auto ids = kept->wantedResIds.get ();
        ids.addIfNotAlreadyThere (resId.get ());
        kept->wantedResIds = ids;
    }
}

bool ResourceInfo::isSettable ()
{
    return canSet.get () != "none";
}

bool ResourceInfo::canSetPartial ()
{
    return canSet.get () == "partial";
}

juce::StringArray ResourceInfo::setEncodings ()
{
    juce::StringArray names;
    for (const auto& name : encodings.get ())
        if (!name.equalsIgnoreCase ("ASCII") && scope::peEncodingNamed (name) != scope::PeEncoding::unknown)
            names.addIfNotAlreadyThere (name);
    return names;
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
    // one the user selected before a Refresh is read again, without being selected again, once it is back
    if (auto kept = notes (false); kept && kept->wantedResIds.get ().contains (id))
        added.wanted = true;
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
    entryProblems = from.entryProblems.get ();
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
    if (!flag (tree, canGetId) || (flag (tree, requireResIdId) && theResId.isEmpty ())
        || tree.getProperty (resourceId).toString () == "ResourceList")
        return false;
    // never asked, or queued to be read again
    const auto get = Request::find (tree, getKind);
    if (get.isValid () && !Request::isNotAsked (get) && !Request::isPending (get))
        return false;
    return theResId.isEmpty () || flag (tree, wantedId);
}

bool ResourceInfo::hasSetToSend (const juce::ValueTree& tree)
{
    const auto set = Request::find (tree, setKind);
    return set.isValid () && Request::isPending (set);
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
    return switchStatusOf (subscribeRequest (), at);
}

bool SubscriptionInfo::canRequest (double at)
{
    const auto now = status (at);
    return now != SwitchStatus::pending && now != SwitchStatus::waiting;
}

void SubscriptionInfo::request (bool on, double at)
{
    subscribeRequest ().ask (at, on);
    endedByDevice = false;
    suspended     = false;
    lost          = false;
    dropWhenEnded = false;
}

void SubscriptionInfo::sent (double at, int theRequestId)
{
    subscribeRequest ().sent (at, theRequestId);
}

void SubscriptionInfo::answered (int status, const juce::String& message, const juce::String& theSubscribeId)
{
    auto req = subscribeRequest ();
    if (status != 200)
    {
        req.failed (peStatusText (status, message));
        return;
    }
    if (!req.on ())
    {
        req.answered ();
        active = false;
        return;
    }
    // without the name the device gives it, the subscription could never be ended, nor its updates known
    if (theSubscribeId.isEmpty ())
    {
        req.failed ("The device gave no subscribeId");
        return;
    }
    req.answered ();
    active      = true;
    subscribeId = theSubscribeId;
}

void SubscriptionInfo::failed (const juce::String& why)
{
    subscribeRequest ().failed (why);
}

void SubscriptionInfo::endByDevice ()
{
    active        = false;
    endedByDevice = true;
    // the device has the last word: a request of ours, sent or not, and how the last one went no longer matter
    subscribeRequest ().reset ();
}

void SubscriptionInfo::suspend ()
{
    active    = false;
    suspended = true;
    subscribeRequest ().reset ();
}

void SubscriptionInfo::lose (int newMuid)
{
    // a new MUID is a device that started again and knows nothing of it: there is nothing to end
    auto req         = subscribeRequest ();
    const bool wasOn = active.get () || req.isOpen () || suspended.get ();
    muid          = newMuid;
    active        = false;
    suspended     = false;
    dropWhenEnded = false;
    subscribeId   = "";
    // lost once is lost until it is asked for again, whatever happens to the device in between
    lost          = wasOn || lost.get ();
    req.reset ();
}

void SubscriptionInfo::endAndForget (double at)
{
    subscribeRequest ().ask (at, false);
    dropWhenEnded = true;
}

std::optional<SubscriptionInfo> ResourceInfo::subscription ()
{
    auto info      = deviceInfoOf (*this);
    auto blockInfo = block ();
    if (!info || !blockInfo)
        return std::nullopt;
    return info->findSubscription (blockInfo->ciMuid.get (), resource.get (), resId.get ());
}

juce::StringArray ResourceInfo::allSpecProblems ()
{
    juce::StringArray all;
    if (resId.get ().isEmpty ())
        all = specProblems ();
    all.addArray (getRequest ().specProblems ());
    all.addArray (setRequest ().specProblems ());
    if (auto sub = subscription ())
        all.addArray (sub->subscribeRequest ().specProblems ());
    return all;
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
        if (sub.subscribeRequest ().isOut () || (resource && resource->canSubscribe.get () && resIdOk))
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
            kept.typedResIds  = juce::StringArray {};
            kept.wantedResIds = juce::StringArray {};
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

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "model/treeChangeWatcher.h"
#include "test/test_DeviceInfo.inl"
#endif
