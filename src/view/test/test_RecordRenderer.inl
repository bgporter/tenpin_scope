// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ci/management.h"
#include "midi/ci/peDisplay.h"
#include "midi/ci/peHeader.h"
#include "midi/ci/peMessage.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"
#include "midi/profile/test/profileTestHelpers.h"
#include "model/appContext.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"
#include "midi/ump/utility.h"
#if JUCE_DEBUG
#include "controller/syntheticScript.h"
#endif

class Test_RecordRenderer : public TestSuite
{
public:
    Test_RecordRenderer ()
    : TestSuite ("RecordRenderer", "view")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        // wide enough that nothing in the tests that use it is broken to fit
        static constexpr int anyWidth = 120;

        /// The line is the note that the record's message is incomplete, and nothing else.
        const auto isNote = [] (const std::vector<Field>& line)
        { return line.size () == 1 && line[0].label.isEmpty () && line[0].value == "(incomplete)" && line[0].incomplete; };

        auto noteOn = [] (int endpoint)
        {
            Packet p { Midi2NoteOn (1_gr, 2_ch, 60, (uint16_t) 0x8000) };
            p.endpointIndex = endpoint;
            p.timestamp     = 1.5;
            return p;
        };
        auto receiveSysex = [] (Capture& capture, std::span<const uint8_t> bytes)
        {
            for (const auto& s : makeSysex7Packets (1_gr, bytes))
                capture.ingest.receive (Packet { s });
            return capture.log.endSequence () - 1;
        };

        // a made-up profile that interprets, enabled on channel 2 of group 1 of endpoint 0
        const ProfileId testProfile { 0x7D, 0x00, 0x01, 0x01, 0x01 };
        ProfileRegistry profileRegistry;
        profileRegistry.add (testProfile,
                             { "Test", ProfileKind::singleChannel,
                               [] { return std::make_unique<profile_test::EchoInterpreter> (); } });
        auto enableTestProfile = [&] (Capture& capture)
        {
            const auto ep = capture.addEndpoint ("Synth");
            for (const auto& s : makeSysex7Packets (1_gr, CiProfileEnabled::make (2, 0x100, testProfile, 1, 1)))
            {
                Packet p { s };
                p.endpointIndex = ep;
                capture.ingest.receive (p);
            }
            return ep;
        };

        test ("a note a profile interpreted shows it in its row, in its full text and to a screen reader",
              [&] ()
              {
                  Capture capture { profileRegistry };
                  const auto ep = enableTestProfile (capture);
                  capture.ingest.receive (noteOn (ep));
                  const auto seq = capture.log.endSequence () - 1;
                  const RecordRenderer renderer { capture };

                  const auto row = renderer.render (seq, RenderSettings {});
                  expect (spokenText (row).contains ("Test Profile: class 0 sub 1"), spokenText (row));
                  // on a line of its own, with no label
                  const auto profileLine = std::find_if (row.lines.begin (), row.lines.end (), [] (const auto& line)
                                                         { return !line.empty () && line.front ().value == "Test"; });
                  expect (profileLine != row.lines.end () && profileLine != row.lines.begin ()
                          && profileLine->front ().label.isEmpty ());
                  const auto lines = juce::StringArray::fromLines (renderer.fullText (seq, RenderSettings {}, anyWidth));
                  expect (lines.joinIntoString ("\n").contains (" Test Profile: class 0 sub 1\n"),
                          lines.joinIntoString ("\n"));
              });

        test ("the setting hides and shows the text on a row already captured, and the interpretation stays",
              [&] ()
              {
                  Capture capture { profileRegistry };
                  const auto ep = enableTestProfile (capture);
                  capture.ingest.receive (noteOn (ep));
                  const auto seq = capture.log.endSequence () - 1;
                  const RecordRenderer renderer { capture };

                  RenderSettings hidden;
                  hidden.showProfileInterpretation = false;
                  expect (!spokenText (renderer.render (seq, hidden)).contains ("Profile:"));
                  expect (!spokenText (renderer.render (seq, hidden)).contains ("Test"));
                  expect (!renderer.fullText (seq, hidden, anyWidth).contains ("Profile:"));
                  expect (capture.log.interpretation (seq).has_value ());
                  expect (spokenText (renderer.render (seq, RenderSettings {})).contains ("Profile:"));
              });

        test ("a CI profile message names a profile the app knows, ahead of its ID",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("Synth");
                  const RecordRenderer renderer { capture };
                  const ProfileId organ { 0x7E, 0x20, 0x01, 0x01, 0x02 };
                  const ProfileId unknown { 0x7E, 0x60, 0x00, 0x01, 0x01 };
                  const ProfileId made { 0x7D, 0x20, 0x01, 0x01, 0x02 };
                  const auto spoken = [&] (const std::vector<uint8_t>& bytes)
                  {
                      const auto seq = receiveSysex (capture, bytes);
                      return spokenText (renderer.render (seq, RenderSettings {}));
                  };
                  const auto named = juce::String ("profile Drawbar Organ (std) bank: ");

                  for (const auto& text : { spoken (CiProfileEnabled::make (2, 0x100, organ, 1, 4)),
                                            spoken (CiProfileSetOn::make (2, 0x100, 0x200, organ, 1, 4)) })
                      expect (text.contains (named), text);
                  const std::array<ProfileId, 1> on { organ };
                  const std::array<ProfileId, 1> off { ProfileId { 0x7E, 0x22, 0x00, 0x01, 0x01 } };
                  const auto reply = spoken (CiProfileInquiryReply::make (2, 0x100, 0x200, on, off));
                  expect (reply.contains ("Drawbar Organ (std)"), reply);
                  expect (reply.contains ("Rotary Speaker (std)"), reply);

                  // one it does not know, and a manufacturer's own, show their ID alone
                  const auto other = spoken (CiProfileEnabled::make (2, 0x100, unknown, 1, 4));
                  expect (other.contains ("profile (std) bank: "), other);
                  const auto own = spoken (CiProfileEnabled::make (2, 0x100, made, 1, 4));
                  expect (own.contains ("profile (mfr) id: "), own);
              });

        test ("a CI profile ID is in pieces a row can wrap between, and one value in full",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("Synth");
                  const RecordRenderer renderer { capture };
                  const ProfileId orchestral { 0x7E, 0x21, 0x01, 0x01, 0x01 };
                  const auto seq = receiveSysex (capture, CiProfileEnabled::make (2, 0x100, orchestral, 1, 2));

                  juce::StringArray pieces;
                  for (const auto& line : renderer.render (seq, RenderSettings {}).lines)
                      for (const auto& field : line)
                          pieces.add (field.value);
                  expect (pieces.contains ("Articulation (std)"), pieces.joinIntoString ("|"));
                  expect (pieces.contains ("bank: 0x21"), pieces.joinIntoString ("|"));
                  expect (pieces.contains ("level: 0x01"), pieces.joinIntoString ("|"));
                  const auto full = renderer.fullText (seq, RenderSettings {}, anyWidth);
                  expect (full.contains ("Note On Orchestral Articulation (std) bank: 0x21 number: 0x01"), full);
              });

        test ("a note nothing interpreted has no profile text",
              [&] ()
              {
                  Capture capture { profileRegistry };
                  const auto ep = capture.addEndpoint ("Synth");
                  capture.ingest.receive (noteOn (ep));
                  expect (!spokenText (RecordRenderer { capture }.render (capture.log.endSequence () - 1, RenderSettings {})).contains ("Profile:"));
              });

        test ("the setting is on by default and the render settings follow it",
              [&] ()
              {
                  AppContext context { juce::File () };
                  PersistentContext pc { context };
                  expect (pc.eventViewContext.showProfileInterpretation.get ());
                  expect (RenderSettings::from (pc).showProfileInterpretation);
                  pc.eventViewContext.showProfileInterpretation = false;
                  expect (!RenderSettings::from (pc).showProfileInterpretation);
              });

        test ("a packet row has its name, style, time, endpoint, fields, then the raw words on a new line",
              [&] ()
              {
                  Capture capture;
                  const auto ep  = capture.addEndpoint ("Synth");
                  const auto seq = capture.log.append (noteOn (ep));
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});

                  expectEquals (row.name, juce::String (packetName (capture.log.packet (seq))));
                  expect (row.style == RowStyle::midi2);
                  expect (!row.message);
                  expectEquals (row.endpoint, juce::String::fromUTF8 ("\u2190 Synth"));
                  expectEquals (row.time, fmt::time (1.5));
                  expectEquals (row.valuesOf ("grp")[0], juce::String ("1"));
                  expectEquals (row.valuesOf ("ch")[0], juce::String ("2"));
                  expectEquals (row.valuesOf ("vel")[0], juce::String ("0x8000"));
                  expectEquals ((int) row.lines.size (), 2);
                  expectEquals (row.lines[1].front ().label, juce::String ("ump"));
                  expect (!row.fallback);
              });

        // a sysex message received from endpoint \c ep, at 1.5 s
        auto receiveSysexFrom = [] (Capture& capture, int ep, std::span<const uint8_t> bytes)
        {
            for (const auto& s : makeSysex7Packets (1_gr, bytes))
            {
                Packet p { s };
                p.endpointIndex = ep;
                p.timestamp     = 1.5;
                capture.ingest.receive (p);
            }
            return capture.log.endSequence () - 1;
        };

        test ("a row's spoken text reads time, endpoint, name, then each field as label and value, in display order",
              [&] ()
              {
                  Row row;
                  row.time     = "00:00:12.003";
                  row.endpoint = juce::String::fromUTF8 ("\u2190 USB Keyboard");
                  row.name     = "Note On";
                  row.lines    = { { { "grp", "1" }, { "ch", "3" }, { "note", "C4 (60)" }, { "vel", "100" } },
                                   { { "ump", "0x20923C64" } } };
                  expectEquals (spokenText (row),
                                juce::String ("00:00:12.003, from USB Keyboard, Note On, grp 1, ch 3, note C4 (60), "
                                              "vel 100, ump 0x20923C64"));
              });

        test ("a sysex7 message's spoken text reads its whole byte list as one field",
              [&] ()
              {
                  Capture capture;
                  const auto ep  = capture.addEndpoint ("Synth");
                  const auto seq = receiveSysexFrom (capture, ep,
                                                     std::vector<uint8_t> { 0x41, 0x10, 0x42, 0x12, 0x00, 0x01 });
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expectEquals (spokenText (row),
                                juce::String ("1.500, from Synth, Sysex7 Message, grp 1, manufacturer 0x41, "
                                              "data 41 10 42 12 00 01"));
              });

        test ("an unlabelled note in parentheses is read on its own, not as part of the value before it",
              [&] ()
              {
                  Row row;
                  row.time     = "00:00:01.000";
                  row.endpoint = juce::String::fromUTF8 ("\u2192 Synth");
                  row.name     = "Sysex7";
                  row.lines    = { { { "mfr", "0x41" }, { "", "(incomplete)" }, { "data", "41" }, { "", "10" } } };
                  expectEquals (spokenText (row),
                                juce::String ("00:00:01.000, to Synth, Sysex7, mfr 0x41, (incomplete), data 41 10"));
              });

        test ("a MIDI-CI message's spoken text reads its name and fields",
              [&] ()
              {
                  Capture capture;
                  const auto ep  = capture.addEndpoint ("Synth");
                  const auto seq = receiveSysexFrom (capture, ep, CiInvalidateMuid::make (1, 0x100, 0x200));
                  expectEquals (spokenText (RecordRenderer { capture }.render (seq, RenderSettings {})),
                                juce::String ("1.500, from Synth, CI Invalidate MUID, device ID function block (0x7F), "
                                              "grp 1, src MUID 0x0000100, target MUID 0x0000200"));
              });

        test ("a fallback row's spoken text reads its generic name and raw words",
              [&] ()
              {
                  Capture capture;
                  Packet packet { Packet::Words { 0xC0000000, 0, 0, 0 } };
                  packet.endpointIndex = capture.addEndpoint ("Synth");
                  packet.timestamp     = 1.5;
                  const auto seq       = capture.log.append (packet);
                  const auto row       = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expect (row.fallback);
                  expectEquals (spokenText (row), juce::String ("1.500, from Synth, Unknown Packet, d0 C0000000, d1 00000000, "
                                                              "ump C0000000 00000000 00000000"));
              });

        test ("a sent message and the packets it was split into all point to the endpoint; a received one points from it",
              [&] ()
              {
                  Capture capture;
                  const auto ep = capture.addEndpoint ("Synthetic Device");
                  const std::vector<uint8_t> bytes { 0x41, 0x10, 0x42, 0x12, 0x00, 0x01, 0x02, 0x03 };
                  std::vector<Packet> packets;
                  for (const auto& s : makeSysex7Packets (1_gr, bytes))
                  {
                      Packet p { s };
                      p.endpointIndex = ep;
                      packets.push_back (p);
                  }
                  Sysex7Message sent { 0, bytes };
                  sent.endpointIndex = ep;
                  capture.ingest.transmit (sent, packets);
                  const auto received = capture.log.endSequence ();
                  for (const auto& p : packets)
                      capture.ingest.receive (p);

                  const RecordRenderer renderer { capture };
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                  {
                      const auto row = renderer.render (seq, RenderSettings {});
                      const auto tag = seq < received ? "\u2192 " : "\u2190 ";
                      expectEquals (row.endpoint, juce::String::fromUTF8 (tag) + "Synthetic Device");
                  }
                  // the sent message, its 2 packets, then the 2 received packets and their message
                  expectEquals ((int) (capture.log.endSequence () - capture.log.firstSequence ()), 6);
                  expect (capture.log.kind (capture.log.firstSequence ()) == RecordKind::message);
                  expect (capture.log.kind (capture.log.endSequence () - 1) == RecordKind::message);
              });

        test ("a record no handler recognises gets a fallback row, marked as one",
              [&] ()
              {
                  Capture capture;
                  // a reserved message type (0xC)
                  const auto seq = capture.log.append (Packet { Packet::Words { 0xC0000000, 0, 0, 0 } });
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expect (row.fallback);
                  expect (row.has ("d0"));
              });

        test ("showParsed off leaves only the raw words; showRaw off leaves only the fields",
              [&] ()
              {
                  Capture capture;
                  const auto seq = capture.log.append (noteOn (capture.addEndpoint ("A")));
                  RecordRenderer renderer { capture };

                  RenderSettings rawOnly;
                  rawOnly.umpShowParsedData = false;
                  const auto raw = renderer.render (seq, rawOnly);
                  expectEquals ((int) raw.fields ().size (), 1);
                  expect (raw.has ("ump"));

                  RenderSettings parsedOnly;
                  parsedOnly.umpShowRawData = false;
                  const auto parsed = renderer.render (seq, parsedOnly);
                  expect (!parsed.has ("ump"));
                  expect (parsed.has ("note"));
                  expectEquals ((int) parsed.lines.size (), 1);
              });

        test ("the value format comes from the settings passed in",
              [&] ()
              {
                  Capture capture;
                  const auto seq = capture.log.append (noteOn (capture.addEndpoint ("A")));
                  RenderSettings decimal;
                  decimal.format.value = ValueFormatType::Decimal;
                  const auto row = RecordRenderer { capture }.render (seq, decimal);
                  expectEquals (row.valuesOf ("vel")[0], juce::String ("32768"));
              });

        test ("a sysex7 row with more bytes than maxDataBytes is expandable; one with fewer is not",
              [&] ()
              {
                  Capture capture;
                  const std::vector<uint8_t> bytes { 0x41, 0x10, 0x42, 0x12, 0x00, 0x01, 0x02, 0x03 };
                  const auto seq = receiveSysex (capture, bytes);
                  RenderSettings settings;
                  settings.format.maxDataBytes = 4;
                  expect (RecordRenderer { capture }.render (seq, settings).expandable);
                  settings.format.maxDataBytes = 8;
                  expect (!RecordRenderer { capture }.render (seq, settings).expandable);
              });

        test ("a record's full text starts with its time, direction and endpoint, and name",
              [&] ()
              {
                  Capture capture;
                  const auto ep = capture.addEndpoint ("Synth");
                  for (const auto& s : makeSysex7Packets (1_gr, std::vector<uint8_t> { 0x41, 0x10, 0x42 }))
                  {
                      Packet p { s };
                      p.endpointIndex = ep;
                      p.timestamp     = 2.25;
                      capture.ingest.receive (p);
                  }
                  const auto seq     = capture.log.endSequence () - 1;
                  const auto message = capture.log.message (seq);
                  const auto heading = juce::StringArray::fromLines (
                      RecordRenderer { capture }.fullText (seq, RenderSettings {}, anyWidth))[0];
                  expect (heading.startsWith (fmt::time (message.timestamp)), heading);
                  expect (heading.contains (juce::String::fromUTF8 ("\u2190 Synth")), heading);
                  expect (heading.endsWith (messageName (message)), heading);
              });

        test ("a sysex message's full text lists all its data, past maxDataBytes, one field per line",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("Synth");
                  const std::vector<uint8_t> bytes { 0x41, 0x10, 0x42, 0x12, 0x00, 0x01, 0x02, 0x03 };
                  const auto seq = receiveSysex (capture, bytes);
                  RenderSettings settings;
                  settings.format.maxDataBytes = 4;
                  const auto lines =
                      juce::StringArray::fromLines (RecordRenderer { capture }.fullText (seq, settings, anyWidth));
                  expect (lines.contains ("data:         41 10 42 12 00 01 02 03"), lines.joinIntoString ("\n"));
                  expect (lines.contains ("manufacturer: 0x41"), lines.joinIntoString ("\n"));
              });

        test ("a record's full text lines its values up one character past its widest label",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  const auto seq   = receiveSysex (capture, CiInvalidateMuid::make (1, 0x100, 0x200));
                  const auto text  = RecordRenderer { capture }.fullText (seq, RenderSettings {}, anyWidth);
                  const auto lines = juce::StringArray::fromLines (text);
                  // "target MUID:" is the widest label
                  expect (lines.contains ("device ID:   function block (0x7F)"), text);
                  expect (lines.contains ("grp:         1"), text);
              });

        test ("a value of several lines starts on its label's line, its other lines indented to the value column",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 5,
                                                                         R"({"status":200,"totalCount":128})", 1, 1,
                                                                         R"({"a":1})"));
                  RecordRenderer renderer { capture };
                  RenderSettings settings;
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                  {
                      if (capture.log.kind (seq) != RecordKind::message
                          || capture.log.message (seq).type != MessageType::propertyExchange)
                          continue;
                      const auto text = renderer.fullText (seq, settings, anyWidth);
                      // "request ID:" is the widest label
                      expect (text.contains ("\nheader:     {\n"
                                             "              \"status\": 200,\n"
                                             "              \"totalCount\": 128\n"
                                             "            }\n"),
                              text);
                  }
              });

        // a record of a message whose last packet came at the given time, in the order they are added
        const std::vector<uint8_t> someBytes { 0x41, 0x10 };
        auto addMessage = [&someBytes] (Capture& capture, double time, bool incomplete)
        {
            scope::Message m { scope::MessageType::sysex7, 0, someBytes };
            m.endpointIndex = 0;
            m.timestamp     = time;
            m.incomplete    = incomplete;
            return capture.log.append (m);
        };
        auto noteOf = [] (const Capture& capture, uint64_t seq)
        { return RecordRenderer { capture }.render (seq, RenderSettings {}).lines.back ().back ().value; };

        test ("an incomplete message listed after a newer row says so",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  addMessage (capture, 2.0, false);
                  const auto seq = addMessage (capture, 1.0, true);
                  expectEquals (noteOf (capture, seq), juce::String ("(incomplete) listed after newer rows"));
              });

        test ("an incomplete message whose time is in order says only that it is incomplete",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  const auto first = addMessage (capture, 1.0, true);
                  const auto same  = addMessage (capture, 1.0, true);
                  const auto later = addMessage (capture, 2.0, true);
                  for (const auto seq : { first, same, later })
                      expectEquals (noteOf (capture, seq), juce::String ("(incomplete)"));
              });

        test ("every incomplete message recorded late together says so",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  addMessage (capture, 5.0, false);
                  const auto first  = addMessage (capture, 1.0, true);
                  const auto second = addMessage (capture, 2.0, true);
                  for (const auto seq : { first, second })
                      expectEquals (noteOf (capture, seq), juce::String ("(incomplete) listed after newer rows"));
              });

        test ("a late incomplete message written in full says why its time is earlier",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  addMessage (capture, 2.0, false);
                  const auto seq  = addMessage (capture, 1.0, true);
                  const auto text = RecordRenderer { capture }.fullText (seq, RenderSettings {}, anyWidth);
                  expect (text.endsWith ("(incomplete) never finished; its time is that of its last packet, "
                                         "so it is listed after newer rows"),
                          text);
              });

        test ("a value with no label starts at the value column",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  const std::vector<uint8_t> unfinished { 0x41, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 };
                  const auto first  = makeSysex7Packets (1_gr, unfinished);
                  const auto second = makeSysex7Packets (1_gr, std::vector<uint8_t> { 0x7D, 0x00 });
                  for (const auto& s : { first[0], first[1], second[0] })
                      capture.ingest.receive (Packet { s });
                  RecordRenderer renderer { capture };
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                  {
                      if (capture.log.kind (seq) != RecordKind::message || !capture.log.message (seq).incomplete)
                          continue;
                      const auto text = renderer.fullText (seq, RenderSettings {}, anyWidth);
                      expect (text.endsWith ("\n              (incomplete)"), text);
                      return;
                  }
                  expect (false, "no incomplete message was recorded");
              });

        // the full text's lines from the Data field on, for a sysex7 message of the bytes 00, 01, 02...
        // "manufacturer:" is its widest label, so the value column is 14
        auto dataLinesAt = [receiveSysex] (int width, int byteCount, const RenderSettings& settings = {})
        {
            Capture capture;
            capture.addEndpoint ("A");
            std::vector<uint8_t> bytes;
            for (int i = 0; i < byteCount; ++i)
                bytes.push_back (static_cast<uint8_t> (i));
            const auto seq   = receiveSysex (capture, bytes);
            const auto lines = juce::StringArray::fromLines (
                RecordRenderer { capture }.fullText (seq, settings, width));
            int data = 0;
            while (data < lines.size () && !lines[data].startsWith ("data:"))
                ++data;
            return lines.joinIntoString ("\n", data);
        };

        test ("data is laid out in as many 16-byte columns as fit after the value column, filled across then down",
              [&] ()
              {
                  // two columns are 47 + 3 + 47 = 97 characters
                  expectEquals (dataLinesAt (111, 40),
                                juce::String ("data:         00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F"
                                              "   10 11 12 13 14 15 16 17 18 19 1A 1B 1C 1D 1E 1F\n"
                                              "              20 21 22 23 24 25 26 27"));
                  expectEquals (dataLinesAt (110, 40),
                                juce::String ("data:         00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F\n"
                                              "              10 11 12 13 14 15 16 17 18 19 1A 1B 1C 1D 1E 1F\n"
                                              "              20 21 22 23 24 25 26 27"));
              });

        test ("data with no room for 16 bytes a line holds as many whole bytes as fit, at the value column",
              [&] ()
              {
                  // "00 01 02 03 04" is 14 characters
                  expectEquals (dataLinesAt (28, 8), juce::String ("data:         00 01 02 03 04\n              05 06 07"));
                  expectEquals (dataLinesAt (27, 8), juce::String ("data:         00 01 02 03\n              04 05 06 07"));
              });

        test ("data with no room for one byte after the value column starts its lines at the left edge",
              [&] ()
              {
                  expectEquals (dataLinesAt (7, 5), juce::String ("data:\n00 01\n02 03\n04"));
                  expectEquals (dataLinesAt (1, 2), juce::String ("data:\n00\n01"));
              });

        test ("decimal data in full is right-aligned in 3 characters a byte; the row's is not padded",
              [&] ()
              {
                  RenderSettings decimal;
                  decimal.format.data = DataFormat::Decimal;
                  // 8 bytes are 31 characters
                  expectEquals (dataLinesAt (45, 10, decimal),
                                juce::String ("data:           0   1   2   3   4   5   6   7\n                8   9"));

                  Capture capture;
                  capture.addEndpoint ("A");
                  const auto seq = receiveSysex (capture, std::vector<uint8_t> { 0, 100, 2 });
                  expectEquals (RecordRenderer { capture }.render (seq, decimal).text ("data"),
                                juce::String ("0 100 2"));
              });

        test ("a value longer than kPeViewMaxChars stops there, with a note saying how much was shown",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("Synth");
                  std::vector<uint8_t> bytes (100000, 0x12);
                  bytes[0]       = 0x7D;
                  const auto seq = receiveSysex (capture, bytes);
                  const auto lines = juce::StringArray::fromLines (
                      RecordRenderer { capture }.fullText (seq, RenderSettings {}, anyWidth));
                  int data = 0;
                  while (data < lines.size () && !lines[data].startsWith ("data:         7D 12 12"))
                      ++data;
                  expect (data < lines.size ());
                  // the bytes shown, rejoined from their lines, are as many as fit in kPeViewMaxChars
                  auto shown = lines[data].fromFirstOccurrenceOf ("data:", false, false).trim ();
                  int note   = data + 1;
                  for (; note < lines.size () && !lines[note].contains ("of 100000 bytes"); ++note)
                      shown << " " << lines[note].trim ();
                  expect (note < lines.size (), "the note says how much was shown");
                  expect (lines[note].startsWith (juce::String::fromUTF8 ("              \u2026")), lines[note]);
                  juce::StringArray bytesShown;
                  bytesShown.addTokens (shown, " ", "");
                  bytesShown.removeEmptyStrings ();
                  const auto compact = bytesShown.joinIntoString (" ").length ();
                  expect (static_cast<size_t> (compact) <= kPeViewMaxChars);
                  expect (static_cast<size_t> (compact) > kPeViewMaxChars - 3);
              });

        test ("a packet row is not expandable",
              [&] ()
              {
                  Capture capture;
                  const auto seq = capture.log.append (noteOn (capture.addEndpoint ("Synth")));
                  expect (!RecordRenderer { capture }.render (seq, RenderSettings {}).expandable);
              });

        test ("a sysex7 message row lists its payload and is drawn as a message",
              [&] ()
              {
                  Capture capture;
                  const std::vector<uint8_t> bytes { 0x41, 0x10, 0x42, 0x12, 0x00, 0x01, 0x02, 0x03 };
                  const auto seq = receiveSysex (capture, bytes);
                  expect (capture.log.kind (seq) == RecordKind::message);
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expect (row.style == RowStyle::sysex7);
                  expect (row.message);
                  expectEquals (row.text ("data"), juce::String ("41 10 42 12 00 01 02 03"));
                  expect (!row.valuesOf ("").contains ("(incomplete)"));
              });

        test ("Data format Decimal lists a sysex7 message's bytes in decimal; its manufacturer ID stays hex",
              [&] ()
              {
                  Capture capture;
                  const std::vector<uint8_t> bytes { 0x41, 0x10, 0x42, 0x12, 0x00, 0x01, 0x02, 0x03 };
                  const auto seq = receiveSysex (capture, bytes);
                  RenderSettings settings;
                  settings.format.data = DataFormat::Decimal;
                  const auto row = RecordRenderer { capture }.render (seq, settings);
                  expectEquals (row.text ("data"), juce::String ("65 16 66 18 0 1 2 3"));
                  expectEquals (row.valuesOf ("manufacturer")[0], juce::String ("0x41"));
              });

        test ("Value format Midi shows a centred pitch bend as 64",
              [&] ()
              {
                  Capture capture;
                  const auto ep = capture.addEndpoint ("A");
                  Packet p { Midi1PitchBend (1_gr, 1_ch, (uint16_t) 8192) };
                  p.endpointIndex = ep;
                  const auto seq  = capture.log.append (p);
                  RenderSettings settings;
                  settings.format.value = ValueFormatType::Midi;
                  const auto row = RecordRenderer { capture }.render (seq, settings);
                  expectEquals (row.valuesOf ("val")[0], juce::String ("64.00"));
              });

        test ("a CI message's MUIDs are identifiers and its device ID is named",
              [&] ()
              {
                  Capture capture;
                  const auto seq = receiveSysex (capture, CiInvalidateMuid::make (1, 0x100, 0x200));
                  RenderSettings settings;
                  settings.format.value = ValueFormatType::Decimal;
                  const auto row = RecordRenderer { capture }.render (seq, settings);
                  expectEquals (row.valuesOf ("src MUID")[0], juce::String ("0x0000100"));
                  expectEquals (row.valuesOf ("device ID")[0], juce::String ("function block (0x7F)"));
              });

        test ("an incomplete message says so on a line of its own, after its fields",
              [&] ()
              {
                  Capture capture;
                  const std::vector<uint8_t> bytes { 1, 2, 3 };
                  Sysex7Message m { 0, bytes };
                  m.incomplete = true;
                  const auto seq = capture.log.append (m);
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expect (isNote (row.lines.back ()));
                  expectEquals (row.text ("data"), juce::String ("01 02 03"));
              });

        test ("an incomplete message's note comes before what is wrong with it",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  // a message another one takes the place of
                  const auto first  = makeSysex7Packets (1_gr, std::vector<uint8_t> (13, 0x41));
                  const auto second = makeSysex7Packets (1_gr, std::vector<uint8_t> { 0x7D, 0x00 });
                  for (const auto& s : { first[0], second[0] })
                      capture.ingest.receive (Packet { s });
                  RenderSettings settings;
                  settings.checkSpecProblems = true;
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                  {
                      if (capture.log.kind (seq) != RecordKind::message || !capture.log.message (seq).incomplete)
                          continue;
                      const auto row  = RecordRenderer { capture }.render (seq, settings);
                      const auto note = std::find_if (row.lines.begin (), row.lines.end (), isNote);
                      expect (note != row.lines.end ());
                      if (note != row.lines.end ())
                          expect (std::next (note) != row.lines.end () && std::next (note)->front ().problem);
                      return;
                  }
                  expect (false, "no incomplete message was recorded");
              });

        test ("an incomplete stream or Flex Data text says so",
              [&] ()
              {
                  Capture capture;
                  const std::vector<uint8_t> bytes { 'G', 'r', 'a', 'n', 'd' };
                  TextMessage stream { StreamStatus::endpointNameNotification, 0, bytes };
                  TextMessage flex { 0, 0, 1, static_cast<int> (FlexDataStatusBank::metadataText),
                                     static_cast<int> (MetadataTextStatus::composerName), bytes };
                  for (auto m : { stream, flex })
                  {
                      const auto whole = RecordRenderer { capture }.render (capture.log.append (m), RenderSettings {});
                      expect (!whole.valuesOf ("").contains ("(incomplete)"));
                      m.incomplete   = true;
                      const auto row = RecordRenderer { capture }.render (capture.log.append (m), RenderSettings {});
                      expect (isNote (row.lines.back ()));
                      expectEquals (row.valuesOf ("text")[0], juce::String ("Grand"));
                  }
              });

        test ("an incomplete text that stops part way through a character shows the whole ones before it",
              [&] ()
              {
                  Capture capture;
                  const auto shown = [&capture] (const std::string& text)
                  {
                      const std::vector<uint8_t> bytes { text.begin (), text.end () };
                      TextMessage m { StreamStatus::endpointNameNotification, 0, bytes };
                      m.incomplete   = true;
                      const auto row = RecordRenderer { capture }.render (capture.log.append (m), RenderSettings {});
                      return row.valuesOf ("text")[0];
                  };
                  // one of each length of character, each a byte short, then one that is all there
                  expectEquals (shown ("Caf\xc3"), juce::String ("Caf"));
                  expectEquals (shown ("A\xe2\x99"), juce::String ("A"));
                  expectEquals (shown ("B\xf0\x9f\x8e"), juce::String ("B"));
                  expectEquals (shown ("Caf\xc3\xa9"), juce::String::fromUTF8 ("Caf\xc3\xa9"));
              });

        test ("a MIDI-CI message renders with its specific name",
              [&] ()
              {
                  Capture capture;
                  const auto seq = receiveSysex (capture, CiInvalidateMuid::make (1, 0x100, 0x200));
                  expect (capture.log.message (seq).type == MessageType::ci);
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expectEquals (row.name, juce::String ("CI Invalidate MUID"));
                  expect (row.style == RowStyle::midiCi);
                  expect (row.has ("target MUID"));
              });

        test ("a MIDI-CI message with no specific rendering gets its name, address and the rest of its payload",
              [&] ()
              {
                  Capture capture;
                  auto bytes = CiInvalidateMuid::make (1, 0x100, 0x200);
                  bytes[3]   = 0x10; // protocol negotiation: no hook renders it
                  const auto seq = receiveSysex (capture, bytes);
                  expect (capture.log.message (seq).type == MessageType::ci);
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expectEquals (row.name, juce::String ("CI Initiate Protocol Negotiation"));
                  expect (row.style == RowStyle::midiCi);
                  expect (row.message);
                  expectEquals (row.valuesOf ("device ID")[0], juce::String ("function block (0x7F)"));
                  expectEquals (row.valuesOf ("grp")[0], juce::String ("1"));
                  expectEquals (row.valuesOf ("src MUID")[0], juce::String ("0x0000100"));
                  expectEquals (row.valuesOf ("dst MUID")[0], juce::String ("broadcast"));
                  // after the 13-byte common header: the target MUID 0x200, 7 bits a byte, LSB first
                  expectEquals (row.text ("data"), juce::String ("00 04 00 00"));
                  // no specific display: the CI family's generic rendering is a fallback row
                  expect (row.fallback);
              });

        test ("the rest of a CI payload is capped at maxDataBytes",
              [&] ()
              {
                  Capture capture;
                  auto bytes = CiInvalidateMuid::make (1, 0x100, 0x200);
                  bytes[3]   = 0x10;
                  const auto seq = receiveSysex (capture, bytes);
                  RenderSettings settings;
                  settings.format.maxDataBytes = 2;
                  const auto row = RecordRenderer { capture }.render (seq, settings);
                  expectEquals (row.text ("data"), juce::String::fromUTF8 ("00 04 (+2 bytes\u2026)"));
              });

        // Property Exchange: chunk rows and joined message rows

        auto lastOf = [] (const Capture& capture, MessageType type)
        {
            for (auto seq = capture.log.endSequence (); seq-- > capture.log.firstSequence ();)
                if (capture.log.kind (seq) == RecordKind::message && capture.log.message (seq).type == type)
                    return seq;
            jassertfalse;
            return capture.log.firstSequence ();
        };
        auto asText = [] (std::span<const uint8_t> bytes)
        { return std::string { reinterpret_cast<const char*> (bytes.data ()), bytes.size () }; };
        const std::string resourceHeader { R"({"resource":"DeviceInfo","status":200})" };
        const std::string jsonBody { R"({"manufacturer":"Acme","family":"Synth"})" };

        test ("a 1-of-1 PE chunk and its joined message show the same header fields and body",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 5, resourceHeader, 1, 1,
                                                                         jsonBody));
                  RecordRenderer renderer { capture };
                  const auto chunk = renderer.render (lastOf (capture, MessageType::ci), RenderSettings {});
                  const auto joined =
                      renderer.render (lastOf (capture, MessageType::propertyExchange), RenderSettings {});

                  for (const auto* row : { &chunk, &joined })
                  {
                      expectEquals (row->valuesOf ("resource")[0], juce::String ("DeviceInfo"));
                      expectEquals (row->valuesOf ("status")[0], juce::String ("200"));
                      expectEquals (row->valuesOf ("request ID")[0], juce::String ("5"));
                      expect (row->text ("data").contains ("Acme"));
                  }
                  expectEquals (chunk.text ("data"), joined.text ("data"));
                  expectEquals (chunk.valuesOf ("chunk")[0], juce::String ("1 of 1"));
                  expect (!chunk.has ("  value"));
              });

        test ("a joined PE message row and a PE chunk row with short JSON are expandable; a short middle chunk is not",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 5, R"({"status":200})", 1,
                                                                         1, R"({"a":1})"));
                  RecordRenderer renderer { capture };
                  expect (renderer.render (lastOf (capture, MessageType::ci), RenderSettings {}).expandable);
                  expect (renderer.render (lastOf (capture, MessageType::propertyExchange), RenderSettings {})
                              .expandable);

                  const auto middle = receiveSysex (capture,
                                                    CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 7, "", 3, 2, "abc"));
                  expect (!renderer.render (middle, RenderSettings {}).expandable);
              });

        test ("a PE message's full text has its header and its whole body pretty-printed",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  juce::StringArray entries;
                  for (int i = 0; i < 40; ++i)
                      entries.add ("\"key" + juce::String (i) + "\":" + juce::String (i));
                  const auto body = ("{" + entries.joinIntoString (",") + "}").toStdString ();
                  expect (body.size () > 300);
                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 5, resourceHeader, 1, 1,
                                                                         body));
                  const auto text = RecordRenderer { capture }.fullText (lastOf (capture, MessageType::propertyExchange),
                                                                         RenderSettings {}, anyWidth);
                  const auto lines = juce::StringArray::fromLines (text);
                  expect (text.contains ("\nheader:     {\n"), text);
                  expect (text.contains ("\ndata:       {\n"), text);
                  // one property per line, indented, to the last
                  for (const auto* key : { "\"resource\": \"DeviceInfo\"", "\"key0\": 0", "\"key39\": 39" })
                  {
                      bool found = false;
                      for (const auto& line : lines)
                          found = found || (line.startsWith (" ") && line.contains (key));
                      expect (found, juce::String (key) + " in\n" + text);
                  }
                  expect (!text.contains (juce::String::fromUTF8 ("\u2026")), text);
              });

        test ("an MDS Message row says how many bytes its data set holds and how many chunks it took",
              [&] ()
              {
                  Capture capture;
                  const int endpoint = capture.addEndpoint ("A");
                  // more than one chunk holds, and far more than a row shows
                  const std::vector<uint8_t> data (60000, 0x55);
                  for (auto packet : makeMixedDataSetPackets (1_gr, 1, 0x0041, 0x10, 1, 2, data))
                  {
                      packet.endpointIndex = endpoint;
                      capture.ingest.receive (packet);
                  }
                  const RecordRenderer renderer { capture };
                  const auto row = renderer.render (lastOf (capture, MessageType::mixedDataSet), RenderSettings {});
                  expectEquals (row.text ("bytes"), juce::String ("60000"));
                  expectEquals (row.text ("chunks"), juce::String ("2"));
              });

        test ("an MDS Message row is three lines: what it is, how big it is, then its data",
              [&] ()
              {
                  Capture capture;
                  const int endpoint = capture.addEndpoint ("A");
                  const auto receive = [&] (Packet packet)
                  {
                      packet.endpointIndex = endpoint;
                      capture.ingest.receive (packet);
                  };
                  const RecordRenderer renderer { capture };
                  // the last data set's row, a line of text for each of its lines
                  const auto lines = [&] ()
                  {
                      const auto row = renderer.render (lastOf (capture, MessageType::mixedDataSet), RenderSettings {});
                      juce::StringArray out;
                      for (const auto& line : row.lines)
                      {
                          juce::StringArray fields;
                          for (const auto& field : line)
                              fields.add ((field.label + " " + field.value).trim ());
                          out.add (fields.joinIntoString (", "));
                      }
                      return out.joinIntoString ("\n");
                  };
                  const juce::String ids { "grp 1, MDS ID 1, manufacturer 0x41, device ID 0x0010, sub ID 1 0x0001, "
                                            "sub ID 2 0x0002\n" };

                  for (const auto& packet : makeMixedDataSetPackets (1_gr, 1, 0x0041, 0x10, 1, 2,
                                                                     std::vector<uint8_t> { 1, 2, 3 }))
                      receive (packet);
                  expectEquals (lines (), ids + "bytes 3, chunks 1\ndata 01 02 03");

                  // one its sender gave up on
                  receive (MixedDataSetHeader (1_gr, 1, 16, 0, 1, 0x0041, 0x10, 1, 2));
                  receive (MixedDataSetHeader (1_gr, 1, 16, 0, 0, 0x0041, 0x10, 1, 2));
                  expectEquals (lines (), ids + "bytes 0, chunks 2\ndata\n(incomplete)");
              });

        test ("an MDS Message row's data is a field for each column of 16 bytes, written as the detail panel writes them",
              [&] ()
              {
                  Capture capture;
                  const int endpoint = capture.addEndpoint ("A");
                  std::vector<uint8_t> data;
                  for (int i = 0; i < 40; ++i)
                      data.push_back (static_cast<uint8_t> (i));
                  for (auto packet : makeMixedDataSetPackets (1_gr, 1, 0x0041, 0x10, 1, 2, data))
                  {
                      packet.endpointIndex = endpoint;
                      capture.ingest.receive (packet);
                  }
                  const RecordRenderer renderer { capture };
                  const auto at      = lastOf (capture, MessageType::mixedDataSet);
                  const auto columns = [&] (const RenderSettings& settings)
                  {
                      juce::StringArray out;
                      const auto row = renderer.render (at, settings);
                      for (const auto& field : row.lines.back ())
                      {
                          expect (field.column);
                          out.add ((field.label + "|" + field.value));
                      }
                      return out.joinIntoString ("\n");
                  };

                  RenderSettings settings;
                  settings.format.maxDataBytes = 40;
                  expectEquals (columns (settings),
                                juce::String ("data|00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F\n"
                                              "|10 11 12 13 14 15 16 17 18 19 1A 1B 1C 1D 1E 1F\n"
                                              "|20 21 22 23 24 25 26 27"));
                  expect (!renderer.render (at, settings).expandable);

                  settings.format.maxDataBytes = 18;
                  settings.format.data         = DataFormat::Decimal;
                  expectEquals (columns (settings),
                                juce::String::fromUTF8 ("data|  0   1   2   3   4   5   6   7   8   9  10  11  12  13  14  15\n"
                                                        "| 16  17\n"
                                                        "|(+22 bytes\xe2\x80\xa6)"));
                  expect (renderer.render (at, settings).expandable);
              });

        test ("a PE header's spec problems are under the header in the row and the full text, only while the check is on",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 5, R"({"message":"hi"})", 1, 1,
                                                                         R"({"a":1})"));
                  RecordRenderer renderer { capture };
                  const auto broken = lastOf (capture, MessageType::propertyExchange);
                  RenderSettings check;
                  check.checkSpecProblems = true;
                  const auto text   = renderer.fullText (broken, check, anyWidth);
                  const auto at     = text.indexOf (
                      juce::String::fromUTF8 ("\nspec problem: no status in the reply (M2-103 \xc2\xa7""7.4)\n"));
                  expect (at > text.indexOf ("\nheader:"), text);
                  expect (at < text.indexOf ("\ndata:"), text);
                  expectEquals (renderer.render (broken, check).text ("spec problem"),
                                juce::String ("no status in the reply"), "a row cites no section");
                  expect (renderer.render (broken, check).hasSpecProblem ());
                  expect (!renderer.render (broken, RenderSettings {}).hasSpecProblem ());
                  expect (!renderer.render (broken, RenderSettings {}).has ("spec problem"));
                  expect (!renderer.fullText (broken, RenderSettings {}, anyWidth).contains ("spec problem"));

                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 6, R"({"status":200})", 1, 1,
                                                                         R"({"a":1})"));
                  const auto clean = renderer.fullText (lastOf (capture, MessageType::propertyExchange), check, anyWidth);
                  expect (!clean.contains ("spec problem"), clean);
              });

        test ("a MIDI-CI message's spec problems are in its row only while the check is on, and only if received",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  auto bytes = CiProfileInquiry::make (2, 0x100, 0x200);
                  bytes[1]   = 0x10;
                  receiveSysex (capture, bytes);
                  RecordRenderer renderer { capture };
                  const auto at = lastOf (capture, MessageType::ci);
                  RenderSettings check;
                  check.checkSpecProblems = true;
                  expectEquals (renderer.render (at, check).text ("spec problem"), juce::String ("reserved device ID"));
                  expect (renderer.render (at, check).hasSpecProblem ());
                  expect (renderer.fullText (at, check, anyWidth)
                              .contains (juce::String::fromUTF8 ("reserved device ID (M2-101 \xc2\xa7""5.2.1)")));
                  expect (!renderer.render (at, RenderSettings {}).has ("spec problem"));

                  // a type with no display of its own is marked too
                  bytes[1] = 0x7F;
                  bytes[3] = 0x2A;
                  receiveSysex (capture, bytes);
                  const auto unknown = renderer.render (lastOf (capture, MessageType::ci), check);
                  expect (unknown.fallback);
                  expectEquals (unknown.text ("spec problem"), juce::String ("reserved message type"));

                  const auto packets = makeSysex7Packets (1_gr, bytes);
                  std::vector<Packet> sent (packets.begin (), packets.end ());
                  capture.ingest.transmit (scope::Message { MessageType::ci, 0, bytes }, sent);
                  const auto tx = lastOf (capture, MessageType::ci);
                  expect (capture.log.message (tx).direction == Direction::tx);
                  expect (!renderer.render (tx, check).has ("spec problem"));
                  expect (!renderer.render (tx, check).hasSpecProblem ());
              });

        test ("a row with a spec problem is expandable: only the record written in full says which section it breaks",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  capture.ingest.receive (Packet { { 0x10F80102u, 0, 0, 0 } });
                  const auto packet = capture.log.endSequence () - 1;
                  auto bytes        = CiProfileInquiry::make (2, 0x100, 0x200);
                  bytes[1]          = 0x10;
                  receiveSysex (capture, bytes);
                  const auto message = lastOf (capture, MessageType::ci);

                  RecordRenderer renderer { capture };
                  RenderSettings check;
                  check.checkSpecProblems = true;
                  for (const auto record : { packet, message })
                  {
                      expect (renderer.render (record, check).expandable, juce::String (record));
                      expect (!renderer.render (record, RenderSettings {}).expandable, juce::String (record));
                  }
              });

        test ("an inquiry's full text is checked as an inquiry: a Get with no resource says so",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  receiveSysex (capture, CiPeGetPropertyDataInquiry::make (1, 0x100, 0x200, 5, R"({"resId":"x"})"));
                  RenderSettings check;
                  check.checkSpecProblems = true;
                  const auto text = RecordRenderer { capture }.fullText (lastOf (capture, MessageType::propertyExchange),
                                                                         check, anyWidth);
                  expect (text.contains ("no \"resource\""), text);
                  expect (!text.contains (scope::peNoStatusProblem.what), text);
              });

        test ("a 1-of-1 chunk with zlib+Mcoded7 data shows the decoded JSON",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  const std::string header { R"({"resource":"DeviceInfo","mutualEncoding":"zlib+Mcoded7"})" };
                  const auto payload = PeMessage::make (header, jsonBody, PeEncoding::zlibMcoded7);
                  const PeMessage encoded { 0, PeAddress {}, payload };
                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 6, header, 1, 1,
                                                                         asText (encoded.propertyData ())));
                  RecordRenderer renderer { capture };
                  const auto chunk = renderer.render (lastOf (capture, MessageType::ci), RenderSettings {});
                  const auto joined =
                      renderer.render (lastOf (capture, MessageType::propertyExchange), RenderSettings {});
                  expect (chunk.text ("data").startsWith ("{"));
                  expect (chunk.text ("data").contains ("Acme"));
                  expectEquals (chunk.text ("data"), joined.text ("data"));
              });

        test ("a chunk of a multi-chunk reply shows N of M, its byte count and its bytes in the Data format",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  const auto seq = receiveSysex (capture,
                                                 CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 7, "", 3, 2, "abc"));
                  expect (capture.log.message (seq).type == MessageType::ci);
                  RecordRenderer renderer { capture };
                  const auto hex = renderer.render (seq, RenderSettings {});
                  expectEquals (hex.valuesOf ("chunk")[0], juce::String ("2 of 3"));
                  expectEquals (hex.valuesOf ("bytes")[0], juce::String ("3"));
                  expectEquals (hex.text ("data"), juce::String ("61 62 63"));

                  RenderSettings decimal;
                  decimal.format.data = DataFormat::Decimal;
                  expectEquals (renderer.render (seq, decimal).text ("data"), juce::String ("97 98 99"));
              });

        test ("a chunk whose total is unknown shows N of ?",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  const auto seq = receiveSysex (capture,
                                                 CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 8, "", 0, 4, "x"));
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expectEquals (row.valuesOf ("chunk")[0], juce::String ("4 of ?"));
              });

        test ("chunk 1 shows the header one field per property; chunk 2 has no header fields",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  receiveSysex (capture,
                                CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 9, resourceHeader, 2, 1, "{\"a\""));
                  const auto first = lastOf (capture, MessageType::ci);
                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 9, "", 2, 2, ":1}"));
                  const auto second = lastOf (capture, MessageType::ci);
                  RecordRenderer renderer { capture };

                  const auto one = renderer.render (first, RenderSettings {});
                  expectEquals (one.valuesOf ("resource")[0], juce::String ("DeviceInfo"));
                  expectEquals (one.valuesOf ("status")[0], juce::String ("200"));
                  expectEquals (one.valuesOf ("chunk")[0], juce::String ("1 of 2"));

                  const auto two = renderer.render (second, RenderSettings {});
                  expect (!two.has ("resource"));
                  expect (!two.has ("header"));
                  expectEquals (two.valuesOf ("chunk")[0], juce::String ("2 of 2"));
              });

        test ("a PE message says how many chunks it came in, and whether it ended cleanly, as a labelled value",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  auto joinedRow = [&] ()
                  {
                      for (auto seq = capture.log.endSequence (); seq-- > capture.log.firstSequence ();)
                          if (capture.log.kind (seq) == RecordKind::message
                              && capture.log.message (seq).type == MessageType::propertyExchange)
                              return RecordRenderer { capture }.render (seq, RenderSettings {});
                      return Row {};
                  };

                  receiveSysex (capture,
                                CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 5, resourceHeader, 2, 1, "{"));
                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 5, "", 2, 2, "}"));
                  expectEquals (joinedRow ().valuesOf ("chunks")[0], juce::String ("2"));

                  // chunk 2 of 3 never comes
                  receiveSysex (capture,
                                CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 6, resourceHeader, 3, 1, "{"));
                  receiveSysex (capture, CiPeGetPropertyDataReply::make (1, 0x100, 0x200, 6, "", 3, 3, "}"));
                  expectEquals (joinedRow ().valuesOf ("chunks")[0], juce::String ("1"));
                  expect (isNote (joinedRow ().lines.back ()));
              });

        test ("a problem found across messages marks its record; an incomplete message alone is not one",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("A");
                  RenderSettings check;
                  check.checkSpecProblems = true;
                  // a SysEx 7 End with no Start
                  capture.ingest.receive (Packet { { 0x30310100u, 0, 0, 0 } });
                  const RecordRenderer renderer { capture };
                  expect (renderer.render (capture.log.firstSequence (), check).hasSpecProblem ());

                  Row incomplete;
                  RowBuilder builder { incomplete };
                  builder.addIncompleteNote ();
                  expect (!incomplete.hasSpecProblem ());
              });

        // a packet of these words, rendered with "Check for spec problems" as given
        auto checkedRow = [] (std::initializer_list<uint32_t> words, bool check, Direction direction, auto use)
        {
            Capture capture;
            const auto ep = capture.addEndpoint ("Synth");
            const std::vector<uint32_t> data { words };
            Packet p { data.data (), data.size () };
            p.endpointIndex = ep;
            if (direction == Direction::tx)
                capture.ingest.transmit (p);
            else
                capture.ingest.receive (p);
            const RecordRenderer renderer { capture };
            RenderSettings settings;
            settings.checkSpecProblems = check;
            // the packet, ahead of any message it completes
            const auto seq = capture.log.firstSequence ();
            use (renderer.render (seq, settings), renderer.fullText (seq, settings, anyWidth));
        };
        const auto bitsOf = [] (const Row& row)
        {
            std::vector<Field> out;
            for (const auto& field : row.fields ())
                if (field.badBits)
                    out.push_back (field);
            return out;
        };

        test ("a packet with a spec problem is marked only while the check is on",
              [&] ()
              {
                  // off unless asked for
                  expect (!RenderSettings {}.checkSpecProblems);
                  checkedRow ({ 0x10F80102u }, false, Direction::rx,
                              [&] (const Row& row, const juce::String& full)
                              {
                                  expect (!row.has ("spec problem"));
                                  expect (bitsOf (row).empty ());
                                  expect (!row.hasSpecProblem ());
                                  expect (!row.expandable);
                                  expect (!full.contains ("spec problem"));
                              });
                  checkedRow ({ 0x10F80102u }, true, Direction::rx,
                              [&] (const Row& row, const juce::String&)
                              {
                                  expectEquals (row.text ("spec problem"), juce::String ("reserved bits set"));
                                  // the detail panel says which rule it breaks
                                  expect (row.hasSpecProblem ());
                                  expect (row.expandable);
                              });
              });

        test ("the row shows the packet's bits, a half word to a field, with the bad ones marked",
              [&] ()
              {
                  checkedRow ({ 0x10F80102u }, true, Direction::rx,
                              [&] (const Row& row, const juce::String&)
                              {
                                  const auto bits = bitsOf (row);
                                  expectEquals (static_cast<int> (bits.size ()), 2);
                                  if (bits.size () != 2)
                                      return;
                                  expectEquals (bits[0].label, juce::String ("bits"));
                                  expectEquals (bits[0].value, juce::String ("0001 0000 1111 1000"));
                                  expect (*bits[0].badBits == 0u);
                                  // led by a space, to stand apart from the half it continues
                                  expectEquals (bits[1].value, juce::String (" 0000 0001 0000 0010"));
                                  expect (*bits[1].badBits == 0x0102u);
                              });
                  // a longer packet: a line for each word, numbered
                  checkedRow ({ 0x30027D01u, 0x00000100u }, true, Direction::rx,
                              [&] (const Row& row, const juce::String&)
                              {
                                  const auto bits = bitsOf (row);
                                  expectEquals (static_cast<int> (bits.size ()), 4);
                                  if (bits.size () != 4)
                                      return;
                                  expectEquals (bits[0].label, juce::String ("bits 1"));
                                  expectEquals (bits[2].label, juce::String ("bits 2"));
                                  expect (*bits[3].badBits == 0x0100u);
                              });
              });

        test ("a screen reader hears what is wrong, not the digits",
              [&] ()
              {
                  checkedRow ({ 0x10F80102u }, true, Direction::rx,
                              [&] (const Row& row, const juce::String&)
                              {
                                  const auto spoken = spokenText (row);
                                  expect (spoken.contains ("spec problem reserved bits set"), spoken);
                                  expect (!spoken.contains ("0001 0000"), spoken);
                              });
              });

        test ("written in full, a problem names its section, with a ^ under each bad bit",
              [&] ()
              {
                  checkedRow ({ 0x10F80102u }, true, Direction::rx,
                              [&] (const Row&, const juce::String& full)
                              {
                                  const auto section = juce::String::fromUTF8 ("(M2-104 \u00a77.6)");
                                  expect (full.contains ("reserved bits set " + section), full);
                                  const auto lines = juce::StringArray::fromLines (full);
                                  int at           = -1;
                                  for (int i = 0; i < lines.size (); ++i)
                                      if (lines[i].contains ("0001 0000 1111 1000 0000 0001 0000 0010"))
                                          at = i;
                                  expect (at >= 0 && at + 1 < lines.size (), full);
                                  if (at < 0 || at + 1 >= lines.size ())
                                      return;
                                  const int start  = lines[at].indexOf ("0001 0000");
                                  const auto under = lines[at + 1];
                                  // bit 8 and bit 1, counting from the right
                                  expectEquals (under.indexOfChar ('^') - start, 28);
                                  expectEquals (under.lastIndexOfChar ('^') - start, 37);
                              });
              });

        test ("written too narrow for 32 bits, each half has its own carets under it",
              [&] ()
              {
                  Capture capture;
                  Packet packet { { 0x10F80102u, 0, 0, 0 } };
                  packet.endpointIndex = capture.addEndpoint ("Device");
                  capture.ingest.receive (packet);
                  RenderSettings settings;
                  settings.checkSpecProblems = true;

                  const RecordRenderer renderer { capture };
                  for (const int width : { 40, 24 })
                  {
                      const auto full  = renderer.fullText (capture.log.firstSequence (), settings, width);
                      const auto lines = juce::StringArray::fromLines (full);
                      int first        = -1;
                      for (int i = 0; i < lines.size (); ++i)
                          if (lines[i].endsWith ("0001 0000 1111 1000"))
                              first = i;
                      expect (first >= 0 && first + 2 < lines.size (), full);
                      if (first < 0 || first + 2 >= lines.size ())
                          continue;
                      // the first half is clean, so the second follows at once, with its carets under it
                      const auto second = lines[first + 1];
                      const int start   = second.indexOf ("0000 0001 0000 0010");
                      expect (start >= 0, full);
                      expectEquals (lines[first + 2].indexOfChar ('^') - start, 8);
                      expectEquals (lines[first + 2].lastIndexOfChar ('^') - start, 17);
                      for (const auto& line : lines)
                          if (line.containsChar ('^') || line.endsWith ("1000") || line.endsWith ("0010"))
                              expect (line.length () <= width, full);
                  }
              });

        test ("sent packets and clean packets are never marked; a reserved message type is",
              [&] ()
              {
                  const auto unmarked = [&] (const Row& row, const juce::String&)
                  {
                      expect (!row.has ("spec problem"));
                      expect (bitsOf (row).empty ());
                  };
                  checkedRow ({ 0x10F80102u }, true, Direction::tx, unmarked);
                  checkedRow ({ 0x10F80000u }, true, Direction::rx, unmarked);
                  checkedRow ({ 0x60000000u }, true, Direction::rx,
                              [&] (const Row& row, const juce::String&)
                              { expectEquals (row.text ("spec problem"), juce::String ("reserved message type")); });
              });

        /// The fields of a packet's row as a screen reader says them, without its raw words, time or name.
        const auto fieldsOf = [] (const Packet& packet)
        {
            Capture capture;
            RenderSettings settings;
            settings.umpShowRawData = false;
            Row row = RecordRenderer { capture }.render (capture.log.append (packet), settings);
            row.time = row.endpoint = row.name = {};
            return spokenText (row);
        };

        test ("stream rows name their fields in words, and list the flags that are set",
              [&] ()
              {
                  expectEquals (fieldsOf (EndpointDiscovery (1, 1, true, true, true, true, true)),
                                juce::String ("UMP version 1.1, requests endpoint info, device identity, endpoint name, "
                                              "product instance ID, stream config"));
                  expectEquals (fieldsOf (EndpointDiscovery (1, 1, false, false, true, false, false)),
                                juce::String ("UMP version 1.1, requests endpoint name"));
                  expectEquals (fieldsOf (EndpointInfoNotification (1, 1, true, 3, true, true, false, false)),
                                juce::String ("UMP version 1.1, function blocks 3 (static), protocols MIDI 1.0, MIDI 2.0, "
                                              "JR timestamps none"));
                  expectEquals (fieldsOf (EndpointInfoNotification (1, 1, false, 3, true, false, true, false)),
                                juce::String ("UMP version 1.1, function blocks 3 (dynamic), protocols MIDI 2.0, "
                                              "JR timestamps receive"));
                  expectEquals (fieldsOf (StreamConfigurationRequest (2, true, true)),
                                juce::String ("protocol MIDI 2.0 (0x02), JR timestamps receive, transmit"));
                  expectEquals (fieldsOf (FunctionBlockDiscovery (0xFF, true, true)),
                                juce::String ("function block all, requests info, name"));

                  FunctionBlockInfoNotification block { Packet { Packet::Words { 0xF0110000, 0, 0, 0 } } };
                  block.functionBlockNumber (1);
                  block.active (true);
                  block.direction (3);
                  block.uiHint (2);
                  block.firstGroup (0);
                  block.numGroups (4);
                  block.midiCiVersion (2);
                  block.maxSysex8Streams (1);
                  expectEquals (fieldsOf (block),
                                juce::String ("active Y, function block 1, direction Bidirectional (3), UI hint sender (2), "
                                              "MIDI 1.0 port no (0), groups 1-4, MIDI-CI 1.2 (2), SysEx 8 streams 1"));
              });

        test ("flex data rows read as music, and show a channel only when addressed to one",
              [&] ()
              {
                  expectEquals (fieldsOf (SetTempo (1_gr, 120.0)),
                                juce::String::fromUTF8 ("grp 1, tempo 120.000 bpm (50000000 \u00d7 10 ns)"));
                  expectEquals (fieldsOf (SetTimeSignature (1_gr, 6, 3, 8)),
                                juce::String ("grp 1, time 6/8, 1/32 notes per 24 clocks 8"));
                  expectEquals (fieldsOf (SetMetronome (1_gr, 24, 4, 0, 0, 2, 0)),
                                juce::String ("grp 1, clocks per click 24, bar accents 4, subdivisions 1 2"));
                  expectEquals (fieldsOf (SetKeySignature (1_gr, 3, TonicNote::f)),
                                juce::String ("grp 1, key 3 sharps (+3), tonic F#"));

                  const uint8_t text[] { 'H', 'i' };
                  FlexDataText lyric { 1_gr, FlexDataFormat::complete, FlexDataStatusBank::performanceText, 1, text, 2 };
                  expectEquals (fieldsOf (lyric), juce::String ("grp 1, part Complete (0x0), text \"Hi\""));
                  lyric.address (FlexDataAddress::channel);
                  lyric.userChannel (5);
                  expectEquals (fieldsOf (lyric), juce::String ("grp 1, ch 5, part Complete (0x0), text \"Hi\""));

                  const auto messageRow = [&] (const FlexDataText& packet)
                  {
                      Capture capture;
                      Packet p { packet };
                      p.endpointIndex = capture.addEndpoint ("A");
                      capture.ingest.receive (p);
                      const auto seq = capture.log.endSequence () - 1;
                      expect (capture.log.kind (seq) == RecordKind::message);
                      return RecordRenderer { capture }.render (seq, RenderSettings {});
                  };
                  expectEquals (messageRow (lyric).text ("ch"), juce::String ("5"));
                  lyric.address (FlexDataAddress::group);
                  lyric.channel (0);
                  expect (!messageRow (lyric).has ("ch"));
              });

        test ("SysEx 8, Mixed Data Set and JR rows say what their numbers are",
              [&] ()
              {
                  expectEquals (fieldsOf (MixedDataSetHeader (1_gr, 1, 16, 5, 2, 0x0041, 0x10, 1, 2)),
                                juce::String ("grp 1, MDS ID 1, bytes 16, chunk 2 of 5, manufacturer 0x41, "
                                              "device ID 0x0010, sub ID 1 0x0001, sub ID 2 0x0002"));
                  expect (fieldsOf (MixedDataSetHeader (1_gr, 1, 16, 0, 2, 0x0041, 0x10, 1, 2)).contains ("chunk 2 of ?"));
                  expect (fieldsOf (MixedDataSetHeader (1_gr, 1, 16, 1, 1, 0xA109, 0x10, 1, 2)).contains ("manufacturer 00 21 09,"));
                  // a complete packet of the stream ID (7) and one byte
                  expect (fieldsOf (Packet { Packet::Words { 0x50020742, 0, 0, 0 } }).contains ("stream ID 7"));
                  expectEquals (fieldsOf (JrTimestamp (1000)), juce::String ("ticks 1000 (32.000 ms)"));
              });

        test ("a SysEx 8 message names its manufacturer, from its first two bytes, and still lists them",
              [&] ()
              {
                  const auto spoken = [&] (std::vector<uint8_t> bytes)
                  {
                      Capture capture;
                      const auto ep = capture.addEndpoint ("Synth");
                      for (const auto& s : makeSysex8Packets (1_gr, 7, bytes))
                      {
                          Packet p { s };
                          p.endpointIndex = ep;
                          capture.ingest.receive (p);
                      }
                      const auto seq = capture.log.endSequence () - 1;
                      expect (capture.log.kind (seq) == RecordKind::message);
                      return spokenText (RecordRenderer { capture }.render (seq, RenderSettings {}));
                  };
                  const auto three = spoken ({ 0xA1, 0x09, 0x10 });
                  expect (three.endsWith ("grp 1, stream ID 7, manufacturer 00 21 09, data A1 09 10"), three);
                  const auto one = spoken ({ 0x00, 0x41, 0x10 });
                  expect (one.endsWith ("grp 1, stream ID 7, manufacturer 0x41, data 00 41 10"), one);
                  // too short to hold one
                  const auto none = spoken ({ 0x00 });
                  expect (none.endsWith ("grp 1, stream ID 7, data 00"), none);
              });

        test ("registered controllers are named, assignable ones are not, and a relative change keeps its sign",
              [&] ()
              {
                  const auto pitch = fieldsOf (Midi2RegisteredPerNoteController (Packet { Packet::Words { 0x40003C03, 0, 0, 0 } }));
                  expect (pitch.contains ("ctrl Pitch 7.25 (3)"), pitch);
                  const auto own = fieldsOf (Packet { Packet::Words { 0x40103C03, 0, 0, 0 } });
                  expect (own.contains ("ctrl 3"), own);
                  const auto rpn = fieldsOf (Packet { Packet::Words { 0x40200001, 0, 0, 0 } });
                  expect (rpn.contains ("bank 0, ctrl Fine Tuning (1)"), rpn);
                  const auto nrpn = fieldsOf (Packet { Packet::Words { 0x40300001, 0, 0, 0 } });
                  expect (nrpn.contains ("bank 0, ctrl 1"), nrpn);
                  const auto down = fieldsOf (Packet { Packet::Words { 0x40400001, 0xFFFFFFFF, 0, 0 } });
                  expect (down.contains ("ctrl Fine Tuning (1), val -0x00000001"), down);
                  const auto nrpnDown = fieldsOf (Packet { Packet::Words { 0x40500001, 0xFFFFFFFF, 0, 0 } });
                  expect (nrpnDown.contains ("ctrl 1, val -0x00000001"), nrpnDown);
              });

        test ("an ACK or NAK names its status and the message it answers",
              [&] ()
              {
                  Capture capture;
                  capture.addEndpoint ("Synth");
                  const RecordRenderer renderer { capture };
                  const auto spoken = [&] (const std::vector<uint8_t>& bytes)
                  { return spokenText (renderer.render (receiveSysex (capture, bytes), RenderSettings {})); };

                  const auto nak = spoken (CiNak::make (2, 0x100, 0x200, CiType::discoveryInquiry, CiNakStatus::malformed, 0, {}, ""));
                  expect (nak.contains ("original message CI Discovery Inquiry (0x70), status Message was malformed (0x41), "
                                        "status data 0,"),
                          nak);
                  const auto busy = spoken (CiNak::make (2, 0x100, 0x200, CiType::discoveryInquiry, CiNakStatus::busy, 5, {}, ""));
                  expect (busy.contains ("status Busy, try again (0x43), status data 5 (500 ms)"), busy);
                  const auto wait = spoken (CiAck::make (2, 0x100, 0x200, 0x05, CiAckStatus::timeout, 3, {}, ""));
                  expect (wait.contains ("original message Unknown (0x05), status Timeout wait (0x10), status data 3 (300 ms)"),
                          wait);
                  const auto inquiry = spoken (CiEndpointInquiry::make (2, 0x100, 0x200, 0));
                  expect (inquiry.contains ("status product instance ID (0x00)"), inquiry);
              });

#if JUCE_DEBUG
        test ("every record of the scripted test traffic has a specific row, not the raw fallback",
              [&] ()
              {
                  Capture capture;
                  const int endpoint = capture.addEndpoint ("Script");
                  for (const auto& event : syntheticScript ())
                  {
                      auto packet          = event.packet;
                      packet.endpointIndex = endpoint;
                      capture.ingest.receive (packet);
                  }

                  const RecordRenderer renderer { capture };
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                  {
                      const bool isPacket = capture.log.kind (seq) == RecordKind::packet;
                      const auto row      = renderer.render (seq, RenderSettings {});
                      expect (!row.fallback,
                              juce::String (isPacket ? "packet " : "message ") + juce::String (seq) + ": " + row.name);
                      for (const auto& manufacturer : row.valuesOf ("manufacturer"))
                          expect (!manufacturer.contains ("Reserved"), row.name + ": " + manufacturer);
                  }
              });
#endif
    }
};

static Test_RecordRenderer testRecordRenderer;
