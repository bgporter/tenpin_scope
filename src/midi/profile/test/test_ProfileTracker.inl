// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ci/profile.h"
#include "midi/ci/test/ciTestHelpers.h"
#include "midi/ump/channelVoice2.h"
#include "profileTestHelpers.h"

class Test_ProfileTracker : public TestSuite
{
public:
    Test_ProfileTracker ()
    : TestSuite ("ProfileTracker", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        // a made-up profile of each kind, that interprets
        const ProfileId single { 0x7D, 0x00, 0x01, 0x01, 0x01 };
        const ProfileId multi { 0x7D, 0x00, 0x02, 0x01, 0x01 };
        const ProfileId groupWide { 0x7D, 0x00, 0x03, 0x01, 0x01 };
        const ProfileId blockWide { 0x7D, 0x00, 0x04, 0x01, 0x01 };
        const ProfileId unknown { 0x7D, 0x00, 0x05, 0x01, 0x01 };

        ProfileRegistry registry;
        const auto echo = [] { return std::make_unique<profile_test::EchoInterpreter> (); };
        registry.add (single, { "Single", ProfileKind::singleChannel, echo });
        registry.add (multi, { "Multi", ProfileKind::multiChannel, echo });
        registry.add (groupWide, { "Group", ProfileKind::group, echo });
        registry.add (blockWide, { "Block", ProfileKind::functionBlock, echo });

        const auto ciMessage = [] (const std::vector<uint8_t>& bytes, int group, int endpoint) -> scope::Message
        {
            scope::Message m { MessageType::ci, group, bytes };
            m.endpointIndex = endpoint;
            return m;
        };
        const auto note = [] (int group, int channel, int endpoint = 0)
        {
            Packet p = Midi2NoteOn (static_cast<MidiGroup> (group + 1), static_cast<MidiChannel> (channel + 1), 60, 0x8000);
            p.endpointIndex = endpoint;
            return p;
        };
        // what a device says
        const auto enabled = [&] (ProfileTracker& t, const ProfileId& id, int address, int channels, int group = 0,
                                  int endpoint = 0)
        {
            const auto bytes = CiProfileEnabled::make (2, 0x100, id, channels, address);
            t.hear (ciMessage (bytes, group, endpoint));
        };
        const auto disabled = [&] (ProfileTracker& t, const ProfileId& id, int address, int group = 0, int endpoint = 0)
        {
            const auto bytes = CiProfileDisabled::make (2, 0x100, id, 1, address);
            t.hear (ciMessage (bytes, group, endpoint));
        };
        const auto covered = [] (ProfileTracker& t, int group, int channel, int endpoint = 0)
        { return t.covering (endpoint, group, channel).size (); };

        test ("nothing covers a record before a profile is enabled",
              [&] ()
              {
                  ProfileTracker t { registry };
                  expectEquals ((int) covered (t, 0, 0), 0);
                  expect (!t.interpret (note (0, 0)).has_value ());
              });

        test ("a Profile Enabled report covers its channel at once, and a Disabled report ends it",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, single, 2, 1);
                  expectEquals ((int) covered (t, 0, 2), 1);
                  expectEquals ((int) covered (t, 0, 3), 0);
                  const auto i = t.interpret (note (0, 2));
                  expect (i.has_value ());
                  expect (i->profile == single);
                  expect (!t.interpret (note (0, 3)).has_value ());

                  disabled (t, single, 2);
                  expectEquals ((int) covered (t, 0, 2), 0);
                  expect (!t.interpret (note (0, 2)).has_value ());
              });

        test ("a multi-channel profile covers as many channels as its report gave, one if it did not say",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, multi, 4, 3);
                  expectEquals ((int) covered (t, 0, 3), 0);
                  for (int c = 4; c <= 6; ++c)
                      expectEquals ((int) covered (t, 0, c), 1);
                  expectEquals ((int) covered (t, 0, 7), 0);

                  const auto format1 = CiProfileEnabled::make (1, 0x100, multi, 0, 9);
                  t.hear (ciMessage (format1, 0, 0));
                  expectEquals ((int) covered (t, 0, 9), 1);
                  expectEquals ((int) covered (t, 0, 10), 0);
              });

        test ("a group profile covers its group, and a function block profile only the group it was heard on "
              "when function blocks are not known",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, groupWide, CiDeviceId::group, 16, 1);
                  enabled (t, blockWide, CiDeviceId::functionBlock, 16, 3);
                  expectEquals ((int) covered (t, 1, 15), 1);
                  expectEquals ((int) covered (t, 0, 15), 0);
                  expectEquals ((int) covered (t, 3, 0), 1);
                  expectEquals ((int) covered (t, 2, 0), 0);
              });

        test ("a function block profile covers every group of its function block",
              [&] ()
              {
                  ProfileTracker t { registry };
                  t.setFunctionBlockGroups ([] (int, int) { return std::pair { 1, 3 }; });
                  enabled (t, blockWide, CiDeviceId::functionBlock, 48, 2);
                  expectEquals ((int) covered (t, 0, 5), 0);
                  for (int g = 1; g <= 3; ++g)
                      expectEquals ((int) covered (t, g, 5), 1);
                  expectEquals ((int) covered (t, 4, 5), 0);
              });

        test ("a function block learned after its profile was enabled still covers it, and a Disabled report still ends it",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, blockWide, CiDeviceId::functionBlock, 48, 2);
                  expectEquals ((int) covered (t, 1, 0), 0);
                  t.setFunctionBlockGroups ([] (int, int) { return std::pair { 1, 3 }; });
                  expectEquals ((int) covered (t, 1, 0), 1);
                  disabled (t, blockWide, CiDeviceId::functionBlock, 2);
                  expectEquals ((int) covered (t, 1, 0), 0);
              });

        test ("a Profile Inquiry Reply says what is on at its address, and what it leaves out is off",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, single, 1, 1);
                  enabled (t, single, 2, 1);
                  const std::vector<ProfileId> on { single }, off { groupWide };
                  const auto reply = CiProfileInquiryReply::make (2, 0x100, 0x200, on, off, 1);
                  t.hear (ciMessage (reply, 0, 0));
                  expectEquals ((int) covered (t, 0, 1), 1);
                  expectEquals ((int) covered (t, 0, 2), 1); // another address: not its business
                  const auto empty = CiProfileInquiryReply::make (2, 0x100, 0x200, {}, {}, 1);
                  t.hear (ciMessage (empty, 0, 0));
                  expectEquals ((int) covered (t, 0, 1), 0);
                  expectEquals ((int) covered (t, 0, 2), 1);
              });

        test ("a reply that lists a multi-channel profile already on keeps the channels its report gave",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, multi, 0, 4);
                  const std::vector<ProfileId> on { multi };
                  t.hear (ciMessage (CiProfileInquiryReply::make (2, 0x100, 0x200, on, {}, 0), 0, 0));
                  expectEquals ((int) covered (t, 0, 3), 1);
              });

        test ("a profile removed from the device is no longer enabled",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, single, 0, 1);
                  t.hear (ciMessage (CiProfileRemoved::make (2, 0x100, single), 0, 0)); // at the function block
                  expectEquals ((int) covered (t, 0, 0), 1);
                  const auto removed = CiWriter { CiType::profileRemoved, 2, 0x100, ciBroadcastMuid, 0 }.profile (single).take ();
                  t.hear (ciMessage (removed, 0, 0));
                  expectEquals ((int) covered (t, 0, 0), 0);
              });

        test ("a request to switch a profile on, or one offered, changes nothing until the device reports",
              [&] ()
              {
                  ProfileTracker t { registry };
                  t.hear (ciMessage (CiProfileSetOn::make (2, 0x200, 0x100, single, 1, 0), 0, 0));
                  t.hear (ciMessage (CiProfileAdded::make (2, 0x100, single), 0, 0));
                  expectEquals ((int) covered (t, 0, 0), 0);
              });

        test ("forgetting an endpoint drops everything its device had enabled, and no other endpoint's",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, single, 0, 1);
                  enabled (t, groupWide, CiDeviceId::group, 16, 5);
                  enabled (t, single, 0, 1, 0, 1);
                  t.forget (0);
                  expectEquals ((int) covered (t, 0, 0), 0);
                  expectEquals ((int) covered (t, 5, 0), 0);
                  expect (!t.interpret (note (0, 0)).has_value ());
                  expectEquals ((int) covered (t, 0, 0, 1), 1);
                  enabled (t, single, 0, 1);
                  expectEquals ((int) covered (t, 0, 0), 1, "a new report counts again");
              });

        test ("forgetting a function block drops what was reported on its groups, and nothing else",
              [&] ()
              {
                  ProfileTracker t { registry };
                  for (int group : { 0, 1, 2, 3 })
                      enabled (t, single, 0, 1, group);
                  enabled (t, single, 0, 1, 1, 1);
                  t.forget (0, 1, 2);
                  expectEquals ((int) covered (t, 0, 0), 1);
                  expectEquals ((int) covered (t, 1, 0), 0);
                  expectEquals ((int) covered (t, 2, 0), 0);
                  expectEquals ((int) covered (t, 3, 0), 1);
                  expectEquals ((int) covered (t, 1, 0, 1), 1, "another endpoint's");
              });

        test ("a forgotten profile's interpreter starts afresh when it is reported again",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, single, 0, 1);
                  t.interpret (note (0, 0));
                  t.forget (0, 0, 1);
                  enabled (t, single, 0, 1);
                  expectEquals ((int) t.interpret (note (0, 0))->subclass, 1);
              });

        test ("a profile the registry does not know is not tracked",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, unknown, 0, 1);
                  expectEquals ((int) covered (t, 0, 0), 0);
              });

        test ("each endpoint has its own profiles",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, single, 0, 1, 0, 1);
                  expectEquals ((int) covered (t, 0, 0, 0), 0);
                  expectEquals ((int) covered (t, 0, 0, 1), 1);
                  expect (!t.interpret (note (0, 0, 0)).has_value ());
                  expect (t.interpret (note (0, 0, 1)).has_value ());
              });

        test ("only channel voice packets are interpreted",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, groupWide, CiDeviceId::group, 16);
                  const Packet noop;
                  expect (!t.interpret (noop).has_value ());
              });

        test ("every covering profile sees a packet, so each builds its state; the first with a result gives it",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, single, 0, 1);
                  enabled (t, groupWide, CiDeviceId::group, 16);
                  expectEquals ((int) covered (t, 0, 0), 2);
                  const auto first = t.interpret (note (0, 0));
                  expect (first.has_value () && first->profile == single);
                  expectEquals ((int) first->subclass, 1);
                  // the group profile has seen it too: its own count is already at 1
                  disabled (t, single, 0);
                  const auto second = t.interpret (note (0, 0));
                  expect (second.has_value () && second->profile == groupWide);
                  expectEquals ((int) second->subclass, 2);
              });

        test ("forgetting empties everything",
              [&] ()
              {
                  ProfileTracker t { registry };
                  enabled (t, single, 0, 1);
                  t.forget ();
                  expectEquals ((int) covered (t, 0, 0), 0);
              });
    }
};

static Test_ProfileTracker testProfileTracker;
