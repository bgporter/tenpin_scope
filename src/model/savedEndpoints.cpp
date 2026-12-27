// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "savedEndpoints.h"

#include "midiEndpointProperties.h"

namespace
{
/// True for a request with an outcome: answered, refused, no reply or not sent. One that has timed out is marked so
/// for good, as its time means nothing on another run's clock.
bool isFinished (const juce::ValueTree& tree, double at)
{
    if (Request::isNotAsked (tree))
        return false;
    Request request { tree };
    request.releaseIfTimedOut (at);
    return !request.isOpen ();
}

/// True for a subscription that is neither on nor about to be, nor waiting for the device.
bool isOver (const juce::ValueTree& tree, double at)
{
    const auto request = Request::find (tree, SubscriptionInfo::subscribeKind);
    return !static_cast<bool> (tree[SubscriptionInfo::activeId])
           && !static_cast<bool> (tree[SubscriptionInfo::suspendedId])
           && (!request.isValid () || Request::isNotAsked (request) || isFinished (request, at));
}

/// Takes out of a copy of a device's info, at any depth, the requests and subscriptions still in progress, and what is
/// kept only to send them.
void removeInProgress (juce::ValueTree tree, double at)
{
    const auto remove = [&tree] (std::initializer_list<juce::Identifier> properties)
    {
        for (const auto& id : properties)
            tree.removeProperty (id, nullptr);
    };
    if (tree.hasType (DeviceInfo::type))
    {
        const bool noReply = static_cast<bool> (tree[DeviceInfo::awaitingId])
                             && Request::hasTimedOut (static_cast<double> (tree[DeviceInfo::queryTimeId]), at);
        remove ({ DeviceInfo::queriedId, DeviceInfo::awaitingId, DeviceInfo::queryTimeId, DeviceInfo::wantedId,
                  DeviceInfo::identifyId, DeviceInfo::refreshId, DeviceInfo::timedOutId });
        if (noReply)
        {
            // asked before any clock started, so it reads as no reply whenever it is read
            tree.setProperty (DeviceInfo::awaitingId, true, nullptr);
            tree.setProperty (DeviceInfo::queryTimeId, -2.0 * kNoReplySeconds, nullptr);
        }
    }
    else if (tree.hasType (FunctionBlockInfo::type))
        remove ({ FunctionBlockInfo::nextRequestIdId });
    else if (tree.hasType (ResourceInfo::type))
        remove ({ ResourceInfo::readMoreWantedId, ResourceInfo::setBodyId, ResourceInfo::setPartialId,
                  ResourceInfo::setEncodingId });

    for (int i = tree.getNumChildren () - 1; i >= 0; --i)
    {
        const auto child = tree.getChild (i);
        if ((child.hasType (Request::type) && !isFinished (child, at))
            || (child.hasType (SubscriptionInfo::type) && !isOver (child, at)))
            tree.removeChild (i, nullptr);
        else
            removeInProgress (child, at);
    }
}

juce::ValueTree savedEndpoint (const juce::ValueTree& endpoint, double at)
{
    using Props = MidiEndpointProperties;
    juce::ValueTree saved { Props::type };
    for (const auto& id : { Props::endpointIndexId, Props::nameId, Props::endpointIdId, Props::isAppEndpointId,
                            Props::isInputAliveId, Props::isOutputAliveId, Props::pauseId, Props::muteId, Props::soloId,
                            Props::mutedBySoloId, Props::condensedId, Props::deviceKindId, Props::partnerEndpointId,
                            Props::protocolId })
        if (endpoint.hasProperty (id))
            saved.setProperty (id, endpoint[id], nullptr);

    if (const auto info = endpoint.getChildWithName (DeviceInfo::type); info.isValid ())
    {
        auto copy = info.createCopy ();
        removeInProgress (copy, at);
        saved.appendChild (copy, nullptr);
    }
    return saved;
}
} // namespace

juce::ValueTree savedEndpoints (MidiProperties& midiProperties, double at)
{
    juce::ValueTree saved { Endpoints::type };
    // pausing everything shows on every card
    saved.setProperty (MidiProperties::pauseId, midiProperties.pause.get (), nullptr);
    for (const auto& endpoint : midiProperties.endpoints)
        saved.appendChild (savedEndpoint (endpoint, at), nullptr);
    return saved;
}

#if RUN_UNIT_TESTS
#include "test/test_SavedEndpoints.inl"
#endif
