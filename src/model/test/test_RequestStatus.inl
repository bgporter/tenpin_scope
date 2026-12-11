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
        constexpr double late = kNoReplySeconds + 1.0;

        test ("a resource says what it is waiting for, or what went wrong, beside its name",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expectEquals (readLine (r, 1.0).text, juce::String ());
                  r.ask (1.0, 1);
                  expectEquals (readLine (r, 2.0).text, juce::String ("Waiting..."));
                  expect (readLine (r, 2.0).level == StatusLevel::none);
                  expectEquals (readLine (r, 100.0).text, juce::String ("No reply"));
                  expect (readLine (r, 100.0).level == StatusLevel::warning, "no reply warns");
                  r.hasReply = true;
                  r.status   = 404;
                  expectEquals (readLine (r, 2.0).text, juce::String ("Status 404"));
                  expect (readLine (r, 2.0).level == StatusLevel::error, "an error reply is an error");
                  r.status = 200;
                  expectEquals (readLine (r, 2.0).text, juce::String ());
                  expect (readLine (r, 2.0).level == StatusLevel::none);
              });

        test ("a resource that needs a resId says so until it has some",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r         = props.deviceInfo.functionBlock (0).resource ("X-Patch");
                  r.requireResId = true;
                  expectEquals (readLine (r, 1.0).text, juce::String ("Needs a resId"));
                  expect (readLine (r, 1.0).level == StatusLevel::none);
                  r.addLinkedResId ("p01", "Warm Pad");
                  expectEquals (readLine (r, 1.0).text, juce::String ());
              });

        test ("a resId says it has not been read, and that it is not valid, with what the device said",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r         = props.deviceInfo.functionBlock (0).resource ("X-Patch");
                  r.requireResId = true;
                  auto p01       = *r.addLinkedResId ("p01", "Warm Pad");
                  auto odd       = *r.addTypedResId ("Odd One");
                  expectEquals (readLine (p01, 1.0).text, juce::String ("Not read yet"));
                  expect (readLine (p01, 1.0).level == StatusLevel::none);
                  expectEquals (readLine (odd, 1.0).text, juce::String ("Not a valid resId (a-z, 0-9, _)"));
                  expect (readLine (odd, 1.0).level == StatusLevel::error, "an invalid resId is an error");
                  odd.hasReply = true;
                  odd.status   = 404;
                  expectEquals (readLine (odd, 1.0).text, juce::String ("Not a valid resId (a-z, 0-9, _); Status 404"),
                                "what the device said shows too");

                  p01.ask (1.0, 2);
                  expectEquals (readLine (p01, 2.0).text, juce::String ("Waiting..."));
                  p01.hasReply = true;
                  p01.status   = 404;
                  expectEquals (readLine (p01, 2.0).text, juce::String ("Status 404"));
                  expect (readLine (p01, 2.0).level == StatusLevel::error);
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
                  expectEquals (readLine (r, 2.0).text, juce::String ());
                  r.requestReadMore ();
                  r.ask (2.0, 4);
                  expectEquals (readLine (r, 2.5).text, juce::String ("Reading more..."));
                  expect (readLine (r, 2.5).level == StatusLevel::none);
                  expectEquals (readLine (r, 2.0 + late).text, juce::String ("Read more failed: No reply"));
                  expect (readLine (r, 2.0 + late).level == StatusLevel::error);
                  r.getRequest ().answered ();
                  r.pageError = "Status 500: Busy";
                  expectEquals (readLine (r, 2.5).text, juce::String ("Read more failed: Status 500: Busy"));
                  expect (readLine (r, 2.5).level == StatusLevel::error, "a failed page is an error");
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
                  const auto line = readLine (r, 3.5);
                  expectEquals (line.text, juce::String ("Read more failed: Status 500: Busy"));
                  expect (line.level == StatusLevel::error, "the words say it failed, so the level does");
              });

        test ("a Set says where it stands: sending, OK, no reply, or why it failed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expectEquals (setLine (r, 1.0).text, juce::String ());
                  r.requestSet ("{}", false, "ASCII", 1.0);
                  expectEquals (setLine (r, 1.5).text, juce::String ("Setting..."));
                  r.setSent (1.5, 3);
                  expectEquals (setLine (r, 2.0).text, juce::String ("Setting..."));
                  expect (setLine (r, 2.0).level == StatusLevel::none);
                  expectEquals (setLine (r, 100.0).text, juce::String ("Set: no reply"));
                  expect (setLine (r, 100.0).level == StatusLevel::warning);
                  r.setAnswered (200, {});
                  expectEquals (setLine (r, 2.0).text, juce::String ("Set OK"));
                  expect (setLine (r, 2.0).level == StatusLevel::none);
                  r.requestSet ("{}", false, "ASCII", 3.0);
                  r.setSent (3.0, 4);
                  r.setAnswered (400, "Bad value");
                  expectEquals (setLine (r, 3.5).text, juce::String ("Set failed: Status 400: Bad value"));
                  expect (setLine (r, 3.5).level == StatusLevel::error);
              });

        test ("a subscription says where it stands: subscribing, subscribed, ending, ended by the device, no reply, or why it failed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x42;
                  auto r       = block.resource ("A");
                  expectEquals (subscribeLine (r, 1.0).text, juce::String ());

                  r.requestSubscribe (true, 1.0);
                  expectEquals (subscribeLine (r, 1.5).text, juce::String ("Subscribing..."));
                  auto sub = *r.subscription ();
                  sub.sent (1.5, 3);
                  expectEquals (subscribeLine (r, 2.0).text, juce::String ("Subscribing..."));
                  expectEquals (subscribeLine (r, 100.0).text, juce::String ("Subscribe: no reply"));
                  expect (subscribeLine (r, 100.0).level == StatusLevel::warning);
                  sub.answered (200, {}, "s1");
                  expectEquals (subscribeLine (r, 2.0).text, juce::String ("Subscribed"));

                  r.requestSubscribe (false, 3.0);
                  expectEquals (subscribeLine (r, 3.0).text, juce::String ("Unsubscribing..."));
                  sub.sent (3.0, 4);
                  sub.answered (400, "No", {});
                  expectEquals (subscribeLine (r, 3.5).text, juce::String ("Unsubscribe failed: Status 400: No"));
                  expect (subscribeLine (r, 3.5).level == StatusLevel::error);

                  sub.endByDevice ();
                  expectEquals (subscribeLine (r, 4.0).text, juce::String ("Ended by device"));

                  r.requestSubscribe (true, 5.0);
                  sub.sent (5.0, 5);
                  sub.answered (405, {}, {});
                  expectEquals (subscribeLine (r, 5.5).text, juce::String ("Subscribe failed: Status 405"));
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
                  expectEquals (subscribeLine (r, 2.0).text, juce::String ("Suspended"));

                  sub.request (true, 3.0);
                  sub.sent (3.0, 4);
                  sub.answered (200, {}, "s1");
                  block.ciMuid = 0x43;
                  props.deviceInfo.matchSubscriptions (block, 4.0);
                  expectEquals (subscribeLine (r, 4.0).text, juce::String ("Lost: device restarted"));
              });

        test ("a profile's switch note says it was not sent, got no reply, or was rejected",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto p = props.deviceInfo.functionBlock (0).profile ({ 0x7E, 0, 1, 2, 3 }, 1);
                  p.enabled = true;
                  expectEquals (profileSwitchLine (p, 1.0).text, juce::String ());

                  p.requestSwitch (false, 1.0);
                  expectEquals (profileSwitchLine (p, 100.0).text, juce::String ("Not sent"));
                  expect (profileSwitchLine (p, 100.0).level == StatusLevel::warning);
                  p.switchRequest ().sent (1.0);
                  expectEquals (profileSwitchLine (p, 2.0).text, juce::String ());
                  expectEquals (profileSwitchLine (p, 100.0).text, juce::String ("No reply: the device did not report it off"));
                  expect (profileSwitchLine (p, 100.0).level == StatusLevel::warning);

                  p.switchRequest ().failed ("Busy");
                  expectEquals (profileSwitchLine (p, 100.0).text, juce::String ("Rejected: Busy"));
                  expect (profileSwitchLine (p, 100.0).level == StatusLevel::error);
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
                  const auto statuses = props.deviceInfo.statuses (2.0 + kNoReplySeconds);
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
                  juce::StringArray shown { "A, " + readLine (r, at).text, "A, " + setLine (r, at).text, "A, " + subscribeLine (r, at).text,
                                            "Profile 7E 00 01 02 03, " + profileSwitchLine (p, at).text };
                  expectEquals (said.joinIntoString (" | "), shown.joinIntoString (" | "));
                  expectEquals (said.joinIntoString (" | "),
                                juce::String ("A, No reply | A, Set failed: Status 400: Bad value | A, Subscribe: not sent | "
                                              "Profile 7E 00 01 02 03, Not sent"));
              });

        test ("a Get, a Set and a subscription the send path refused say not sent, as a warning, in the tabs and the statuses",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x42;
                  auto r       = block.resource ("A");
                  r.ask (1.0, 1);
                  r.getRequest ().notSent ();
                  r.requestSet ("{}", false, "ASCII", 1.0);
                  r.setSent (1.0, 2);
                  r.setRequest ().notSent ();
                  r.requestSubscribe (true, 1.0);
                  r.subscription ()->sent (1.0, 3);
                  r.subscription ()->subscribeRequest ().notSent ();

                  expectEquals (readLine (r, 1.0).text, juce::String ("Not sent"));
                  expect (readLine (r, 1.0).level == StatusLevel::warning);
                  expectEquals (setLine (r, 1.0).text, juce::String ("Set: not sent"));
                  expect (setLine (r, 1.0).level == StatusLevel::warning);
                  expectEquals (subscribeLine (r, 1.0).text, juce::String ("Subscribe: not sent"));
                  expect (subscribeLine (r, 1.0).level == StatusLevel::warning);

                  juce::StringArray said;
                  for (const auto& item : props.deviceInfo.statuses (1.0))
                      said.add (item.text);
                  expectEquals (said.joinIntoString (" | "),
                                juce::String ("A, Not sent | A, Set: not sent | A, Subscribe: not sent"));
              });

        test ("a profile switch the send path refused says not sent, never rejected",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto p = props.deviceInfo.functionBlock (0).profile ({ 0x7E, 0, 1, 2, 3 }, 1);
                  p.requestSwitch (true, 1.0);
                  p.switchRequest ().sent (1.0);
                  p.switchRequest ().notSent ();
                  expectEquals (profileSwitchLine (p, 1.0).text, juce::String ("Not sent"));
                  expect (profileSwitchLine (p, 1.0).level == StatusLevel::warning);
              });

        test ("a Discovery or a feature inquiry that never reached the device says not sent",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block          = props.deviceInfo.functionBlock (0);
                  block.midiCiVersion = 2;
                  block.discoveryRequest ().ask (1.0);
                  expect (block.ciStatus (1.0 + late) == CiStatus::notSent);
                  expect (block.profileStatus (1.0 + late) == FeatureStatus::discoveryNotSent);
                  juce::StringArray said;
                  for (const auto& item : props.deviceInfo.statuses (1.0 + late))
                      said.add (item.text);
                  expectEquals (said.joinIntoString (" | "), juce::String ("MIDI-CI Discovery, not sent"));

                  block.hasCiReply   = true;
                  block.ciCategories = scope::CiCategory::propertyExchange | scope::CiCategory::profileConfiguration;
                  block.profileRequest ().ask (1.0);
                  block.capabilitiesRequest ().ask (1.0);
                  expect (block.profileStatus (1.0 + late) == FeatureStatus::notSent);
                  said.clear ();
                  for (const auto& item : props.deviceInfo.statuses (1.0 + late))
                      said.add (item.text);
                  expectEquals (said.joinIntoString (" | "), juce::String ("Profiles, not sent | Property Exchange, not sent"));
              });
    }
};

static Test_RequestStatus test_RequestStatus;
