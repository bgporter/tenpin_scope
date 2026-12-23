// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "savedEndpoints.h"

#include "midiEndpointProperties.h"

namespace
{
/// Takes out of a device's info, at any depth, what is about our requests rather than the device.
void removeRequestState (juce::ValueTree tree)
{
    const auto remove = [&tree] (std::initializer_list<juce::Identifier> properties)
    {
        for (const auto& id : properties)
            tree.removeProperty (id, nullptr);
    };
    if (tree.hasType (DeviceInfo::type))
        remove ({ DeviceInfo::queriedId, DeviceInfo::awaitingId, DeviceInfo::queryTimeId, DeviceInfo::wantedId,
                  DeviceInfo::refreshId, DeviceInfo::timedOutId });
    else if (tree.hasType (FunctionBlockInfo::type))
        remove ({ FunctionBlockInfo::nextRequestIdId });
    else if (tree.hasType (ResourceInfo::type))
        remove ({ ResourceInfo::askedOffsetId, ResourceInfo::askedLimitId, ResourceInfo::readMoreWantedId,
                  ResourceInfo::setBodyId, ResourceInfo::setPartialId, ResourceInfo::setEncodingId });

    for (int i = tree.getNumChildren () - 1; i >= 0; --i)
    {
        const auto child = tree.getChild (i);
        if (child.hasType (Request::type) || child.hasType (SubscriptionInfo::type))
            tree.removeChild (i, nullptr);
        else
            removeRequestState (child);
    }
}

juce::ValueTree savedEndpoint (const juce::ValueTree& endpoint)
{
    using Props = MidiEndpointProperties;
    juce::ValueTree saved { Props::type };
    for (const auto& id : { Props::endpointIndexId, Props::nameId, Props::endpointIdId, Props::isAppEndpointId,
                            Props::isInputAliveId, Props::isOutputAliveId, Props::pauseId, Props::muteId, Props::soloId,
                            Props::mutedBySoloId, Props::condensedId, Props::deviceKindId, Props::partnerEndpointId })
        if (endpoint.hasProperty (id))
            saved.setProperty (id, endpoint[id], nullptr);

    if (const auto info = endpoint.getChildWithName (DeviceInfo::type); info.isValid ())
    {
        auto copy = info.createCopy ();
        removeRequestState (copy);
        saved.appendChild (copy, nullptr);
    }
    return saved;
}
} // namespace

juce::ValueTree savedEndpoints (MidiProperties& midiProperties)
{
    juce::ValueTree saved { Endpoints::type };
    // pausing everything shows on every card
    saved.setProperty (MidiProperties::pauseId, midiProperties.pause.get (), nullptr);
    for (const auto& endpoint : midiProperties.endpoints)
        saved.appendChild (savedEndpoint (endpoint), nullptr);
    return saved;
}

#if RUN_UNIT_TESTS
#include "test/test_SavedEndpoints.inl"
#endif
