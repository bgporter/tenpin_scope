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

#include <juce_core/juce_core.h>

#if JUCE_DEBUG

#include <deque>
#include <map>
#include <memory>
#include <span>
#include <vector>

#include <JuceHeader.h>

#include "midi/capture/captureLog.h"
#include "midi/capture/ingest.h"
#include "midi/ci/ciMessage.h"
#include "midi/handler/dispatcher.h"
#include "midi/packet.h"

/**
 * @brief A made-up MIDI 2.0 device that answers what the app sends, as hardware would: UMP Stream discovery,
 * MIDI-CI Discovery, Profile Configuration (Profile Inquiry, Set Profile On / Off) and Property Exchange (Get, Set,
 * Subscription), with a few profiles and resources to try them on: X-Program needs a resId, and X-ProgramList, read
 * in pages (canPaginate, with a totalCount in every reply), links to each of its resIds.
 *
 * It also plays the Initiator to the app, as the app is a MIDI-CI Responder too: once the app has sent it a
 * Discovery, it sends its own, and asks the app that answers about its Profiles and Property Exchange (which the app
 * does not do). A restart invalidates its old MUID and announces the new one.
 *
 * It reads what it is sent with the app's own assemblers and parsers, and builds its answers with the app's own
 * builders. Each answer is due kReplyDelay after what it answers; a subscription's updates come on a clock. It
 * has no timer of its own: whoever holds it hands it what is sent (receive) and asks for what is due (take), with
 * the time, so tests can drive it. Debug builds put it behind the "Synthetic Device" endpoint.
 */
class SyntheticDevice
{
public:
    /// How long after a request its answer is due, in seconds.
    static constexpr double kReplyDelay { 0.05 };
    /// The largest sysex message it says it takes, and how many PE requests at once.
    static constexpr int kMaxSysex { 512 };
    static constexpr int kSimultaneousRequests { 2 };
    /// How often a subscribed resource changes by itself, in seconds.
    static constexpr double kSettingsPeriod { 3.0 };
    static constexpr double kModePeriod { 5.0 };
    static constexpr double kPatchNamesPeriod { 7.0 };
    /// How often each subscribed X-Program resId changes by itself, in seconds.
    static constexpr double kProgramPeriod { 4.0 };
    /// How many programs X-ProgramList lists, each an X-Program resId (p01 up). The list is read in pages.
    static constexpr int kPrograms { 128 };
    /// How many notifies X-PatchNames sends before it ends the subscription itself.
    static constexpr int kPatchNamesNotifies { 3 };

    /// Its profiles, made up under the development manufacturer ID. On the function block, on to start, and can be
    /// switched:
    static constexpr scope::ProfileId kBlockProfile { 0x7D, 0x00, 0x00, 0x01, 0x00 };
    /// On channel 1 (CI device ID 0x00), off to start, and can be switched; its reports say 1 channel:
    static constexpr scope::ProfileId kChannelProfile { 0x7D, 0x00, 0x00, 0x02, 0x00 };
    /// On the function block, and cannot be switched: it stays off, and a Set Profile On gets a Profile Disabled.
    static constexpr scope::ProfileId kFixedProfile { 0x7D, 0x00, 0x00, 0x03, 0x00 };

    /// Standard profiles that interpret Note Ons, each on a channel of its own (channels 2 and 3), off to start, and
    /// can be switched. A Set Profile On or Off for one is followed by a few notes on its channel, with attributes
    /// that show what the interpretation says (and, once it is off, that it says nothing).
    static constexpr scope::ProfileId kPianoProfile { 0x7E, 0x20, 0x00, 0x01, 0x01 };
    static constexpr scope::ProfileId kOrchestralProfile { 0x7E, 0x21, 0x01, 0x01, 0x01 };
    /// The CI device IDs of those channels, and how far apart and how long those notes are, in seconds.
    static constexpr int kPianoChannel { 1 };
    static constexpr int kOrchestralChannel { 2 };
    static constexpr double kNoteSpacing { 0.1 };
    static constexpr double kNoteLength { 0.05 };

    /// Standard profiles that say what controllers mean, off to start, and can be switched: the mapping on channel 4,
    /// and the organ and the rotary speaker it plays through together on channel 5. A Set Profile On or Off for one is followed by a few controller messages on its
    /// channel, kNoteSpacing apart, the last one the profile does not define. The organ is at level 2, so it has the
    /// optional controllers.
    static constexpr scope::ProfileId kMappingProfile { 0x7E, 0x21, 0x00, 0x01, 0x01 };
    static constexpr scope::ProfileId kOrganProfile { 0x7E, 0x20, 0x01, 0x01, 0x02 };
    static constexpr scope::ProfileId kRotaryProfile { 0x7E, 0x22, 0x00, 0x01, 0x01 };
    static constexpr int kMappingChannel { 3 };
    static constexpr int kOrganChannel { 4 };
    static constexpr int kRotaryChannel { kOrganChannel };

    /// MPE, off to start, and can be switched: a zone of kMpeChannels, its Manager Channel channel 6 and channels 7
    /// to 10 its Members. It assigns that many whatever a Set Profile On asks for, as the app asks for one until it
    /// has heard a count. A Set Profile On or Off is followed by a couple of notes with their controllers across the
    /// zone, kNoteSpacing apart.
    static constexpr scope::ProfileId kMpeProfile { 0x7E, 0x31, 0x00, 0x01, 0x01 };
    static constexpr int kMpeManagerChannel { 5 };
    static constexpr int kMpeChannels { 5 };

    /// The General MIDI 2 profiles, off to start, and can be switched: on the function block, and a Single Channel
    /// one on channel 16. A Set Profile On or Off for one is followed by Program Changes, notes and controllers,
    /// kNoteSpacing apart: the first on channels 1, 10 and 11, the second on its own, some of them ones it says
    /// nothing about.
    static constexpr scope::ProfileId kGm2Profile { 0x7E, 0x00, 0x00, 0x01, 0x01 };
    static constexpr scope::ProfileId kGm2ChannelProfile { 0x7E, 0x20, 0x02, 0x01, 0x01 };
    static constexpr int kGm2Channel { 15 };

    /// A device with this MUID; a random one if none is given.
    explicit SyntheticDevice (int muid = 0);
    ~SyntheticDevice ();

    /// Takes packets the app sent, at this time (seconds).
    void receive (std::span<const scope::Packet> packets, double at);
    /// The packets due by this time, oldest first, taken off the queue.
    std::vector<scope::Packet> take (double at);
    /// Starts again as if switched off and on: a new MUID (random if 0), every profile and resource back to its
    /// starting state, no subscriptions, nothing else waiting to go out but an Invalidate MUID for the old MUID and
    /// a Discovery from the new one.
    void restart (int newMuid = 0);

    int muid () const { return deviceMuid; }

    class Responder;

private:
    /// Queues packets to go out at this time.
    void queue (std::span<const scope::Packet> packets, double due);

    int deviceMuid;
    /// What is waiting to go out, with when it is due.
    std::deque<std::pair<double, scope::Packet>> outbox;
    scope::CaptureLog log;
    scope::Ingest ingest { log };
    uint64_t next { 0 };
    std::unique_ptr<scope::Dispatcher> dispatcher;
    std::unique_ptr<Responder> responder;
};

#endif // JUCE_DEBUG
