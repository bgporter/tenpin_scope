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

        test ("the status line says the direction in words", [&] ()
              {
                  expectEquals (endpointStatusText (status (D::receiveOnly)), juce::String ("Receive only"));
                  expectEquals (endpointStatusText (status (D::sendOnly)), juce::String ("Send only"));
                  expectEquals (endpointStatusText (status (D::receiveAndSend)), juce::String ("Receive and send"));
              });

        test ("a disconnected endpoint's status line says so after its direction", [&] ()
              {
                  expectEquals (endpointStatusText (status (D::receiveOnly, true)),
                                utf8 ("Receive only \xc2\xb7 Disconnected"));
                  expectEquals (endpointStatusText (status (D::sendOnly, true)),
                                utf8 ("Send only \xc2\xb7 Disconnected"));
                  expectEquals (endpointStatusText (status (D::receiveAndSend, true)),
                                utf8 ("Receive and send \xc2\xb7 Disconnected"));
              });

        test ("with no direction known, the status line says only whether it is disconnected", [&] ()
              {
                  expectEquals (endpointStatusText (status (D::unknown, true)), juce::String ("Disconnected"));
                  expectEquals (endpointStatusText (status (D::unknown)), juce::String ());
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

        test ("the description says only the counts that apply", [&] ()
              {
                  expectEquals (endpointDescription (status (D::receiveAndSend)),
                                juce::String ("Received 120, sent 4"));
                  expectEquals (endpointDescription (status (D::receiveOnly)), juce::String ("Received 120"));
                  expectEquals (endpointDescription (status (D::sendOnly)), juce::String ("Sent 4"));
              });

        test ("a disconnected endpoint's description says so first, then its last direction's counts", [&] ()
              {
                  expectEquals (endpointDescription (status (D::receiveOnly, true)),
                                juce::String ("Disconnected, received 120"));
                  expectEquals (endpointDescription (status (D::sendOnly, true)),
                                juce::String ("Disconnected, sent 4"));
                  expectEquals (endpointDescription (status (D::unknown, true, true, 0, 0)),
                                juce::String ("Disconnected, received 0, sent 0"));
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
