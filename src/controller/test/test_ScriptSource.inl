// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ump/systemCommon.h"

class Test_ScriptSource : public TestSuite
{
public:
    Test_ScriptSource ()
    : TestSuite ("ScriptSource", "controller")
    {
    }

    void runTest () override
    {
        // three events: 100 ms after play, then 50 ms later, then 200 ms later
        const std::vector<ScriptEvent> script { { 100, scope::TimingClock (1) },
                                                { 50, scope::Start (1) },
                                                { 200, scope::Stop (1) } };

        test ("nothing plays until play ()",
              [&] ()
              {
                  double now = 10.0;
                  ScriptSource source { script, [&] { return now; } };
                  now = 20.0;
                  expect (poll (source).empty ());
                  expect (!source.isPlaying ());
              });

        test ("each event arrives its delay after the one before, at the time it is polled",
              [&] ()
              {
                  double now = 10.0;
                  ScriptSource source { script, [&] { return now; } };
                  source.play ();
                  expect (source.isPlaying ());

                  now = 10.099;
                  expect (poll (source).empty ());
                  now = 10.1;
                  auto got = poll (source);
                  expectEquals ((int) got.size (), 1);
                  expect (got[0].first.words () == script[0].packet.words ());
                  expectEquals (got[0].second, 10.1);

                  now = 10.149;
                  expect (poll (source).empty ());
                  now = 10.2;
                  got = poll (source);
                  expectEquals ((int) got.size (), 1);
                  expect (got[0].first.words () == script[1].packet.words ());
                  expectEquals (got[0].second, 10.2);

                  // the next delay counts from when the event was due (10.15), not when it was polled
                  now = 10.35;
                  got = poll (source);
                  expectEquals ((int) got.size (), 1);
                  expect (got[0].first.words () == script[2].packet.words ());
                  expect (!source.isPlaying ());
              });

        test ("a late poll delivers every event that has come due, in order",
              [&] ()
              {
                  double now = 0.0;
                  ScriptSource source { script, [&] { return now; } };
                  source.play ();
                  now      = 5.0;
                  auto got = poll (source);
                  expectEquals ((int) got.size (), 3);
                  for (size_t i = 0; i < got.size (); ++i)
                      expect (got[i].first.words () == script[i].packet.words ());
                  expect (!source.isPlaying ());
                  now = 10.0;
                  expect (poll (source).empty ());
              });

        test ("play () starts again from the first event",
              [&] ()
              {
                  double now = 0.0;
                  ScriptSource source { script, [&] { return now; } };
                  source.play ();
                  now = 0.1;
                  expectEquals ((int) poll (source).size (), 1);

                  source.play ();
                  now = 0.15;
                  expect (poll (source).empty ());
                  now = 0.2;
                  const auto got = poll (source);
                  expectEquals ((int) got.size (), 1);
                  expect (got[0].first.words () == script[0].packet.words ());
              });

        test ("sends are dropped, and clear () does not stop playback",
              [&] ()
              {
                  double now = 0.0;
                  ScriptSource source { script, [&] { return now; } };
                  const std::vector<scope::Packet> out { scope::Start (1) };
                  expect (source.send (out));
                  source.play ();
                  source.clear ();
                  now = 1.0;
                  expectEquals ((int) poll (source).size (), 3);
              });

        test ("an empty script never plays",
              [&] ()
              {
                  ScriptSource source { {}, [] { return 1.0; } };
                  source.play ();
                  expect (!source.isPlaying ());
                  expect (poll (source).empty ());
              });
    }

private:
    static std::vector<std::pair<scope::Packet, double>> poll (ScriptSource& source)
    {
        std::vector<std::pair<scope::Packet, double>> got;
        source.poll ([&] (const scope::Packet& p, double t) { got.emplace_back (p, t); });
        return got;
    }
};

static Test_ScriptSource testScriptSource;
