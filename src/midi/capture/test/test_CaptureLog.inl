// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_CaptureLog : public TestSuite
{
public:
    Test_CaptureLog ()
    : TestSuite ("CaptureLog", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        auto note = [] (int n, double t = 0.0, int endpoint = 0, Direction d = Direction::rx)
        {
            Packet p = Midi2NoteOn (1_gr, 1_ch, static_cast<uint8_t> (n), 0x8000);
            p.timestamp     = t;
            p.endpointIndex = endpoint;
            p.direction     = d;
            return p;
        };

        test ("packets are numbered from 1 and read back with their record info",
              [&] ()
              {
                  CaptureLog log;
                  expect (log.empty ());
                  const auto s1 = log.append (note (60, 1.25, 2, Direction::tx));
                  const auto s2 = log.append (note (61));
                  expectEquals ((int) s1, 1);
                  expectEquals ((int) s2, 2);
                  expectEquals ((int) log.size (), 2);
                  expect (log.kind (s1) == RecordKind::packet);

                  const auto p = log.packet (s1);
                  expect (p.words () == note (60).words ());
                  expectEquals (p.timestamp, 1.25);
                  expectEquals (p.endpointIndex, 2);
                  expect (p.direction == Direction::tx);
                  expectEquals ((int) p.sequence, 1);
                  expectEquals ((int) Midi2NoteOn (log.packet (s2)).note (), 61);
              });

        test ("a message's payload is copied into the log",
              [&] ()
              {
                  CaptureLog log;
                  std::vector<uint8_t> bytes { 1, 2, 3, 4 };
                  Sysex8Message m { 2, 9, bytes };
                  m.timestamp     = 3.0;
                  m.endpointIndex = 1;
                  m.incomplete    = true;
                  m.firstPacket   = 0;
                  const auto seq  = log.append (m);
                  bytes.assign (4, 0); // the caller's buffer can change

                  expect (log.kind (seq) == RecordKind::message);
                  const auto back = log.message (seq);
                  expect (back.type == MessageType::sysex8);
                  expectEquals (back.group, 2);
                  expect (back.incomplete);
                  expectEquals (back.timestamp, 3.0);
                  expectEquals (back.endpointIndex, 1);
                  expectEquals ((int) back.sequence, (int) seq);
                  expectEquals (Sysex8Message (back).streamId (), 9);
                  expect (std::vector<uint8_t> (back.payload.begin (), back.payload.end ())
                          == std::vector<uint8_t> { 1, 2, 3, 4 });
              });

        test ("a message keeps the range of packets it came from",
              [&] ()
              {
                  CaptureLog log;
                  const auto first = log.append (note (1));
                  log.append (note (2));
                  scope::Message m { MessageType::sysex7, 0, {} };
                  m.firstPacket = first;
                  m.packetCount = 2;
                  const auto seq = log.append (m);
                  const auto back = log.message (seq);
                  expectEquals ((int) back.firstPacket, (int) first);
                  expectEquals ((int) back.packetCount, 2);
              });

        test ("payloads stay valid as the log grows",
              [&] ()
              {
                  CaptureLog log;
                  std::vector<uint8_t> big (40000, 7);
                  const auto first = log.append (Sysex7Message (0, big));
                  const auto* data = log.message (first).payload.data ();
                  for (int i = 0; i < 20; ++i)
                      log.append (Sysex7Message (0, big));
                  for (int i = 0; i < 5000; ++i)
                      log.append (note (i % 128));
                  expect (log.message (first).payload.data () == data);
                  expectEquals ((int) log.message (first).payload.size (), 40000);
                  expectEquals ((int) log.message (first).payload[39999], 7);
              });

        test ("clear empties the log but numbering continues",
              [&] ()
              {
                  CaptureLog log;
                  log.append (note (1));
                  log.append (note (2));
                  log.clear ();
                  expect (log.empty ());
                  expectEquals ((int) log.firstSequence (), 3);
                  expectEquals ((int) log.append (note (3)), 3);
                  expect (!log.contains (2));
                  expect (log.contains (3));
              });

        test ("an interpretation is kept with its record and goes with the log's records",
              [&] ()
              {
                  CaptureLog log;
                  const auto first  = log.append (note (1));
                  const auto second = log.append (note (2));
                  Interpretation made;
                  made.profile        = { 0x7D, 0, 0, 1, 1 };
                  made.classification = 3;
                  made.subclass       = 4;
                  made.value          = 500;
                  log.setInterpretation (second, made);

                  expect (!log.interpretation (first));
                  expect (log.interpretation (second) == made);
                  expect (!log.interpretation (99)); // not in the log
                  log.setInterpretation (99, made); // nor can one be given
                  expect (!log.interpretation (99));

                  log.clear ();
                  expect (!log.interpretation (second));
                  expectEquals ((int) log.append (note (3)), 3);
                  expect (!log.interpretation (3));
              });

        test ("records are compact",
              [&] () { expect (sizeof (CaptureLog::Record) <= 48); });

        test ("dropping the oldest records leaves the rest as they were, numbers and payloads included",
              [&] ()
              {
                  CaptureLog log;
                  // several chunks of payload, and some too big to share one
                  std::vector<std::vector<uint8_t>> payloads;
                  for (int i = 0; i < 60; ++i)
                      payloads.emplace_back (i % 7 == 0 ? 70000 : 5000, static_cast<uint8_t> (i));
                  for (const auto& bytes : payloads)
                      log.append (Sysex8Message { 0, 0, bytes });
                  log.setInterpretation (2, {});
                  log.setInterpretation (59, {});
                  expect (!log.hasDropped ());

                  for (const uint64_t first : { 20, 58 })
                  {
                      log.dropBefore (first);
                      expect (log.hasDropped ());
                      expect (log.firstSequence () == first);
                      expect (log.endSequence () == 61);
                      expect (!log.contains (first - 1));
                      for (auto seq = first; seq < log.endSequence (); ++seq)
                      {
                          const auto m = log.message (seq);
                          expect (std::vector<uint8_t> (m.payload.begin (), m.payload.end ()) == payloads[seq - 1]);
                      }
                  }
                  expect (!log.interpretation (2));
                  expect (log.interpretation (59).has_value ());

                  // everything, then on: a new payload does not land in a chunk that has gone
                  log.dropBefore (1000);
                  expect (log.empty ());
                  const auto seq = log.append (Sysex8Message { 0, 0, payloads[1] });
                  expectEquals ((int) seq, 61);
                  expect (log.message (seq).payload.size () == payloads[1].size ());
                  log.clear ();
                  expect (!log.hasDropped ());
              });
    }
};

static Test_CaptureLog testCaptureLog;
