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

#include "midi/ci/management.h"
#include "midi/ci/profile.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/sysex7.h"

class Test_AppResponder : public TestSuite
{
public:
    Test_AppResponder ()
    : TestSuite ("AppResponder", "controller")
    {
    }

    static constexpr int them { 0x00405060 };

    /// An AppResponder whose hooks note what they are told.
    struct Rig
    {
        struct Sent
        {
            int endpoint;
            int group;
            std::vector<uint8_t> bytes;
            int ciType () const { return bytes.size () > 3 ? bytes[3] : -1; }
        };
        std::vector<Sent> sent;
        int muidChanges { 0 };
        std::vector<int> left;
        std::vector<std::pair<int, int>> discovered;
        AppResponder responder { { [this] (int endpoint, const scope::Message& m)
                                   {
                                       sent.push_back ({ endpoint, m.group, { m.payload.begin (), m.payload.end () } });
                                       return true;
                                   },
                                   [this] { ++muidChanges; },
                                   [this] (int muid) { left.push_back (muid); },
                                   [this] (int endpoint, const scope::CiDiscoveryInquiry& d)
                                   { discovered.emplace_back (endpoint, d.sourceMuid ()); } } };

        /// The bytes arrive at this endpoint as sysex7 packets on this (zero-based) group.
        void arrive (int endpoint, const std::vector<uint8_t>& bytes, int group = 0)
        {
            for (const scope::Packet& p : scope::makeSysex7Packets (MidiGroup { group + 1 }, bytes))
                responder.receive (endpoint, p);
        }
    };

    void runTest () override
    {
        using namespace scope;

        test ("a Discovery that arrives in packets is answered on the next pass, to the endpoint it came from",
              [&] ()
              {
                  Rig rig;
                  rig.arrive (4, CiDiscoveryInquiry::make (2, them, {}, 0, 512), 2);
                  rig.responder.receive (4, TimingClock (1));
                  expect (rig.sent.empty (), "nothing until it answers");
                  rig.responder.answerAll ();
                  expectEquals ((int) rig.sent.size (), 1);
                  if (rig.sent.empty ())
                      return;
                  expectEquals (rig.sent[0].endpoint, 4);
                  expectEquals (rig.sent[0].group, 2);
                  expectEquals (rig.sent[0].ciType (), CiType::discoveryReply);
                  expect (rig.discovered == std::vector<std::pair<int, int>> { { 4, them } }, "a device's own Discovery");
                  rig.responder.answerAll ();
                  expectEquals ((int) rig.sent.size (), 1, "answered once");
              });

        test ("a Discovery at the app's own endpoint gets a Reply naming its Function Block 0; elsewhere, none (0x7F)",
              [&] ()
              {
                  Rig rig;
                  rig.responder.setOwnEndpoint (3);
                  rig.arrive (3, CiDiscoveryInquiry::make (2, them, {}, 0, 512));
                  rig.arrive (4, CiDiscoveryInquiry::make (2, them + 1, {}, 0, 512));
                  rig.responder.answerAll ();
                  expectEquals ((int) rig.sent.size (), 2);
                  if (rig.sent.size () < 2)
                      return;
                  const auto block = [] (const Rig::Sent& s)
                  { return CiDiscoveryReply { scope::Message { MessageType::ci, 0, s.bytes } }.functionBlock (); };
                  expectEquals (block (rig.sent[0]), 0);
                  expectEquals (block (rig.sent[1]), 0x7F);
              });

        test ("once it has a Product Instance ID, Inquiry: Endpoint Information gets a Reply carrying it", [&] ()
              {
                  Rig rig;
                  rig.responder.setProductInstanceId ("FEDCBA9876543210");
                  rig.arrive (2, CiEndpointInquiry::make (2, them, appMuid (), 0));
                  rig.responder.answerAll ();
                  expectEquals ((int) rig.sent.size (), 1);
                  if (rig.sent.empty ())
                      return;
                  const CiEndpointReply reply { scope::Message { MessageType::ci, 0, rig.sent[0].bytes } };
                  expectEquals (reply.ciType (), CiType::endpointReply);
                  expectEquals (juce::String (reply.productInstanceId ()), juce::String ("FEDCBA9876543210"));
              });

        test ("each endpoint's packets are joined on their own, however they interleave",
              [&] ()
              {
                  Rig rig;
                  const auto a = makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiry::make (2, them, appMuid ()));
                  const auto b = makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiry::make (2, them + 1, appMuid ()));
                  for (size_t i = 0; i < std::max (a.size (), b.size ()); ++i)
                  {
                      if (i < a.size ())
                          rig.responder.receive (1, a[i]);
                      if (i < b.size ())
                          rig.responder.receive (2, b[i]);
                  }
                  rig.responder.answerAll ();
                  expectEquals ((int) rig.sent.size (), 2);
              });

        test ("a message begun before an endpoint missed packets is not joined to what comes after, nor answered",
              [&] ()
              {
                  Rig rig;
                  const auto packets = makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiry::make (2, them, appMuid ()));
                  for (const int endpoint : { 1, 2 })
                      rig.responder.receive (endpoint, packets.front ());
                  rig.responder.missed (1);
                  for (const int endpoint : { 1, 2 })
                      for (size_t i = 1; i < packets.size (); ++i)
                          rig.responder.receive (endpoint, packets[i]);
                  rig.responder.answerAll ();
                  expectEquals ((int) rig.sent.size (), 1);
                  if (!rig.sent.empty ())
                      expectEquals (rig.sent[0].endpoint, 2);
              });

        test ("an Invalidate MUID for the app takes it a new MUID and tells the conversations; one for a device tells them it left",
              [&] ()
              {
                  const int before = appMuid ();
                  Rig rig;
                  rig.arrive (1, CiInvalidateMuid::make (2, them, before));
                  rig.responder.answerAll ();
                  expect (appMuid () != before, "a new MUID");
                  expectEquals (rig.muidChanges, 1);
                  expect (rig.sent.empty (), "no reply");

                  rig.arrive (1, CiInvalidateMuid::make (2, them, them));
                  rig.responder.answerAll ();
                  expect (rig.left == std::vector<int> { them });
                  setAppMuid (before);
              });

        test ("a collision: the duplicate is invalidated from the old MUID, then the app takes a new one",
              [&] ()
              {
                  const int before = appMuid ();
                  Rig rig;
                  rig.arrive (3, CiDiscoveryInquiry::make (2, before, { { 0x7D, 0, 0 } }, 0, 512));
                  rig.responder.answerAll ();
                  expectEquals ((int) rig.sent.size (), 1);
                  if (!rig.sent.empty ())
                  {
                      const scope::Message m { MessageType::ci, 0, rig.sent[0].bytes };
                      expectEquals (CiInvalidateMuid { m }.targetMuid (), before);
                      expectEquals (CiInvalidateMuid { m }.sourceMuid (), before);
                  }
                  expect (appMuid () != before);
                  expectEquals (rig.muidChanges, 1);
                  expect (rig.discovered.empty ());
                  setAppMuid (before);
              });
    }
};

static Test_AppResponder test_AppResponder;
