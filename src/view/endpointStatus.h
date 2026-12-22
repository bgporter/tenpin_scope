// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/**
 * @brief What an endpoint row says about its endpoint in words: its protocol, direction, state and counts. The row's status line and its description to a screen reader are each worded here, and only here.
 */

/// What an endpoint does, said from the app's side (see GLOSSARY.md, Endpoint).
enum class EndpointDirection
{
    /// Neither side has been seen alive.
    unknown,
    receiveOnly,
    sendOnly,
    receiveAndSend
};

/**
 * @brief An endpoint's direction: the sides alive now, or, once neither is, the sides last seen alive, so a
 * disconnected endpoint keeps its last direction.
 */
EndpointDirection effectiveDirection (bool receiveAlive, bool sendAlive, bool seenReceiving, bool seenSending);

/// Whether an endpoint going this way shows its received count: one that sends only doesn't. With no direction known,
/// both counts show.
bool showsReceived (EndpointDirection direction);
/// Whether an endpoint going this way shows its sent count: one that receives only doesn't.
bool showsSent (EndpointDirection direction);

/// What an endpoint row says in words: what endpointStatusText and endpointDescription word.
struct EndpointStatus
{
    EndpointDirection direction { EndpointDirection::unknown };
    /// The system no longer lists the endpoint (see GLOSSARY.md, Disconnected).
    bool disconnected { false };
    /// False only for the app's own endpoint while it is not published.
    bool published { true };
    /// A MIDI 1.0 device; otherwise MIDI 2.0.
    bool midi1 { false };
    /// Muted with its own M button.
    bool muted { false };
    /// Muted because other endpoints are soloed.
    bool mutedBySolo { false };
    /// Not being recorded, whether it or every endpoint is paused.
    bool paused { false };
    /// UMP packets received from and sent to the endpoint.
    int received { 0 };
    int sent { 0 };
};

/**
 * @brief The row's status line: the protocol ("MIDI 1.0", "MIDI 2.0"), then " · " and one of: "Disconnected"; "Muted",
 * "Muted by solo" or "Paused" ("Muted · Paused" for both on its own M button); otherwise the direction ("Receive
 * only", "Send only", "Receive and send"). "Not published" alone for the app's own endpoint while it isn't.
 */
juce::String endpointStatusText (const EndpointStatus& status);

/**
 * @brief The row's description to a screen reader: the protocol, "disconnected", the direction, "muted" or "muted by
 * solo", "paused" and the counts that apply; or "Not published" for the app's own endpoint while it isn't.
 */
juce::String endpointDescription (const EndpointStatus& status);
