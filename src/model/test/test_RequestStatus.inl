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


class Test_RequestStatus : public TestSuite
{
public:
    Test_RequestStatus ()
    : TestSuite ("RequestStatus", "model")
    {
    }

    void runTest () override
    {
        using namespace requestStatus;
        constexpr double late = kDeviceInfoNoReplySeconds + 1.0;

        test ("a resource says what it is waiting for, or what went wrong, beside its name",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expectEquals (read (r, 1.0).text, juce::String ());
                  r.ask (1.0, 1);
                  expectEquals (read (r, 2.0).text, juce::String ("Waiting..."));
                  expect (read (r, 2.0).level == StatusLevel::none);
                  expectEquals (read (r, 100.0).text, juce::String ("No reply"));
                  expect (read (r, 100.0).level == StatusLevel::warning, "no reply warns");
                  r.hasReply = true;
                  r.status   = 404;
                  expectEquals (read (r, 2.0).text, juce::String ("Status 404"));
                  expect (read (r, 2.0).level == StatusLevel::error, "an error reply is an error");
                  r.status = 200;
                  expectEquals (read (r, 2.0).text, juce::String ());
                  expect (read (r, 2.0).level == StatusLevel::none);
              });

        test ("a resource that needs a resId says so until it has some",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r         = props.deviceInfo.functionBlock (0).resource ("X-Patch");
                  r.requireResId = true;
                  expectEquals (read (r, 1.0).text, juce::String ("Needs a resId"));
                  expect (read (r, 1.0).level == StatusLevel::none);
                  r.addLinkedResId ("p01", "Warm Pad");
                  expectEquals (read (r, 1.0).text, juce::String ());
              });

        test ("a resId says it has not been read, and that it is not valid, with what the device said",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r         = props.deviceInfo.functionBlock (0).resource ("X-Patch");
                  r.requireResId = true;
                  auto p01       = *r.addLinkedResId ("p01", "Warm Pad");
                  auto odd       = *r.addTypedResId ("Odd One");
                  expectEquals (read (p01, 1.0).text, juce::String ("Not read yet"));
                  expect (read (p01, 1.0).level == StatusLevel::none);
                  expectEquals (read (odd, 1.0).text, juce::String ("Not a valid resId (a-z, 0-9, _)"));
                  expect (read (odd, 1.0).level == StatusLevel::error, "an invalid resId is an error");
                  odd.hasReply = true;
                  odd.status   = 404;
                  expectEquals (read (odd, 1.0).text, juce::String ("Not a valid resId (a-z, 0-9, _); Status 404"),
                                "what the device said shows too");

                  p01.ask (1.0, 2);
                  expectEquals (read (p01, 2.0).text, juce::String ("Waiting..."));
                  p01.hasReply = true;
                  p01.status   = 404;
                  expectEquals (read (p01, 2.0).text, juce::String ("Status 404"));
                  expect (read (p01, 2.0).level == StatusLevel::error);
              });

        /// A list read in pages, its first page of 50 in.
        auto partlyRead = [] (MidiEndpointProperties& props)
        {
            auto r        = props.deviceInfo.functionBlock (0).resource ("X-ProgramList");
            r.canPaginate = true;
            r.ask (1.0, 3);
            r.getRequest ().answered ();
            r.hasReply  = true;
            r.status    = 200;
            r.mediaType = "application/json";
            r.recordPage (50, 128);
            return r;
        };

        test ("a page on its way, or one that failed or got no reply, shows beside the list's name",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = partlyRead (props);
                  expectEquals (read (r, 2.0).text, juce::String ());
                  r.requestReadMore ();
                  r.ask (2.0, 4);
                  expectEquals (read (r, 2.5).text, juce::String ("Reading more..."));
                  expect (read (r, 2.5).level == StatusLevel::none);
                  expectEquals (read (r, 2.0 + late).text, juce::String ("Read more failed: No reply"));
                  expect (read (r, 2.0 + late).level == StatusLevel::error);
                  r.getRequest ().answered ();
                  r.pageError = "Status 500: Busy";
                  expectEquals (read (r, 2.5).text, juce::String ("Read more failed: Status 500: Busy"));
                  expect (read (r, 2.5).level == StatusLevel::error, "a failed page is an error");
              });

        test ("a failed page with the list's first page being read again says so, and its level agrees",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = partlyRead (props);
                  r.requestReadMore ();
                  r.ask (2.0, 4);
                  r.getRequest ().answered ();
                  r.pageError = "Status 500: Busy";
                  // a read again goes out for the first page: no later page is on its way
                  r.readAgain ();
                  r.ask (3.0, 5);
                  expect (!r.isReadingMore ());
                  const auto line = read (r, 3.5);
                  expectEquals (line.text, juce::String ("Read more failed: Status 500: Busy"));
                  expect (line.level == StatusLevel::error, "the words say it failed, so the level does");
              });

        test ("a Set says where it stands: sending, OK, no reply, or why it failed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expectEquals (set (r, 1.0).text, juce::String ());
                  r.requestSet ("{}", false, "ASCII", 1.0);
                  expectEquals (set (r, 1.5).text, juce::String ("Setting..."));
                  r.setSent (1.5, 3);
                  expectEquals (set (r, 2.0).text, juce::String ("Setting..."));
                  expect (set (r, 2.0).level == StatusLevel::none);
                  expectEquals (set (r, 100.0).text, juce::String ("Set: no reply"));
                  expect (set (r, 100.0).level == StatusLevel::warning);
                  r.setAnswered (200, {});
                  expectEquals (set (r, 2.0).text, juce::String ("Set OK"));
                  expect (set (r, 2.0).level == StatusLevel::none);
                  r.requestSet ("{}", false, "ASCII", 3.0);
                  r.setSent (3.0, 4);
                  r.setAnswered (400, "Bad value");
                  expectEquals (set (r, 3.5).text, juce::String ("Set failed: Status 400: Bad value"));
                  expect (set (r, 3.5).level == StatusLevel::error);
              });

        test ("a subscription says where it stands: subscribing, subscribed, ending, ended by the device, no reply, or why it failed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x42;
                  auto r       = block.resource ("A");
                  expectEquals (subscribe (r, 1.0).text, juce::String ());

                  r.requestSubscribe (true, 1.0);
                  expectEquals (subscribe (r, 1.5).text, juce::String ("Subscribing..."));
                  auto sub = *r.subscription ();
                  sub.sent (1.5, 3);
                  expectEquals (subscribe (r, 2.0).text, juce::String ("Subscribing..."));
                  expectEquals (subscribe (r, 100.0).text, juce::String ("Subscribe: no reply"));
                  expect (subscribe (r, 100.0).level == StatusLevel::warning);
                  sub.answered (200, {}, "s1");
                  expectEquals (subscribe (r, 2.0).text, juce::String ("Subscribed"));

                  r.requestSubscribe (false, 3.0);
                  expectEquals (subscribe (r, 3.0).text, juce::String ("Unsubscribing..."));
                  sub.sent (3.0, 4);
                  sub.answered (400, "No", {});
                  expectEquals (subscribe (r, 3.5).text, juce::String ("Unsubscribe failed: Status 400: No"));
                  expect (subscribe (r, 3.5).level == StatusLevel::error);

                  sub.endByDevice ();
                  expectEquals (subscribe (r, 4.0).text, juce::String ("Ended by device"));

                  r.requestSubscribe (true, 5.0);
                  sub.sent (5.0, 5);
                  sub.answered (405, {}, {});
                  expectEquals (subscribe (r, 5.5).text, juce::String ("Subscribe failed: Status 405"));
              });

        test ("a subscription suspended for a pause, or lost when the device started again, says so",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x42;
                  auto r       = block.resource ("A");
                  r.canSubscribe = true;
                  r.requestSubscribe (true, 1.0);
                  auto sub = *r.subscription ();
                  sub.sent (1.0, 3);
                  sub.answered (200, {}, "s1");
                  sub.suspend ();
                  expectEquals (subscribe (r, 2.0).text, juce::String ("Suspended"));

                  sub.request (true, 3.0);
                  sub.sent (3.0, 4);
                  sub.answered (200, {}, "s1");
                  block.ciMuid = 0x43;
                  props.deviceInfo.matchSubscriptions (block, 4.0);
                  expectEquals (subscribe (r, 4.0).text, juce::String ("Lost: device restarted"));
              });

        test ("a profile's switch note says it was not sent, got no reply, or was rejected",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto p = props.deviceInfo.functionBlock (0).profile ({ 0x7E, 0, 1, 2, 3 }, 1);
                  p.enabled = true;
                  expectEquals (profileSwitch (p, 1.0).text, juce::String ());

                  p.requestSwitch (false, 1.0);
                  expectEquals (profileSwitch (p, 100.0).text, juce::String ("Not sent"));
                  expect (profileSwitch (p, 100.0).level == StatusLevel::warning);
                  p.switchRequest ().sent (1.0);
                  expectEquals (profileSwitch (p, 2.0).text, juce::String ());
                  expectEquals (profileSwitch (p, 100.0).text, juce::String ("No reply: the device did not report it off"));
                  expect (profileSwitch (p, 100.0).level == StatusLevel::warning);

                  p.switchRequest ().failed ("Busy");
                  expectEquals (profileSwitch (p, 100.0).text, juce::String ("Rejected: Busy"));
                  expect (profileSwitch (p, 100.0).level == StatusLevel::error);
              });

        test ("a device's statuses: Property Exchange with no reply warns; a resource's error status is an error",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block         = props.deviceInfo.functionBlock (0);
                  block.hasInfo      = true;
                  block.hasCiReply   = true;
                  block.ciCategories = scope::CiCategory::propertyExchange;
                  block.capabilitiesRequest ().sent (1.0);
                  expect (props.deviceInfo.statuses (2.0).empty (), "waiting is not news");

                  const auto statuses = props.deviceInfo.statuses (1.0 + late);
                  expectEquals (static_cast<int> (statuses.size ()), 1);
                  expectEquals (statuses.front ().text, juce::String ("Property Exchange, no reply"));
                  expect (statuses.front ().level == StatusLevel::warning);

                  block.hasResourceList = true;
                  auto r                = block.resource ("X-Program");
                  r.hasReply            = true;
                  r.status              = 404;
                  const auto failed     = props.deviceInfo.statuses (1.0 + late);
                  expectEquals (static_cast<int> (failed.size ()), 1);
                  expectEquals (failed.front ().text, juce::String ("X-Program, Status 404"));
                  expect (failed.front ().level == StatusLevel::error);
              });

        test ("with more than one function block, a status names its block",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  props.deviceInfo.functionBlock (0).name = "Keys";
                  auto pads                               = props.deviceInfo.functionBlock (1);
                  pads.name                               = "Pads";
                  pads.midiCiVersion                      = 2;
                  pads.discoveryRequest ().sent (1.0);
                  const auto statuses = props.deviceInfo.statuses (2.0 + kDeviceInfoNoReplySeconds);
                  expectEquals (static_cast<int> (statuses.size ()), 1);
                  expectEquals (statuses.front ().text, juce::String ("Pads, MIDI-CI Discovery, no reply"));
              });

        test ("a device's statuses say each request's trouble in the words the tabs show",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x42;
                  auto r       = block.resource ("A");
                  r.ask (1.0, 1);
                  r.requestSet ("{}", false, "ASCII", 1.0);
                  r.setSent (1.0, 2);
                  r.setAnswered (400, "Bad value");
                  r.requestSubscribe (true, 1.0);
                  auto p = block.profile ({ 0x7E, 0, 1, 2, 3 }, 1);
                  p.requestSwitch (true, 1.0);
                  const double at = 1.0 + late;

                  juce::StringArray said;
                  for (const auto& item : props.deviceInfo.statuses (at))
                      said.add (item.text);
                  juce::StringArray shown { "A, " + read (r, at).text, "A, " + set (r, at).text, "A, " + subscribe (r, at).text,
                                            "Profile 7E 00 01 02 03, " + profileSwitch (p, at).text };
                  expectEquals (said.joinIntoString (" | "), shown.joinIntoString (" | "));
                  expectEquals (said.joinIntoString (" | "),
                                juce::String ("A, No reply | A, Set failed: Status 400: Bad value | A, Subscribe: no reply | "
                                              "Profile 7E 00 01 02 03, Not sent"));
              });
    }
};

static Test_RequestStatus test_RequestStatus;
