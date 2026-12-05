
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

class Test_PeAssembler : public TestSuite
{
public:
    Test_PeAssembler ()
    : TestSuite ("PE Assembler", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        constexpr int initiator = 0x01234567;
        constexpr int responder = 0x0654321;

        /// What was emitted, with the payload copied out (it is only valid during the emit call).
        struct Emitted
        {
            std::vector<uint8_t> bytes;
            scope::Message message;
            PeMessage view () const
            {
                PeMessage m { message };
                m.payload = bytes;
                return m;
            }
            std::string data () const
            {
                const auto d = view ().propertyData ();
                return { d.begin (), d.end () };
            }
        };

        struct Harness
        {
            PeAssembler assembler;
            std::vector<Emitted> out;
            uint64_t nextPacket { 1 };

            /// Feeds a CI message as if its sysex had arrived as \c packets packets.
            void feed (const std::vector<uint8_t>& bytes, int group = 0, uint32_t packets = 2)
            {
                scope::Message ci { MessageType::ci, group, bytes };
                ci.firstPacket   = nextPacket;
                ci.packetCount   = packets;
                ci.timestamp     = static_cast<double> (nextPacket);
                ci.endpointIndex = 4;
                nextPacket += packets + 1; // the CI record follows its packets
                assembler.process (ci,
                                   [this] (const scope::Message& m)
                                   {
                                       Emitted e { { m.payload.begin (), m.payload.end () }, m };
                                       e.message.payload = {};
                                       out.push_back (std::move (e));
                                   });
            }
        };

        auto reply = [] (int requestId, int total, int number, std::string_view data,
                         std::string_view header = R"({"status":200})", int src = responder)
        {
            return CiPeGetPropertyDataReply::make (2, src, initiator, requestId, number == 1 ? header : "", total,
                                                   number, data);
        };

        test ("a 1-chunk message is emitted at once",
              [&] ()
              {
                  Harness h;
                  h.feed (CiPeGetPropertyDataInquiry::make (2, initiator, responder, 5, R"({"resource":"X"})"));
                  expectEquals ((int) h.out.size (), 1);
                  const auto m = h.out[0].view ();
                  expect (m.type == MessageType::propertyExchange);
                  expectEquals (m.ciType (), CiType::peGetPropertyDataInquiry);
                  expectEquals (m.requestId (), 5);
                  expectEquals (m.sourceMuid (), initiator);
                  expectEquals (m.destMuid (), responder);
                  expectEquals (m.deviceId (), CiDeviceId::functionBlock);
                  expectEquals (m.messageFormat (), 2);
                  expectEquals (m.chunkCount (), 1);
                  expect (m.headerText () == R"({"resource":"X"})");
                  expect (!m.incomplete && !m.isUncertain ());
              });

        test ("N chunks are joined, with time and packet range from the chunks",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (1, 3, 1, "abc"), 2);
                  h.feed (reply (1, 3, 2, "def"), 2);
                  expect (h.out.empty ());
                  h.feed (reply (1, 3, 3, "gh"), 2);
                  expectEquals ((int) h.out.size (), 1);
                  const auto m = h.out[0].view ();
                  expect (h.out[0].data () == "abcdefgh");
                  expect (m.headerText () == R"({"status":200})");
                  expectEquals (m.chunkCount (), 3);
                  expectEquals (m.group, 2);
                  expectEquals (m.endpointIndex, 4);
                  expectEquals ((int) m.firstPacket, 1);
                  expectEquals ((int) m.packetCount, 8); // packets 1-2, CI, 4-5, CI, 7-8
                  expectEquals (m.timestamp, 7.0);        // the last chunk's
                  expect (!m.incomplete);
              });

        test ("interleaved requests are joined separately",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (1, 2, 1, "a1"));
                  h.feed (reply (2, 2, 1, "b1"));
                  h.feed (reply (2, 2, 2, "b2"));
                  h.feed (reply (1, 2, 2, "a2"));
                  expectEquals ((int) h.out.size (), 2);
                  expect (h.out[0].data () == "b1b2");
                  expect (h.out[1].data () == "a1a2");
              });

        test ("the same request ID from two senders, or for two types, are separate messages",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (7, 2, 1, "r1"));
                  h.feed (CiPeSetPropertyDataInquiry::make (2, responder, initiator, 7, "{}", 2, 1, "s1"));
                  h.feed (reply (7, 2, 1, "x1", "{}", 0x0111111));
                  h.feed (reply (7, 2, 2, "x2", "{}", 0x0111111));
                  h.feed (CiPeSetPropertyDataInquiry::make (2, responder, initiator, 7, "", 2, 2, "s2"));
                  h.feed (reply (7, 2, 2, "r2"));
                  expectEquals ((int) h.out.size (), 3);
                  expect (h.out[0].data () == "x1x2");
                  expect (h.out[1].data () == "s1s2");
                  expectEquals (h.out[1].view ().ciType (), CiType::peSetPropertyDataInquiry);
                  expect (h.out[2].data () == "r1r2");
              });

        test ("an unknown count is settled by the last chunk",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (1, 0, 1, "ab"));
                  h.feed (reply (1, 0, 2, "cd"));
                  expect (h.out.empty ());
                  h.feed (reply (1, 3, 3, "ef"));
                  expectEquals ((int) h.out.size (), 1);
                  expect (h.out[0].data () == "abcdef");
                  expect (!h.out[0].view ().incomplete);
              });

        test ("a count lowered on a chunk ends the message there",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (1, 5, 1, "ab"));
                  h.feed (reply (1, 2, 2, "cd"));
                  expectEquals ((int) h.out.size (), 1);
                  expect (h.out[0].data () == "abcd");
                  expect (!h.out[0].view ().incomplete);
              });

        test ("chunk number 0 ends the message as uncertain",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (1, 0, 1, "ab"));
                  h.feed (reply (1, 0, 0, "cd"));
                  expectEquals ((int) h.out.size (), 1);
                  const auto m = h.out[0].view ();
                  expect (h.out[0].data () == "abcd");
                  expect (m.isUncertain ());
                  expect (!m.incomplete);
                  expectEquals (m.chunkCount (), 2);
              });

        test ("a skipped chunk ends the message as incomplete and its later chunks are ignored",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (1, 4, 1, "ab"));
                  h.feed (reply (1, 4, 3, "ef"));
                  expectEquals ((int) h.out.size (), 1);
                  expect (h.out[0].data () == "ab");
                  expect (h.out[0].view ().incomplete);
                  expectEquals (h.out[0].view ().chunkCount (), 1);
                  h.feed (reply (1, 4, 4, "gh"));
                  expectEquals ((int) h.out.size (), 1);
              });

        test ("a new chunk 1 ends the message in progress as incomplete",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (1, 3, 1, "ab"));
                  h.feed (reply (1, 2, 1, "xy"));
                  expectEquals ((int) h.out.size (), 1);
                  expect (h.out[0].view ().incomplete);
                  h.feed (reply (1, 2, 2, "z"));
                  expectEquals ((int) h.out.size (), 2);
                  expect (h.out[1].data () == "xyz");
                  expect (!h.out[1].view ().incomplete);
              });

        test ("NAK Terminate ends the request it names, from either side",
              [&] ()
              {
                  Harness h;
                  const CiNak::Details request3 { 3, 0, 0, 0, 0 };
                  const CiNak::Details request4 { 4, 0, 0, 0, 0 };
                  h.feed (reply (3, 4, 1, "ab"));
                  h.feed (reply (4, 4, 1, "cd"));
                  // the initiator gives up on Get request 3
                  h.feed (CiNak::make (2, initiator, responder, CiType::peGetPropertyDataInquiry,
                                       CiNakStatus::responderTerminates, 0x01, request3, ""));
                  expectEquals ((int) h.out.size (), 1);
                  expect (h.out[0].data () == "ab");
                  expect (h.out[0].view ().incomplete);

                  // another status, or another request, ends nothing
                  h.feed (CiNak::make (2, responder, initiator, CiType::peGetPropertyDataInquiry, CiNakStatus::busy,
                                       0, request4, ""));
                  h.feed (CiNak::make (2, responder, initiator, CiType::peGetPropertyDataInquiry,
                                       CiNakStatus::responderTerminates, 0, request3, ""));
                  expectEquals ((int) h.out.size (), 1);

                  // the responder ends a Set inquiry's chunks
                  h.feed (CiPeSetPropertyDataInquiry::make (2, initiator, responder, 5, "{}", 3, 1, "s1"));
                  const CiNak::Details request5 { 5, 0, 0, 0, 0 };
                  h.feed (CiNak::make (2, responder, initiator, CiType::peSetPropertyDataInquiry,
                                       CiNakStatus::responderTerminates, 0, request5, ""));
                  expectEquals ((int) h.out.size (), 2);
                  expect (h.out[1].data () == "s1");
                  expect (h.out[1].view ().incomplete);
              });

        test ("Notify with status 144 ends the request, and is itself a PE message",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (6, 4, 1, "ab"));
                  h.feed (CiPeNotify::make (2, initiator, responder, 6, R"({"status":144})", 1, 1, {}));
                  expectEquals ((int) h.out.size (), 2);
                  expect (h.out[0].data () == "ab");
                  expect (h.out[0].view ().incomplete);
                  expectEquals (h.out[1].view ().ciType (), CiType::peNotify);

                  h.feed (reply (7, 2, 1, "cd"));
                  h.feed (CiPeNotify::make (2, initiator, responder, 7, R"({"status":200})", 1, 1, {}));
                  expectEquals ((int) h.out.size (), 3); // only the notify
              });

        test ("chunks with no chunk 1 seen are ignored",
              [&] ()
              {
                  Harness h;
                  h.feed (reply (1, 3, 2, "cd"));
                  h.feed (reply (1, 3, 3, "ef"));
                  h.feed (reply (1, 0, 0, "gh"));
                  expect (h.out.empty ());
              });

        test ("the device ID and group come from the chunks",
              [&] ()
              {
                  Harness h;
                  CiWriter w { CiType::peGetPropertyDataReply, 2, responder, initiator, 0x03 };
                  w.u7 (1).u14 (2).text ("{}").u14 (1).u14 (1).u14 (1).text ("x");
                  h.feed (w.take (), 5);
                  expectEquals ((int) h.out.size (), 1);
                  expectEquals (h.out[0].view ().deviceId (), 0x03);
                  expectEquals (h.out[0].view ().group, 5);
              });

        test ("non-PE CI messages and PE capabilities pass through",
              [&] ()
              {
                  Harness h;
                  h.feed (CiPeCapabilitiesInquiry::make (2, initiator, responder, 2, 1, 0));
                  h.feed (CiInvalidateMuid::make (2, initiator, responder));
                  expect (h.out.empty ());
              });
    }
};

static Test_PeAssembler testPeAssembler;
