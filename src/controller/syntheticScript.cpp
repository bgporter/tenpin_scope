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

#include "syntheticScript.h"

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

namespace
{
/// Builds the script one family at a time.
class ScriptBuilder
{
public:
    std::vector<ScriptEvent> events;

    void build ();

private:
    void addUtilityEvents ();
    void addSystemCommonEvents ();
    void addSysex7Events ();
    void addSysex8Events ();
    void addFlexDataTextEvents ();
    void addMidi1Events ();
    void addFlexDataEvents ();
    void addMidi2Events ();
    void addStreamEvents ();
    void addCiMessage (const std::vector<uint8_t>& bytes);
    void addCiPeCapabilitiesEvents ();
    void addCiPeGetPropertyDataEvents ();
    void addCiPeSetPropertyDataEvents ();
    void addCiPeSubscriptionEvents ();
    void addCiPeNotifyEvent ();
    void addCiPeChunkedEvents ();
    void addCiProcessInquiryEvents ();
    void addCiProfileEvents ();
    void addCiProfileSetEvents ();
    void addCiProfileDetailsEvents ();
    void addCiProfileEnabledDisabledEvents ();
    void addCiProfileReportEvents ();
    void addCiProfileSpecificDataEvent ();
    void addCiDiscoveryEvents ();
    void addCiEndpointEvents ();
    void addCiInvalidateMuidEvent ();
    void addCiNakEvent ();
    void addCiAckEvent ();
    void addMixedDataSetEvents ();
    void addSpecProblemEvents ();

    void addEvent (uint32_t deltaTimeMs, const scope::Packet& packet) { events.push_back ({ deltaTimeMs, packet }); }
    template <typename PacketRange> void addPackets (const PacketRange& packets)
    {
        for (const auto& p : packets)
            addEvent (100, p);
    }
};
} // namespace

std::vector<ScriptEvent> syntheticScript ()
{
    ScriptBuilder builder;
    builder.build ();
    return std::move (builder.events);
}

void ScriptBuilder::build ()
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
    addSpecProblemEvents ();
}

void ScriptBuilder::addUtilityEvents ()
{
    addEvent (100, scope::NoOp ());
    addEvent (100, scope::JrClock (480));
    addEvent (100, scope::JrTimestamp (960));
    addEvent (100, scope::DeltaTicksPerQuarter (480));
    addEvent (100, scope::DeltaTicksSinceLast (240));
}

void ScriptBuilder::addSystemCommonEvents ()
{
    addEvent (100, scope::MidiTimeCode       (1, MtcMessageType::secondsCountMsb, 9));
    addEvent (100, scope::SongPositionPointer (1, MidiWord { 1024 }));
    addEvent (100, scope::SongSelect          (1, MidiByte { 3 }));
    addEvent (100, scope::TuneRequest         (1));
    addEvent (100, scope::TimingClock         (1));
    addEvent (100, scope::Start               (1));
    addEvent (100, scope::Continue            (1));
    addEvent (100, scope::Stop                (1));
    addEvent (100, scope::ActiveSensing       (1));
    addEvent (100, scope::SystemReset         (1));
}

void ScriptBuilder::addSysex7Events ()
{
    // Complete messages: varying byte counts
    addEvent (100, scope::Sysex7 (1, SysexStatus::complete, 0));
    addEvent (100, scope::Sysex7 (1, SysexStatus::complete, 1, 0x41));
    addEvent (100, scope::Sysex7 (1, SysexStatus::complete, 3, 0x7E, 0x7F, 0x06));
    addEvent (100, scope::Sysex7 (1, SysexStatus::complete, 6, 0x7E, 0x7F, 0x09, 0x01, 0x00, 0x00));

    // Multi-packet: 16-byte payload split across start / continue / end
    addEvent (100, scope::Sysex7 (1, SysexStatus::start,     6, 0x41, 0x10, 0x42, 0x12, 0x40, 0x00));
    addEvent (100, scope::Sysex7 (1, SysexStatus::continue_, 6, 0x00, 0x7F, 0x00, 0x00, 0x41, 0x00));
    addEvent (100, scope::Sysex7 (1, SysexStatus::end,       4, 0x01, 0x02, 0x03, 0x00));

    // Factory: 20-byte payload auto-sliced into start / continue / continue / end
    const uint8_t payload[] = {
        0x7E, 0x7F, 0x06, 0x01,              // Universal Non-Realtime: Identity Request
        0x41, 0x10, 0x42, 0x12, 0x40, 0x00,  // Roland GS header
        0x00, 0x7F, 0x00, 0x00, 0x41, 0x00,  // GS parameter data
        0x01, 0x02, 0x03, 0x00               // trailing bytes
    };
    addPackets (scope::makeSysex7Packets (1, std::span (payload)));
}

void ScriptBuilder::addSysex8Events ()
{
    // Complete messages: empty (stream ID only), small, and full 13-byte
    addEvent (100, scope::Sysex8 (1, SysexStatus::complete, 0x01, std::span<const uint8_t> {}));
    const uint8_t threeBytes[] = { 0x41, 0x10, 0x42 };
    addEvent (100, scope::Sysex8 (1, SysexStatus::complete, 0x01, std::span (threeBytes)));
    const uint8_t fullPacket[] = { 0xFF, 0x80, 0xC0, 0xA0, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09 };
    addEvent (100, scope::Sysex8 (1, SysexStatus::complete, 0x01, std::span (fullPacket)));

    // Hand-built multi-packet sequence (stream ID 0x02)
    const uint8_t startBytes[]    = { 0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xFE, 0xDC, 0xBA, 0x98 };
    const uint8_t continueBytes[] = { 0x76, 0x54, 0x32, 0x10, 0xFF, 0xEE, 0xDD, 0xCC, 0xBB, 0xAA, 0x99, 0x88, 0x77 };
    const uint8_t endBytes[]      = { 0x01, 0x02, 0x03 };
    addEvent (100, scope::Sysex8 (1, SysexStatus::start,     0x02, std::span (startBytes)));
    addEvent (100, scope::Sysex8 (1, SysexStatus::continue_, 0x02, std::span (continueBytes)));
    addEvent (100, scope::Sysex8 (1, SysexStatus::end,       0x02, std::span (endBytes)));

    // Special early-termination end packets
    addEvent (100, scope::Sysex8 (1, SysexStatus::start, 0x03, std::span (startBytes)));
    addEvent (100, scope::Sysex8 (1, 0x03, scope::Sysex8EndType::valid));
    addEvent (100, scope::Sysex8 (1, SysexStatus::start, 0x03, std::span (startBytes)));
    addEvent (100, scope::Sysex8 (1, 0x03, scope::Sysex8EndType::unknown));

    // Factory: 30-byte payload auto-sliced into start / continue / end (stream ID 0x04)
    const uint8_t payload[] = {
        0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0x00, 0x01, 0x02, 0x03,
        0xFF, 0xEE, 0xDD, 0xCC, 0xBB, 0xAA, 0x99, 0x88, 0x77, 0x66, 0x55, 0x44, 0x33,
        0x22, 0x11, 0x00, 0xAB
    };
    addPackets (scope::makeSysex8Packets (1, 0x04, std::span (payload)));
}

void ScriptBuilder::addFlexDataTextEvents ()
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

void ScriptBuilder::addMidi1Events ()
{
    addEvent (500, scope::Midi1NoteOn          (1, 1, 60, 100));
    addEvent (250, scope::Midi1NoteOff         (1, 1, 60, 0));
    addEvent (100, scope::Midi1ControlChange   (1, 1, 7, 100));
    addEvent (100, scope::Midi1PitchBend       (1, 1, MidiWord { 12288 }));
    addEvent (100, scope::Midi1PitchBend       (1, 1, MidiWord { 8192 }));
    addEvent (150, scope::Midi1PolyPressure    (1, 1, 60, 64));
    addEvent (150, scope::Midi1ChannelPressure (1, 1, 80));
    addEvent (150, scope::Midi1ProgramChange   (1, 1, 42));
}

void ScriptBuilder::addFlexDataEvents ()
{
    addEvent (100, scope::SetTempo (1, 120.0));
    addEvent (100, scope::SetTempo (1, 93.5));
    addEvent (100, scope::SetTimeSignature (1, 4, 2, 8));    // 4/4, 8 x 1/32nd notes
    addEvent (100, scope::SetTimeSignature (1, 6, 3, 8));    // 6/8, 8 x 1/32nd notes
    addEvent (100, scope::SetMetronome (1, 24, 4, 0, 0, 2, 0));  // 4/4: 24 clocks/click, 4-beat accent, 2 subdivisions
    addEvent (100, scope::SetMetronome (1, 12, 3, 2, 0, 3, 0));  // 5/4 (3+2), 12 clocks/click, 3 subdivisions
    addEvent (100, scope::SetKeySignature (1,  0, TonicNote::c));  // C major
    addEvent (100, scope::SetKeySignature (1,  1, TonicNote::g));  // G major (1 sharp)
    addEvent (100, scope::SetKeySignature (1, -1, TonicNote::f));  // F major (1 flat)
    addEvent (100, scope::SetKeySignature (1, -8, TonicNote::unknown));  // unknown key

    // No chord (clear)
    addEvent (100, scope::SetChord (1, 0, TonicNote::unknown, ChordType::noChord));
    // Bb Minor (spec example)
    addEvent (100, scope::SetChord (1, -1, TonicNote::b, ChordType::minor));
    // D Major / F# bass (spec example)
    {
        scope::SetChord e (1, 0, TonicNote::d, ChordType::major);
        e.bassSharpsFlats (1);
        e.bassNote (TonicNote::f);
        addEvent (100, e);
    }
    // C Major 7th with raised 11th (spec example CMaj7#11)
    {
        scope::SetChord e (1, 0, TonicNote::c, ChordType::major7th);
        e.alter1Type (AlterationType::raise);
        e.alter1Degree (11);
        addEvent (100, e);
    }
}

void ScriptBuilder::addMidi2Events ()
{
    addEvent (1000, scope::Midi2NoteOn  (1, 1, 62, MidiUnipolarFloat (0.8f)));
    addEvent (250,  scope::Midi2NoteOff (1, 1, 62, MidiUnipolarFloat (0.25f)));
}

void ScriptBuilder::addStreamEvents ()
{
    // Endpoint Discovery — request all notification types
    addEvent (100, scope::EndpointDiscovery (1, 1, true, true, true, true, true));

    // Endpoint Info — 2 static function blocks, supports both MIDI 1.0 and 2.0
    addEvent (100, scope::EndpointInfoNotification (1, 1, true, 2, true, true, false, false));

    // Device Identity — Yamaha (0x43), family 5, model 3, revision 1.0.0.0
    addEvent (100, scope::DeviceIdentityNotification (0x43, 0, 0,
                                                               MidiWord (5), MidiWord (3),
                                                               1, 0, 0, 0));

    // Endpoint name (fits one packet) and product instance ID
    addPackets (scope::makeStreamTextPackets (StreamStatus::endpointNameNotification, 0, "Synth Piano"));
    addPackets (scope::makeStreamTextPackets (StreamStatus::productInstanceId, 0, "SN20250401"));

    // Stream configuration — request MIDI 2.0, no JR timestamps; device confirms
    addEvent (100, scope::StreamConfigurationRequest      (2, false, false));
    addEvent (100, scope::StreamConfigurationNotification (2, false, false));

    // Function Block Discovery — all blocks, request info and name for each
    addEvent (100, scope::FunctionBlockDiscovery (0xFF, true, true));

    // Function Block 0: Keys — bidirectional, MIDI 2.0, group 0, 16 SysEx8 streams
    //   uiHint=3 (sender+receiver), midi1=0 (not a MIDI 1.0 port), direction=3 (bidirectional), MIDI-CI 1.2
    addEvent (100, scope::FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 16));

    // Function Block 1: Pads — input only, MIDI 2.0, group 1, 8 SysEx8 streams
    //   uiHint=2 (sender), midi1=0, direction=1 (input to MIDI device), no MIDI-CI
    addEvent (100, scope::FunctionBlockInfoNotification (true, 1, 2, 0, 1, 1, 1, 0, 8));

    // Function block names
    addPackets (scope::makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 0, "Keys"));
    addPackets (scope::makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 1, "Pads"));

    // Clip markers
    addEvent (100, scope::StartOfClip ());
    addEvent (100, scope::EndOfClip   ());
}

namespace
{
constexpr int ciGroup       = 1;
constexpr int initiatorMuid = 0x01234567;
constexpr int responderMuid = 0x0654321;
constexpr int ciFormat      = scope::ciMessageFormatLatest;
const scope::ProfileId pianoProfile { 0x7E, 0x00, 0x21, 0x01, 0x01 }; // Standard Piano profile
} // namespace

void ScriptBuilder::addCiMessage (const std::vector<uint8_t>& bytes)
{
    addPackets (scope::makeSysex7Packets (ciGroup, bytes));
}

void ScriptBuilder::addCiPeCapabilitiesEvents ()
{
    // Initiator asks responder about PE capabilities (v2: major=1, minor=0)
    addCiMessage (scope::CiPeCapabilitiesInquiry::make (ciFormat, initiatorMuid, responderMuid, 3, 1, 0));
    // Responder reports it supports 2 simultaneous requests, same PE version
    addCiMessage (scope::CiPeCapabilitiesReply::make (ciFormat, responderMuid, initiatorMuid, 2, 1, 0));
}

void ScriptBuilder::addCiPeGetPropertyDataEvents ()
{
    // Inquiry: request the value of the "X-DeviceName" resource
    addCiMessage (scope::CiPeGetPropertyDataInquiry::make (ciFormat, initiatorMuid, responderMuid, 1,
                                                           R"({"resource":"X-DeviceName"})"));
    // Reply: property value is "Synth Piano"
    addCiMessage (scope::CiPeGetPropertyDataReply::make (ciFormat, responderMuid, initiatorMuid, 1,
                                                         R"({"status":200})", 1, 1, R"("Synth Piano")"));
}

void ScriptBuilder::addCiPeSetPropertyDataEvents ()
{
    // Inquiry: write a new value to "X-DeviceName"
    addCiMessage (scope::CiPeSetPropertyDataInquiry::make (ciFormat, initiatorMuid, responderMuid, 2,
                                                           R"({"resource":"X-DeviceName","command":"full"})", 1,
                                                           1, R"("Grand Piano")"));
    // Reply: status 200 OK, no property data
    addCiMessage (
        scope::CiPeSetPropertyDataReply::make (ciFormat, responderMuid, initiatorMuid, 2, R"({"status":200})"));
}

void ScriptBuilder::addCiPeSubscriptionEvents ()
{
    // Inquiry: subscribe to "X-State" property updates
    addCiMessage (scope::CiPeSubscriptionInquiry::make (ciFormat, initiatorMuid, responderMuid, 3,
                                                        R"({"command":"start","resource":"X-State"})", 1, 1, {}));
    // Reply: subscription confirmed, current value included
    addCiMessage (scope::CiPeSubscriptionReply::make (ciFormat, responderMuid, initiatorMuid, 3,
                                                      R"({"status":200,"subscribeId":"sub1"})", 1, 1,
                                                      R"({"active":true})"));
}

void ScriptBuilder::addCiPeNotifyEvent ()
{
    // Notify (0x3F) is deprecated; emitted here only to exercise legacy-device parsing.
    // 144 = 0x90, an example error code
    addCiMessage (scope::CiPeNotify::make (ciFormat, responderMuid, initiatorMuid, 1, R"({"status":144})", 1, 1, {}));
}

void ScriptBuilder::addCiPeChunkedEvents ()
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

void ScriptBuilder::addCiProcessInquiryEvents ()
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
    addEvent (100, Midi2ControlChange (ciGroup, 1, 7, MidiUnipolarFloat (0.6f)));
    addEvent (100, Midi2ControlChange (ciGroup, 1, 74, MidiUnipolarFloat (0.25f)));
    addEvent (100, Midi2ProgramChange (ciGroup, 1, 0, 5));

    addCiMessage (CiPiMessageReportEnd::make (ciFormat, responderMuid, initiatorMuid, channel1));
}

void ScriptBuilder::addCiProfileEvents ()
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

void ScriptBuilder::addCiProfileSetEvents ()
{
    // Initiator enables the Piano profile on channel 1, then disables it
    addCiMessage (scope::CiProfileSetOn::make (ciFormat, initiatorMuid, responderMuid, pianoProfile, 1, 0x00));
    addCiMessage (scope::CiProfileSetOff::make (ciFormat, initiatorMuid, responderMuid, pianoProfile, 0x00));
}

void ScriptBuilder::addCiProfileDetailsEvents ()
{
    // Inquiry: initiator asks for the number of MIDI Channels (target 0x00)
    addCiMessage (scope::CiProfileDetailsInquiry::make (ciFormat, initiatorMuid, responderMuid, pianoProfile, 0x00));
    // Reply: 1 channel in use of at most 16
    const std::vector<uint8_t> data { 0x01, 0x00, 0x10, 0x00 };
    addCiMessage (scope::CiProfileDetailsInquiryReply::make (responderMuid, initiatorMuid, pianoProfile, 0x00, data));
}

void ScriptBuilder::addCiProfileEnabledDisabledEvents ()
{
    // Responder reports the Piano profile enabled on channel 1, then disabled
    addCiMessage (scope::CiProfileEnabled::make (ciFormat, responderMuid, pianoProfile, 1, 0x00));
    addCiMessage (scope::CiProfileDisabled::make (ciFormat, responderMuid, pianoProfile, 1, 0x00));
}

void ScriptBuilder::addCiProfileReportEvents ()
{
    // Responder announces a newly available standard profile, and one it no longer supports.
    addCiMessage (scope::CiProfileAdded::make (ciFormat, responderMuid, { 0x7E, 0x00, 0x2B, 0x01, 0x01 }));
    addCiMessage (scope::CiProfileRemoved::make (ciFormat, responderMuid, pianoProfile));
}

void ScriptBuilder::addCiProfileSpecificDataEvent ()
{
    const std::vector<uint8_t> data { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06 };
    addCiMessage (scope::CiProfileSpecificData::make (ciFormat, initiatorMuid, responderMuid, pianoProfile, data));
}

void ScriptBuilder::addCiDiscoveryEvents ()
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

void ScriptBuilder::addCiEndpointEvents ()
{
    constexpr int productInstanceId = 0x00;
    // Inquiry: initiator asks responder for its Product Instance ID
    addCiMessage (scope::CiEndpointInquiry::make (ciFormat, initiatorMuid, responderMuid, productInstanceId));
    // Reply: responder provides its Product Instance ID
    addCiMessage (scope::CiEndpointReply::make (ciFormat, responderMuid, initiatorMuid, productInstanceId,
                                                "SN20250401-SYNTH"));
}

void ScriptBuilder::addCiInvalidateMuidEvent ()
{
    addCiMessage (scope::CiInvalidateMuid::make (ciFormat, initiatorMuid, responderMuid));
}

void ScriptBuilder::addCiNakEvent ()
{
    // NAK from responder: Discovery is not supported.
    addCiMessage (scope::CiNak::make (ciFormat, responderMuid, initiatorMuid, scope::CiType::discoveryInquiry,
                                      scope::CiNakStatus::messageNotSupported, 0, {},
                                      "Discovery not supported on this device"));
}

void ScriptBuilder::addCiAckEvent ()
{
    // ACK from responder confirming the Discovery Inquiry was received.
    addCiMessage (scope::CiAck::make (ciFormat, responderMuid, initiatorMuid, scope::CiType::discoveryInquiry,
                                      scope::CiAckStatus::ack, 0, {}, "Discovery acknowledged"));
}

void ScriptBuilder::addMixedDataSetEvents ()
{
    // Hand-constructed, MDS ID 1: 19 bytes in two chunks, the first sent before the sender knows how many there
    // will be. A chunk's valid byte count is 16 for its Header, then 2 and its data for each Payload UMP.
    const uint8_t p1[] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08,
                            0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E };
    const uint8_t p2[] = { 0x0F, 0x10, 0x11, 0x12, 0x13 };
    addEvent (100, scope::MixedDataSetHeader  (1, 1, 32, 0, 1, 0x0041, 0x0010, 0x01, 0x01));
    addEvent (100, scope::MixedDataSetPayload (1, 1, std::span (p1)));
    addEvent (100, scope::MixedDataSetHeader  (1, 1, 23, 2, 2, 0x0041, 0x0010, 0x01, 0x01));
    addEvent (100, scope::MixedDataSetPayload (1, 1, std::span (p2)));

    // Factory: 30-byte payload → one chunk, 1 header + 3 payloads (last has 2 bytes), MDS ID 2
    const uint8_t payload[] = {
        0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xFF, 0xFE, 0xFD, 0xFC, 0xFB,
        0xFA, 0xF9, 0xF8, 0xF7, 0xF6, 0xF5, 0xF4, 0xF3, 0xF2, 0xF1, 0xF0, 0xEF, 0xEE, 0xED,
        0xEC, 0xEB
    };
    addPackets (scope::makeMixedDataSetPackets (1, 2, 0x0041, 0x0010, 0x02, 0x03, std::span (payload)));
}

void ScriptBuilder::addSpecProblemEvents ()
{
    // traffic that breaks the specs on purpose, for "Check for spec problems" to mark
    // UMP packets
    addEvent (100, scope::Packet { { 0x001F1234u, 0, 0, 0 } });          // JR Clock with reserved bits set
    addEvent (100, scope::Packet { { 0x10F80102u, 0, 0, 0 } });          // Timing Clock with data bytes
    addEvent (100, scope::Packet { { 0x20C0057Fu, 0, 0, 0 } });          // MIDI 1.0 Program Change, byte 4 set
    addEvent (100, scope::Packet { { 0x30027D01u, 0x00000100u, 0, 0 } }); // SysEx7 with an unused byte set

    // Property Exchange replies whose headers break M2-103
    const auto getReply = [this] (int requestId, std::string_view header)
    {
        addCiMessage (scope::CiPeGetPropertyDataReply::make (ciFormat, responderMuid, initiatorMuid, requestId, header,
                                                             1, 1, R"({"active":true})"));
    };
    getReply (16, R"({"status":"200"})");  // the status is a string
    getReply (17, R"({"message":"ok"})");  // no status
    getReply (18, R"({"status":299})");    // not a reply status
    getReply (19, R"({"cacheTime":60, "status":200})"); // whitespace, and status is not first

    // MIDI-CI messages that break M2-101
    const scope::CiDeviceIdentity identity { { 0x41, 0x00, 0x00 }, 0x42, 0x12, { 3, 1, 0, 0 } };
    // a reserved category bit, and a Function Block that can't exist
    addCiMessage (scope::CiDiscoveryReply::make (ciFormat, responderMuid, initiatorMuid, identity, 0x0D, 512, 0, 40));
    auto setOff = scope::CiProfileSetOff::make (ciFormat, initiatorMuid, responderMuid, pianoProfile);
    setOff[18]  = 1; // the first of its reserved bytes
    addCiMessage (setOff);
    addCiMessage (scope::CiNak::make (ciFormat, responderMuid, initiatorMuid, scope::CiType::profileSetOn, 0x60, 0, {},
                                      "Reserved status"));
    // a reserved Process Inquiry feature, then a reserved data control value and a reserved note bit
    addCiMessage (scope::CiPiCapabilitiesReply::make (ciFormat, responderMuid, initiatorMuid, 0x03));
    addCiMessage (scope::CiPiMessageReportInquiry::make (ciFormat, initiatorMuid, responderMuid, 0x7F, 0x05,
                                                         { 0x07, 0x00, 0x3F, 0x3F }));
    // a reply to a Set, which never has property data, with some
    auto setReply = scope::CiPeGetPropertyDataReply::make (ciFormat, responderMuid, initiatorMuid, 20,
                                                           R"({"status":200})", 1, 1, R"({"active":true})");
    setReply[3]   = scope::CiType::peSetPropertyDataReply;
    addCiMessage (setReply);
    // Property Exchange addressed to channel 16, not the Function Block
    auto capabilities = scope::CiPeCapabilitiesReply::make (ciFormat, responderMuid, initiatorMuid, 4, 0, 0);
    capabilities[1]   = 0x0F;
    addCiMessage (capabilities);

    // what only shows across packets
    // SysEx 7: a note in the middle of one, an End with no Start, and one not ended before the next
    addEvent (100, scope::Sysex7 (1, SysexStatus::start, 2, 0x7D, 0x01));
    addEvent (100, scope::Midi2NoteOn (1, 1, 60, MidiUnipolarFloat (0.5f)));
    addEvent (100, scope::Sysex7 (1, SysexStatus::end, 1, 0x02));
    addEvent (100, scope::Sysex7 (1, SysexStatus::end, 1, 0x03));
    addEvent (100, scope::Sysex7 (1, SysexStatus::start, 2, 0x7D, 0x04));
    addEvent (100, scope::Sysex7 (1, SysexStatus::start, 2, 0x7D, 0x05));
    addEvent (100, scope::Sysex7 (1, SysexStatus::end, 1, 0x06));
    // SysEx 8: a Continue with no Start
    const uint8_t stray[] = { 0x7D, 0x07 };
    addEvent (100, scope::Sysex8 (1, SysexStatus::continue_, 0x07, std::span (stray)));
    // a title started again before its End
    const auto title = scope::makeFlexDataTextPackets (1, FlexDataStatusBank::metadataText,
                                                       static_cast<int> (MetadataTextStatus::compositionName),
                                                       "A title that starts over");
    addEvent (100, title.front ());
    addPackets (title);
    // a Product Instance ID of 43 bytes, one more than is allowed
    addPackets (scope::makeStreamTextPackets (StreamStatus::productInstanceId, 0,
                                              "0123456789012345678901234567890123456789012"));
    // Property Exchange replies with chunk 2 missing, and with chunk 1 never sent
    const auto chunk = [this] (int requestId, int number, int total)
    {
        addCiMessage (scope::CiPeGetPropertyDataReply::make (ciFormat, responderMuid, initiatorMuid, requestId,
                                                             number == 1 ? R"({"status":200})" : "", total, number,
                                                             R"([1,2,3])"));
    };
    chunk (21, 1, 3);
    chunk (21, 3, 3);
    chunk (22, 2, 2);

    // Mixed Data Sets last, so that they are on screen when the script has played
    const std::vector<uint8_t> fourteen (14, 0x55);
    // MDS ID 4: a valid byte count of the data alone, leaving out the Header and what else is counted
    addEvent (100, scope::MixedDataSetHeader (1, 4, 14, 1, 1, 0x0041, 0x0010, 0x01, 0x01));
    addEvent (100, scope::MixedDataSetPayload (1, 4, fourteen));
    // MDS ID 3: chunk 2 of 3 is never sent, so what chunk 1 carried is kept as an incomplete data set
    addEvent (100, scope::MixedDataSetHeader (1, 3, 32, 3, 1, 0x0041, 0x0010, 0x01, 0x01));
    addEvent (100, scope::MixedDataSetPayload (1, 3, fourteen));
    addEvent (100, scope::MixedDataSetHeader (1, 3, 23, 3, 3, 0x0041, 0x0010, 0x01, 0x01));
    addEvent (100, scope::MixedDataSetPayload (1, 3, std::span (fourteen).first (5)));
}

#if RUN_UNIT_TESTS
#include "test/test_SyntheticScript.inl"
#endif

#endif // JUCE_DEBUG
