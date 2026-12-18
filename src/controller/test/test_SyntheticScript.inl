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
#include "midi/check/packetCheck.h"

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

        test ("the only packets with spec problems are the ones meant to have them",
              [&] ()
              {
                  juce::StringArray marked;
                  for (const auto& event : syntheticScript ())
                      if (!scope::umpSpecProblems (event.packet).empty ())
                          marked.add (juce::String::toHexString (static_cast<juce::int64> (event.packet.word (0))));
                  expectEquals (marked.joinIntoString (" "), juce::String ("1f1234 10f80102 20c0057f 30027d01"));
              });
    }
};

static Test_SyntheticScript testSyntheticScript;
