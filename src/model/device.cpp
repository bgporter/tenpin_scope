// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "device.h"

#include "midiEndpointProperties.h"

juce::String sendReasonText (SendReason reason)
{
    switch (reason)
    {
        case SendReason::canSend: return {};
        case SendReason::paused: return "Recording is paused, so nothing can be sent to the device.";
        case SendReason::viewing: return "This is a saved capture, so nothing can be sent to the device.";
        case SendReason::offline: return "The device is offline, so nothing can be sent to it.";
        case SendReason::cantBeAsked: return "This device can't be asked, so nothing can be sent to it.";
    }
    return {};
}

namespace
{
using Props = MidiEndpointProperties;

/// The endpoint's tree, read by property, so no wrapper is built for an endpoint that is only looked at.
juce::ValueTree findEndpoint (MidiProperties& midiProperties, int endpointIndex)
{
    if (endpointIndex < 0)
        return {};
    for (const auto& tree : midiProperties.endpoints)
        if (static_cast<int> (tree.getProperty (Props::endpointIndexId, -1)) == endpointIndex)
            return tree;
    return {};
}

/// True for a port that hears the device: its endpoint ID has a source.
bool isInput (const juce::ValueTree& endpoint)
{
    return juce::VariantConverter<juce::ump::EndpointId>::fromVar (endpoint.getProperty (Props::endpointIdId))
        .get (juce::ump::IOKind::src)
        .isNotEmpty ();
}
} // namespace

std::optional<Device> deviceFor (MidiProperties& midiProperties, int endpointIndex)
{
    const auto self = findEndpoint (midiProperties, endpointIndex);
    if (!self.isValid ())
        return std::nullopt;

    Device device;
    device.kind     = static_cast<DeviceKind> (static_cast<int> (self.getProperty (Props::deviceKindId, 0)));
    const auto name = self.getProperty (Props::nameId).toString ();

    juce::ValueTree holder;
    juce::ValueTree asker;
    switch (device.kind)
    {
        case DeviceKind::ump:
            // the app's own endpoint is the app: there is nothing to find out, but MIDI-CI is answered through it
            if (!static_cast<bool> (self.getProperty (Props::isAppEndpointId, false)))
                holder = self;
            asker = self;
#if JUCE_DEBUG
            // the script plays to the capture; nothing answers it
            if (static_cast<bool> (self.getProperty (Props::isSyntheticId, false)))
                asker = {};
#endif
            break;
        case DeviceKind::midi1Paired:
        {
            const auto partner = findEndpoint (midiProperties, self.getProperty (Props::partnerEndpointId, -1));
            // a pair needs both ports, one each way
            if (partner.isValid () && isInput (self) != isInput (partner))
            {
                holder = isInput (self) ? self : partner;
                asker  = isInput (self) ? partner : self;
            }
            else
            {
                // its partner is gone, until the next pairing: on its own, as a port with no partner is
                device.kind       = DeviceKind::midi1Unpaired;
                device.foundInput = isInput (self);
            }
            break;
        }
        case DeviceKind::midi1Single:
        {
            const bool sends    = self.getProperty (Props::isInputAliveId, false);
            const bool receives = self.getProperty (Props::isOutputAliveId, false);
            if (sends == receives)
            {
                // both ways, or disconnected
                holder = self;
                asker  = self;
            }
            else
            {
                // one way only: it can't be asked and answer. Its ID has both ways whatever it does
                device.kind       = DeviceKind::midi1Unpaired;
                device.foundInput = sends;
            }
            break;
        }
        case DeviceKind::midi1Ambiguous: break;
        case DeviceKind::midi1Unpaired: device.foundInput = isInput (self); break;
    }

    if (holder.isValid ())
    {
        device.infoEndpoint = holder.getProperty (Props::endpointIndexId);
        device.info.emplace (cello::Object { Props::type.toString (), holder });
        device.answeredStream = device.kind == DeviceKind::midi1Paired && device.info->hasEndpointInfo.get ();
    }
    using Protocol  = DeviceInfo::Protocol;
    device.protocol = static_cast<Protocol> (static_cast<int> (self.getProperty (Props::protocolId, 0)));
    // a saved capture's times are another run's, so what it settled then stands
    if (device.info && !midiProperties.isViewing ())
        if (const auto answered = device.info->protocol (); answered != Protocol::undecided)
            device.protocol = answered;
    const bool midi1 = device.protocol == Protocol::undecided ? device.kind != DeviceKind::ump
                                                              : device.protocol == Protocol::midi1;
    device.title     = midi1 ? name + " (MIDI 1.0)" : name;
    if (asker.isValid ())
    {
        device.askingEndpoint = asker.getProperty (Props::endpointIndexId);
        if (midiProperties.isViewing ())
            device.sendReason = SendReason::viewing;
        else if (!static_cast<bool> (asker.getProperty (Props::isOutputAliveId, false)))
            device.sendReason = SendReason::offline;
        else if (midiProperties.pause.get () || static_cast<bool> (asker.getProperty (Props::pauseId, false)))
            device.sendReason = SendReason::paused;
        else
            device.sendReason = SendReason::canSend;
    }
    return device;
}

std::pair<int, int> functionBlockGroups (MidiProperties& midiProperties, int endpointIndex, int group)
{
    if (auto device = deviceFor (midiProperties, endpointIndex); device && device->info)
        if (auto block = device->info->functionBlockForGroup (group))
            return { block->firstGroup.get (), block->numGroups.get () };
    return { group, 1 };
}

#if RUN_UNIT_TESTS
#include "test/test_Device.inl"
#endif
