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


#include "device.h"

#include "midiEndpointProperties.h"

juce::String sendReasonText (SendReason reason)
{
    switch (reason)
    {
        case SendReason::canSend: return {};
        case SendReason::paused: return "Recording is paused, so nothing can be sent to the device.";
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
        case DeviceKind::midi1Ambiguous: break;
        case DeviceKind::midi1Unpaired: device.foundInput = isInput (self); break;
    }

    if (holder.isValid ())
    {
        device.infoEndpoint = holder.getProperty (Props::endpointIndexId);
        device.info.emplace (cello::Object { Props::type.toString (), holder });
        device.answeredStream = device.kind == DeviceKind::midi1Paired && device.info->hasEndpointInfo.get ();
    }
    device.title = device.isUmpEndpoint () ? name : name + " (MIDI 1.0)";
    if (asker.isValid ())
    {
        device.askingEndpoint = asker.getProperty (Props::endpointIndexId);
        if (!static_cast<bool> (asker.getProperty (Props::isOutputAliveId, false)))
            device.sendReason = SendReason::offline;
        else if (midiProperties.pause.get () || static_cast<bool> (asker.getProperty (Props::pauseId, false)))
            device.sendReason = SendReason::paused;
        else
            device.sendReason = SendReason::canSend;
    }
    return device;
}

#if RUN_UNIT_TESTS
#include "test/test_Device.inl"
#endif
