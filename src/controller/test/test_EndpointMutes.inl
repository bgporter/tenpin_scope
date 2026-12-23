// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_EndpointMutes : public TestSuite
{
public:
    Test_EndpointMutes ()
    : TestSuite ("EndpointMutes", "controller")
    {
    }

    /// Three endpoints, and a filter that says which are shown.
    struct Rig
    {
        Rig ()
        {
            for (int i = 0; i < 3; ++i)
            {
                endpoints[i].endpointIndex = i;
                endpoints[i].name          = "E" + juce::String (i);
                mutes.add (endpoints[i]);
            }
        }
        /// The endpoints whose records pass the filter.
        juce::String shown ()
        {
            scope::CaptureLog log;
            juce::String all;
            for (int i = 0; i < 3; ++i)
            {
                scope::Packet packet;
                packet.endpointIndex = i;
                if (filter.accepts (log, log.append (packet)))
                    all << i;
            }
            return all;
        }
        juce::String said ()
        {
            announcer.tick (0.0);
            return std::exchange (spoken, {}).joinIntoString (". ");
        }

        juce::StringArray spoken;
        EventFilter filter;
        Announcer announcer { [this] (const juce::String& text, auto) { spoken.add (text); } };
        int changes { 0 };
        EndpointMutes mutes { filter, announcer, [this] { ++changes; } };
        MidiEndpointProperties endpoints[3] { juce::ump::EndpointId {}, juce::ump::EndpointId {}, juce::ump::EndpointId {} };
    };

    void runTest () override
    {
        test ("a muted endpoint is left out until it is unmuted",
              [&] ()
              {
                  Rig rig;
                  expectEquals (rig.shown (), juce::String ("012"));
                  const int before      = rig.changes;
                  rig.endpoints[1].mute = true;
                  expect (rig.changes > before);
                  expectEquals (rig.shown (), juce::String ("02"));
                  rig.endpoints[1].mute = false;
                  expectEquals (rig.shown (), juce::String ("012"));
              });

        test ("a solo mutes the others; soloing a muted endpoint unmutes it, and muting a soloed one ends its solo",
              [&] ()
              {
                  Rig rig;
                  rig.endpoints[1].mute          = true;
                  rig.endpoints[1].soloRequested = true;
                  expect (!rig.endpoints[1].soloRequested.get ());
                  expect (rig.endpoints[1].solo.get ());
                  expect (!rig.endpoints[1].mute.get ());
                  expect (rig.endpoints[0].mutedBySolo.get ());
                  expectEquals (rig.shown (), juce::String ("1"));
                  expect (rig.said ().contains ("Solo E1"));

                  rig.endpoints[2].soloOnlyRequested = true;
                  expectEquals (rig.shown (), juce::String ("2"));
                  rig.endpoints[2].mute = true;
                  expect (!rig.endpoints[2].solo.get ());
                  expectEquals (rig.shown (), juce::String ("01"));
              });

        test ("an endpoint listed during a solo is muted by it",
              [&] ()
              {
                  Rig rig;
                  rig.endpoints[0].soloRequested = true;
                  MidiEndpointProperties late { juce::ump::EndpointId {} };
                  late.endpointIndex = 3;
                  rig.mutes.add (late);
                  expect (late.mutedBySolo.get ());
                  rig.mutes.showAll ();
                  expect (!late.mutedBySolo.get ());
                  expectEquals (rig.shown (), juce::String ("012"));
              });

        test ("starting over shows everything, says nothing, and follows only what is listed after",
              [&] ()
              {
                  Rig rig;
                  rig.endpoints[0].soloRequested = true;
                  rig.said ();
                  rig.mutes.startOver ();
                  expectEquals (rig.said (), juce::String ());
                  expectEquals (rig.shown (), juce::String ("012"));
                  expect (!rig.endpoints[0].solo.get ());

                  // another list's endpoint, with an index one of the first had
                  MidiEndpointProperties other { juce::ump::EndpointId {} };
                  other.endpointIndex = 1;
                  other.mute          = true;
                  rig.mutes.add (other);
                  expect (!other.mute.get ());
                  other.soloRequested = true;
                  expect (!rig.endpoints[0].mutedBySolo.get ());
                  expect (!rig.endpoints[1].solo.get ());
              });
    }
};

static Test_EndpointMutes testEndpointMutes;
