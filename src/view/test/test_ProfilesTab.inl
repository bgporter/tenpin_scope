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

class Test_ProfilesTab : public TestSuite
{
public:
    Test_ProfilesTab ()
    : TestSuite ("ProfilesTab", "view")
    {
    }

    /// A device whose block 0 supports Profile Configuration.
    struct Fixture
    {
        MidiEndpointProperties props { juce::ump::EndpointId {} };
        DeviceInfo& info { props.deviceInfo };
        FunctionBlockInfo block { info.functionBlock (0) };

        Fixture ()
        {
            block.hasInfo       = true;
            block.numGroups     = 1;
            block.midiCiVersion = 1;
            block.hasCiReply    = true;
            block.ciCategories  = scope::CiCategory::profileConfiguration;
        }

        ProfileInfo profile (uint8_t last, bool enabled = false)
        {
            auto p    = block.profile ({ 0x7E, 0, 1, 2, last }, 0);
            p.enabled = enabled;
            return p;
        }
    };

    void runTest () override
    {
        constexpr double now  = 10.0;
        constexpr double late = 100.0;
        const auto first = ProfileInfo::toString ({ 0x7E, 0, 1, 2, 3 });

        test ("a section is titled by its block, or as a MIDI 1.0 device",
              [&] ()
              {
                  Fixture d;
                  d.block.name = "Pads";
                  auto midi1      = d.info.functionBlock (1);
                  midi1.hasInfo   = true;
                  midi1.ciAssumed = true;
                  const auto snap = profilesSnapshot (d.info, SendReason::canSend, now);
                  expectEquals ((int) snap.sections.size (), 2);
                  expectEquals (snap.sections[0].title, juce::String ("Function block 0: Pads"));
                  expectEquals (snap.sections[1].title, juce::String ("MIDI 1.0 device"));
              });

        test ("no function blocks yet says so",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  const auto snap = profilesSnapshot (props.deviceInfo, SendReason::canSend, now);
                  expect (snap.sections.empty ());
                  expectEquals (snap.emptyMessage, juce::String ("No function blocks reported yet."));
              });

        test ("a block with no profiles shows its status, with its level; profiles clear it; an answer of none says so",
              [&] ()
              {
                  Fixture d;
                  d.block.hasCiReply = false;
                  d.block.discoveryRequest ().ask (1.0);
                  d.block.discoveryRequest ().sent (1.0);
                  auto status = profilesSnapshot (d.info, SendReason::canSend, late).sections[0].status;
                  expectEquals (status.text, juce::String ("No reply to MIDI-CI Discovery"));
                  expect (status.level == StatusLevel::warning);

                  d.profile (3);
                  status = profilesSnapshot (d.info, SendReason::canSend, late).sections[0].status;
                  expect (status.text.isEmpty ());
                  expect (status.level == StatusLevel::none);

                  Fixture none;
                  none.block.hasProfileReply = true;
                  expectEquals (profilesSnapshot (none.info, SendReason::canSend, now).sections[0].status.text,
                                juce::String ("No profiles"));
              });

        test ("a profile's entry: its cells, and a usable switch labelled for what it would do",
              [&] ()
              {
                  Fixture d;
                  d.profile (3, true);
                  const auto profiles = profilesSnapshot (d.info, SendReason::canSend, now).sections[0].profiles;
                  expectEquals ((int) profiles.size (), 1);
                  const auto& p = profiles[0];
                  expect (!p.cells.empty ());
                  expectEquals (p.switchLabel, juce::String ("Turn off"));
                  expect (p.switchUsable);
                  expect (p.disabledReason.isEmpty ());
              });

        test ("a switch whose request is out is disabled, labelled with where it stands, with no can't-send reason",
              [&] ()
              {
                  Fixture d;
                  auto p = d.profile (3);
                  p.requestSwitch (true, now);
                  const auto entry = profilesSnapshot (d.info, SendReason::canSend, now).sections[0].profiles[0];
                  expectEquals (entry.switchLabel, juce::String ("Sending..."));
                  expect (!entry.switchUsable);
                  expect (entry.disabledReason.isEmpty ());
              });

        test ("while the device can't be sent to, every switch is disabled and says why",
              [&] ()
              {
                  Fixture d;
                  d.profile (3);
                  const std::pair<SendReason, juce::String> reasons[] {
                      { SendReason::paused, "Recording is paused, so nothing can be sent to the device." },
                      { SendReason::offline, "The device is offline, so nothing can be sent to it." },
                      { SendReason::cantBeAsked, "This device can't be asked, so nothing can be sent to it." }
                  };
                  for (const auto& [reason, words] : reasons)
                  {
                      const auto entry = profilesSnapshot (d.info, reason, now).sections[0].profiles[0];
                      expect (!entry.switchUsable);
                      expectEquals (entry.disabledReason, words);
                  }
              });

        test ("a rejected switch's note comes with its level",
              [&] ()
              {
                  Fixture d;
                  auto p = d.profile (3, true);
                  p.requestSwitch (false, 1.0);
                  p.switchRequest ().sent (1.0);
                  p.switchRequest ().failed ("Busy");
                  const auto entry = profilesSnapshot (d.info, SendReason::canSend, now).sections[0].profiles[0];
                  expectEquals (entry.note.text, juce::String ("Rejected: Busy"));
                  expect (entry.note.level == StatusLevel::error);
                  expectEquals (entry.switchLabel, juce::String ("Retry"));
                  expect (entry.switchUsable);
              });

        test ("a switch describes itself with its note, or with why nothing can be sent, which comes first",
              [&] ()
              {
                  Fixture d;
                  auto p = d.profile (3, true);
                  expect (profilesSnapshot (d.info, SendReason::canSend, now).sections[0].profiles[0].switchDescription
                              .isEmpty (),
                          "nothing to say beyond its label");
                  p.requestSwitch (false, 1.0);
                  p.switchRequest ().sent (1.0);
                  p.switchRequest ().failed ("Busy");
                  expectEquals (profilesSnapshot (d.info, SendReason::canSend, now).sections[0].profiles[0].switchDescription,
                                juce::String ("Rejected: Busy"));
                  expectEquals (profilesSnapshot (d.info, SendReason::paused, now).sections[0].profiles[0].switchDescription,
                                juce::String ("Recording is paused, so nothing can be sent to the device."));
              });

        test ("a snapshot writes nothing",
              [&] ()
              {
                  Fixture d;
                  d.profile (3, true).requestSwitch (false, 1.0);
                  d.profile (4);
                  const auto before = juce::ValueTree (d.info).createCopy ();
                  profilesSnapshot (d.info, SendReason::canSend, now);
                  profilesSnapshot (d.info, SendReason::paused, late);
                  expect (juce::ValueTree (d.info).isEquivalentTo (before));
              });

        test ("asking for a switch asks for the opposite of what the device reports, and nothing more",
              [&] ()
              {
                  Fixture d;
                  auto p = d.profile (3, true);
                  expect (requestProfileSwitch (d.info, 0, first, 0, SendReason::canSend, now));
                  expect (p.switchStatus (now) == SwitchStatus::pending);
                  expect (!p.switchRequest ().on (), "asked to turn it off");
                  expect (p.enabled.get (), "still on until the device reports it");
              });

        test ("asking does nothing while a request is out, the device can't be sent to, or the profile is unknown",
              [&] ()
              {
                  Fixture d;
                  auto p = d.profile (3);
                  expect (!requestProfileSwitch (d.info, 0, first, 0, SendReason::paused, now));
                  expect (!requestProfileSwitch (d.info, 0, first, 0, SendReason::offline, now));
                  expect (p.switchStatus (now) == SwitchStatus::idle);
                  expect (requestProfileSwitch (d.info, 0, first, 0, SendReason::canSend, now));
                  expect (!requestProfileSwitch (d.info, 0, first, 0, SendReason::canSend, now),
                          "already out");
                  expect (!requestProfileSwitch (d.info, 0, first, 5, SendReason::canSend, now));
                  expect (!requestProfileSwitch (d.info, 2, first, 0, SendReason::canSend, now));
                  expect (!p.enabled.get ());
              });
    }
};

static Test_ProfilesTab test_ProfilesTab;
