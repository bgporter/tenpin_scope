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

#include "midi/test/midiTestHelpers.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/utility.h"

class Test_PacketCheck : public TestSuite
{
public:
    Test_PacketCheck ()
    : TestSuite ("PacketCheck", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;

        test ("Utility packets",
              [&] ()
              {
                  passes ({ 0x00000000u, 0x00101234u, 0x0020ABCDu, 0x003001E0u, 0x004FFFFFu });
                  // a group, on a message type that has none
                  fails (0x05101234u, 0x05000000u, "reserved bits set", "7.2");
                  fails (0x00000001u, 0x00000001u, "bits set in a NOOP", "7.2.1");
                  fails (0x00111234u, 0x00010000u, "reserved bits set", "7.2.2.1");
                  fails (0x0028ABCDu, 0x00080000u, "reserved bits set", "7.2.2.2");
                  fails (0x003401E0u, 0x00040000u, "reserved bits set", "7.2.3.1");
                  fails (0x00300000u, 0x0000FFFFu, "0 ticks per quarter note is reserved", "7.2.3.1");
                  fails (0x00500000u, 0x00F00000u, "reserved status", "7.2");
              });

        test ("System Common and Real Time packets",
              [&] ()
              {
                  passes ({ 0x10F17F00u, 0x15F27F7Fu, 0x10F37F00u, 0x10F60000u, 0x10F80000u, 0x10FA0000u,
                            0x10FB0000u, 0x10FC0000u, 0x10FE0000u, 0x10FF0000u });
                  fails (0x10F18000u, 0x00008000u, "data byte above 127", "7.6");
                  fails (0x10F37F01u, 0x00000001u, "reserved bits set", "7.6");
                  fails (0x10F27F80u, 0x00000080u, "data byte above 127", "7.6");
                  fails (0x10F80102u, 0x00000102u, "reserved bits set", "7.6");
                  for (const uint32_t status : { 0x00u, 0x7Fu, 0xF0u, 0xF4u, 0xF5u, 0xF7u, 0xF9u, 0xFDu })
                      fails (0x10000000u | (status << 16), 0x00FF0000u, "reserved status", "7.6");
              });

        test ("MIDI 1.0 Channel Voice packets",
              [&] ()
              {
                  passes ({ 0x20807F7Fu, 0x2F9F7F7Fu, 0x20A07F7Fu, 0x20B07F7Fu, 0x20C07F00u, 0x20D07F00u,
                            0x20E07F7Fu });
                  fails (0x20908040u, 0x00008000u, "data byte above 127", "7.3.2");
                  fails (0x209040FFu, 0x00000080u, "data byte above 127", "7.3.2");
                  fails (0x20808040u, 0x00008000u, "data byte above 127", "7.3.1");
                  fails (0x20A04080u, 0x00000080u, "data byte above 127", "7.3.3");
                  fails (0x20B08040u, 0x00008000u, "data byte above 127", "7.3.4");
                  fails (0x20C00501u, 0x00000001u, "reserved bits set", "7.3.5");
                  fails (0x20D08000u, 0x00008000u, "data byte above 127", "7.3.6");
                  fails (0x20E00080u, 0x00000080u, "data byte above 127", "7.3.7");
                  fails (0x20700000u, 0x00F00000u, "reserved status", "7.3");
                  fails (0x20F00000u, 0x00F00000u, "reserved status", "7.3");
              });

        test ("SysEx7 packets",
              [&] ()
              {
                  expect (problems ({ 0x30067F7Fu, 0x7F7F7F7Fu }).empty ());
                  expect (problems ({ 0x30327F7Fu, 0x00000000u }).empty ());

                  expectProblem ({ 0x30400000u, 0 }, { 0x00F00000u, 0 }, "reserved status", "7.7");
                  expectProblem ({ 0x30070000u, 0 }, { 0x000F0000u, 0 }, "more than 6 bytes", "7.7");
                  expectProblem ({ 0x30068000u, 0x00000080u }, { 0x00008000u, 0x00000080u }, "data byte above 127",
                                 "7.7");
                  expectProblem ({ 0x30020102u, 0x03000000u }, { 0, 0x03000000u }, "unused bits set", "7.7");
                  expectProblem ({ 0x30000100u, 0 }, { 0x00000100u, 0 }, "unused bits set", "7.7");
              });

        test ("MIDI 2.0 Channel Voice reserved bits",
              [&] ()
              {
                  passes ({ 0x40007F01u, 0x40107FFFu, 0x40207F7Fu, 0x40307F7Fu, 0x40407F7Fu, 0x40507F7Fu,
                            0x40607F00u, 0x40807F03u, 0x40907F03u, 0x40A07F00u, 0x40B07F00u, 0x40D00000u,
                            0x40E00000u });
                  clean ({ { 0x40C00001u, 0x7F007F7Fu }, { 0x40C00000u, 0x7F000000u }, { 0x40F07F03u, 0 } });

                  fails (0x40008001u, 0x00008000u, "reserved bits set", "7.4.4");
                  fails (0x40108001u, 0x00008000u, "reserved bits set", "7.4.4");
                  fails (0x40208000u, 0x00008000u, "reserved bits set", "7.4.7");
                  fails (0x40300080u, 0x00000080u, "reserved bits set", "7.4.7");
                  fails (0x40408000u, 0x00008000u, "reserved bits set", "7.4.8");
                  fails (0x40500080u, 0x00000080u, "reserved bits set", "7.4.8");
                  fails (0x40607F01u, 0x00000001u, "reserved bits set", "7.4.12");
                  fails (0x40808003u, 0x00008000u, "reserved bits set", "7.4.1");
                  fails (0x40908003u, 0x00008000u, "reserved bits set", "7.4.2");
                  fails (0x40A07F01u, 0x00000001u, "reserved bits set", "7.4.3");
                  fails (0x40B07F01u, 0x00000001u, "reserved bits set", "7.4.6");
                  fails (0x40D00100u, 0x00000100u, "reserved bits set", "7.4.10");
                  fails (0x40E00001u, 0x00000001u, "reserved bits set", "7.4.11");
                  fails (0x40700000u, 0x00F00000u, "reserved status", "7.4");

                  expectProblem ({ 0x40C00103u, 0 }, { 0x00000102u, 0 }, "reserved bits set", "7.4.9");
                  expectProblem ({ 0x40C00001u, 0x80FF8080u }, { 0, 0x80FF8080u }, "reserved bits set", "7.4.9");
                  expectProblem ({ 0x40C00000u, 0x00000102u }, { 0, 0x00000102u },
                                 "bank bits set without the bank valid flag", "7.4.9");
                  expectProblem ({ 0x40F07F04u, 0 }, { 0x00000004u, 0 }, "reserved bits set", "7.4.5");
                  expectProblem ({ 0x40F07F03u, 0x00000001u }, { 0, 0x00000001u }, "reserved bits set", "7.4.5");
              });

        test ("MIDI 2.0 attribute types and per-note controller numbers",
              [&] ()
              {
                  // 0x04 is the piano profile's, 0x10 to 0x1F the orchestral articulation profile's
                  for (const uint32_t type : { 0x01u, 0x03u, 0x04u, 0x10u, 0x17u, 0x1Au, 0x1Fu })
                      expect (problems ({ 0x40903C00u | type, 0x00001234u }).empty (), "type " + hexWord (type));
                  for (const uint32_t type : { 0x05u, 0x0Fu, 0x18u, 0x19u, 0x20u, 0xFFu })
                      fails (0x40903C00u | type, 0x000000FFu, "reserved attribute type", "7.4.14");

                  clean ({ { 0x40903C00u, 0xFFFF0000u } });
                  expectProblem ({ 0x40803C00u, 0x00000001u }, { 0, 0x00000001u },
                                 "attribute bits set without an attribute type", "7.4.14");

                  for (const uint32_t number : { 1u, 3u, 8u, 11u, 12u, 15u, 70u, 79u, 91u, 95u })
                      expect (problems ({ 0x40003C00u | number, 0 }).empty (), "number " + juce::String (number));
                  for (const uint32_t number : { 0u, 4u, 9u, 16u, 69u, 80u, 96u, 255u })
                      fails (0x40003C00u | number, 0x000000FFu, "reserved controller number", "7.4.4");
                  // assignable per-note controllers have no reserved numbers
                  passes ({ 0x40103C00u, 0x40103CFFu });
              });

        test ("SysEx8 packets",
              [&] ()
              {
                  clean ({ { 0x50010000u },
                           { 0x500E00FFu, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu },
                           // the two ways to abort a message
                           { 0x503F0100u },
                           { 0x50310100u } });

                  fails (0x50000000u, 0x000F0000u, "byte count is not 1 to 14", "7.8");
                  fails (0x500F0000u, 0x000F0000u, "byte count is not 1 to 14", "7.8");
                  fails (0x501F0000u, 0x000F0000u, "byte count is not 1 to 14", "7.8");
                  expectProblem ({ 0x50020102u, 0x03000000u, 0, 0x00000001u }, { 0, 0x03000000u, 0, 0x00000001u },
                                 "unused bits set", "7.8");
                  fails (0x503F0101u, 0x00000001u, "bits set in an aborted message", "7.8.1");
                  for (const uint32_t status : { 0x4u, 0x7u, 0xAu, 0xFu })
                      fails (0x50010000u | (status << 20), 0x00F00000u, "reserved status", "7.8");
              });

        test ("Mixed Data Set packets",
              [&] ()
              {
                  clean ({ { 0x50800010u, 0x00010001u, 0x007D0000u }, { 0x50800010u, 0x00010001u, 0x82330000u },
                           { 0x50900000u, 0xFFFFFFFFu, 0xFFFFFFFFu, 0xFFFFFFFFu } });
                  for (const uint32_t id : { 0x0000u, 0x0080u, 0x0100u, 0x8080u })
                      expectProblem ({ 0x50800010u, 0x00010001u, id << 16 }, { 0, 0, 0xFFFF0000u },
                                     "not a manufacturer ID", "7.10");

                  // a number of chunks not yet known, and the 0 that ends a set early
                  clean ({ { 0x50800010u, 0x00000007u, 0x007D0000u }, { 0x50800010u, 0x00030000u, 0x007D0000u } });
                  for (const uint32_t count : { 0u, 14u, 15u })
                      expectProblem ({ 0x50800000u | count, 0x00010001u, 0x007D0000u }, { 0x0000FFFFu },
                                     "valid byte count is less than the Header's 16", "7.9");
                  expectProblem ({ 0x50800010u, 0x00020003u, 0x007D0000u }, { 0, 0x0000FFFFu },
                                 "chunk number is past the number of chunks", "7.9");
              });

        test ("Flex Data addressing and status",
              [&] ()
              {
                  clean ({ { 0xD0100101u }, { 0xD0050005u }, { 0xD010010Du }, { 0xD0100204u } });
                  fails (0xD0200101u, 0x00300000u, "reserved address", "7.5.1");
                  fails (0xD0110101u, 0x00010000u, "channel bits set on a message not sent to a channel", "7.5.1");
                  fails (0xD0100300u, 0x0000FF00u, "reserved status bank", "7.5.1");
                  for (const uint32_t status : { 0x03u, 0x04u, 0x07u })
                      fails (0xD0100000u | status, 0x000000FFu, "reserved status", "7.5");
                  fails (0xD010010Eu, 0x000000FFu, "reserved status", "7.5");
                  fails (0xD0100205u, 0x000000FFu, "reserved status", "7.5");
              });

        test ("Flex Data setup messages",
              [&] ()
              {
                  clean ({ { 0xD0100000u, 50000000u }, { 0xD0100001u, 0x04020800u },
                           { 0xD0100002u, 0x18040000u, 0x02000000u }, { 0xD0100005u, 0x13000000u },
                           // D major over F sharp, as in M2-104 Figure 76
                           { 0xD0100006u, 0x04010000u, 0, 0x16000000u },
                           // B flat minor, whose bass is its tonic
                           { 0xD0100006u, 0xF2070000u, 0, 0x80000000u } });

                  expectProblem ({ 0xD0500000u }, { 0x00C00000u }, "format must be 0", "7.5.3");
                  expectProblem ({ 0xD0000000u }, { 0x00300000u }, "address must be the group", "7.5.3");
                  expectProblem ({ 0xD0100000u, 1, 2, 3 }, { 0, 0, 2, 3 }, "reserved bits set", "7.5.3");
                  expectProblem ({ 0xD0100001u, 0x04020801u }, { 0, 0x00000001u }, "reserved bits set", "7.5.4");
                  expectProblem ({ 0xD0100002u, 0x18040000u, 0x00000001u }, { 0, 0, 0x00000001u },
                                 "reserved bits set", "7.5.5");
                  expectProblem ({ 0xD0100005u, 0x08000000u }, { 0, 0x0F000000u }, "reserved note", "7.5.7");
                  expectProblem ({ 0xD0100005u, 0x13000001u }, { 0, 0x00000001u }, "reserved bits set", "7.5.7");

                  const auto chord = [&] (uint32_t one, uint32_t two, uint32_t three, scope::Packet::Words bits,
                                          const char* what)
                  { expectProblem ({ 0xD0100006u, one, two, three }, bits, what, "7.5.8"); };
                  chord (0x34010000u, 0, 0, { 0, 0xF0000000u }, "reserved sharps/flats value");
                  chord (0x84010000u, 0, 0, { 0, 0xF0000000u }, "reserved sharps/flats value");
                  chord (0x04010000u, 0, 0x36000000u, { 0, 0, 0, 0xF0000000u }, "reserved sharps/flats value");
                  chord (0x08010000u, 0, 0, { 0, 0x0F000000u }, "reserved note");
                  chord (0x04010000u, 0, 0x08000000u, { 0, 0, 0, 0x0F000000u }, "reserved note");
                  chord (0x041C0000u, 0, 0, { 0, 0x00FF0000u }, "reserved chord type");
                  chord (0x04010000u, 0, 0x001C0000u, { 0, 0, 0, 0x00FF0000u }, "reserved chord type");
                  chord (0x04015050u, 0xF0F00000u, 0x0000F0F0u, { 0, 0x0000F0F0u, 0xF0F00000u, 0x0000F0F0u },
                         "reserved alteration type");
                  chord (0x04010000u, 0x00000001u, 0, { 0, 0, 0x00000001u }, "reserved bits set");
              });

        test ("Flex Data text",
              [&] ()
              {
                  clean ({ { 0xD0100101u, 0x41420000u },
                           { 0xD0500101u, 0x41424344u, 0x45464748u, 0x494A4B4Cu },
                           { 0xD0D00101u, 0x41000000u },
                           // a melisma, and the continue packet 7.5.9 and 7.5.10 disagree about
                           { 0xD0100201u },
                           { 0xD0900201u },
                           { 0xD0900203u } });

                  expectProblem ({ 0xD0500101u, 0x41424344u, 0x45464748u, 0x494A4B00u },
                                 { 0, 0, 0, 0x000000FFu }, "zero byte before the last packet", "7.5.9");
                  expectProblem ({ 0xD0500201u, 0x41424344u, 0x45464748u, 0x494A4B00u },
                                 { 0, 0, 0, 0x000000FFu }, "zero byte before the last packet", "7.5.9");
                  expectProblem ({ 0xD0900202u, 0x41424344u, 0x45464748u, 0x494A4B00u },
                                 { 0, 0, 0, 0x000000FFu }, "zero byte before the last packet", "7.5.9");
                  expectProblem ({ 0xD0100101u, 0x41004200u }, { 0, 0x00004200u }, "bits set after the end of the text",
                                 "7.5.9");
              });

        test ("Stream discovery and configuration",
              [&] ()
              {
                  clean ({ { 0xF0000101u, 0x0000001Fu },
                           { 0xF0010101u, 0xA0000303u },
                           { 0xF0020000u, 0x007D0000u, 0x7F7F7F7Fu, 0x7F7F7F7Fu },
                           { 0xF0050203u },
                           { 0xF0060100u },
                           { 0xF010FF03u },
                           { 0xF0200000u },
                           { 0xF0210000u } });

                  expectProblem ({ 0xF4000101u }, { 0x0C000000u }, "format must be 0", "7.1.1");
                  expectProblem ({ 0xF0000101u, 0x00000020u, 1, 1 }, { 0, 0x00000020u, 1, 1 }, "reserved bits set",
                                 "7.1.1");
                  expectProblem ({ 0xF0010101u, 0x21000000u }, { 0, 0x7F000000u }, "more than 32 function blocks",
                                 "7.1.2");
                  expectProblem ({ 0xF0010101u, 0x00000404u }, { 0, 0x00000404u }, "reserved bits set", "7.1.2");
                  expectProblem ({ 0xF0020001u, 0x01800000u, 0x80000000u, 0x00000080u },
                                 { 0x00000001u, 0x01800000u, 0x80000000u, 0x00000080u }, "reserved bits set", "7.1.3");
                  expectProblem ({ 0xF0050000u }, { 0x0000FF00u }, "reserved protocol", "7.1.6.2");
                  expectProblem ({ 0xF0060300u }, { 0x0000FF00u }, "reserved protocol", "7.1.6.3");
                  expectProblem ({ 0xF0050204u }, { 0x00000004u }, "reserved bits set", "7.1.6.2");
                  expectProblem ({ 0xF010FF04u }, { 0x00000004u }, "reserved bits set", "7.1.7");
                  expectProblem ({ 0xF0200001u }, { 0x00000001u }, "reserved bits set", "7.1.10");
                  expectProblem ({ 0xF0210000u, 0, 0, 1 }, { 0, 0, 0, 1 }, "reserved bits set", "7.1.11");
                  expectProblem ({ 0xF4200000u }, { 0x0C000000u }, "format must be 0", "7.1.10");
                  expectProblem ({ 0xF0070000u }, { 0x03FF0000u }, "reserved status", "7.1");
              });

        test ("Stream Function Block notifications",
              [&] ()
              {
                  clean ({ { 0xF0119F3Bu, 0x00010108u }, { 0xF0110003u, 0x00100000u }, { 0xF0120041u } });

                  const auto info = [&] (uint32_t low, uint32_t second, scope::Packet::Words bits, const char* what)
                  { expectProblem ({ 0xF0110000u | low, second }, bits, what, "7.1.8"); };
                  info (0x2003u, 0x00010000u, { 0x00007F00u }, "function block above 31");
                  info (0x0000u, 0x00010000u, { 0x00000003u }, "reserved direction");
                  info (0x000Fu, 0x00010000u, { 0x0000000Cu }, "reserved MIDI 1.0 value");
                  info (0x0012u, 0x00010000u, { 0x00000030u }, "receiver hint on an output-only block");
                  info (0x0003u, 0x10010000u, { 0, 0xFF000000u }, "first group above 15");
                  info (0x0003u, 0x00000000u, { 0, 0x00FF0000u }, "number of groups is not 1 to 16");
                  info (0x0003u, 0x00110000u, { 0, 0x00FF0000u }, "number of groups is not 1 to 16");
                  info (0x0007u, 0x00020000u, { 0, 0x00FF0000u }, "a MIDI 1.0 block spans one group");
                  info (0x0043u, 0x00010000u, { 0x00000040u }, "reserved bits set");

                  expectProblem ({ 0xF0122041u }, { 0x0000FF00u }, "function block above 31", "7.1.9");
              });

        test ("Stream names",
              [&] ()
              {
                  clean ({ { 0xF0034142u },
                           { 0xF4034142u, 0x43444546u, 0x4748494Au, 0x4B4C4D4Eu },
                           { 0xF004207Eu },
                           { 0xF4120041u, 0x42434445u, 0x46474849u, 0x4A4B4C4Du } });

                  expectProblem ({ 0xF4034142u, 0x43444546u, 0x4748494Au, 0x4B4C4D00u }, { 0, 0, 0, 0x000000FFu },
                                 "zero byte before the last packet", "7.1.4");
                  expectProblem ({ 0xF0034100u, 0x42000000u }, { 0, 0x42000000u }, "bits set after the end of the text",
                                 "7.1.4");
                  expectProblem ({ 0xF004417Fu }, { 0x000000FFu }, "byte outside ASCII 32 to 126", "7.1.5");
                  expectProblem ({ 0xF0041F00u }, { 0x0000FF00u }, "byte outside ASCII 32 to 126", "7.1.5");
                  expectProblem ({ 0xF4120041u, 0x42434445u, 0x46474849u, 0x4A4B4C00u }, { 0, 0, 0, 0x000000FFu },
                                 "zero byte before the last packet", "7.1.9");
              });

        test ("reserved message types",
              [&] ()
              {
                  for (const uint32_t type : { 0x6u, 0x7u, 0x8u, 0x9u, 0xAu, 0xBu, 0xCu, 0xEu })
                      fails (type << 28, 0xF0000000u, "reserved message type", "2.1.4");
              });

        test ("a packet can have several problems",
              [&] ()
              {
                  const auto found = problems ({ 0x20C08001u, 0 });
                  expectEquals (static_cast<int> (found.size ()), 2);
              });

        test ("packets the app builds have none",
              [&] ()
              {
                  for (const Packet& packet : std::initializer_list<Packet> {
                           NoOp (), JrClock (0xFFFF), JrTimestamp (0xFFFF), DeltaTicksPerQuarter (480),
                           DeltaTicksSinceLast (0xFFFFF),
                           SystemCommon (MidiGroup (16), UmpValues::SystemCommon::timingClock),
                           Midi1NoteOn (MidiGroup (16), MidiChannel (16), MidiByte (127), MidiByte (127)),
                           Midi1ProgramChange (MidiGroup (1), MidiChannel (1), MidiByte (127)) })
                      expect (umpSpecProblems (packet).empty (), "word " + hexWord (packet.word (0)));
              });
    }

private:
    static std::vector<scope::UmpSpecProblem> problems (const scope::Packet::Words& words)
    {
        return scope::umpSpecProblems (scope::Packet { words });
    }

    /// None of these packets has a problem.
    void clean (std::initializer_list<scope::Packet::Words> packets)
    {
        for (const auto& words : packets)
            expect (problems (words).empty (), "packet " + hexWord (words[0]) + " " + hexWord (words[1]));
    }

    void passes (std::initializer_list<uint32_t> words)
    {
        for (const auto word : words)
            expect (problems ({ word, 0 }).empty (), "word " + hexWord (word));
    }

    /// The packet has exactly this one problem.
    void expectProblem (const scope::Packet::Words& words, const scope::Packet::Words& bits, const char* what,
                        const char* section)
    {
        const auto found = problems (words);
        expectEquals (static_cast<int> (found.size ()), 1, "word " + hexWord (words[0]));
        if (found.size () != 1)
            return;
        for (size_t i = 0; i < 4; ++i)
            expectEquals (hexWord (found[0].bits[i]), hexWord (bits[i]), "word " + hexWord (words[0]));
        expectEquals (juce::String (found[0].what), juce::String (what));
        expectEquals (juce::String (found[0].section), juce::String (section));
    }

    /// The same, for a one-word packet.
    void fails (uint32_t word, uint32_t bits, const char* what, const char* section)
    {
        expectProblem ({ word, 0 }, { bits, 0 }, what, section);
    }
};

static Test_PacketCheck testPacketCheck;
