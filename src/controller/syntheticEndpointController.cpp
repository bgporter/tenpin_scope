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

#include "syntheticEndpointController.h"

#include "midi/ci/discovery.h"
#include "midi/ci/management.h"
#include "midi/ci/processInquiry.h"
#include "midi/ci/profile.h"
#include "midi/ci/management.h"
#include "midi/ci/peMessage.h"
#include "midi/ci/propertyExchange.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/utility.h"


SyntheticEndpointController::SyntheticEndpointController (const MidiProperties& mp,
                                                           const juce::String& name,
                                                           AppContext& ac, CaptureClock& theClock,
                                                           std::function<void ()> flushReceived)
: midiProperties { mp }
, midiEndpointProperties { juce::ump::EndpointId {} }
, runtimeContext { ac }
, capture { ac.capture }
, endpointIndex { ac.capture->addEndpoint (name.toStdString ()) }
, clock { theClock }
, sendPath { capture->ingest, theClock, endpointIndex,
             { [] (std::span<const scope::Packet>) { return true; }, // no output: sends are dropped
               [this] { return midiProperties.pause.get () || midiEndpointProperties.pause.get (); },
               std::move (flushReceived), nullptr } }
{
    midiEndpointProperties.name         = name;
    midiEndpointProperties.isInputAlive = true;
    midiEndpointProperties.isSynthetic  = true;
    midiProperties.endpoints.append (&midiEndpointProperties);
    midiEndpointProperties.endpointIndex = endpointIndex;

    midiEndpointProperties.playRequested.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            if (midiEndpointProperties.playRequested.get ())
                startPlayback ();
        });

    buildDefaultEventList ();
}

void SyntheticEndpointController::startPlayback ()
{
    if (eventList.eventList.empty ())
        return;
    nextEventIndex = 0;
    nextFireTimeMs = juce::Time::currentTimeMillis () + eventList.eventList[0].deltaTimeMs;
    playing        = true;
    midiEndpointProperties.playRequested = false;
}

void SyntheticEndpointController::processPackets ()
{
    if (!playing || processing)
        return;
    const juce::ScopedValueSetter<bool> guard { processing, true };

    const auto nowMs = juce::Time::currentTimeMillis ();
    while (playing && nowMs >= nextFireTimeMs)
    {
        const double elapsed = clock.elapsed (juce::Time::getMillisecondCounterHiRes () * 0.001);

        auto& entry = eventList.eventList[nextEventIndex];
        auto packet          = entry.packet;
        packet.timestamp     = elapsed;
        packet.endpointIndex = endpointIndex;
        if (!midiProperties.pause.get () && !midiEndpointProperties.pause.get ())
            capture->ingest.receive (packet);

        ++nextEventIndex;
        if (nextEventIndex >= eventList.eventList.size ())
        {
            playing = false;
            break;
        }
        nextFireTimeMs += eventList.eventList[nextEventIndex].deltaTimeMs;
    }
}

void SyntheticEndpointController::buildDefaultEventList ()
{
    addUtilityEvents ();
    addSystemCommonEvents ();
    addSysex7Events ();
    addSysex8Events ();
    addMixedDataSetEvents ();
    addFlexDataEvents ();
    addFlexDataTextEvents ();
    addMidi1Events ();
    addMidi2Events ();
    addStreamEvents ();
    addCiPeCapabilitiesEvents ();
    addCiPeGetPropertyDataEvents ();
    addCiPeSetPropertyDataEvents ();
    addCiPeSubscriptionEvents ();
    addCiPeNotifyEvent ();
    addCiPeChunkedEvents ();
    addCiProcessInquiryEvents ();
    addCiProfileEvents ();
    addCiProfileSetEvents ();
    addCiProfileEnabledDisabledEvents ();
    addCiProfileReportEvents ();
    addCiProfileDetailsEvents ();
    addCiProfileSpecificDataEvent ();
    addCiDiscoveryEvents ();
    addCiEndpointEvents ();
    addCiInvalidateMuidEvent ();
    addCiNakEvent ();
    addCiAckEvent ();
}

void SyntheticEndpointController::addUtilityEvents ()
{
    eventList.addEvent (100, scope::NoOp ());
    eventList.addEvent (100, scope::JrClock (480));
    eventList.addEvent (100, scope::JrTimestamp (960));
    eventList.addEvent (100, scope::DeltaTicksPerQuarter (480));
    eventList.addEvent (100, scope::DeltaTicksSinceLast (240));
}

void SyntheticEndpointController::addSystemCommonEvents ()
{
    eventList.addEvent (100, scope::MidiTimeCode       (1, MtcMessageType::secondsCountMsb, 9));
    eventList.addEvent (100, scope::SongPositionPointer (1, MidiWord { 1024 }));
    eventList.addEvent (100, scope::SongSelect          (1, MidiByte { 3 }));
    eventList.addEvent (100, scope::TuneRequest         (1));
    eventList.addEvent (100, scope::TimingClock         (1));
    eventList.addEvent (100, scope::Start               (1));
    eventList.addEvent (100, scope::Continue            (1));
    eventList.addEvent (100, scope::Stop                (1));
    eventList.addEvent (100, scope::ActiveSensing       (1));
    eventList.addEvent (100, scope::SystemReset         (1));
}

void SyntheticEndpointController::addSysex7Events ()
{
    // Complete messages: varying byte counts
    eventList.addEvent (100, scope::Sysex7 (1, SysexStatus::complete, 0));
    eventList.addEvent (100, scope::Sysex7 (1, SysexStatus::complete, 1, 0x41));
    eventList.addEvent (100, scope::Sysex7 (1, SysexStatus::complete, 3, 0x7E, 0x7F, 0x06));
    eventList.addEvent (100, scope::Sysex7 (1, SysexStatus::complete, 6, 0x7E, 0x7F, 0x09, 0x01, 0x00, 0x00));

    // Multi-packet: 16-byte payload split across start / continue / end
    eventList.addEvent (100, scope::Sysex7 (1, SysexStatus::start,     6, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00));
    eventList.addEvent (100, scope::Sysex7 (1, SysexStatus::continue_, 6, 0x00, 0x7F, 0x00, 0x00, 0x41, 0x00));
    eventList.addEvent (100, scope::Sysex7 (1, SysexStatus::end,       4, 0x01, 0x02, 0x03, 0x00));

    // Factory: 20-byte payload auto-sliced into start / continue / continue / end
    const uint8_t payload[] = {
        0x7E, 0x7F, 0x06, 0x01,              // Universal Non-Realtime: Identity Request
        0x41, 0x10, 0x42, 0x12, 0x40, 0x00,  // Roland GS header
        0x00, 0x7F, 0x00, 0x00, 0x41, 0x00,  // GS parameter data
        0x01, 0x02, 0x03, 0x00               // trailing bytes
    };
    addPackets (scope::makeSysex7Packets (1, std::span (payload)));
}

void SyntheticEndpointController::addSysex8Events ()
{
    // Complete messages: empty (stream ID only), small, and full 13-byte
    eventList.addEvent (100, scope::Sysex8 (1, SysexStatus::complete, 0x01, std::span<const uint8_t> {}));
    const uint8_t threeBytes[] = { 0x41, 0x10, 0x42 };
    eventList.addEvent (100, scope::Sysex8 (1, SysexStatus::complete, 0x01, std::span (threeBytes)));
    const uint8_t fullPacket[] = { 0xFF, 0x80, 0xC0, 0xA0, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09 };
    eventList.addEvent (100, scope::Sysex8 (1, SysexStatus::complete, 0x01, std::span (fullPacket)));

    // Hand-built multi-packet sequence (stream ID 0x02)
    const uint8_t startBytes[]    = { 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xFE, 0xDC, 0xBA, 0x98 };
    const uint8_t continueBytes[] = { 0x76, 0x54, 0x32, 0x10, 0xFF, 0xEE, 0xDD, 0xCC, 0xBB, 0xAA, 0x99, 0x88, 0x77 };
    const uint8_t endBytes[]      = { 0x01, 0x02, 0x03 };
    eventList.addEvent (100, scope::Sysex8 (1, SysexStatus::start,     0x02, std::span (startBytes)));
    eventList.addEvent (100, scope::Sysex8 (1, SysexStatus::continue_, 0x02, std::span (continueBytes)));
    eventList.addEvent (100, scope::Sysex8 (1, SysexStatus::end,       0x02, std::span (endBytes)));

    // Special early-termination end packets
    eventList.addEvent (100, scope::Sysex8 (1, 0x03, scope::Sysex8EndType::valid));
    eventList.addEvent (100, scope::Sysex8 (1, 0x03, scope::Sysex8EndType::unknown));

    // Factory: 30-byte payload auto-sliced into start / continue / end (stream ID 0x04)
    const uint8_t payload[] = {
        0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0x00, 0x01, 0x02, 0x03,
        0xFF, 0xEE, 0xDD, 0xCC, 0xBB, 0xAA, 0x99, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33,
        0x22, 0x11, 0x00, 0xAB
    };
    addPackets (scope::makeSysex8Packets (1, 0x04, std::span (payload)));
}

void SyntheticEndpointController::addFlexDataTextEvents ()
{
    auto addText = [this] (FlexDataStatusBank bank, int status, std::string_view text)
    { addPackets (scope::makeFlexDataTextPackets (1, bank, status, text)); };

    // Short — fits in one complete packet
    addText (FlexDataStatusBank::metadataText, static_cast<int> (MetadataTextStatus::composerName), "J.S. Bach");

    // Longer — spans three packets (start / continue / end); 26 chars = 12+12+2
    addText (FlexDataStatusBank::metadataText, static_cast<int> (MetadataTextStatus::compositionName),
                          "Brandenburg Concerto No. 3");

    // Arranger — single packet
    addText (FlexDataStatusBank::metadataText, static_cast<int> (MetadataTextStatus::arrangerName), "Ravel");

    // Performance text — single packet
    addText (FlexDataStatusBank::performanceText, static_cast<int> (PerformanceTextStatus::lyrics), "Twinkle");
}

void SyntheticEndpointController::addMidi1Events ()
{
    eventList.addEvent (500, scope::Midi1NoteOn          (1, 1, 60, 100));
    eventList.addEvent (250, scope::Midi1NoteOff         (1, 1, 60, 0));
    eventList.addEvent (100, scope::Midi1ControlChange   (1, 1, 7, 100));
    eventList.addEvent (100, scope::Midi1PitchBend       (1, 1, MidiWord { 12288 }));
    eventList.addEvent (100, scope::Midi1PitchBend       (1, 1, MidiWord { 8192 }));
    eventList.addEvent (150, scope::Midi1PolyPressure    (1, 1, 60, 64));
    eventList.addEvent (150, scope::Midi1ChannelPressure (1, 1, 80));
    eventList.addEvent (150, scope::Midi1ProgramChange   (1, 1, 42));
}

void SyntheticEndpointController::addFlexDataEvents ()
{
    eventList.addEvent (100, scope::SetTempo (1, 120.0));
    eventList.addEvent (100, scope::SetTempo (1, 93.5));
    eventList.addEvent (100, scope::SetTimeSignature (1, 4, 2, 8));    // 4/4, 8 x 1/32nd notes
    eventList.addEvent (100, scope::SetTimeSignature (1, 6, 3, 8));    // 6/8, 8 x 1/32nd notes
    eventList.addEvent (100, scope::SetMetronome (1, 24, 4, 0, 0, 2, 0));  // 4/4: 24 clocks/click, 4-beat accent, 2 subdivisions
    eventList.addEvent (100, scope::SetMetronome (1, 12, 3, 2, 0, 3, 0));  // 5/4 (3+2), 12 clocks/click, 3 subdivisions
    eventList.addEvent (100, scope::SetKeySignature (1,  0, TonicNote::c));  // C major
    eventList.addEvent (100, scope::SetKeySignature (1,  1, TonicNote::g));  // G major (1 sharp)
    eventList.addEvent (100, scope::SetKeySignature (1, -1, TonicNote::f));  // F major (1 flat)
    eventList.addEvent (100, scope::SetKeySignature (1, -8, TonicNote::unknown));  // unknown key

    // No chord (clear)
    eventList.addEvent (100, scope::SetChord (1, 0, TonicNote::unknown, ChordType::noChord));
    // Bb Minor (spec example)
    eventList.addEvent (100, scope::SetChord (1, -1, TonicNote::b, ChordType::minor));
    // D Major / F# bass (spec example)
    {
        scope::SetChord e (1, 0, TonicNote::d, ChordType::major);
        e.bassSharpsFlats (1);
        e.bassNote (TonicNote::f);
        eventList.addEvent (100, e);
    }
    // C Major 7th with raised 11th (spec example CMaj7#11)
    {
        scope::SetChord e (1, 0, TonicNote::c, ChordType::major7th);
        e.alter1Type (AlterationType::raise);
        e.alter1Degree (11);
        eventList.addEvent (100, e);
    }
}

void SyntheticEndpointController::addMidi2Events ()
{
    eventList.addEvent (1000, scope::Midi2NoteOn  (1, 1, 62, MidiUnipolarFloat (0.8f)));
    eventList.addEvent (250,  scope::Midi2NoteOff (1, 1, 62, MidiUnipolarFloat (0.25f)));
}

void SyntheticEndpointController::addStreamEvents ()
{
    // Endpoint Discovery — request all notification types
    eventList.addEvent (100, scope::EndpointDiscovery (1, 1, true, true, true, true, true));

    // Endpoint Info — 2 static function blocks, supports both MIDI 1.0 and 2.0
    eventList.addEvent (100, scope::EndpointInfoNotification (1, 1, true, 2, true, true, false, false));

    // Device Identity — Yamaha (0x43), family 5, model 3, revision 1.0.0.0
    eventList.addEvent (100, scope::DeviceIdentityNotification (0x43, 0, 0,
                                                               MidiWord (5), MidiWord (3),
                                                               1, 0, 0, 0));

    // Endpoint name (fits one packet) and product instance ID
    addPackets (scope::makeStreamTextPackets (StreamStatus::endpointNameNotification, 0, "Synth Piano"));
    addPackets (scope::makeStreamTextPackets (StreamStatus::productInstanceId, 0, "SN20250401"));

    // Stream configuration — request MIDI 2.0, no JR timestamps; device confirms
    eventList.addEvent (100, scope::StreamConfigurationRequest      (2, false, false));
    eventList.addEvent (100, scope::StreamConfigurationNotification (2, false, false));

    // Function Block Discovery — all blocks, request info and name for each
    eventList.addEvent (100, scope::FunctionBlockDiscovery (0xFF, true, true));

    // Function Block 0: Keys — bidirectional, MIDI 2.0, group 0, 16 SysEx8 streams
    //   uiHint=3 (sender+receiver), midi1=0 (no restriction), direction=3 (bidirectional)
    eventList.addEvent (100, scope::FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 16, 16));

    // Function Block 1: Pads — input only, MIDI 2.0, group 1, 8 SysEx8 streams
    //   uiHint=2 (sender), midi1=0, direction=1 (input to MIDI device)
    eventList.addEvent (100, scope::FunctionBlockInfoNotification (true, 1, 2, 0, 1, 1, 1, 16, 8));

    // Function block names
    addPackets (scope::makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 0, "Keys"));
    addPackets (scope::makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 1, "Pads"));

    // Clip markers
    eventList.addEvent (100, scope::StartOfClip ());
    eventList.addEvent (100, scope::EndOfClip   ());
}

namespace
{
constexpr int ciGroup       = 1;
constexpr int initiatorMuid = 0x01234567;
constexpr int responderMuid = 0x0654321;
constexpr int ciFormat      = scope::ciMessageFormatLatest;
const scope::ProfileId pianoProfile { 0x7E, 0x00, 0x21, 0x01, 0x01 }; // Standard Piano profile
} // namespace

void SyntheticEndpointController::addCiMessage (const std::vector<uint8_t>& bytes)
{
    addPackets (scope::makeSysex7Packets (ciGroup, bytes));
}

void SyntheticEndpointController::addCiPeCapabilitiesEvents ()
{
    // Initiator asks responder about PE capabilities (v2: major=1, minor=0)
    addCiMessage (scope::CiPeCapabilitiesInquiry::make (ciFormat, initiatorMuid, responderMuid, 3, 1, 0));
    // Responder reports it supports 2 simultaneous requests, same PE version
    addCiMessage (scope::CiPeCapabilitiesReply::make (ciFormat, responderMuid, initiatorMuid, 2, 1, 0));
}

void SyntheticEndpointController::addCiPeGetPropertyDataEvents ()
{
    // Inquiry: request the value of the "X-DeviceName" resource
    addCiMessage (scope::CiPeGetPropertyDataInquiry::make (ciFormat, initiatorMuid, responderMuid, 1,
                                                           R"({"resource":"X-DeviceName"})"));
    // Reply: property value is "Synth Piano"
    addCiMessage (scope::CiPeGetPropertyDataReply::make (ciFormat, responderMuid, initiatorMuid, 1,
                                                         R"({"status":200})", 1, 1, R"("Synth Piano")"));
}

void SyntheticEndpointController::addCiPeSetPropertyDataEvents ()
{
    // Inquiry: write a new value to "X-DeviceName"
    addCiMessage (scope::CiPeSetPropertyDataInquiry::make (ciFormat, initiatorMuid, responderMuid, 2,
                                                           R"({"resource":"X-DeviceName","command":"full"})", 1,
                                                           1, R"("Grand Piano")"));
    // Reply: status 200 OK, no property data
    addCiMessage (
        scope::CiPeSetPropertyDataReply::make (ciFormat, responderMuid, initiatorMuid, 2, R"({"status":200})"));
}

void SyntheticEndpointController::addCiPeSubscriptionEvents ()
{
    // Inquiry: subscribe to "X-State" property updates
    addCiMessage (scope::CiPeSubscriptionInquiry::make (ciFormat, initiatorMuid, responderMuid, 3,
                                                        R"({"resource":"X-State","command":"start"})", 1, 1, {}));
    // Reply: subscription confirmed, current value included
    addCiMessage (scope::CiPeSubscriptionReply::make (ciFormat, responderMuid, initiatorMuid, 3,
                                                      R"({"status":200,"command":"start"})", 1, 1,
                                                      R"({"active":true})"));
}

void SyntheticEndpointController::addCiPeNotifyEvent ()
{
    // Notify (0x3F) is deprecated; emitted here only to exercise legacy-device parsing.
    // 144 = 0x90, an example error code
    addCiMessage (scope::CiPeNotify::make (ciFormat, responderMuid, initiatorMuid, 1, R"({"status":144})", 1, 1, {}));
}

void SyntheticEndpointController::addCiPeChunkedEvents ()
{
    using namespace scope;
    const auto getReply = [] (int requestId)
    {
        return PeAddress { CiType::peGetPropertyDataReply, ciFormat, CiDeviceId::functionBlock, responderMuid,
                           initiatorMuid, requestId };
    };
    const auto chunksOf = [] (const PeAddress& address, std::string_view header, std::string_view body,
                              PeEncoding encoding, int maxChunkBytes)
    {
        const auto payload = PeMessage::make (header, body, encoding);
        return splitPeChunks (PeMessage { 0, address, payload }, maxChunkBytes);
    };

    // A ResourceList reply in 3 chunks
    addCiMessage (CiPeGetPropertyDataInquiry::make (ciFormat, initiatorMuid, responderMuid, 10,
                                                    R"({"resource":"ResourceList"})"));
    const std::string resourceList {
        R"([{"resource":"DeviceInfo"},{"resource":"ChannelList"},{"resource":"JSONSchema"},)"
        R"({"resource":"X-DeviceName","canSet":"full"},{"resource":"X-State","canSubscribe":true}])"
    };
    for (const auto& chunk : chunksOf (getReply (10), R"({"status":200})", resourceList, PeEncoding::ascii, 64))
        addCiMessage (chunk);

    // A zlib-compressed, Mcoded7-encoded ChannelList reply in 2 chunks
    addCiMessage (CiPeGetPropertyDataInquiry::make (ciFormat, initiatorMuid, responderMuid, 11,
                                                    R"({"resource":"ChannelList","mutualEncoding":"zlib+Mcoded7"})"));
    std::string channelList { "[" };
    for (int ch = 1; ch <= 16; ++ch)
        channelList += (ch > 1 ? "," : "") + std::string (R"({"title":"Channel )") + std::to_string (ch)
                       + R"(","channel":)" + std::to_string (ch) + "}";
    channelList += "]";
    const auto zlibChunks = chunksOf (getReply (11), R"({"status":200,"mutualEncoding":"zlib+Mcoded7"})",
                                      channelList, PeEncoding::zlibMcoded7, 48);
    for (const auto& chunk : zlibChunks)
        addCiMessage (chunk);

    // Two replies whose chunks arrive interleaved
    const auto a = chunksOf (getReply (12), R"({"status":200})", R"({"manufacturer":"Tetrakite","family":"Scope"})",
                             PeEncoding::ascii, 20);
    const auto b = chunksOf (getReply (13), R"({"status":200})", R"("Synth Piano, layered with strings")",
                             PeEncoding::ascii, 20);
    for (size_t i = 0; i < std::max (a.size (), b.size ()); ++i)
    {
        if (i < a.size ())
            addCiMessage (a[i]);
        if (i < b.size ())
            addCiMessage (b[i]);
    }

    // A reply whose sender did not know the number of chunks until the last one
    const auto unknown = [] (std::string_view header, int total, int number, std::string_view data)
    {
        return CiPeGetPropertyDataReply::make (ciFormat, responderMuid, initiatorMuid, 14, header, total, number,
                                               data);
    };
    addCiMessage (unknown (R"({"status":200})", 0, 1, R"({"active":true,)"));
    addCiMessage (unknown ({}, 0, 2, R"("volume":100,)"));
    addCiMessage (unknown ({}, 3, 3, R"("pan":64})"));

    // A reply the initiator ends with NAK Terminate after its first chunk
    addCiMessage (CiPeGetPropertyDataReply::make (ciFormat, responderMuid, initiatorMuid, 15, R"({"status":200})",
                                                  3, 1, R"({"truncated":)"));
    addCiMessage (CiNak::make (ciFormat, initiatorMuid, responderMuid, CiType::peGetPropertyDataInquiry,
                               CiNakStatus::responderTerminates, 0x01, { 15, 0, 0, 0, 0 }, "Initiator stopped"));
}

void SyntheticEndpointController::addCiProcessInquiryEvents ()
{
    using namespace scope;
    // Initiator asks which Process Inquiry features the responder supports; it supports MIDI Message Report
    addCiMessage (CiPiCapabilitiesInquiry::make (ciFormat, initiatorMuid, responderMuid));
    addCiMessage (CiPiCapabilitiesReply::make (ciFormat, responderMuid, initiatorMuid, CiPiFeature::messageReport));

    // Initiator asks for the non-default CC, Program Change and Note state on channel 1 (device ID 0x00)
    constexpr int channel1 = 0x00;
    const CiPiMessageBitmaps requested { 0, 0, CiPiChannel::controlChange | CiPiChannel::programChange,
                                         CiPiNote::notes };
    addCiMessage (CiPiMessageReportInquiry::make (ciFormat, initiatorMuid, responderMuid, channel1,
                                                  CiPiDataControl::nonDefault, requested));

    // Responder will report CC and Program Change, but not notes
    const CiPiMessageBitmaps reported { 0, 0, CiPiChannel::controlChange | CiPiChannel::programChange, 0 };
    addCiMessage (CiPiMessageReportReply::make (ciFormat, responderMuid, initiatorMuid, channel1, reported));

    // The report itself: ordinary channel voice messages carrying the current values
    eventList.addEvent (100, Midi2ControlChange (ciGroup, 1, 7, MidiUnipolarFloat (0.6f)));
    eventList.addEvent (100, Midi2ControlChange (ciGroup, 1, 74, MidiUnipolarFloat (0.25f)));
    eventList.addEvent (100, Midi2ProgramChange (ciGroup, 1, 0, 5));

    addCiMessage (CiPiMessageReportEnd::make (ciFormat, responderMuid, initiatorMuid, channel1));
}

void SyntheticEndpointController::addCiProfileEvents ()
{
    // Inquiry: initiator asks responder which profiles it supports
    addCiMessage (scope::CiProfileInquiry::make (ciFormat, initiatorMuid, responderMuid));

    // Reply: two enabled profiles (one standard, one manufacturer), one disabled
    const std::vector<scope::ProfileId> enabled {
        { 0x7E, 0x00, 0x21, 0x01, 0x01 }, // Standard: Piano (bank 0, #0x21, v1, lvl1)
        { 0x41, 0x00, 0x00, 0x01, 0x00 }, // Manufacturer: Roland
    };
    const std::vector<scope::ProfileId> disabled {
        { 0x7E, 0x00, 0x24, 0x01, 0x01 }, // Standard: Drawbar Organ (bank 0, #0x24, v1, lvl1)
    };
    addCiMessage (scope::CiProfileInquiryReply::make (ciFormat, responderMuid, initiatorMuid, enabled, disabled));
}

void SyntheticEndpointController::addCiProfileSetEvents ()
{
    // Initiator enables the Piano profile on 2 channels, then disables it
    addCiMessage (scope::CiProfileSetOn::make (ciFormat, initiatorMuid, responderMuid, pianoProfile, 2));
    addCiMessage (scope::CiProfileSetOff::make (ciFormat, initiatorMuid, responderMuid, pianoProfile));
}

void SyntheticEndpointController::addCiProfileDetailsEvents ()
{
    // Inquiry: initiator asks for registered target data (0x01)
    addCiMessage (scope::CiProfileDetailsInquiry::make (ciFormat, initiatorMuid, responderMuid, pianoProfile, 0x01));
    // Reply: responder provides 4 bytes of target data
    const std::vector<uint8_t> data { 0x01, 0x00, 0x10, 0x00 };
    addCiMessage (scope::CiProfileDetailsInquiryReply::make (responderMuid, initiatorMuid, pianoProfile, 0x01, data));
}

void SyntheticEndpointController::addCiProfileEnabledDisabledEvents ()
{
    // Responder reports the Piano profile enabled on 2 channels, then disabled on them
    addCiMessage (scope::CiProfileEnabled::make (ciFormat, responderMuid, pianoProfile, 2));
    addCiMessage (scope::CiProfileDisabled::make (ciFormat, responderMuid, pianoProfile, 2));
}

void SyntheticEndpointController::addCiProfileReportEvents ()
{
    // Responder announces a newly available standard profile, and one it no longer supports.
    addCiMessage (scope::CiProfileAdded::make (ciFormat, responderMuid, { 0x7E, 0x00, 0x2B, 0x01, 0x01 }));
    addCiMessage (scope::CiProfileRemoved::make (ciFormat, responderMuid, pianoProfile));
}

void SyntheticEndpointController::addCiProfileSpecificDataEvent ()
{
    const std::vector<uint8_t> data { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 };
    addCiMessage (scope::CiProfileSpecificData::make (ciFormat, initiatorMuid, responderMuid, pianoProfile, data));
}

void SyntheticEndpointController::addCiDiscoveryEvents ()
{
    const int categories = scope::CiCategory::profileConfiguration | scope::CiCategory::propertyExchange;

    // Inquiry — broadcast. Roland, family 0x42, model 0x12, revision 1.2.0.0
    const scope::CiDeviceIdentity initiator { { 0x41, 0x00, 0x00 }, 0x42, 0x12, { 1, 2, 0, 0 } };
    addCiMessage (scope::CiDiscoveryInquiry::make (ciFormat, initiatorMuid, initiator, categories, 512));

    // Reply — unicast back to the initiator, revision 3.1.0.0
    const scope::CiDeviceIdentity responder { { 0x41, 0x00, 0x00 }, 0x42, 0x12, { 3, 1, 0, 0 } };
    addCiMessage (
        scope::CiDiscoveryReply::make (ciFormat, responderMuid, initiatorMuid, responder, categories, 512));
}

void SyntheticEndpointController::addCiEndpointEvents ()
{
    constexpr int productInstanceId = 0x00;
    // Inquiry: initiator asks responder for its Product Instance ID
    addCiMessage (scope::CiEndpointInquiry::make (ciFormat, initiatorMuid, responderMuid, productInstanceId));
    // Reply: responder provides its Product Instance ID
    addCiMessage (scope::CiEndpointReply::make (ciFormat, responderMuid, initiatorMuid, productInstanceId,
                                                "SN20250401-SYNTH"));
}

void SyntheticEndpointController::addCiInvalidateMuidEvent ()
{
    addCiMessage (scope::CiInvalidateMuid::make (ciFormat, initiatorMuid, responderMuid));
}

void SyntheticEndpointController::addCiNakEvent ()
{
    // NAK from responder: Discovery is not supported.
    addCiMessage (scope::CiNak::make (ciFormat, responderMuid, initiatorMuid, scope::CiType::discoveryInquiry,
                                      scope::CiNakStatus::messageNotSupported, 0, {},
                                      "Discovery not supported on this device"));
}

void SyntheticEndpointController::addCiAckEvent ()
{
    // ACK from responder confirming the Discovery Inquiry was received.
    addCiMessage (scope::CiAck::make (ciFormat, responderMuid, initiatorMuid, scope::CiType::discoveryInquiry,
                                      scope::CiAckStatus::ack, 0, {}, "Discovery acknowledged"));
}

void SyntheticEndpointController::addMixedDataSetEvents ()
{
    // Hand-constructed: header + 2 payloads (20 bytes total, MDS ID 1)
    const uint8_t p1[] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                            0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E };
    const uint8_t p2[] = { 0x0F, 0x10, 0x11, 0x12, 0x13 };
    // totalBytes = 14 + 5 = 19, 2 payload packets
    eventList.addEvent (100, scope::MixedDataSetHeader  (1, 1, 19, 2, 1, 0x0041, 0x0010, 0x01, 0x01));
    eventList.addEvent (100, scope::MixedDataSetPayload (1, 1, std::span (p1)));
    eventList.addEvent (100, scope::MixedDataSetPayload (1, 1, std::span (p2)));

    // Factory: 30-byte payload → 1 header + 3 payloads (last has 2 bytes), MDS ID 2
    const uint8_t payload[] = {
        0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xFF, 0xFE, 0xFD, 0xFC, 0xFB,
        0xFA, 0xF9, 0xF8, 0xF7, 0xF6, 0xF5, 0xF4, 0xF3, 0xF2, 0xF1, 0xF0, 0xEF, 0xEE, 0xED,
        0xEC, 0xEB
    };
    addPackets (scope::makeMixedDataSetPackets (1, 2, 0x0041, 0x0010, 0x02, 0x03, std::span (payload)));
}

void SyntheticEndpointController::updateCounts ()
{
    const auto counts              = capture->ingest.counts (endpointIndex);
    midiEndpointProperties.rxCount = static_cast<int> (counts.received);
    midiEndpointProperties.txCount = static_cast<int> (counts.transmitted);
}
