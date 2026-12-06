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

#include <set>

class Test_DeviceInfo : public TestSuite
{
public:
    Test_DeviceInfo ()
    : TestSuite ("DeviceInfo", "model")
    {
    }

    void runTest () override
    {
        test ("a fresh DeviceInfo has not been queried",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  expect (props.deviceInfo.status (10.0) == DeviceInfo::Status::notQueried);
              });

        test ("after a query it waits, then reports no reply once the timeout has passed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  props.deviceInfo.markQueried (10.0);
                  expect (props.deviceInfo.queried.get ());
                  expect (props.deviceInfo.status (10.5) == DeviceInfo::Status::waiting);
                  expect (props.deviceInfo.status (10.0 + kDeviceInfoNoReplySeconds + 0.1)
                          == DeviceInfo::Status::noReply);
              });

        test ("a reply ends the wait and the info is data",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  props.deviceInfo.markQueried (10.0);
                  props.deviceInfo.hasEndpointInfo = true;
                  props.deviceInfo.gotReply ();
                  expect (props.deviceInfo.status (99.0) == DeviceInfo::Status::data);
              });

        test ("a reconnect marks what we know stale and lets the next query go out; nothing known stays unqueried",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  props.deviceInfo.markReconnected ();
                  expect (props.deviceInfo.status (1.0) == DeviceInfo::Status::notQueried);

                  props.deviceInfo.markQueried (1.0);
                  props.deviceInfo.hasEndpointInfo = true;
                  props.deviceInfo.gotReply ();
                  props.deviceInfo.markReconnected ();
                  expect (!props.deviceInfo.queried.get ());
                  expect (props.deviceInfo.status (2.0) == DeviceInfo::Status::stale);

                  props.deviceInfo.markQueried (2.0);
                  props.deviceInfo.gotReply ();
                  expect (props.deviceInfo.status (3.0) == DeviceInfo::Status::data);
              });

        test ("function blocks are found by number and added once",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto& info = props.deviceInfo;
                  expect (!info.findFunctionBlock (2).has_value ());

                  auto fb = info.functionBlock (2);
                  fb.name = "Keys";
                  info.functionBlock (0);
                  info.functionBlock (2).active = true;

                  expectEquals ((int) info.functionBlocks ().size (), 2);
                  auto found = info.findFunctionBlock (2);
                  expect (found.has_value ());
                  expectEquals (found->name.get (), juce::String ("Keys"));
                  expect (found->active.get ());
              });

        test ("forgetWhatWeKnow drops the blocks and fields but not the query state",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto& info = props.deviceInfo;
                  info.markQueried (1.0);
                  info.hasEndpointInfo = true;
                  info.name            = "Old";
                  info.functionBlock (0);
                  info.functionBlock (1);
                  info.forgetWhatWeKnow ();
                  expect (!info.hasEndpointInfo.get ());
                  expectEquals (info.name.get (), juce::String ());
                  expectEquals ((int) info.functionBlocks ().size (), 0);
                  expect (info.queried.get ());
                  expect (info.awaiting.get ());
              });

        test ("a block's MIDI-CI status: none, not asked, waiting, no reply, replied",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  expect (block.ciStatus (1.0) == CiStatus::none);

                  block.midiCiVersion = 2;
                  expect (block.claimsCi ());
                  expect (block.ciStatus (1.0) == CiStatus::notAsked);

                  block.ciQueried   = true;
                  block.ciAwaiting  = true;
                  block.ciQueryTime = 10.0;
                  expect (block.ciStatus (10.5) == CiStatus::waiting);
                  expect (block.ciStatus (10.0 + kDeviceInfoNoReplySeconds + 0.1) == CiStatus::noReply);

                  block.hasCiReply = true;
                  expect (block.ciStatus (99.0) == CiStatus::replied);
              });

        test ("a block we made up for a MIDI 1.0 device is asked even though it claims nothing",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block       = props.deviceInfo.functionBlock (0);
                  block.ciAssumed  = true;
                  expect (block.claimsCi ());
                  expect (block.ciStatus (1.0) == CiStatus::notAsked);
              });

        test ("what a block supports comes from the categories in its reply",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.ciCategories = scope::CiCategory::profileConfiguration | scope::CiCategory::propertyExchange;
                  // categories mean nothing until it has replied
                  expect (!block.supportsProfiles ());
                  block.hasCiReply = true;
                  expect (block.supportsProfiles ());
                  expect (block.supportsPropertyExchange ());
                  block.ciCategories = scope::CiCategory::profileConfiguration;
                  expect (block.supportsProfiles ());
                  expect (!block.supportsPropertyExchange ());
              });

        test ("a reconnect makes each block's MIDI-CI Discovery be asked again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block         = props.deviceInfo.functionBlock (0);
                  block.midiCiVersion = 2;
                  block.ciQueried    = true;
                  block.hasCiReply   = true;
                  block.ciMuid       = 0x42;
                  expect (block.ciStatus (1.0) == CiStatus::replied);
                  props.deviceInfo.markReconnected ();
                  expect (block.ciStatus (1.0) == CiStatus::notAsked);
              });

        test ("a block's profiles are found by ID and address, added once and dropped by either",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  const scope::ProfileId piano { 0x7E, 0x00, 0x01, 0x02, 0x03 };
                  const scope::ProfileId drums { 0x7E, 0x04, 0x05, 0x06, 0x07 };

                  auto p = block.profile (piano, ProfileInfo::addressFunctionBlock);
                  p.enabled = true;
                  block.profile (piano, ProfileInfo::addressFunctionBlock); // the same one
                  block.profile (piano, 3);                                  // the same ID on a channel: another
                  block.profile (drums, 3);
                  expectEquals ((int) block.profiles ().size (), 3);
                  expect (block.profile (piano, ProfileInfo::addressFunctionBlock).enabled.get ());
                  expect (block.profiles ()[0].id () == piano);
                  expectEquals (block.profiles ()[0].profileId.get (), juce::String ("7E00010203"));

                  block.removeProfile (piano, 3);
                  expectEquals ((int) block.profiles ().size (), 2);
                  block.removeProfilesAt (3);
                  expectEquals ((int) block.profiles ().size (), 1);
                  // a block's profiles do not count as function blocks
                  expectEquals ((int) props.deviceInfo.functionBlocks ().size (), 1);
              });

        test ("a profile's switch: asked, sent, waiting, no reply, rejected, and a new ask while one is in progress",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto p = props.deviceInfo.functionBlock (0).profile ({ 0x7E, 0, 1, 2, 3 }, 1);
                  expect (p.switchStatus (1.0) == SwitchStatus::idle);

                  expect (p.requestSwitch (true, 1.0));
                  expect (p.switchStatus (1.0) == SwitchStatus::pending);
                  expectEquals (p.switchRequest.get (), 1);
                  expect (!p.requestSwitch (false, 1.0)); // not sent yet: no second ask
                  expectEquals (p.switchRequest.get (), 1);

                  // a request nothing sends does not hold the switch for good
                  expect (p.switchStatus (1.0 + kDeviceInfoNoReplySeconds + 1.0) == SwitchStatus::noReply);
                  expect (p.canRequestSwitch (1.0 + kDeviceInfoNoReplySeconds + 1.0));

                  // what the initiator does when it sends
                  p.switchRequest  = 0;
                  p.switchAwaiting = true;
                  p.switchTarget   = true;
                  p.switchTime     = 2.0;
                  expect (p.switchStatus (3.0) == SwitchStatus::waiting);
                  expect (!p.canRequestSwitch (3.0));
                  expect (p.switchStatus (2.0 + kDeviceInfoNoReplySeconds + 1.0) == SwitchStatus::noReply);
                  expect (p.canRequestSwitch (2.0 + kDeviceInfoNoReplySeconds + 1.0));

                  p.switchAwaiting  = false;
                  p.switchRejection = "Busy";
                  expect (p.switchStatus (3.0) == SwitchStatus::rejected);
                  expect (p.requestSwitch (false, 3.0));
                  expectEquals (p.switchRequest.get (), 2);
                  expect (p.switchRejection.get ().isEmpty ()); // a new try forgets the old rejection
              });

        test ("a profile ID survives being written as text",
              [&] ()
              {
                  const scope::ProfileId id { 0x7E, 0x7F, 0x00, 0x10, 0x05 };
                  expect (ProfileInfo::fromString (ProfileInfo::toString (id)) == id);
              });

        test ("Profile Configuration status: no CI, discovery pending, not supported, not asked, waiting, no reply, data",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  expect (block.profileStatus (1.0) == FeatureStatus::noCi);

                  block.midiCiVersion = 2;
                  expect (block.profileStatus (1.0) == FeatureStatus::discoveryWaiting);
                  block.ciQueried   = true;
                  block.ciAwaiting  = true;
                  block.ciQueryTime = 1.0;
                  expect (block.profileStatus (100.0) == FeatureStatus::discoveryNoReply);

                  block.hasCiReply   = true;
                  block.ciCategories = scope::CiCategory::propertyExchange;
                  expect (block.profileStatus (100.0) == FeatureStatus::notSupported);

                  block.ciCategories = scope::CiCategory::profileConfiguration;
                  expect (block.profileStatus (100.0) == FeatureStatus::notAsked);
                  block.profileQueried   = true;
                  block.profileAwaiting  = true;
                  block.profileQueryTime = 50.0;
                  expect (block.profileStatus (50.5) == FeatureStatus::waiting);
                  expect (block.profileStatus (50.0 + kDeviceInfoNoReplySeconds + 1) == FeatureStatus::noReply);

                  block.hasProfileReply = true;
                  expect (block.profileStatus (100.0) == FeatureStatus::data);
              });

        test ("a profile that arrived on its own is data even without a reply to our inquiry",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block          = props.deviceInfo.functionBlock (0);
                  block.midiCiVersion = 2;
                  block.hasCiReply    = true;
                  block.ciCategories  = scope::CiCategory::profileConfiguration;
                  block.profile ({ 0x7E, 0, 1, 2, 3 }, ProfileInfo::addressFunctionBlock);
                  expect (block.profileStatus (1.0) == FeatureStatus::data);
              });

        test ("a reconnect makes each block's profiles be asked again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block            = props.deviceInfo.functionBlock (0);
                  block.profileQueried  = true;
                  block.hasProfileReply = true;
                  block.profile ({ 0x7E, 1, 2, 3, 4 }, 3);
                  props.deviceInfo.markReconnected ();
                  expect (!block.profileQueried.get ());
                  expect (!block.hasProfileReply.get ());
                  // and the old profiles are not shown as current
                  expectEquals ((int) block.profiles ().size (), 0);
              });

        test ("a block is found by one of its groups",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto a       = props.deviceInfo.functionBlock (0);
                  a.hasInfo    = true;
                  a.firstGroup = 0;
                  a.numGroups  = 2;
                  auto b       = props.deviceInfo.functionBlock (1);
                  b.hasInfo    = true;
                  b.firstGroup = 2;
                  b.numGroups  = 1;
                  props.deviceInfo.functionBlock (2); // no info yet: has no groups to match

                  expectEquals (props.deviceInfo.functionBlockForGroup (1)->number.get (), 0);
                  expectEquals (props.deviceInfo.functionBlockForGroup (2)->number.get (), 1);
                  expect (!props.deviceInfo.functionBlockForGroup (3).has_value ());
              });

        test ("a block's resources are found by name and added once, and are not function blocks or profiles",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.resource ("DeviceInfo").canSet = "full";
                  block.resource ("ChannelList");
                  block.resource ("DeviceInfo"); // the same one
                  expectEquals ((int) block.resources ().size (), 2);
                  expectEquals (block.resources ()[0].canSet.get (), juce::String ("full"));
                  expect (block.resource ("ChannelList").canGet.get ());
                  expect (!block.findResource ("Nope").has_value ());
                  expectEquals ((int) block.profiles ().size (), 0);
                  expectEquals ((int) props.deviceInfo.functionBlocks ().size (), 1);

                  block.keepResources (juce::StringArray { "ChannelList" });
                  expectEquals ((int) block.resources ().size (), 1);
                  block.clearResources ();
                  expectEquals ((int) block.resources ().size (), 0);
              });

        test ("a resource is waiting, then has no reply, until a reply makes it data or an error",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("DeviceInfo");
                  expect (r.state (1.0) == ResourceStatus::notAsked);
                  r.awaiting  = true;
                  r.queryTime = 10.0;
                  expect (r.state (11.0) == ResourceStatus::waiting);
                  expect (r.state (10.0 + kDeviceInfoNoReplySeconds + 1.0) == ResourceStatus::noReply);
                  r.hasReply = true;
                  r.status   = 200;
                  expect (r.state (11.0) == ResourceStatus::data);
                  r.status = 404;
                  expect (r.state (11.0) == ResourceStatus::error);
              });

        test ("a PE request that times out lets go of its request ID and no longer counts as in flight",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.listAwaiting  = true;
                  block.listQueried   = true;
                  block.listQueryTime = 10.0;
                  block.listRequestId = block.takeRequestId ();
                  auto r      = block.resource ("A");
                  r.awaiting  = true;
                  r.queryTime = 10.0;
                  r.requestId = block.takeRequestId ();
                  expectEquals (block.requestsInFlight (11.0), 2);

                  const double late = 10.0 + kDeviceInfoNoReplySeconds + 1.0;
                  props.deviceInfo.recordTimeouts (late);
                  expect (!r.awaiting.get (), "a reply that comes now is not taken as the answer");
                  expect (!block.listAwaiting.get ());
                  expect (r.state (late) == ResourceStatus::noReply);
                  expect (block.propertiesStatus (late) != FeatureStatus::waiting);
                  expectEquals (block.requestsInFlight (late), 0);
                  expectEquals (props.deviceInfo.timedOut.get (), 1); // the resource; the list's block has no CI

                  // both IDs are free again: 128 more requests out at once get every ID there is
                  std::set<int> ids;
                  for (int i = 0; i < 128; ++i)
                  {
                      auto other      = block.resource ("R" + juce::String (i));
                      other.awaiting  = true;
                      other.queryTime = late;
                      other.requestId = block.takeRequestId ();
                      ids.insert (other.requestId.get ());
                  }
                  expectEquals ((int) ids.size (), 128);
              });

        test ("a resource asked for again after no reply is waiting, not still timed out",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r      = props.deviceInfo.functionBlock (0).resource ("A");
                  r.awaiting  = true;
                  r.queryTime = 10.0;
                  props.deviceInfo.recordTimeouts (20.0);
                  expect (r.state (20.0) == ResourceStatus::noReply);
                  r.ask (30.0, 5);
                  expect (r.state (30.5) == ResourceStatus::waiting);
                  expectEquals (r.requestId.get (), 5);
              });

        test ("a Set: asked, sent, waiting, OK, rejected, no reply, and no second Set while one is in progress",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expect (r.setStatus (1.0) == SetStatus::idle);

                  expect (r.requestSet (R"({"x":1})", false, "ASCII", 10.0));
                  expect (r.setStatus (10.5) == SetStatus::pending);
                  expectEquals (r.setBody.get (), juce::String (R"({"x":1})"));
                  expect (!r.requestSet ("{}", false, "ASCII", 10.5), "one Set at a time");

                  r.setSent (11.0, 7);
                  expect (r.setStatus (11.5) == SetStatus::waiting);
                  expectEquals (r.setRequestId.get (), 7);
                  expect (!r.requestSet ("{}", false, "ASCII", 11.5));

                  r.setAnswered (200, {});
                  expect (r.setStatus (12.0) == SetStatus::ok);
                  expect (r.requestSet ("{}", true, "Mcoded7", 12.0), "a new Set after the last was answered");
                  expect (r.setPartial.get ());
                  expectEquals (r.setEncoding.get (), juce::String ("Mcoded7"));

                  r.setSent (13.0, 8);
                  r.setAnswered (400, "Bad value");
                  expect (r.setStatus (13.5) == SetStatus::rejected);
                  expectEquals (r.setRejection.get (), juce::String ("Status 400: Bad value"));

                  expect (r.requestSet ("{}", false, "ASCII", 14.0));
                  r.setSent (14.0, 9);
                  props.deviceInfo.recordTimeouts (14.0 + kDeviceInfoNoReplySeconds + 1.0);
                  expect (r.setStatus (20.0) == SetStatus::noReply);
                  expect (!r.setAwaiting.get ());
                  expectEquals (props.deviceInfo.timedOut.get (), 1, "a watcher hears that the Set timed out");
              });

        test ("a Set that nothing sends does not hold the resource for good",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  r.requestSet ("{}", false, "ASCII", 10.0);
                  expect (r.setStatus (10.0 + kDeviceInfoNoReplySeconds + 1.0) == SetStatus::noReply);
                  // once it has timed out it is given up, not sent when the block can be asked again
                  props.deviceInfo.recordTimeouts (10.0 + kDeviceInfoNoReplySeconds + 1.0);
                  expect (!r.setPending.get ());
                  expect (r.setStatus (30.0) == SetStatus::noReply);
                  expect (r.requestSet ("{}", false, "ASCII", 20.0));
              });

        test ("a Set waiting for its reply holds its request ID and counts as in flight",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  auto r     = block.resource ("A");
                  r.requestSet ("{}", false, "ASCII", 10.0);
                  r.setSent (10.0, block.takeRequestId ());
                  expectEquals (block.requestsInFlight (10.5), 1);
                  for (int i = 0; i < 127; ++i)
                      expect (block.takeRequestId () != r.setRequestId.get ());
                  props.deviceInfo.recordTimeouts (10.0 + kDeviceInfoNoReplySeconds + 1.0);
                  expectEquals (block.requestsInFlight (20.0), 0);
              });

        test ("a reconnect starts the request IDs again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.takeRequestId ();
                  block.takeRequestId ();
                  props.deviceInfo.markReconnected ();
                  expectEquals (block.takeRequestId (), 0);
              });

        test ("Property Exchange status: no CI, discovery pending, not supported, not asked, waiting, no reply, data",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.hasInfo = true;
                  expect (block.propertiesStatus (1.0) == FeatureStatus::noCi);

                  block.midiCiVersion = 2;
                  expect (block.propertiesStatus (1.0) == FeatureStatus::discoveryWaiting);
                  block.ciQueried   = true;
                  block.ciQueryTime = 1.0;
                  expect (block.propertiesStatus (100.0) == FeatureStatus::discoveryNoReply);

                  // it answers, with Profiles only: Properties are not supported, which is not an error
                  block.hasCiReply   = true;
                  block.ciCategories = scope::CiCategory::profileConfiguration;
                  expect (block.propertiesStatus (100.0) == FeatureStatus::notSupported);

                  block.ciCategories = scope::CiCategory::propertyExchange;
                  expect (block.propertiesStatus (100.0) == FeatureStatus::notAsked);
                  block.peQueried   = true;
                  block.peQueryTime = 100.0;
                  expect (block.propertiesStatus (101.0) == FeatureStatus::waiting);
                  expect (block.propertiesStatus (200.0) == FeatureStatus::noReply);

                  block.hasPeReply = true;
                  expect (block.propertiesStatus (101.0) == FeatureStatus::notAsked);
                  block.listQueried   = true;
                  block.listQueryTime = 101.0;
                  expect (block.propertiesStatus (102.0) == FeatureStatus::waiting);
                  expect (block.propertiesStatus (200.0) == FeatureStatus::noReply);

                  block.hasResourceList = true;
                  expect (block.propertiesStatus (200.0) == FeatureStatus::data);
              });

        test ("a reconnect forgets a block's resources and asks again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.resource ("DeviceInfo");
                  block.peQueried       = true;
                  block.hasPeReply      = true;
                  block.listQueried     = true;
                  block.hasResourceList = true;
                  props.deviceInfo.markReconnected ();
                  expectEquals ((int) block.resources ().size (), 0);
                  expect (!block.peQueried.get () && !block.hasPeReply.get ());
                  expect (!block.listQueried.get () && !block.hasResourceList.get ());
              });

        test ("the DeviceInfo is shared by copies of the endpoint properties",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  props.deviceInfo.name = "Orba";
                  MidiEndpointProperties copy { props };
                  expectEquals (copy.deviceInfo.name.get (), juce::String ("Orba"));
              });

        test ("recording timeouts writes the count to the model once, so a watcher hears it",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto& info = props.deviceInfo;
                  info.markQueried (10.0);
                  int heard = 0;
                  TreeChangeWatcher watcher { [&] { ++heard; } };
                  watcher.watch (info);

                  info.recordTimeouts (10.0 + kDeviceInfoNoReplySeconds - 1.0);
                  expectEquals (heard, 0);
                  expectEquals (info.timedOut.get (), 0);

                  info.recordTimeouts (10.0 + kDeviceInfoNoReplySeconds + 1.0);
                  expectEquals (heard, 1);
                  expectEquals (info.timedOut.get (), 1);

                  // nothing new has timed out: nothing is written
                  info.recordTimeouts (10.0 + kDeviceInfoNoReplySeconds + 2.0);
                  expectEquals (heard, 1);
              });

        test ("a watcher hears property changes and children added anywhere below the tree",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  int heard = 0;
                  TreeChangeWatcher watcher { [&] { ++heard; } };
                  watcher.watch (props.deviceInfo);
                  auto block = props.deviceInfo.functionBlock (0);
                  expect (heard > 0);
                  heard = 0;
                  block.peQueried = true;
                  expect (heard > 0);
                  heard = 0;
                  block.resource ("DeviceInfo");
                  expect (heard > 0);
              });
    }
};

static Test_DeviceInfo test_DeviceInfo;
