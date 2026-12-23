// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_ValueFormat : public TestSuite
{
public:
    Test_ValueFormat ()
    : TestSuite ("ValueFormat", "View")
    {
    }

    void runTest () override
    {
        using fmt::Scale;
        const auto with = [] (ValueFormatType value)
        {
            fmt::Settings s;
            s.value = value;
            return s;
        };
        const auto decimal = with (ValueFormatType::Decimal);
        const auto hex     = with (ValueFormatType::Hex);
        const auto flt     = with (ValueFormatType::Float);
        const auto midi    = with (ValueFormatType::Midi);
        const auto percent = with (ValueFormatType::Percent);
        const auto uni     = Scale::unipolar;
        const auto bi      = Scale::bipolar;

        test ("time: seconds and milliseconds, then minutes and hours as they are reached",
              [&] ()
              {
                  expectEquals (fmt::time (1.5), juce::String ("1.500"));
                  expectEquals (fmt::time (12.034), juce::String ("12.034"));
                  expectEquals (fmt::time (62.0), juce::String ("1:02.000"));
                  expectEquals (fmt::time (3600.0 + 2.0 * 60.0 + 3.25), juce::String ("1:02:03.250"));
              });

        test ("quantity, Decimal: the raw value, whatever its width or scale",
              [&] ()
              {
                  expectEquals (fmt::quantity (0u, 7, uni, decimal), juce::String ("0"));
                  expectEquals (fmt::quantity (127u, 7, uni, decimal), juce::String ("127"));
                  expectEquals (fmt::quantity (8192u, 14, bi, decimal), juce::String ("8192"));
                  expectEquals (fmt::quantity (0xFFFFu, 16, uni, decimal), juce::String ("65535"));
                  expectEquals (fmt::quantity (0xFFFFFFFFu, 32, uni, decimal), juce::String ("4294967295"));
              });

        test ("quantity, Hex: 0x and upper-case digits padded to the width",
              [&] ()
              {
                  expectEquals (fmt::quantity (0x7Fu, 7, uni, hex), juce::String ("0x7F"));
                  expectEquals (fmt::quantity (0x5u, 7, uni, hex), juce::String ("0x05"));
                  expectEquals (fmt::quantity (0x2000u, 14, bi, hex), juce::String ("0x2000"));
                  expectEquals (fmt::quantity (0xFFFFu, 16, uni, hex), juce::String ("0xFFFF"));
                  expectEquals (fmt::quantity (0x0000ABCDu, 32, uni, hex), juce::String ("0x0000ABCD"));
                  expectEquals (fmt::quantity (0xFFFFFFFFu, 32, uni, hex), juce::String ("0xFFFFFFFF"));
              });

        test ("quantity, Float unipolar: MIN, MID and MAX at the ends and centre, else 0..1",
              [&] ()
              {
                  for (const int bits : { 7, 14, 16, 32 })
                  {
                      const auto max = bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1u;
                      expectEquals (fmt::quantity (0u, bits, uni, flt), juce::String ("MIN"));
                      expectEquals (fmt::quantity (1u << (bits - 1), bits, uni, flt), juce::String ("MID"));
                      expectEquals (fmt::quantity (max, bits, uni, flt), juce::String ("MAX"));
                  }
                  // 32 / 127 ~= 0.252
                  expectEquals (fmt::quantity (32u, 7, uni, flt), juce::String ("0.25"));
                  expectEquals (fmt::quantity (0xC0000000u, 32, uni, flt), juce::String ("0.75"));
              });

        test ("quantity, Float bipolar: MIN, MID and MAX at the ends and centre, else -1..1",
              [&] ()
              {
                  for (const int bits : { 14, 32 })
                  {
                      const auto max = bits == 32 ? 0xFFFFFFFFu : (1u << bits) - 1u;
                      expectEquals (fmt::quantity (0u, bits, bi, flt), juce::String ("MIN"));
                      expectEquals (fmt::quantity (1u << (bits - 1), bits, bi, flt), juce::String ("MID"));
                      expectEquals (fmt::quantity (max, bits, bi, flt), juce::String ("MAX"));
                  }
                  expectEquals (fmt::quantity (0x40000000u, 32, bi, flt), juce::String ("-0.50"));
                  expectEquals (fmt::quantity (0xC0000000u, 32, bi, flt), juce::String ("0.50"));
                  expectEquals (fmt::quantity (8193u, 14, bi, flt), juce::String ("0.00"));
              });

        test ("quantity, Midi: 0..127 with a fraction for wider values",
              [&] ()
              {
                  expectEquals (fmt::quantity (0u, 7, uni, midi), juce::String ("0"));
                  expectEquals (fmt::quantity (64u, 7, uni, midi), juce::String ("64"));
                  expectEquals (fmt::quantity (127u, 7, uni, midi), juce::String ("127"));
                  expectEquals (fmt::quantity (0u, 16, uni, midi), juce::String ("0.00"));
                  expectEquals (fmt::quantity (0x8000u, 16, uni, midi), juce::String ("64.00"));
                  expectEquals (fmt::quantity (0x00000000u, 32, uni, midi), juce::String ("0.00"));
                  expectEquals (fmt::quantity (0x80000000u, 32, uni, midi), juce::String ("64.00"));
                  // top 7 bits = 40, low 25 bits = half of 2^25
                  expectEquals (fmt::quantity (0x51000000u, 32, uni, midi), juce::String ("40.50"));
                  expect (fmt::quantity (0xFFFFFFFFu, 32, uni, midi).startsWith ("127.99"));
              });

        test ("quantity, Midi bipolar: a centred pitch bend reads 64 (regression: it read 63)",
              [&] ()
              {
                  expectEquals (fmt::quantity (8192u, 14, bi, midi), juce::String ("64.00"));
                  expectEquals (fmt::quantity (0x80000000u, 32, bi, midi), juce::String ("64.00"));
                  expectEquals (fmt::quantity (0u, 14, bi, midi), juce::String ("0.00"));
                  expect (fmt::quantity (16383u, 14, bi, midi).startsWith ("127.99"));
              });

        test ("quantity, Percent: 0..100% unipolar, -100..100% bipolar",
              [&] ()
              {
                  expectEquals (fmt::quantity (0u, 7, uni, percent), juce::String ("0.00%"));
                  expectEquals (fmt::quantity (127u, 7, uni, percent), juce::String ("100.00%"));
                  expectEquals (fmt::quantity (0xFFFFFFFFu, 32, uni, percent), juce::String ("100.00%"));
                  expectEquals (fmt::quantity (0u, 14, bi, percent), juce::String ("-100.00%"));
                  expectEquals (fmt::quantity (8192u, 14, bi, percent), juce::String ("0.00%"));
                  expectEquals (fmt::quantity (16383u, 14, bi, percent), juce::String ("100.00%"));
                  expectEquals (fmt::quantity (0x80000000u, 32, bi, percent), juce::String ("0.00%"));
              });

        test ("quantity: precision sets the digits after the point",
              [&] ()
              {
                  auto s      = midi;
                  s.precision = 3;
                  expectEquals (fmt::quantity (0x51000000u, 32, uni, s), juce::String ("40.500"));
                  s.value = ValueFormatType::Float;
                  expectEquals (fmt::quantity (0x40000000u, 32, bi, s), juce::String ("-0.500"));
              });

        test ("identifier: 0x, upper case, padded to the width, for 7, 8, 16, 28 and 32 bits",
              [&] ()
              {
                  expectEquals (fmt::identifier (0x7Fu, 7), juce::String ("0x7F"));
                  expectEquals (fmt::identifier (0x5u, 8), juce::String ("0x05"));
                  expectEquals (fmt::identifier (0xABu, 16), juce::String ("0x00AB"));
                  expectEquals (fmt::identifier (0xABCDEFu, 28), juce::String ("0x0ABCDEF"));
                  expectEquals (fmt::identifier (0xFFFFFFFFu, 32), juce::String ("0xFFFFFFFF"));
              });

        test ("identifier ignores every setting: it takes none",
              [&] ()
              {
                  // the interface has no Settings parameter; a MUID is the same whatever the value format
                  expectEquals (fmt::muid (0x0123456), juce::String ("0x0123456"));
                  expectEquals (fmt::muid (0x0FFFFFFF), juce::String ("broadcast"));
                  const std::vector<uint8_t> rev { 0x01, 0x0A, 0x7F };
                  expectEquals (fmt::identifierBytes (rev), juce::String ("01 0A 7F"));
              });

        test ("data: hex is 2-digit upper case with no prefix; decimal is unpadded",
              [&] ()
              {
                  const std::vector<uint8_t> bytes { 0xF0, 0x41, 0x0A, 0x00 };
                  fmt::Settings s;
                  expectEquals (fmt::data (bytes, s), juce::String ("F0 41 0A 00"));
                  s.data = DataFormat::Decimal;
                  expectEquals (fmt::data (bytes, s), juce::String ("240 65 10 0"));
              });

        test ("data: empty, under, at and over the maxDataBytes cap",
              [&] ()
              {
                  fmt::Settings s;
                  s.maxDataBytes = 3;
                  const std::vector<uint8_t> none;
                  const std::vector<uint8_t> two { 1, 2 };
                  const std::vector<uint8_t> three { 1, 2, 3 };
                  const std::vector<uint8_t> five { 1, 2, 3, 4, 5 };
                  expectEquals (fmt::data (none, s), juce::String ());
                  expectEquals (fmt::data (two, s), juce::String ("01 02"));
                  expectEquals (fmt::data (three, s), juce::String ("01 02 03"));
                  expectEquals (fmt::data (five, s), juce::String::fromUTF8 ("01 02 03 (+2 bytes…)"));
                  s.maxDataBytes = 0;
                  expectEquals (fmt::data (two, s), juce::String::fromUTF8 ("(+2 bytes…)"));
              });

        test ("settings are independent: Midi quantities with decimal data bytes",
              [&] ()
              {
                  const std::vector<uint8_t> bytes { 0xF0, 0x41 };
                  auto s = midi;
                  s.data = DataFormat::Decimal;
                  expectEquals (fmt::quantity (64u, 7, uni, s), juce::String ("64"));
                  expectEquals (fmt::data (bytes, s), juce::String ("240 65"));
                  for (const auto v : { ValueFormatType::Decimal, ValueFormatType::Hex, ValueFormatType::Float,
                                        ValueFormatType::Percent })
                  {
                      fmt::Settings other;
                      other.value = v;
                      expectEquals (fmt::data (bytes, other), juce::String ("F0 41"));
                  }
              });

        test ("words: 8 upper-case hex digits each, no prefix",
              [&] ()
              {
                  const std::vector<uint32_t> w { 0x40903C00u, 0x7FFFu };
                  expectEquals (fmt::words (w), juce::String ("40903C00 00007FFF"));
              });

        test ("number: always decimal",
              [&] ()
              {
                  expectEquals (fmt::number (0), juce::String ("0"));
                  expectEquals (fmt::number (16), juce::String ("16"));
                  expectEquals (fmt::number (-3), juce::String ("-3"));
              });

        test ("text: quoted, stops at a zero byte, escapes what is not printable ASCII",
              [&] ()
              {
                  const std::vector<uint8_t> bytes { 'H', 'i', 0x0A, 0xC3, 0, 'x' };
                  expectEquals (fmt::text (bytes), juce::String ("\"Hi\\x0A\\xC3\""));
              });

        test ("named fields read Name (n), n in the field's radix",
              [&] ()
              {
                  expectEquals (fmt::note (60, OctaveType::Yamaha), juce::String ("C3 (60)"));
                  expectEquals (fmt::note (61, OctaveType::Roland), juce::String ("C#4 (61)"));
                  expectEquals (fmt::note (0, OctaveType::Yamaha), juce::String ("C-2 (0)"));
                  expectEquals (fmt::controller (7), juce::String ("Main Volume (7)"));
                  expectEquals (fmt::controller (64), juce::String ("Sustain Pedal (64)"));
                  expectEquals (fmt::noteAttribute (3, {}), juce::String ("Pitch 7.9 (3)"));
                  expectEquals (fmt::sysexStatus (SysexStatus::start), juce::String ("Start (0x1)"));
                  expectEquals (fmt::textFormat (3), juce::String ("End (0x3)"));
                  expectEquals (fmt::mtcType (MtcMessageType::secondsCountLsb), juce::String ("Seconds LSB (2)"));
                  expectEquals (fmt::chordType (ChordType::minor7th), juce::String ("Minor 7th"));
                  expectEquals (fmt::keySignature (2), juce::String ("2 sharps (+2)"));
                  expectEquals (fmt::keySignature (-1), juce::String ("1 flat (-1)"));
                  expectEquals (fmt::keySignature (0), juce::String ("No accidentals (0)"));
                  expectEquals (fmt::tonic (3, 1), juce::String ("C#"));
                  expectEquals (fmt::tonic (2, -2), juce::String ("Bbb"));
                  expectEquals (fmt::alteration (AlterationType::raise, 5), juce::String ("raise 5"));
                  expectEquals (fmt::protocol (2), juce::String ("MIDI 2.0 (0x02)"));
                  expectEquals (fmt::direction (2), juce::String ("Output (2)"));
                  expectEquals (fmt::deviceId (2), juce::String ("ch 3 (0x02)"));
                  expectEquals (fmt::deviceId (0x7E), juce::String ("group (0x7E)"));
                  expectEquals (fmt::deviceId (0x7F), juce::String ("function block (0x7F)"));
                  expectEquals (fmt::manufacturerId (0x41, 0, 0), juce::String ("0x41"));
                  expectEquals (fmt::manufacturerId (0x00, 0x21, 0x09), juce::String ("00 21 09"));
              });

        test ("an attribute type with no name, and an attribute value, are plain integers in the Data format",
              [&] ()
              {
                  fmt::Settings decimal;
                  decimal.data = DataFormat::Decimal;
                  expectEquals (fmt::noteAttribute (9, {}), juce::String ("0x09"));
                  expectEquals (fmt::noteAttribute (0x10, decimal), juce::String ("16"));
                  expectEquals (fmt::integer (0x5000, 16, {}), juce::String ("0x5000"));
                  // never scaled, whatever the Value format
                  fmt::Settings percent;
                  percent.value = ValueFormatType::Percent;
                  expectEquals (fmt::integer (0x8000, 16, percent), juce::String ("0x8000"));
              });

        test ("a Pitch 7.9 attribute shows its note number and fraction, after the raw value unless the format is Midi",
              [&] ()
              {
                  // 60.5: note 60 in the top 7 bits, half of 512 in the low 9
                  fmt::Settings settings;
                  expectEquals (fmt::pitch79 (0x7900, settings), juce::String ("0x7900 (60.50)"));
                  settings.data = DataFormat::Decimal;
                  expectEquals (fmt::pitch79 (0x7900, settings), juce::String ("30976 (60.50)"));
                  settings.value     = ValueFormatType::Midi;
                  settings.precision = 3;
                  expectEquals (fmt::pitch79 (0x7900, settings), juce::String ("60.500"));
                  expectEquals (fmt::pitch79 (0x7800, settings), juce::String ("60.000"));
                  expectEquals (fmt::pitch79 (0xFFFF, settings), juce::String ("127.998"));
                  expectEquals (fmt::pitch79 (0, settings), juce::String ("0.000"));
              });

        test ("a 16-bit manufacturer ID is written as the 1 or 3 bytes it packs",
              [&] ()
              {
                  expectEquals (fmt::manufacturerId16 (0x0041), juce::String ("0x41"));
                  expectEquals (fmt::manufacturerId16 (0x007E), juce::String ("0x7E"));
                  expectEquals (fmt::manufacturerId16 (0xA109), juce::String ("00 21 09"));
                  expectEquals (fmt::manufacturerId16 (0x8306), juce::String ("00 03 06"));
                  expectEquals (fmt::manufacturerId16 (0x0000), juce::String ("Reserved (0x0000)"));
                  expectEquals (fmt::manufacturerId16 (0x1234), juce::String ("Reserved (0x1234)"));
                  expectEquals (fmt::manufacturerId16 (0xA189), juce::String ("Reserved (0xA189)"));
              });

        test ("a relative change is signed in every value format",
              [&] ()
              {
                  fmt::Settings settings;
                  const auto as = [&] (ValueFormatType type, int32_t change)
                  {
                      settings.value = type;
                      return fmt::relative (change, settings);
                  };
                  constexpr auto lowest = std::numeric_limits<int32_t>::min ();
                  expectEquals (as (ValueFormatType::Decimal, -1), juce::String ("-1"));
                  expectEquals (as (ValueFormatType::Decimal, 5), juce::String ("+5"));
                  expectEquals (as (ValueFormatType::Decimal, 0), juce::String ("0"));
                  expectEquals (as (ValueFormatType::Decimal, lowest), juce::String ("-2147483648"));
                  expectEquals (as (ValueFormatType::Hex, -1), juce::String ("-0x00000001"));
                  expectEquals (as (ValueFormatType::Percent, lowest), juce::String ("-50.00%"));
                  expectEquals (as (ValueFormatType::Float, 0x40000000), juce::String ("+0.25"));
                  expectEquals (as (ValueFormatType::Midi, -(3 << 24)), juce::String ("-1.50"));
              });

        test ("a key's tonic has the accidental its key signature gives it",
              [&] ()
              {
                  const auto tonic = [] (TonicNote note, int key) { return fmt::keyTonic (static_cast<int> (note), key); };
                  expectEquals (tonic (TonicNote::f, 3), juce::String ("F#"));
                  expectEquals (tonic (TonicNote::a, 3), juce::String ("A"));
                  expectEquals (tonic (TonicNote::b, -2), juce::String ("Bb"));
                  expectEquals (tonic (TonicNote::g, -2), juce::String ("G"));
                  expectEquals (tonic (TonicNote::c, 7), juce::String ("C#"));
                  expectEquals (tonic (TonicNote::c, -7), juce::String ("Cb"));
                  expectEquals (tonic (TonicNote::f, -8), juce::String ("F"));
                  expectEquals (fmt::keyTonic (0, 3), juce::String ("unknown"));
                  expectEquals (fmt::keyTonic (9, 3), juce::String ("Reserved (9)"));
              });

        test ("a code with no name still shows its number",
              [&] ()
              {
                  expectEquals (fmt::nakStatus (0x55, 0), juce::String ("Unknown (0x55)"));
                  expectEquals (fmt::nakStatus (0x20, 1), juce::String ("Initiator terminates transaction (0x20)"));
                  expectEquals (fmt::ackStatus (0x55), juce::String ("Unknown (0x55)"));
                  expectEquals (fmt::ciEndpointStatus (1), juce::String ("Reserved (0x01)"));
                  expectEquals (fmt::registeredController (0, 9), juce::String ("9"));
                  expectEquals (fmt::registeredController (1, 0), juce::String ("0"));
                  expectEquals (fmt::registeredPerNoteController (0), juce::String ("0"));
                  expectEquals (fmt::ciVersion (3), juce::String ("3"));
                  expectEquals (fmt::midi1Port (3), juce::String ("Reserved (3)"));
                  expectEquals (fmt::timeSignature (4, 0), juce::String ("4/? (non-standard)"));
                  expectEquals (fmt::timeSignature (4, 200), juce::String ("4/2^200"));
              });

        test ("a controller shows its name and number, or just its number when it has no name",
              [&] ()
              {
                  expectEquals (fmt::controller (3), juce::String ("3"));
                  expectEquals (fmt::controller (35), juce::String ("35"));
                  expectEquals (fmt::controller (88), juce::String ("High Resolution Velocity Prefix (88)"));
              });

        test ("unknown inputs format as Reserved (n) or Unknown (n), without asserting",
              [&] ()
              {
                  expectEquals (fmt::note (200, OctaveType::Yamaha), juce::String ("Reserved (200)"));
                  expectEquals (fmt::controller (200), juce::String ("Reserved (200)"));
                  expectEquals (fmt::sysexStatus (static_cast<SysexStatus> (5)), juce::String ("Unknown (0x5)"));
                  expectEquals (fmt::sysexStatus (SysexStatus::mdsHeader), juce::String ("Unknown (0x8)"));
                  expectEquals (fmt::textFormat (7), juce::String ("Unknown (0x7)"));
                  expectEquals (fmt::mtcType (static_cast<MtcMessageType> (9)), juce::String ("Reserved (9)"));
                  expectEquals (fmt::chordType (static_cast<ChordType> (0x7E)), juce::String ("Reserved (0x7E)"));
                  expectEquals (fmt::keySignature (-8), juce::String ("Unknown (-8)"));
                  expectEquals (fmt::keySignature (12), juce::String ("Reserved (12)"));
                  expectEquals (fmt::tonic (9, 0), juce::String ("Reserved (9)"));
                  expectEquals (fmt::alteration (static_cast<AlterationType> (9), 1), juce::String ("Reserved (9)"));
                  expectEquals (fmt::protocol (5), juce::String ("Reserved (0x05)"));
                  expectEquals (fmt::direction (0), juce::String ("Reserved (0)"));
                  expectEquals (fmt::deviceId (0x20), juce::String ("Reserved (0x20)"));
              });

        test ("the endpoint column shows an arrow for a record's direction, then names its endpoint, packet or message",
              [&] ()
              {
                  scope::Capture capture;
                  const auto ep = capture.addEndpoint ("Synthetic Device");

                  scope::Packet packet;
                  packet.endpointIndex = ep;
                  expectEquals (fmt::endpoint (capture, packet), juce::String::fromUTF8 ("\u2190 Synthetic Device"));
                  packet.direction = scope::Direction::tx;
                  expectEquals (fmt::endpoint (capture, packet), juce::String::fromUTF8 ("\u2192 Synthetic Device"));

                  scope::Message message;
                  message.endpointIndex = ep;
                  expectEquals (fmt::endpoint (capture, message), juce::String::fromUTF8 ("\u2190 Synthetic Device"));
                  message.direction = scope::Direction::tx;
                  expectEquals (fmt::endpoint (capture, message), juce::String::fromUTF8 ("\u2192 Synthetic Device"));
              });
    }
};

static Test_ValueFormat testValueFormat;
