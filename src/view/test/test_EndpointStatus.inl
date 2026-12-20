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

class Test_EndpointStatus : public TestSuite
{
public:
    Test_EndpointStatus ()
    : TestSuite ("EndpointStatus", "view")
    {
    }

    static juce::String utf8 (const char* text) { return juce::String (juce::CharPointer_UTF8 (text)); }

    static EndpointStatus status (EndpointDirection direction, bool disconnected = false, bool published = true,
                                  int received = 120, int sent = 4)
    {
        EndpointStatus s;
        s.direction    = direction;
        s.disconnected = disconnected;
        s.published    = published;
        s.received     = received;
        s.sent         = sent;
        return s;
    }

    void runTest () override
    {
        using D = EndpointDirection;

        test ("the status line says the protocol and the direction", [&] ()
              {
                  expectEquals (endpointStatusText (status (D::receiveOnly)), utf8 ("MIDI 2.0 \xc2\xb7 Receive only"));
                  expectEquals (endpointStatusText (status (D::sendOnly)), utf8 ("MIDI 2.0 \xc2\xb7 Send only"));
                  auto midi1 = status (D::receiveAndSend);
                  midi1.midi1 = true;
                  expectEquals (endpointStatusText (midi1), utf8 ("MIDI 1.0 \xc2\xb7 Receive and send"));
                  expectEquals (endpointStatusText (status (D::unknown)), juce::String ("MIDI 2.0"));
              });

        test ("a muted or paused state takes the direction's place", [&] ()
              {
                  auto line = [] (bool muted, bool bySolo, bool paused)
                  {
                      auto s        = status (D::receiveOnly);
                      s.midi1       = true;
                      s.muted       = muted;
                      s.mutedBySolo = bySolo;
                      s.paused      = paused;
                      return endpointStatusText (s);
                  };
                  expectEquals (line (true, false, false), utf8 ("MIDI 1.0 \xc2\xb7 Muted"));
                  expectEquals (line (false, true, false), utf8 ("MIDI 1.0 \xc2\xb7 Muted by solo"));
                  expectEquals (line (false, false, true), utf8 ("MIDI 1.0 \xc2\xb7 Paused"));
                  expectEquals (line (true, false, true), utf8 ("MIDI 1.0 \xc2\xb7 Muted \xc2\xb7 Paused"));
                  expectEquals (line (false, true, true), utf8 ("MIDI 1.0 \xc2\xb7 Muted"));
                  // its own mute says so, whether or not a solo mutes it too
                  expectEquals (line (true, true, false), utf8 ("MIDI 1.0 \xc2\xb7 Muted"));
                  expectEquals (line (true, true, true), utf8 ("MIDI 1.0 \xc2\xb7 Muted \xc2\xb7 Paused"));
              });

        test ("disconnected takes the place of the direction, muted and paused", [&] ()
              {
                  auto s   = status (D::receiveAndSend, true);
                  s.muted  = true;
                  s.paused = true;
                  expectEquals (endpointStatusText (s), utf8 ("MIDI 2.0 \xc2\xb7 Disconnected"));
                  expectEquals (endpointStatusText (status (D::unknown, true)),
                                utf8 ("MIDI 2.0 \xc2\xb7 Disconnected"));
              });

        test ("the app's own endpoint, while not published, says only that", [&] ()
              {
                  // not published, it is listed by no one: disconnected as well
                  expectEquals (endpointStatusText (status (D::receiveAndSend, true, false)),
                                juce::String ("Not published"));
                  expectEquals (endpointStatusText (status (D::unknown, true, false)), juce::String ("Not published"));
              });

        test ("only the counts that apply show: both when no direction is known", [&] ()
              {
                  expect (showsReceived (D::receiveOnly) && !showsSent (D::receiveOnly));
                  expect (!showsReceived (D::sendOnly) && showsSent (D::sendOnly));
                  expect (showsReceived (D::receiveAndSend) && showsSent (D::receiveAndSend));
                  expect (showsReceived (D::unknown) && showsSent (D::unknown));
              });

        test ("the description gives the protocol, the direction, every state and the counts that apply", [&] ()
              {
                  expectEquals (endpointDescription (status (D::receiveAndSend)),
                                juce::String ("MIDI 2.0, receive and send, received 120, sent 4"));
                  auto s        = status (D::sendOnly);
                  s.midi1       = true;
                  s.mutedBySolo = true;
                  s.paused      = true;
                  expectEquals (endpointDescription (s),
                                juce::String ("MIDI 1.0, send only, muted by solo, paused, sent 4"));
                  s.muted = true;
                  expectEquals (endpointDescription (s), juce::String ("MIDI 1.0, send only, muted, paused, sent 4"));
              });

        test ("a disconnected endpoint's description says so ahead of its last direction", [&] ()
              {
                  expectEquals (endpointDescription (status (D::receiveOnly, true)),
                                juce::String ("MIDI 2.0, disconnected, receive only, received 120"));
                  expectEquals (endpointDescription (status (D::unknown, true, true, 0, 0)),
                                juce::String ("MIDI 2.0, disconnected, received 0, sent 0"));
              });

        test ("the app's own endpoint, while not published, is described as only that", [&] ()
              {
                  expectEquals (endpointDescription (status (D::receiveAndSend, true, false)),
                                juce::String ("Not published"));
              });

        test ("the sides alive now give the direction", [&] ()
              {
                  expect (effectiveDirection (true, false, true, false) == D::receiveOnly);
                  expect (effectiveDirection (false, true, false, true) == D::sendOnly);
                  expect (effectiveDirection (true, true, true, true) == D::receiveAndSend);
                  // one side of a two-way endpoint gone: what is alive is what it does now
                  expect (effectiveDirection (false, true, true, true) == D::sendOnly);
              });

        test ("a disconnected endpoint keeps the direction it was last seen with", [&] ()
              {
                  expect (effectiveDirection (false, false, true, false) == D::receiveOnly);
                  expect (effectiveDirection (false, false, false, true) == D::sendOnly);
                  expect (effectiveDirection (false, false, true, true) == D::receiveAndSend);
              });

        test ("an endpoint never seen alive has no direction", [&] ()
              { expect (effectiveDirection (false, false, false, false) == D::unknown); });
    }
};

static Test_EndpointStatus test_EndpointStatus;
