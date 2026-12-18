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

#include "midi/capture/capture.h"
#include "midi/check/ciCheck.h"
#include "midi/check/packetCheck.h"
#include "midi/check/sequenceCheck.h"
#include "midi/ci/peHeader.h"
#include "midi/ci/peMessage.h"

class Test_SyntheticScript : public TestSuite
{
public:
    Test_SyntheticScript ()
    : TestSuite ("SyntheticScript", "controller")
    {
    }

    void runTest () override
    {
        test ("every scripted packet is recorded, and some are assembled into messages",
              [&] ()
              {
                  const auto script = syntheticScript ();
                  expect (!script.empty ());
                  scope::Capture capture;
                  const int endpoint = capture.addEndpoint ("Script");
                  for (const auto& event : script)
                  {
                      auto packet          = event.packet;
                      packet.endpointIndex = endpoint;
                      capture.ingest.receive (packet);
                  }

                  int packets  = 0;
                  int messages = 0;
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                      ++(capture.log.kind (seq) == scope::RecordKind::packet ? packets : messages);
                  expectEquals (packets, static_cast<int> (script.size ()));
                  // sysex, Mixed Data Sets, text and MIDI-CI are assembled into messages too
                  expect (messages > 0);
              });

        test ("the scripted Mixed Data Sets are joined whole, but for the ones broken on purpose",
              [&] ()
              {
                  scope::Capture capture;
                  const int endpoint = capture.addEndpoint ("Script");
                  for (const auto& event : syntheticScript ())
                  {
                      auto packet          = event.packet;
                      packet.endpointIndex = endpoint;
                      capture.ingest.receive (packet);
                  }

                  juce::StringArray sets;
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                  {
                      if (capture.log.kind (seq) != scope::RecordKind::message
                          || capture.log.message (seq).type != scope::MessageType::mixedDataSet)
                          continue;
                      const scope::MixedDataSetMessage m { capture.log.message (seq) };
                      sets.add ("ID " + juce::String (m.mdsId ()) + ", "
                                + juce::String (static_cast<int> (m.payload.size ())) + " bytes, chunks "
                                + juce::String (m.numChunks ()) + (m.incomplete ? ", incomplete" : ""));
                  }
                  expectEquals (sets.joinIntoString ("; "),
                                juce::String ("ID 1, 19 bytes, chunks 2; ID 2, 30 bytes, chunks 1; "
                                              "ID 4, 0 bytes, chunks 1, incomplete; "
                                              "ID 3, 14 bytes, chunks 3, incomplete"));
              });

        test ("the only packets with spec problems are the ones meant to have them",
              [&] ()
              {
                  juce::StringArray marked;
                  for (const auto& event : syntheticScript ())
                      if (!scope::umpSpecProblems (event.packet).empty ())
                          marked.add (juce::String::toHexString (static_cast<juce::int64> (event.packet.word (0))));
                  expectEquals (marked.joinIntoString (" "),
                                juce::String ("1f1234 10f80102 20c0057f 30027d01 5084000e"));
              });

        test ("the only MIDI-CI messages with spec problems are the ones meant to have them",
              [&] ()
              {
                  scope::Capture capture;
                  const int endpoint = capture.addEndpoint ("Script");
                  for (const auto& event : syntheticScript ())
                  {
                      auto packet          = event.packet;
                      packet.endpointIndex = endpoint;
                      capture.ingest.receive (packet);
                  }

                  juce::StringArray marked;
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                      if (capture.log.kind (seq) == scope::RecordKind::message)
                          for (const auto& problem : scope::ciSpecProblems (capture.log.message (seq)))
                              marked.add (problem.what);
                  expectEquals (marked.joinIntoString ("; "),
                                juce::String ("reserved bits set in CI categories; function block above 31; "
                                              "reserved bits set after the profile ID; reserved NAK status; "
                                              "reserved bits set in features; reserved data control value; "
                                              "reserved bits set in note messages; "
                                              "property data in a message that carries none; "
                                              "device ID is not 0x7F"));
              });

        test ("the only traffic with problems across packets is the traffic meant to have them",
              [&] ()
              {
                  scope::Capture capture;
                  const int endpoint = capture.addEndpoint ("Script");
                  for (const auto& event : syntheticScript ())
                  {
                      auto packet          = event.packet;
                      packet.endpointIndex = endpoint;
                      capture.ingest.receive (packet);
                  }

                  juce::StringArray marked;
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                  {
                      for (const auto& problem : capture.log.specProblems (seq))
                          marked.add (problem.what);
                      if (capture.log.kind (seq) == scope::RecordKind::message)
                          for (const auto& problem : scope::assembledSpecProblems (capture.log.message (seq)))
                              marked.add (problem.what);
                  }
                  expectEquals (marked.joinIntoString ("; "),
                                juce::String ("sent in the middle of a SysEx 7 message; End with no Start; "
                                              "sent in the middle of a SysEx 7 message; message has no End; "
                                              "Continue with no Start; sent before the last message's End; "
                                              "product instance ID is longer than 42 bytes; chunk 3 follows chunk 1; "
                                              "chunk with no first chunk; chunk 3 follows chunk 1; "
                                              "data set is missing a chunk"));
              });

        test ("the only PE headers with spec problems are the ones meant to have them",
              [&] ()
              {
                  scope::Capture capture;
                  const int endpoint = capture.addEndpoint ("Script");
                  for (const auto& event : syntheticScript ())
                  {
                      auto packet          = event.packet;
                      packet.endpointIndex = endpoint;
                      capture.ingest.receive (packet);
                  }

                  juce::StringArray marked;
                  for (auto seq = capture.log.firstSequence (); seq < capture.log.endSequence (); ++seq)
                  {
                      if (capture.log.kind (seq) != scope::RecordKind::message)
                          continue;
                      const auto message = capture.log.message (seq);
                      if (message.type != scope::MessageType::propertyExchange)
                          continue;
                      const scope::PeMessage pe { message };
                      for (const auto& problem : scope::peSpecProblems (pe))
                          marked.add (problem.what);
                  }
                  expectEquals (marked.joinIntoString ("; "),
                                juce::String ("\"status\" is a string, not a number; no status in the reply; "
                                              "status 299 is not one of the reply statuses; "
                                              "whitespace in the header; \"status\" is not the first property"));
              });
    }
};

static Test_SyntheticScript testSyntheticScript;
