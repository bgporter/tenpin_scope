// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <functional>
#include <map>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "controller/ciInitiator.h"
#include "controller/deviceInfoUpdater.h"
#include "midi/ci/discovery.h"
#include "midi/capture/captureLog.h"
#include "midi/ci/peMessage.h"
#include "model/deviceInfo.h"

/**
 * @brief The MIDI-CI conversation with one device (see the glossary): asking it about itself, its Profiles and its
 * Property Exchange resources, and keeping its DeviceInfo up to date from what it answers.
 *
 * The DeviceInfo stays the record of the conversation: what was asked, waited for and answered. The conversation
 * holds only what runs it: the replies it owes the device's own Subscription messages, and whether its last ask
 * was refused. It knows nothing of how the device's endpoints pair up; it is told where the answers arrive and how
 * to reach it. Message thread only.
 */
class CiConversation
{
public:
    /// How the conversation reaches the device: a real device's output, or the Synthetic Device. The conversation
    /// sends through \c packets, \c message and \c chunked only while \c canSend says it may.
    struct Outbound
    {
        /// Sends packets unchanged (the UMP Stream inquiries); false if they did not go out.
        std::function<bool (std::span<const scope::Packet>)> packets;
        /// Sends a message; false if it did not go out.
        std::function<bool (const scope::Message&)> message;
        /// Sends a Property Exchange message in chunks of at most this many bytes of property data.
        std::function<bool (const scope::PeMessage&, int maxChunkBytes)> chunked;
        /// Sends a message as the path closes (recording pausing, the device going, quitting): it goes out, and is
        /// recorded, though the device can no longer be sent to otherwise.
        std::function<bool (const scope::Message&)> closing;
        /// True when the device can be sent to now. Null: never.
        std::function<bool ()> canSend;
    };

    /// Whether the device answers UMP Stream messages, which is how a UMP Endpoint is asked about itself.
    enum class StreamSupport
    {
        yes,
        /// Two MIDI 1.0 ports, recorded as one endpoint or two. They may be the halves of a UMP Endpoint: only its
        /// answers tell.
        unknown,
        /// It is reached over a MIDI 1.0 byte stream, which can't carry them. It may still answer MIDI-CI.
        no
    };

    /// The groups a function block spans: the first, and how many.
    using Groups = std::pair<int, int>;

    /**
     * @param info The device's DeviceInfo.
     * @param receivingEndpoint The endpoint index whose received records are the device's answers.
     * @param streamSupport Anything but \c yes makes up the one function block MIDI-CI is tried on when the device is
     * asked. Stream discovery is sent unless it is \c no.
     * @param outbound How to reach the device.
     */
    CiConversation (DeviceInfo info, int receivingEndpoint, StreamSupport streamSupport, Outbound outbound);

    /**
     * @brief Applies what the device has answered since the last tick, sends what is due (the device asked about
     * itself if a view wants its info, then the MIDI-CI requests), and turns the requests nothing answered in time
     * into ones that timed out. Every request is marked before any message goes out, so a tick that runs while
     * they go (whatever records what came in first) finds them asked.
     */
    void tick (const scope::CaptureLog& log, double now);

    /**
     * @brief Asks the device about itself again now (Endpoint Discovery and Function Block Discovery for every block),
     * forgetting what it said before. False if it could not be sent to.
     */
    bool refresh ();

    /// Recording paused: ends each subscription on the wire, keeping it to start again on resume ().
    void pause ();
    /// Recording resumed: starts the subscriptions again and reads their resources again, as what changed while
    /// paused was not heard.
    void resume (double now);
    /// The device connected again: what it told us may no longer hold, and it is asked again if a view wants it.
    void reconnect ();
    /// The conversation is over (the device has gone, or the app quits): ends each subscription on the wire, where
    /// the path allows, and forgets it.
    void close ();

    /// The app is quitting: tells the device, as the path closes, that the app's MUID is no longer in use (one
    /// Invalidate MUID on the first group of each block that claims MIDI-CI; on group 0, zero-based, if none does).
    void leave ();

    /// The app took a new MUID: every transaction with the device is over, and it is asked Discovery again.
    void muidChanged ();
    /// This MUID was invalidated: the device has left MIDI-CI if it answered with it. Returns the groups of the
    /// function blocks that had it, as far as was ever heard.
    std::vector<Groups> deviceLeft (int muid);
    /// The device's own Discovery to everyone arrived from it: if it is a MUID we do not know it by, it has come
    /// back, and is asked about again. Returns the groups of the function block whose MUID this changed; nothing
    /// for a block that had none.
    std::optional<Groups> deviceDiscovered (const scope::CiDiscoveryInquiry& discovery);

    /// True when the device can be sent to now.
    bool canSend () const { return outbound.canSend && outbound.canSend (); }

private:
    /// The MUID a function block was last heard to answer with, and the groups it spanned then.
    struct HeardMuid
    {
        int muid;
        Groups groups;
    };
    /// Notes the MUID of each block that has one now.
    void rememberMuids ();

    /// Sends the Stream inquiries, or makes up the block of a device that may not answer them; false if they did not
    /// go out.
    bool ask ();
    /// Makes up one function block for MIDI-CI to be tried on.
    void makeUpBlock ();
    /// How a message goes out: an ordinary send, which only goes while the device can be sent to, or as the path
    /// closes (the subscription ends of a pause or a close).
    enum class Path
    {
        open,
        closing
    };
    /// Sends each message its way, and marks what did not go out.
    void sendAll (std::vector<CiOutgoing> messages, Path path);

    DeviceInfo info;
    StreamSupport streamSupport;
    Outbound outbound;
    DeviceInfoUpdater updater;
    CiInitiator initiator;
    /**
     * @brief By first group. Kept apart from the DeviceInfo, which drops a block's MUID on every reconnect and on a
     * change of the app's own: the device has not changed for that, and its profiles are still on until it has.
     */
    std::map<int, HeardMuid> heardMuids;
    /// The last ask did not go out: not tried again until something changes (a reconnect, a resume, a Refresh).
    bool askRefused { false };

    JUCE_DECLARE_NON_COPYABLE (CiConversation)
};
