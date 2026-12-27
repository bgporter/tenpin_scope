// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <optional>

#include <JuceHeader.h>

#include "deviceInfo.h"
#include "endpointPairing.h"
#include "midiProperties.h"

/// Why nothing can be sent to a device right now, or that it can be.
enum class SendReason
{
    canSend,
    /// Recording is paused, for every endpoint or for the one that asks: the replies would be dropped.
    paused,
    /// It is a saved capture's device, of which only the record is here.
    viewing,
    /// The asking endpoint's output is not there.
    offline,
    /// Nothing can ask the device: an ambiguous or unpaired MIDI 1.0 port, or the scripted endpoint.
    cantBeAsked
};

/// The one wording of each reason, for the device panel's status line and every tab; empty for canSend.
juce::String sendReasonText (SendReason reason);

/**
 * @brief The device (see the glossary) an endpoint means, as MidiController's pairing stored it: which endpoint's
 * DeviceInfo describes it, which endpoint asks it, whether it can be sent to now, and its title.
 */
struct Device
{
    /// What sort of device it is. A pair that has lost its partner reads as a port with no partner, and so does a
    /// MIDI 1.0 device listed as one endpoint while it only sends or only receives.
    DeviceKind kind { DeviceKind::ump };
    /// Which MIDI its answers say it speaks; undecided until they settle it.
    DeviceInfo::Protocol protocol { DeviceInfo::Protocol::undecided };
    /// The endpoint's name, with " (MIDI 1.0)" for a MIDI 1.0 device (see MidiEndpointProperties::isMidi1).
    juce::String title;
    /// The endpoint whose DeviceInfo describes the device, or -1 for none.
    int infoEndpoint { -1 };
    /// The endpoint that sends to the device, or -1 when it can't be asked.
    int askingEndpoint { -1 };
    /// The DeviceInfo of infoEndpoint, if there is one.
    std::optional<DeviceInfo> info;
    /// Why nothing can be sent to it now, or that it can be.
    SendReason sendReason { SendReason::cantBeAsked };
    /// For an unpaired MIDI 1.0 port: true if the port found is the input (it hears the device), false for the output.
    bool foundInput { false };
    /// A MIDI 1.0 pair that answered Stream discovery: it is a UMP Endpoint listed as two halves.
    bool answeredStream { false };

    /// A UMP Endpoint: listed as one, or a MIDI 1.0 pair that answered Stream discovery (a MIDI 2.0 endpoint the
    /// system lists as two one-way halves). Its endpoint info is worth showing.
    bool isUmpEndpoint () const { return kind == DeviceKind::ump || answeredStream; }
    /// It can be sent to now.
    bool canSend () const { return sendReason == SendReason::canSend; }
    /// Something can ask it (now or once recording resumes and its output is there).
    bool canBeAsked () const { return askingEndpoint >= 0; }
};

/**
 * @brief The device the endpoint with this index means; none for an unknown index. Reads only what MidiController
 * stored on the endpoints (their kind, partner, pause and output), and builds a wrapper only for the DeviceInfo it
 * returns, so it is cheap enough to call on every tick.
 */
std::optional<Device> deviceFor (MidiProperties& midiProperties, int endpointIndex);

/// The first group, and the number of groups, of the function block that \c group is in, as the endpoint's device said:
/// that group alone if it didn't.
std::pair<int, int> functionBlockGroups (MidiProperties& midiProperties, int endpointIndex, int group);
