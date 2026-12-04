#include <juce_core/juce_core.h>

#include "midi/ci/management.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/sysex7.h"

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
                  expectEquals (row.endpoint, juce::String ("Synth"));
                  expectEquals (row.time, fmt::time (1.5));
                  expectEquals (row.valuesOf ("grp")[0], juce::String ("1"));
                  expectEquals (row.valuesOf ("ch")[0], juce::String ("2"));
                  expectEquals (row.valuesOf ("vel")[0], juce::String ("0x8000"));
                  expectEquals ((int) row.lines.size (), 2);
                  expectEquals (row.lines[1].front ().label, juce::String ("ump"));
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
                  expectEquals (row.valuesOf ("mfr")[0], juce::String ("0x41"));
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

        test ("an incomplete message says so",
              [&] ()
              {
                  Capture capture;
                  const std::vector<uint8_t> bytes { 1, 2, 3 };
                  Sysex7Message m { 0, bytes };
                  m.incomplete = true;
                  const auto seq = capture.log.append (m);
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expect (row.valuesOf ("").contains ("(incomplete)"));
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

        test ("a MIDI-CI message with no specific rendering still gets a row",
              [&] ()
              {
                  Capture capture;
                  auto bytes = CiInvalidateMuid::make (1, 0x100, 0x200);
                  bytes[3]   = 0x10; // protocol negotiation: no hook renders it
                  const auto seq = receiveSysex (capture, bytes);
                  expect (capture.log.message (seq).type == MessageType::ci);
                  const auto row = RecordRenderer { capture }.render (seq, RenderSettings {});
                  expectEquals (row.name, juce::String (messageName (capture.log.message (seq))));
                  expect (row.style == RowStyle::midiCi);
                  expect (row.message);
                  expect (row.text ("data").startsWith ("7E 7F 0D 10"));
              });

        test ("a fallback row caps the payload at maxDataBytes",
              [&] ()
              {
                  Capture capture;
                  auto bytes = CiInvalidateMuid::make (1, 0x100, 0x200);
                  bytes[3]   = 0x10;
                  const auto seq = receiveSysex (capture, bytes);
                  RenderSettings settings;
                  settings.format.maxDataBytes = 4;
                  const auto row = RecordRenderer { capture }.render (seq, settings);
                  expect (row.text ("data").startsWith ("7E 7F 0D 10 (+"));
                  expect (row.text ("data").endsWith (juce::String::fromUTF8 (" bytes\u2026)")));
              });
    }
};

static Test_RecordRenderer testRecordRenderer;
