// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <utility>

#include "midi/capture/captureLog.h"

/**
 * @brief Tells the app's own discovery from the rest of the capture: the Stream and MIDI-CI Discovery inquiries it sends
 * to learn what a device is, and the device's answers to them. Every other packet is something the user would lose.
 *
 * A packet counts as something else unless it is known to be part of discovery: a Stream notification that no inquiry
 * of the app's asked for, a device's own Discovery and the app's Reply to it, and a SysEx message that has not ended
 * all count. It reads each record of the log once. Message thread only.
 */
class OwnDiscovery
{
public:
    /// One number for every endpoint of the same device: a MIDI 1.0 pair is asked on one and answers on the other.
    using DeviceOf = std::function<int (int endpointIndex)>;

    explicit OwnDiscovery (DeviceOf theDeviceOf);

    /// True if the log holds a packet from this sequence number on that is not part of the app's own discovery.
    bool hasOtherPacketFrom (const scope::CaptureLog& log, uint64_t sequence);

private:
    /// Reads the records added since the last time.
    void read (const scope::CaptureLog& log);
    void readPacket (const scope::Packet& packet, uint64_t sequence);
    void readMessage (const scope::CaptureLog& log, uint64_t sequence);
    /// The packet at this sequence number is something else, and so matters more than any before it.
    void foundOther (uint64_t sequence);
    bool answersStream (const scope::Packet& packet) const;

    DeviceOf deviceOf;
    /// The first record not read yet.
    uint64_t next { 0 };
    /// The last packet known to be something else; 0 for none.
    uint64_t lastOther { 0 };
    /// Received SysEx 7 packets after lastOther whose message has not been recorded, with their endpoint and group.
    std::map<uint64_t, std::pair<int, int>> undecided;
    /// The packets of an inquiry whose message has been read: from the first up to, not including, the second.
    std::pair<uint64_t, uint64_t> inquiryPackets { 0, 0 };
    /// When each device was last sent a Stream inquiry, in capture time.
    std::map<int, double> streamAsked;
    /// The MUIDs the app has sent Discovery from.
    std::set<int> askedFrom;
};
