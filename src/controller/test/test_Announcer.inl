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

namespace
{
/// What an Announcer said, in order.
struct Heard
{
    juce::String text;
    Announcer::Priority priority;
};
} // namespace

class Test_Announcer : public TestSuite
{
public:
    Test_Announcer ()
    : TestSuite ("Announcer", "controller")
    {
    }

    void runTest () override
    {
        using announcement::EndpointCount;

        test ("a summary names the one endpoint that had new rows",
              [&] () { expectEquals (announcement::trafficSummary ({ { "USB Keyboard", 340 } }),
                                     juce::String ("340 new events, USB Keyboard")); });

        test ("a summary of one new row says event, not events",
              [&] () { expectEquals (announcement::trafficSummary ({ { "Synth", 1 } }),
                                     juce::String ("1 new event, Synth")); });

        test ("a summary of three endpoints names each, most active first",
              [&] ()
              {
                  expectEquals (announcement::trafficSummary ({ { "Synth", 12 }, { "USB Keyboard", 340 }, { "Pad", 3 } }),
                                juce::String ("340 new events, USB Keyboard; 12, Synth; 3, Pad"));
              });

        test ("a summary of five endpoints names three and counts the others",
              [&] ()
              {
                  expectEquals (announcement::trafficSummary (
                                    { { "A", 5 }, { "B", 50 }, { "C", 1 }, { "D", 20 }, { "E", 2 } }),
                                juce::String ("50 new events, B; 20, D; 5, A; and 2 others"));
                  expectEquals (announcement::trafficSummary ({ { "A", 4 }, { "B", 3 }, { "C", 2 }, { "D", 1 } }),
                                juce::String ("4 new events, A; 3, B; 2, C; and 1 other"));
              });

        test ("no new rows makes no summary; an endpoint with none is left out",
              [&] ()
              {
                  expect (announcement::trafficSummary ({}).isEmpty ());
                  expect (announcement::trafficSummary ({ { "A", 0 }, { "B", 0 } }).isEmpty ());
                  expectEquals (announcement::trafficSummary ({ { "A", 0 }, { "B", 2 } }),
                                juce::String ("2 new events, B"));
              });

        test ("a status moving none, then warning, then error is announced twice",
              [&] ()
              {
                  announcement::StatusRises rises;
                  expect (rises.update ({ { "pe", StatusLevel::none, "Waiting" } }).empty ());
                  const auto warned = rises.update ({ { "pe", StatusLevel::warning, "Property Exchange, no reply" } });
                  expectEquals (static_cast<int> (warned.size ()), 1);
                  expectEquals (warned.front ().text, juce::String ("Property Exchange, no reply"));
                  const auto failed = rises.update ({ { "pe", StatusLevel::error, "Status 404" } });
                  expectEquals (static_cast<int> (failed.size ()), 1);
                  expect (failed.front ().level == StatusLevel::error);
                  expect (rises.update ({ { "pe", StatusLevel::error, "Status 404" } }).empty (), "no change, no news");
              });

        test ("a status falling back, or going away, is not announced; rising again is",
              [&] ()
              {
                  announcement::StatusRises rises;
                  expectEquals (static_cast<int> (rises.update ({ { "pe", StatusLevel::error, "Status 404" } }).size ()), 1,
                                "one that first appears as an error has risen from none");
                  expect (rises.update ({ { "pe", StatusLevel::none, "" } }).empty (), "error to none");
                  expect (rises.update ({ { "pe", StatusLevel::warning, "No reply" } }).size () == 1);
                  expect (rises.update ({ { "pe", StatusLevel::error, "Status 404" } }).size () == 1);
                  expect (rises.update ({ { "pe", StatusLevel::warning, "No reply" } }).empty (), "error to warning");
                  expect (rises.update ({}).empty (), "gone");
                  expect (rises.update ({ { "pe", StatusLevel::warning, "No reply" } }).size () == 1);
              });

        test ("each status is followed on its own",
              [&] ()
              {
                  announcement::StatusRises rises;
                  rises.update ({ { "a", StatusLevel::warning, "A" } });
                  const auto risen = rises.update ({ { "a", StatusLevel::warning, "A" }, { "b", StatusLevel::warning, "B" } });
                  expectEquals (static_cast<int> (risen.size ()), 1);
                  expectEquals (risen.front ().key, juce::String ("b"));
              });

        std::vector<Heard> heard;
        auto makeAnnouncer = [&heard] ()
        {
            heard.clear ();
            return std::make_unique<Announcer> ([&heard] (const juce::String& text, Announcer::Priority priority)
                                                { heard.push_back ({ text, priority }); });
        };

        test ("what is said during a tick is spoken once, at the tick, at the highest priority asked",
              [&] ()
              {
                  auto announcer = makeAnnouncer ();
                  announcer->say ("Capture paused", Announcer::Priority::low);
                  announcer->say ("USB Keyboard disconnected", Announcer::Priority::medium);
                  expect (heard.empty (), "nothing until the tick");
                  announcer->tick (1.0);
                  expectEquals (static_cast<int> (heard.size ()), 1);
                  expectEquals (heard.front ().text, juce::String ("Capture paused. USB Keyboard disconnected"));
                  expect (heard.front ().priority == Announcer::Priority::medium);
                  announcer->tick (2.0);
                  expectEquals (static_cast<int> (heard.size ()), 1, "said once");
              });

        test ("each change to the solo says what happened to which endpoint",
              [&] ()
              {
                  using Event = EndpointSolo::Event;
                  auto announcer = makeAnnouncer ();
                  double now     = 0.0;
                  auto spoken    = [&] (Event event, const juce::String& name)
                  {
                      heard.clear ();
                      announcer->soloChanged (event, name);
                      announcer->tick (now += 1.0);
                      return heard.empty () ? juce::String () : heard.front ().text;
                  };
                  expectEquals (spoken (Event::started, "Synth A"), juce::String ("Solo Synth A, other endpoints muted"));
                  expectEquals (spoken (Event::added, "Synth B"), juce::String ("Synth B added to solo"));
                  expectEquals (spoken (Event::removed, "Synth B"), juce::String ("Synth B removed from solo"));
                  expectEquals (spoken (Event::ended, "Synth A"), juce::String ("Solo ended"));
                  expectEquals (spoken (Event::endedByRemoval, "Synth A"),
                                juce::String ("Solo ended, Synth A removed"));
                  expect (heard.front ().priority == Announcer::Priority::medium);
              });

        test ("the same thing said twice in a tick is spoken once",
              [&] ()
              {
                  auto announcer = makeAnnouncer ();
                  announcer->say ("Synth connected", Announcer::Priority::low);
                  announcer->say ("Synth connected", Announcer::Priority::low);
                  announcer->tick (1.0);
                  expectEquals (heard.front ().text, juce::String ("Synth connected"));
              });

        test ("a device status that rises is spoken with the endpoint's name: an error at medium, a warning at low",
              [&] ()
              {
                  auto announcer = makeAnnouncer ();
                  announcer->deviceStatus (0, "USB Keyboard", { { "pe", StatusLevel::warning, "Property Exchange, no reply" } });
                  announcer->tick (1.0);
                  announcer->deviceStatus (0, "USB Keyboard", { { "pe", StatusLevel::error, "X-Program, Status 404" } });
                  announcer->tick (2.0);
                  announcer->deviceStatus (0, "USB Keyboard", {});
                  announcer->tick (3.0);
                  expectEquals (static_cast<int> (heard.size ()), 2);
                  expectEquals (heard[0].text, juce::String ("USB Keyboard: Property Exchange, no reply"));
                  expect (heard[0].priority == Announcer::Priority::low);
                  expectEquals (heard[1].text, juce::String ("USB Keyboard: X-Program, Status 404"));
                  expect (heard[1].priority == Announcer::Priority::medium);
              });

        test ("each endpoint's statuses are followed apart",
              [&] ()
              {
                  auto announcer = makeAnnouncer ();
                  const std::vector<StatusItem> noReply { { "pe", StatusLevel::warning, "No reply" } };
                  announcer->deviceStatus (0, "A", noReply);
                  announcer->deviceStatus (1, "B", noReply);
                  announcer->tick (1.0);
                  expectEquals (heard.front ().text, juce::String ("A: No reply. B: No reply"));
              });

        test ("a MIDI 1.0 pair's status is said once, under the device's title, not for each port",
              [&] ()
              {
                  auto announcer = makeAnnouncer ();
                  cello::Object root { "Root", nullptr };
                  MidiProperties midi { root };
                  MidiEndpointProperties in { juce::ump::EndpointId::make (juce::ump::IOKind::src, "i") };
                  MidiEndpointProperties out { juce::ump::EndpointId::make (juce::ump::IOKind::dst, "o") };
                  in.endpointIndex  = 1;
                  out.endpointIndex = 2;
                  for (auto* port : { &in, &out })
                  {
                      port->name       = "Orba";
                      port->deviceKind = static_cast<int> (DeviceKind::midi1Paired);
                      midi.endpoints.append (port);
                  }
                  in.partnerEndpoint  = 2;
                  out.partnerEndpoint = 1;
                  // both ports' DeviceInfos say the same; only the input's is the device's
                  in.deviceInfo.markQueried (100.0);
                  out.deviceInfo.markQueried (100.0);

                  AnnouncedEndpoint inWatch { *announcer, midi, in };
                  AnnouncedEndpoint outWatch { *announcer, midi, out };
                  inWatch.checkStatuses (110.0);
                  outWatch.checkStatuses (110.0);
                  announcer->tick (110.0);
                  expectEquals (static_cast<int> (heard.size ()), 1);
                  expectEquals (heard.front ().text, juce::String ("Orba (MIDI 1.0): Endpoint discovery, no reply"));
              });

        test ("with the summary off, as it starts, new rows are never spoken",
              [&] ()
              {
                  auto announcer = makeAnnouncer ();
                  for (double t = 0.0; t < 30.0; t += 0.5)
                  {
                      announcer->countRows (0, "Synth", 10);
                      announcer->tick (t);
                  }
                  expect (heard.empty ());
              });

        test ("with the summary on, new rows are summed up 5 s after the first, and no sooner than 5 s after the last summary",
              [&] ()
              {
                  auto announcer = makeAnnouncer ();
                  announcer->setSummaryOn (true);
                  announcer->tick (0.0);
                  announcer->countRows (0, "Synth", 10);
                  announcer->tick (1.0);
                  announcer->countRows (1, "Pad", 3);
                  announcer->countRows (0, "Synth", 5);
                  announcer->tick (5.9);
                  expect (heard.empty (), "not yet 5 s since the first rows");
                  announcer->tick (6.0);
                  expectEquals (static_cast<int> (heard.size ()), 1);
                  expectEquals (heard[0].text, juce::String ("15 new events, Synth; 3, Pad"));
                  expect (heard[0].priority == Announcer::Priority::low);

                  announcer->countRows (1, "Pad", 1);
                  announcer->tick (6.1);
                  announcer->tick (11.0);
                  expectEquals (static_cast<int> (heard.size ()), 1, "5 s from the rows, not from the last summary");
                  announcer->tick (11.1);
                  expectEquals (static_cast<int> (heard.size ()), 2);
                  expectEquals (heard[1].text, juce::String ("1 new event, Pad"));
              });

        test ("with the summary on and no new rows, nothing is said",
              [&] ()
              {
                  auto announcer = makeAnnouncer ();
                  announcer->setSummaryOn (true);
                  announcer->countRows (0, "Synth", 0);
                  for (double t = 0.0; t < 30.0; t += 0.5)
                      announcer->tick (t);
                  expect (heard.empty ());
              });

        test ("turning the summary off forgets the rows counted so far",
              [&] ()
              {
                  auto announcer = makeAnnouncer ();
                  announcer->setSummaryOn (true);
                  announcer->countRows (0, "Synth", 10);
                  announcer->tick (0.0);
                  announcer->setSummaryOn (false);
                  announcer->setSummaryOn (true);
                  announcer->countRows (0, "Synth", 2);
                  announcer->tick (1.0);
                  announcer->tick (6.0);
                  expectEquals (static_cast<int> (heard.size ()), 1);
                  expectEquals (heard[0].text, juce::String ("2 new events, Synth"));
              });
    }
};

static Test_Announcer testAnnouncer;
