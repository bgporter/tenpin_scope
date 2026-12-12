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
    /// What sort of device it is; a pair that has lost its partner reads as a port with no partner.
    DeviceKind kind { DeviceKind::ump };
    /// The endpoint's name, with " (MIDI 1.0)" for a MIDI 1.0 kind.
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
