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

#include <juce_core/juce_core.h>

#if JUCE_DEBUG

#include "syntheticDevice.h"

#include <algorithm>

#include "midi/ci/discovery.h"
#include "midi/ci/peHeader.h"
#include "midi/ci/jsonPointer.h"
#include "midi/ci/management.h"
#include "midi/ci/peMessage.h"
#include "midi/ci/peSet.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"

namespace
{
using HandlerResult = Handler::Result;

/// The modes CurrentMode can be in, in the order its clock goes through them.
const juce::StringArray kModes { "single", "multi", "drum" };

/// The resource that breaks M2-103.
const char* const kQuirks = "X-Quirks";

juce::var json (const char* text)
{
    return juce::JSON::parse (juce::String (text));
}

/// Two hundred patch names, enough that the list goes out in several chunks.
juce::var patchNames ()
{
    const juce::StringArray adjectives { "Warm", "Bright", "Glass", "Dark", "Soft", "Hollow", "Wide", "Thin", "Deep", "Airy" };
    const juce::StringArray nouns { "Pad", "Lead", "Bass", "Keys", "Pluck", "Choir", "Strings", "Bell", "Organ", "Brass",
                                    "Sweep", "Drone", "Arp", "Flute", "Piano", "Guitar", "Vox", "Hit", "Noise", "Sub" };
    juce::Array<juce::var> names;
    for (int i = 0; i < 200; ++i)
        names.add (juce::String::formatted ("%03d ", i + 1) + adjectives[i % adjectives.size ()] + " "
                   + nouns[(i / adjectives.size ()) % nouns.size ()]);
    return names;
}

/// The titles X-ProgramList's programs take, in turn.
const juce::StringArray kProgramTitles { "Warm Pad",  "Bright Lead", "Glass Keys", "Dark Bass",  "Soft Choir", "Hollow Bell",
                                         "Wide Strings", "Thin Pluck", "Deep Organ", "Airy Flute", "Brass Hit", "Sweep",
                                         "Drone",     "Arp",         "Noise",      "Sub Bass" };

/// The title of program i (0-based): the titles in turn, numbered from their second time round ("Warm Pad 2").
juce::String programTitle (int i)
{
    const int round = i / kProgramTitles.size ();
    return kProgramTitles[i % kProgramTitles.size ()] + (round == 0 ? juce::String () : " " + juce::String (round + 1));
}

/// The resId of program i (0-based): p01 up.
juce::String programId (int i)
{
    return juce::String::formatted ("p%02d", i + 1);
}

/// A JSON object as compact text.
std::string text (const juce::var& value)
{
    return juce::JSON::toString (value, true).toStdString ();
}

juce::var object (std::initializer_list<std::pair<const char*, juce::var>> properties)
{
    auto* o = new juce::DynamicObject ();
    for (const auto& [key, value] : properties)
        o->setProperty (key, value);
    return juce::var { o };
}

/// X-Program's value: each resId's own program.
juce::var programs ()
{
    auto* all = new juce::DynamicObject ();
    for (int i = 0; i < SyntheticDevice::kPrograms; ++i)
        all->setProperty (programId (i), object ({ { "name", programTitle (i) }, { "volume", 127 - i % 128 },
                                                   { "cutoff", (20 + 5 * i) % 128 } }));
    return juce::var { all };
}

/// X-ProgramList: each program's title and a link to its X-Program resId, half by "link" and half by "links".
juce::var programList ()
{
    juce::Array<juce::var> list;
    for (int i = 0; i < SyntheticDevice::kPrograms; ++i)
    {
        juce::Array<juce::var> links;
        links.add (scope::PeLink { "X-Program", programId (i), programTitle (i) }.toVar ());
        auto entry = object ({ { "title", programTitle (i) } });
        entry.getDynamicObject ()->setProperty (i % 2 == 0 ? scope::peLinkKey : scope::peLinksKey, links);
        list.add (entry);
    }
    return list;
}

} // namespace

/**
 * What the device knows and does: its resources and subscriptions, and its answer to each message it is sent. The
 * three handlers the Dispatcher calls pass the messages here.
 */
class SyntheticDevice::Responder
{
public:
    explicit Responder (SyntheticDevice& theDevice)
    : device { theDevice }
    {
        reset ();
    }

    /// The time the messages being handled arrived.
    double now { 0 };

    void reset ()
    {
        profiles = { { kChannelProfile, 0x00, false, true },
                     { kPianoProfile, kPianoChannel, false, true },
                     { kOrchestralProfile, kOrchestralChannel, false, true },
                     { kMappingProfile, kMappingChannel, false, true },
                     { kOrganProfile, kOrganChannel, false, true },
                     { kRotaryProfile, kRotaryChannel, false, true },
                     { kMpeProfile, kMpeManagerChannel, false, true, kMpeChannels },
                     { kGm2ChannelProfile, kGm2Channel, false, true },
                     { kBlockProfile, scope::CiDeviceId::functionBlock, true, true },
                     { kFixedProfile, scope::CiDeviceId::functionBlock, false, false },
                     { kGm2Profile, scope::CiDeviceId::functionBlock, false, true } };
        resources.clear ();
        add ({ "DeviceInfo",
               json (R"({"manufacturerId":[125,0,0],"manufacturer":"Development","familyId":[1,0],"family":"Synthetic",
                         "modelId":[1,0],"model":"Synthetic Device","versionId":[1,0,0,0],"version":"1.0.0.0"})") });
        add ({ "CurrentMode", "single", "full", true });
        add ({ "X-Settings", json (R"({"name":"Init","volume":100,"tempo":120,"lfo":{"rate":5,"shape":"sine"}})"),
               "partial", true, { "ASCII", "Mcoded7", "zlib+Mcoded7" } });
        add ({ "X-PatchNames", patchNames (), "none", true });
        add ({ "X-ProgramList", programList (), "none", false, { "ASCII" }, false, true });
        add ({ "X-Program", programs (), "partial", true, { "ASCII" }, true });
        // its ResourceList entry and the header of its reply break M2-103, for "Check for spec problems" to mark
        add ({ kQuirks, json (R"({"note":"This resource breaks M2-103 on purpose"})") });
        subscriptions.clear ();
        nextSubscribeId = 1;
        nextRequestId   = 0;
        app             = 0;
        askedApp        = false;
    }

    // ---- UMP Stream

    HandlerResult endpointDiscovery (const scope::EndpointDiscovery& d)
    {
        std::vector<scope::Packet> out;
        if (d.requestEndpointInfo ())
            out.push_back (scope::EndpointInfoNotification (1, 1, true, 1, true, false, false, false));
        if (d.requestDeviceIdentity ())
            out.push_back (scope::DeviceIdentityNotification (0x7D, 0, 0, 1, 1, 1, 0, 0, 0));
        if (d.requestEndpointName ())
            for (const auto& p : scope::makeStreamTextPackets (StreamStatus::endpointNameNotification, 0, "Synthetic Device"))
                out.push_back (p);
        if (d.requestProductInstanceId ())
            for (const auto& p : scope::makeStreamTextPackets (StreamStatus::productInstanceId, 0, "SYN-0001"))
                out.push_back (p);
        device.queue (out, now + kReplyDelay);
        return HandlerResult::ok;
    }

    HandlerResult functionBlockDiscovery (const scope::FunctionBlockDiscovery& d)
    {
        if (d.functionBlockNumber () != 0xFF && d.functionBlockNumber () != 0)
            return HandlerResult::ok;
        std::vector<scope::Packet> out;
        // block 0: active, sender and receiver, not MIDI 1.0, bidirectional, group 1 only, MIDI-CI 1.2
        if (d.requestInfo ())
            out.push_back (scope::FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 0));
        if (d.requestName ())
            for (const auto& p : scope::makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 0, "Main"))
                out.push_back (p);
        device.queue (out, now + kReplyDelay);
        return HandlerResult::ok;
    }

    // ---- MIDI-CI

    HandlerResult discoveryInquiry (const scope::CiDiscoveryInquiry& inquiry)
    {
        if (inquiry.destMuid () != scope::ciBroadcastMuid && inquiry.destMuid () != device.deviceMuid)
            return HandlerResult::ok;
        sendCi (inquiry.group, scope::CiDiscoveryReply::make (formatFor (inquiry.messageFormat ()), device.deviceMuid,
                                                              inquiry.sourceMuid (), identity (), kCategories,
                                                              kMaxSysex));
        // as an Initiator too: an app it has not discovered is, once it has had its answer
        if (inquiry.sourceMuid () != app)
        {
            app      = inquiry.sourceMuid ();
            askedApp = false;
            sendCi (inquiry.group, discovery (), now + 2 * kReplyDelay);
        }
        return HandlerResult::ok;
    }

    /// The app's Reply to our Discovery: it is asked about its Profiles and Property Exchange, once.
    HandlerResult discoveryReply (const scope::CiDiscoveryReply& reply)
    {
        if (reply.destMuid () != device.deviceMuid || askedApp)
            return HandlerResult::ok;
        app      = reply.sourceMuid ();
        askedApp = true;
        sendCi (reply.group, scope::CiProfileInquiry::make (2, device.deviceMuid, app));
        sendCi (reply.group, scope::CiPeCapabilitiesInquiry::make (2, device.deviceMuid, app, kSimultaneousRequests, 1, 0));
        return HandlerResult::ok;
    }

    /// Switched off and on: its old MUID is invalidated, then its new one announced with a Discovery, as a device
    /// does after power-up (MIDI-CI 5.5), both due now.
    void announceRestart (int oldMuid)
    {
        sendCi (0, scope::CiInvalidateMuid::make (2, oldMuid, oldMuid), now);
        sendCi (0, discovery (), now);
    }

    HandlerResult peCapabilitiesInquiry (const scope::CiPeCapabilitiesInquiry& inquiry)
    {
        if (inquiry.destMuid () != device.deviceMuid)
            return HandlerResult::ok;
        sendCi (inquiry.group, scope::CiPeCapabilitiesReply::make (formatFor (inquiry.messageFormat ()), device.deviceMuid,
                                                                   inquiry.sourceMuid (), kSimultaneousRequests, 1, 0));
        return HandlerResult::ok;
    }

    // ---- Profile Configuration

    /// To the function block: one reply per address that has profiles, channels first (groups would follow), and
    /// always a last one at the function block. To a channel or the group: that address alone, empty if it has none.
    HandlerResult profileInquiry (const scope::CiProfileInquiry& inquiry)
    {
        if (inquiry.destMuid () != device.deviceMuid)
            return HandlerResult::ok;
        const int address = inquiry.deviceId ();
        if (address == scope::CiDeviceId::functionBlock)
        {
            // the table keeps channels in order, ahead of the function block's own
            std::vector<int> channels;
            for (const auto& p : profiles)
                if (scope::CiDeviceId::isChannel (p.address) && std::find (channels.begin (), channels.end (), p.address) == channels.end ())
                    channels.push_back (p.address);
            for (int channel : channels)
                profileInquiryReply (inquiry, channel);
        }
        profileInquiryReply (inquiry, address);
        return HandlerResult::ok;
    }

    /// Set Profile On / Off: a profile it has at that address switches if it can, and reports from there what it now
    /// is (so the one that cannot be switched answers with the opposite report); one it does not have there gets a
    /// NAK.
    HandlerResult setProfile (const scope::CiProfileMessage& set, bool on)
    {
        if (set.destMuid () != device.deviceMuid)
            return HandlerResult::ok;
        const int format = formatFor (set.messageFormat ());
        const auto it    = std::find_if (profiles.begin (), profiles.end (), [&] (const Profile& p)
                                         { return p.id == set.profile () && p.address == set.deviceId (); });
        if (it == profiles.end ())
        {
            const auto id = set.profile ();
            sendCi (set.group, scope::CiNak::make (format, device.deviceMuid, set.sourceMuid (), set.ciType (),
                                                   scope::CiNakStatus::profileNotSupported, 0,
                                                   { id.byte1, id.byte2, id.byte3, id.byte4, id.byte5 },
                                                   "Profile not supported on the requested Channel, Group, or Function Block", set.deviceId ()));
            return HandlerResult::ok;
        }
        if (it->canSwitch)
            it->enabled = on;
        // a channel's profile is as wide as this device makes it; at the function block the count is the block's,
        // sent as 0
        const int reportedChannels = scope::CiDeviceId::isChannel (it->address) ? it->channels : 0;
        sendCi (set.group, it->enabled ? scope::CiProfileEnabled::make (format, device.deviceMuid, it->id,
                                                                        reportedChannels, it->address)
                                       : scope::CiProfileDisabled::make (format, device.deviceMuid, it->id,
                                                                         reportedChannels, it->address));
        playDemo (it->id);
        return HandlerResult::ok;
    }

    // ---- Property Exchange

    HandlerResult peMessage (const scope::PeMessage& m)
    {
        if (m.destMuid () != device.deviceMuid)
            return HandlerResult::ok;
        switch (m.ciType ())
        {
            case scope::CiType::peGetPropertyDataInquiry: get (m); break;
            case scope::CiType::peSetPropertyDataInquiry: set (m); break;
            case scope::CiType::peSubscriptionInquiry: subscription (m); break;
            default: break; // the app's replies to our Subscription messages need nothing
        }
        return HandlerResult::ok;
    }

    /// The Subscription messages that have come due by this time: the updates on each subscription's clock.
    void runClock (double at)
    {
        for (size_t i = 0; i < subscriptions.size ();)
        {
            auto& sub  = subscriptions[i];
            bool ended = false;
            while (!ended && sub.nextUpdate <= at)
            {
                ended = update (sub, sub.nextUpdate);
                sub.nextUpdate += periodOf (sub.resource);
            }
            if (ended)
                subscriptions.erase (subscriptions.begin () + static_cast<long> (i));
            else
                ++i;
        }
    }

private:
    /// One note's attribute type and attribute, as demonstrated.
    struct DemoNote
    {
        int attributeType;
        int attribute;
    };

    /// One controller message, as demonstrated: a Control Change, or a Registered Controller of a bank.
    struct DemoController
    {
        /// The bank of a Registered Controller, or -1 for a Control Change.
        int bank;
        int number;
        uint32_t value;
    };

    /// A few messages on the channel of a profile that interprets them, after the report of its switch.
    void playDemo (const scope::ProfileId& id)
    {
        if (id == kPianoProfile)
            // three key velocities, then a named attribute type and no attribute, which Piano says nothing about
            playNotes (kPianoChannel, { { 0x04, 12004 }, { 0x04, 0 }, { 0x04, 0xFFFF }, { 0x03, 0x7900 }, { 0x00, 0 } });
        else if (id == kOrchestralProfile)
            // two articulations, a reserved subclass and classification, a custom one, and no attribute
            playNotes (kOrchestralChannel,
                       { { 0x10, 0x5000 }, { 0x17, 0x4000 }, { 0x10, 0xB000 }, { 0x18, 0 }, { 0x1A, 0x3ABC }, { 0x00, 0 } });
        else if (id == kMappingProfile)
            // modulation, volume, pan, sustain and brightness, then an Undefined controller
            playControllers (kMappingChannel, { { -1, 1, 0x40000000 }, { -1, 7, 0xC1041041 }, { -1, 10, 0x80000000 },
                                                { -1, 64, 0xFFFFFFFF }, { -1, 74, 0x80000000 }, { -1, 3, 0 } });
        else if (id == kOrganProfile)
            // three drawbars, expression, two optional controllers, then the reserved one
            playControllers (kOrganChannel, { { 0x40, 0x30, 0xFFFFFFFF }, { 0x40, 0x32, 0x9C71C71D }, { 0x40, 0x38, 0 },
                                              { -1, 11, 0x80000000 }, { 0x40, 0x39, 0xFFFFFFFF },
                                              { 0x40, 0x3B, 0xFFFFFFFF }, { 0x40, 0x3F, 0 } });
        else if (id == kRotaryProfile)
            // fast, brake, a speed, a level and slow, then a controller past the last one
            playControllers (kRotaryChannel, { { 0x60, 0x20, 0xFFFFFFFF }, { 0x60, 0x22, 0xFFFFFFFF },
                                               { 0x60, 0x23, 0x40000000 }, { 0x60, 0x2B, 0xC8000000 },
                                               { 0x60, 0x20, 0 }, { 0x60, 0x2E, 0 } });
        else if (id == kMpeProfile)
            playZone ();
        else if (id == kGm2Profile)
            playGeneralMidi ();
        else if (id == kGm2ChannelProfile)
            playMelodyChannel ();
    }

    /// General MIDI 2's demonstration: on channel 1, a program, a variation of one, a bank with no variation, an RPN
    /// and a controller; on channel 10, a drum, another drum set and a drum of it; and on channel 11, made a Rhythm
    /// Channel, a drum set and a drum.
    void playGeneralMidi ()
    {
        const MidiGroup group { 1 };
        const MidiChannel melody { 1 };
        const MidiChannel drums { 10 };
        const MidiChannel other { 11 };
        const MidiWord gm1 { 0x79 << 7 };
        const uint16_t velocity { 0xA000 };
        const uint16_t release { 0 };

        const scope::Packet messages[] {
            scope::Midi2ProgramChange { group, melody, gm1, MidiByte { 0 } },
            scope::Midi2ProgramChange { group, melody, MidiWord { 0x79 << 7 | 1 }, MidiByte { 80 } },
            scope::Midi2ProgramChange { group, melody, MidiWord { 0x79 << 7 | 9 }, MidiByte { 0 } },
            scope::Midi2RegisteredController { group, melody, MidiByte { 0 }, uint8_t { 0 }, uint32_t { 2 } << 25 },
            scope::Midi2ControlChange { group, melody, MidiByte { 91 }, uint32_t { 0x80000000 } },
            scope::Midi2NoteOn { group, drums, MidiByte { 36 }, velocity },
            scope::Midi2NoteOff { group, drums, MidiByte { 36 }, release },
            scope::Midi2ProgramChange { group, drums, MidiByte { 16 } },
            scope::Midi2NoteOn { group, drums, MidiByte { 38 }, velocity },
            scope::Midi2NoteOff { group, drums, MidiByte { 38 }, release },
            scope::Midi2ProgramChange { group, other, MidiWord { 0x78 << 7 }, MidiByte { 25 } },
            scope::Midi2NoteOn { group, other, MidiByte { 42 }, velocity },
            scope::Midi2NoteOff { group, other, MidiByte { 42 }, release },
        };
        playSpaced (messages);
    }

    /// The Single Channel profile's: a program, a controller, then a rhythm bank and a note on it, which it says
    /// nothing about, and a melody program again.
    void playMelodyChannel ()
    {
        const MidiGroup group { 1 };
        const MidiChannel channel { kGm2Channel + 1 };
        const MidiWord gm1 { 0x79 << 7 };

        const scope::Packet messages[] {
            scope::Midi2ProgramChange { group, channel, gm1, MidiByte { 16 } },
            scope::Midi2ControlChange { group, channel, MidiByte { 74 }, uint32_t { 0x80000000 } },
            scope::Midi2ProgramChange { group, channel, MidiWord { 0x78 << 7 }, MidiByte { 0 } },
            scope::Midi2NoteOn { group, channel, MidiByte { 36 }, uint16_t { 0xA000 } },
            scope::Midi2NoteOff { group, channel, MidiByte { 36 }, uint16_t { 0 } },
            scope::Midi2ProgramChange { group, channel, gm1, MidiByte { 0 } },
        };
        playSpaced (messages);
    }

    /// Queues these packets kNoteSpacing apart, after the report of the switch.
    void playSpaced (std::span<const scope::Packet> packets)
    {
        double at = now + 2 * kReplyDelay;
        for (const auto& packet : packets)
        {
            device.queue (std::span { &packet, 1 }, at);
            at += kNoteSpacing;
        }
    }

    /// MPE's demonstration: the zone's Pitch Bend Sensitivity and bend on the Manager Channel; a note set up and
    /// played on the first Member Channel with Channel Pressure and Control Change 74, and one on the second with the
    /// bipolar Registered Controllers instead; a Poly Key Pressure, which the profile does not define; and the Note
    /// Offs.
    void playZone ()
    {
        const MidiGroup group { 1 };
        const MidiChannel manager { kMpeManagerChannel + 1 };
        const MidiChannel first { kMpeManagerChannel + 2 };
        const MidiChannel second { kMpeManagerChannel + 3 };
        const MidiByte low { 60 };
        const MidiByte high { 64 };
        const uint16_t velocity { 0xA000 };
        const uint16_t release { 0 };

        const scope::Packet messages[] {
            scope::Midi2RegisteredController { group, manager, MidiByte { 0 }, uint8_t { 0 }, uint32_t { 48 } << 25 },
            scope::Midi2PitchBend { group, manager, int32_t { 0x04000000 } },
            scope::Midi2PitchBend { group, first, int32_t { 0x02000000 } },
            scope::Midi2ControlChange { group, first, MidiByte { 74 }, uint32_t { 0x80000000 } },
            scope::Midi2ChannelPressure { group, first, uint32_t { 0 } },
            scope::Midi2NoteOn { group, first, low, velocity },
            scope::Midi2RegisteredController { group, second, MidiByte { 0x20 }, uint8_t { 0x20 }, uint32_t { 0x80000000 } },
            scope::Midi2RegisteredController { group, second, MidiByte { 0x20 }, uint8_t { 0x21 }, uint32_t { 0xC0000000 } },
            scope::Midi2NoteOn { group, second, high, velocity },
            scope::Midi2ChannelPressure { group, first, uint32_t { 0xC0000000 } },
            scope::Midi2PolyPressure { group, second, high, uint32_t { 0x80000000 } },
            scope::Midi2NoteOff { group, first, low, release },
            scope::Midi2NoteOff { group, second, high, release },
        };
        playSpaced (messages);
    }

    void playControllers (int channel, std::initializer_list<DemoController> controllers)
    {
        const MidiGroup group { 1 };
        const MidiChannel midiChannel { channel + 1 };
        // the report of the switch is due first
        double at = now + 2 * kReplyDelay;
        for (const auto& demo : controllers)
        {
            const auto packet = demo.bank < 0
                                    ? scope::Packet { scope::Midi2ControlChange { group, midiChannel, MidiByte { demo.number },
                                                                                  demo.value } }
                                    : scope::Packet { scope::Midi2RegisteredController {
                                          group, midiChannel, MidiByte { demo.bank }, static_cast<uint8_t> (demo.number),
                                          demo.value } };
            device.queue (std::span { &packet, 1 }, at);
            at += kNoteSpacing;
        }
    }

    void playNotes (int channel, std::initializer_list<DemoNote> notes)
    {
        const MidiGroup group { 1 };
        const MidiChannel midiChannel { channel + 1 };
        // the report of the switch is due first
        double at = now + 2 * kReplyDelay;
        int number = 60;
        for (const auto& demo : notes)
        {
            scope::Midi2NoteOn on { group, midiChannel, MidiByte { number }, uint16_t { 0xA000 } };
            on.attributeType (demo.attributeType);
            on.attributeValue (demo.attribute);
            const scope::Packet onPacket { on };
            device.queue (std::span { &onPacket, 1 }, at);
            const scope::Packet offPacket { scope::Midi2NoteOff { group, midiChannel, MidiByte { number }, uint16_t { 0 } } };
            device.queue (std::span { &offPacket, 1 }, at + kNoteLength);
            at += kNoteSpacing;
            ++number;
        }
    }

    struct Resource
    {
        juce::String name;
        juce::var value;
        /// "none", "full" or "partial".
        juce::String canSet { "none" };
        bool canSubscribe { false };
        juce::StringArray encodings { "ASCII" };
        bool requireResId { false };
        /// A list it lets the app read in pages (canPaginate): a Get may give an offset and a limit.
        bool canPaginate { false };
    };

    /// One of its profiles, where it is and whether it is on.
    struct Profile
    {
        scope::ProfileId id;
        /// The CI device ID it is at: a channel (0x00 to 0x0F) or the function block.
        int address;
        bool enabled;
        bool canSwitch;
        /// How many channels it takes from its address up, for one at a channel.
        int channels { 1 };
    };

    struct Subscription
    {
        juce::String id;
        juce::String resource;
        /// The resId it is to, for a resource that needs one.
        juce::String resId;
        /// Who subscribed, and where its messages go.
        int muid;
        int group;
        int format;
        double nextUpdate;
        /// How many times it has changed by itself.
        int changes { 0 };
    };

    /// What it supports, as its Discovery and its Reply to Discovery say.
    static constexpr int kCategories { scope::CiCategory::profileConfiguration | scope::CiCategory::propertyExchange };

    static scope::CiDeviceIdentity identity ()
    {
        scope::CiDeviceIdentity id;
        id.manufacturer = { 0x7D, 0, 0 };
        id.family       = 1;
        id.model        = 1;
        id.revision     = { 1, 0, 0, 0 };
        return id;
    }

    /// Its own Discovery, to everyone.
    std::vector<uint8_t> discovery () const
    {
        return scope::CiDiscoveryInquiry::make (2, device.deviceMuid, identity (), kCategories, kMaxSysex);
    }

    /// The MUID of the app it has discovered (or is discovering), or 0; and whether it has asked it about itself.
    int app { 0 };
    bool askedApp { false };

    /// The Reply to Profile Inquiry for the profiles at this address.
    void profileInquiryReply (const scope::CiMessage& inquiry, int address)
    {
        std::vector<scope::ProfileId> on, off;
        for (const auto& p : profiles)
            if (p.address == address)
                (p.enabled ? on : off).push_back (p.id);
        sendCi (inquiry.group, scope::CiProfileInquiryReply::make (formatFor (inquiry.messageFormat ()), device.deviceMuid,
                                                                   inquiry.sourceMuid (), on, off, address));
    }

    void add (Resource resource) { resources.push_back (std::move (resource)); }

    Resource* find (const juce::String& name)
    {
        for (auto& r : resources)
            if (r.name == name)
                return &r;
        return nullptr;
    }

    static double periodOf (const juce::String& resource)
    {
        if (resource == "X-Settings")
            return kSettingsPeriod;
        if (resource == "CurrentMode")
            return kModePeriod;
        if (resource == "X-Program")
            return kProgramPeriod;
        return kPatchNamesPeriod;
    }

    static int formatFor (int asked) { return std::clamp (asked, scope::ciMessageFormatMin, scope::ciMessageFormatLatest); }

    void sendCi (int group, const std::vector<uint8_t>& bytes, double due)
    {
        const auto typed = scope::makeSysex7Packets (MidiGroup { group + 1 }, bytes);
        const std::vector<scope::Packet> packets (typed.begin (), typed.end ());
        device.queue (packets, due);
    }
    void sendCi (int group, const std::vector<uint8_t>& bytes) { sendCi (group, bytes, now + kReplyDelay); }

    /// Sends a PE message in chunks that fit the largest sysex the app takes.
    void sendPe (int group, const scope::PeAddress& address, const juce::String& header, std::string_view body, double due)
    {
        const auto headerText = header.toStdString ();
        const auto payload    = scope::PeMessage::make (headerText, body);
        const scope::PeMessage message { group, address, payload };
        const int chunkSize = std::max (1, kMaxSysex - scope::kPeChunkOverhead - static_cast<int> (headerText.size ()));
        for (const auto& chunk : scope::splitPeChunks (message, chunkSize))
            sendCi (group, chunk, due);
    }

    /// The reply to a request, with a status (and a message when it is not 200).
    void reply (const scope::PeMessage& request, int replyType, int status, const juce::String& message = {},
                std::string_view body = {}, scope::PeReply header = {})
    {
        header.status  = status;
        header.message = message;
        sendPe (request.group, replyTo (request, replyType), header.encode (), body, now + kReplyDelay);
    }

    /// Where the reply to a request goes.
    scope::PeAddress replyTo (const scope::PeMessage& request, int replyType) const
    {
        return { replyType, formatFor (request.messageFormat ()), scope::CiDeviceId::functionBlock, device.deviceMuid,
                 request.sourceMuid (), request.requestId () };
    }

    /// The reply header of a page of a list: how many entries it has in all.
    static scope::PeReply pageReply (int count)
    {
        scope::PeReply header;
        header.totalCount = count;
        return header;
    }

    /// The reply header of a subscription started with this ID.
    static scope::PeReply startReply (const juce::String& id)
    {
        scope::PeReply header;
        header.subscribeId = id;
        return header;
    }

    juce::var resourceList ()
    {
        juce::Array<juce::var> list;
        for (const auto& r : resources)
        {
            scope::PeResourceEntry entry;
            entry.resource     = r.name;
            entry.canSet       = r.canSet;
            entry.canSubscribe = r.canSubscribe;
            entry.requireResId = r.requireResId;
            entry.canPaginate  = r.canPaginate;
            entry.encodings    = r.encodings;
            if (r.name == kQuirks)
                entry.canSet = "no";
            list.add (entry.toVar ());
        }
        return list;
    }

    void get (const scope::PeMessage& m)
    {
        const auto header = scope::PeGetInquiry::parse (m.header ()).value;
        const auto& name  = header.resource;
        constexpr int type = scope::CiType::peGetPropertyDataReply;
        if (name == "ResourceList")
            return reply (m, type, 200, {}, text (resourceList ()));
        auto* resource = find (name);
        if (resource == nullptr)
            return reply (m, type, 404, "No such resource");
        if (resource->requireResId)
        {
            const auto& resId = header.resId;
            if (resId.isEmpty ())
                return reply (m, type, 400, "resId required");
            const auto entry = resource->value.getProperty (resId, {});
            if (entry.isVoid ())
                return reply (m, type, 404, "No such resId");
            return reply (m, type, 200, {}, text (entry));
        }
        if (name == kQuirks) // a number sent as a string
            return sendPe (m.group, replyTo (m, type), R"({"status":200,"cacheTime":"60"})", text (resource->value),
                           now + kReplyDelay);
        if (resource->canPaginate)
            return reply (m, type, 200, {}, text (page (resource->value, header.page)), pageReply (resource->value.size ()));
        reply (m, type, 200, {}, text (resource->value));
    }

    /// The part of a list a Get asks for: all of it, unless it asks for a page.
    static juce::var page (const juce::var& list, std::optional<scope::PePage> asked)
    {
        const auto* entries = list.getArray ();
        if (entries == nullptr)
            return list;
        const int offset = asked ? std::max (0, asked->offset) : 0;
        const int limit  = asked ? std::max (0, asked->limit) : entries->size ();
        juce::Array<juce::var> part;
        for (int i = offset; i < std::min (entries->size (), offset + limit); ++i)
            part.add (entries->getReference (i));
        return part;
    }

    void set (const scope::PeMessage& m)
    {
        const auto header  = scope::PeSetInquiry::parse (m.header ()).value;
        constexpr int type = scope::CiType::peSetPropertyDataReply;
        auto* resource     = find (header.resource);
        if (resource == nullptr)
            return reply (m, type, 404, "No such resource");
        // a resource that needs a resId holds one value for each
        const auto& resId = header.resId;
        auto current      = resource->value;
        if (resource->requireResId)
        {
            if (resId.isEmpty ())
                return reply (m, type, 400, "resId required");
            current = resource->value.getProperty (resId, {});
            if (current.isVoid ())
                return reply (m, type, 404, "No such resId");
        }
        if (resource->canSet == "none")
            return reply (m, type, 405, "This resource cannot be set");
        const bool partial = header.setPartial;
        if (partial && resource->canSet != "partial")
            return reply (m, type, 405, "This resource takes full Sets only");
        const auto encoding = header.mutualEncoding.isEmpty () ? juce::String ("ASCII") : header.mutualEncoding;
        if (!resource->encodings.contains (encoding, true))
            return reply (m, type, 415, "Encoding not supported: " + encoding);

        const auto decoded = m.decodedData ();
        if (decoded.error.isNotEmpty ())
            return reply (m, type, 400, decoded.error);
        const auto bodyText = juce::String::fromUTF8 (reinterpret_cast<const char*> (decoded.bytes.data ()),
                                                      static_cast<int> (decoded.bytes.size ()));
        if (const auto problem = scope::jsonError (bodyText); problem.isNotEmpty ())
            return reply (m, type, 400, "Not JSON: " + problem);
        const auto data = juce::JSON::fromString (bodyText);

        juce::var updated = data;
        if (partial)
        {
            const auto patched = scope::applyJsonPointers (current, data);
            if (!patched)
                return reply (m, type, 400, "A pointer does not lead to anything in the data");
            updated = *patched;
        }
        if (resource->name == "CurrentMode" && !kModes.contains (updated.toString ()))
            return reply (m, type, 400, "Unknown mode: " + updated.toString ());

        if (resource->requireResId)
            resource->value.getDynamicObject ()->setProperty (resId, updated);
        else
            resource->value = updated;
        reply (m, type, 200);
        // what changed goes to whoever is subscribed to it
        for (auto& sub : subscriptions)
            if (sub.resource == resource->name && sub.resId == resId)
                subscriptionMessage (sub, partial ? scope::PeCommand::partial : scope::PeCommand::full,
                                     partial ? text (data) : text (updated),
                                     now + kReplyDelay);
    }

    void subscription (const scope::PeMessage& m)
    {
        const auto header  = scope::PeSubscription::parse (m.header ()).value;
        constexpr int type = scope::CiType::peSubscriptionReply;
        if (header.command == scope::PeCommand::start)
        {
            auto* resource = find (header.resource);
            if (resource == nullptr)
                return reply (m, type, 404, "No such resource");
            const auto& resId = header.resId;
            if (resource->requireResId && resId.isEmpty ())
                return reply (m, type, 400, "resId required");
            if (resource->requireResId && resource->value.getProperty (resId, {}).isVoid ())
                return reply (m, type, 404, "No such resId");
            if (!resource->canSubscribe)
                return reply (m, type, 405, "This resource cannot be subscribed to");
            const auto id = "sub" + juce::String (nextSubscribeId++);
            subscriptions.push_back ({ id, resource->name, resource->requireResId ? resId : juce::String (), m.sourceMuid (),
                                       m.group, formatFor (m.messageFormat ()), now + periodOf (resource->name) });
            return reply (m, type, 200, {}, {}, startReply (id));
        }
        if (header.command == scope::PeCommand::end)
        {
            const auto& id = header.subscribeId;
            const auto it = std::find_if (subscriptions.begin (), subscriptions.end (),
                                          [&] (const Subscription& s) { return s.id == id && s.muid == m.sourceMuid (); });
            if (it == subscriptions.end ())
                return reply (m, type, 400, "Unknown subscribeId");
            subscriptions.erase (it);
            return reply (m, type, 200);
        }
        reply (m, type, 400, "Unknown command");
    }

    /// One of the device's own Subscription messages.
    void subscriptionMessage (const Subscription& sub, scope::PeCommand command, std::string_view body, double due,
                              const juce::String& endedBy = {})
    {
        scope::PeSubscription header { command, sub.id };
        header.endedBy = endedBy;
        const int requestId = nextRequestId;
        nextRequestId       = (nextRequestId + 1) % 128;
        sendPe (sub.group,
                { scope::CiType::peSubscriptionInquiry, sub.format, scope::CiDeviceId::functionBlock, device.deviceMuid,
                  sub.muid, requestId },
                header.encode (), body, due);
    }

    /// The resource changes by itself, and the subscriber hears of it; true if the device then ends the subscription.
    bool update (Subscription& sub, double at)
    {
        auto* resource = find (sub.resource);
        if (resource == nullptr)
            return true;
        const int change = sub.changes++;
        if (resource->name == "X-Settings")
        {
            // volume and LFO rate in turn: a small change, so a partial update
            const auto* pointer = change % 2 == 0 ? "/volume" : "/lfo/rate";
            const int value     = change % 2 == 0 ? (static_cast<int> (resource->value["volume"]) + 7) % 128
                                                  : static_cast<int> (resource->value["lfo"]["rate"]) % 10 + 1;
            const auto update = object ({ { pointer, value } });
            if (const auto patched = scope::applyJsonPointers (resource->value, update))
                resource->value = *patched;
            subscriptionMessage (sub, scope::PeCommand::partial, text (update), at);
            return false;
        }
        if (resource->name == "X-Program")
        {
            // its volume and cutoff in turn, as a partial update
            auto program        = resource->value.getProperty (sub.resId, {});
            const bool volume   = change % 2 == 0;
            const auto* pointer = volume ? "/volume" : "/cutoff";
            const int value     = (static_cast<int> (program[volume ? "volume" : "cutoff"]) + 3) % 128;
            const auto update   = object ({ { pointer, value } });
            if (const auto patched = scope::applyJsonPointers (program, update))
                resource->value.getDynamicObject ()->setProperty (sub.resId, *patched);
            subscriptionMessage (sub, scope::PeCommand::partial, text (update), at);
            return false;
        }
        if (resource->name == "CurrentMode")
        {
            resource->value = kModes[(kModes.indexOf (resource->value.toString ()) + 1) % kModes.size ()];
            subscriptionMessage (sub, scope::PeCommand::full, text (resource->value), at);
            return false;
        }
        // X-PatchNames: too big for an update in one chunk, so the subscriber is told to read it again
        if (auto* names = resource->value.getArray (); names != nullptr && !names->isEmpty ())
        {
            const int index = change % names->size ();
            names->set (index, names->getReference (index).toString () + " *");
        }
        subscriptionMessage (sub, scope::PeCommand::notify, {}, at);
        if (sub.changes < kPatchNamesNotifies)
            return false;
        subscriptionMessage (sub, scope::PeCommand::end, {}, at, "responder");
        return true;
    }

    SyntheticDevice& device;
    std::vector<Profile> profiles;
    std::vector<Resource> resources;
    std::vector<Subscription> subscriptions;
    int nextSubscribeId { 1 };
    int nextRequestId { 0 };
};

namespace
{
class StreamSide : public scope::PacketHandler
{
public:
    explicit StreamSide (SyntheticDevice::Responder& r)
    : responder { r }
    {
    }

protected:
    HandlerResult onEndpointDiscovery (const scope::EndpointDiscovery& d) override { return responder.endpointDiscovery (d); }
    HandlerResult onFunctionBlockDiscovery (const scope::FunctionBlockDiscovery& d) override
    {
        return responder.functionBlockDiscovery (d);
    }

private:
    SyntheticDevice::Responder& responder;
};

class MessageSide : public scope::MessageHandler
{
public:
    explicit MessageSide (SyntheticDevice::Responder& r)
    : responder { r }
    {
    }

protected:
    HandlerResult onPeMessage (const scope::PeMessage& m) override { return responder.peMessage (m); }

private:
    SyntheticDevice::Responder& responder;
};

class CiSide : public scope::CiHandler
{
public:
    explicit CiSide (SyntheticDevice::Responder& r)
    : responder { r }
    {
    }

protected:
    HandlerResult onCiDiscoveryInquiry (const scope::CiDiscoveryInquiry& m) override { return responder.discoveryInquiry (m); }
    HandlerResult onCiDiscoveryReply (const scope::CiDiscoveryReply& m) override { return responder.discoveryReply (m); }
    HandlerResult onCiPeCapabilitiesInquiry (const scope::CiPeCapabilitiesInquiry& m) override
    {
        return responder.peCapabilitiesInquiry (m);
    }
    HandlerResult onCiProfileInquiry (const scope::CiProfileInquiry& m) override { return responder.profileInquiry (m); }
    HandlerResult onCiProfileSetOn (const scope::CiProfileSetOn& m) override { return responder.setProfile (m, true); }
    HandlerResult onCiProfileSetOff (const scope::CiProfileSetOff& m) override { return responder.setProfile (m, false); }

private:
    SyntheticDevice::Responder& responder;
};
} // namespace

SyntheticDevice::SyntheticDevice (int muid)
: deviceMuid { muid != 0 ? muid : scope::randomMuid () }
, responder { std::make_unique<Responder> (*this) }
{
    dispatcher = std::make_unique<scope::Dispatcher> (std::make_unique<StreamSide> (*responder),
                                                      std::make_unique<MessageSide> (*responder),
                                                      std::make_unique<CiSide> (*responder));
}

SyntheticDevice::~SyntheticDevice () = default;

void SyntheticDevice::receive (std::span<const scope::Packet> packets, double at)
{
    responder->runClock (at);
    responder->now = at;
    for (auto p : packets)
    {
        p.direction     = scope::Direction::rx;
        p.endpointIndex = 0;
        ingest.receive (p);
    }
    for (next = std::max (next, log.firstSequence ()); next < log.endSequence (); ++next)
        dispatcher->dispatch (log, next);
}

std::vector<scope::Packet> SyntheticDevice::take (double at)
{
    responder->runClock (at);
    std::stable_sort (outbox.begin (), outbox.end (), [] (const auto& a, const auto& b) { return a.first < b.first; });
    std::vector<scope::Packet> due;
    while (!outbox.empty () && outbox.front ().first <= at)
    {
        due.push_back (outbox.front ().second);
        outbox.pop_front ();
    }
    return due;
}

void SyntheticDevice::restart (int newMuid)
{
    const int oldMuid = deviceMuid;
    deviceMuid        = newMuid != 0 ? newMuid : scope::randomMuid ();
    outbox.clear ();
    responder->reset ();
    responder->announceRestart (oldMuid);
}

void SyntheticDevice::queue (std::span<const scope::Packet> packets, double due)
{
    for (const auto& p : packets)
        outbox.emplace_back (due, p);
}

#if RUN_UNIT_TESTS
#include "test/test_SyntheticDevice.inl"
#endif

#endif // JUCE_DEBUG
