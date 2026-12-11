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
                  expect (props.deviceInfo.status (10.0 + kNoReplySeconds + 0.1)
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

                  block.discoveryRequest ().sent (10.0);
                  expect (block.ciStatus (10.5) == CiStatus::waiting);
                  expect (block.ciStatus (10.0 + kNoReplySeconds + 0.1) == CiStatus::noReply);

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
                  block.discoveryRequest ().sent (1.0);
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

        test ("a profile's switch is asked once at a time, and asked again after not sent, no reply or a rejection",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto p = props.deviceInfo.functionBlock (0).profile ({ 0x7E, 0, 1, 2, 3 }, 1);
                  expect (p.switchStatus (1.0) == SwitchStatus::idle);

                  expect (p.requestSwitch (true, 1.0));
                  expect (p.switchStatus (1.0) == SwitchStatus::pending);
                  expect (!p.requestSwitch (false, 1.0)); // not sent yet: no second ask
                  expect (p.switchRequest ().on ());

                  // a request nothing sends does not hold the switch for good
                  expect (p.switchStatus (1.0 + kNoReplySeconds + 1.0) == SwitchStatus::notSent);
                  expect (p.canRequestSwitch (1.0 + kNoReplySeconds + 1.0));

                  p.switchRequest ().sent (2.0);
                  expect (p.switchStatus (3.0) == SwitchStatus::waiting);
                  expect (!p.canRequestSwitch (3.0));
                  expect (p.canRequestSwitch (2.0 + kNoReplySeconds + 1.0));

                  p.switchRequest ().failed ("Busy");
                  expect (p.switchStatus (3.0) == SwitchStatus::rejected);
                  expect (p.requestSwitch (false, 3.0));
                  expect (!p.switchRequest ().on ());
                  expect (p.switchRequest ().failure ().isEmpty ()); // a new try forgets the old rejection

                  p.switchRequest ().sent (4.0);
                  p.switchRequest ().answered ();
                  expect (p.switchStatus (5.0) == SwitchStatus::idle, "the device reported it: nothing to say");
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
                  block.discoveryRequest ().sent (1.0);
                  expect (block.profileStatus (100.0) == FeatureStatus::discoveryNoReply);

                  block.hasCiReply   = true;
                  block.ciCategories = scope::CiCategory::propertyExchange;
                  expect (block.profileStatus (100.0) == FeatureStatus::notSupported);

                  block.ciCategories = scope::CiCategory::profileConfiguration;
                  expect (block.profileStatus (100.0) == FeatureStatus::notAsked);
                  block.profileRequest ().sent (50.0);
                  expect (block.profileStatus (50.5) == FeatureStatus::waiting);
                  expect (block.profileStatus (50.0 + kNoReplySeconds + 1) == FeatureStatus::noReply);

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
                  block.profileRequest ().sent (1.0);
                  block.hasProfileReply = true;
                  block.profile ({ 0x7E, 1, 2, 3, 4 }, 3);
                  props.deviceInfo.markReconnected ();
                  expect (!block.profileRequest ().wentOut ());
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
                  r.ask (10.0, 1);
                  expect (r.state (11.0) == ResourceStatus::waiting);
                  expect (r.state (10.0 + kNoReplySeconds + 1.0) == ResourceStatus::noReply);
                  r.hasReply = true;
                  r.status   = 200;
                  expect (r.state (11.0) == ResourceStatus::data);
                  r.status = 404;
                  expect (r.state (11.0) == ResourceStatus::error);
              });

        test ("with resources and resIds in mixed states, the PE record's counts, request IDs and timeouts take in each",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x42;
                  auto requests  = block.peRequests ();
                  const double t = 10.0;
                  const double late = t + kNoReplySeconds + 1.0;

                  block.listRequest ().sent (t + 2.0, 15); // the ResourceList Get out now
                  auto getFresh = block.resource ("GetFresh"); // a Get out now
                  getFresh.ask (t + 2.0, 5);
                  auto getOld = block.resource ("GetOld"); // a Get that will have timed out
                  getOld.ask (t, 6);
                  auto setOut = block.resource ("SetOut"); // a Set out now
                  setOut.requestSet ("{}", false, "ASCII", t + 2.0);
                  setOut.setSent (t + 2.0, 7);
                  auto setWaiting = block.resource ("SetWaiting"); // a Set not sent yet
                  setWaiting.requestSet ("{}", false, "ASCII", t + 2.0);
                  auto idle = block.resource ("Idle"); // read, nothing going on
                  idle.ask (t, 8);
                  idle.getRequest ().answered ();
                  idle.hasReply = true;
                  idle.status   = 200;

                  auto parent = block.resource ("Parent");
                  parent.requireResId = true;
                  for (int i = 0; i < 20; ++i)
                      parent.addLinkedResId ("r" + juce::String (i), {}); // found, never read
                  auto resGet = *parent.findResId ("r1"); // a resId's Get out now
                  resGet.want ();
                  resGet.ask (t + 2.0, 9);
                  auto resOld = *parent.findResId ("r2"); // a resId's Get that will have timed out
                  resOld.want ();
                  resOld.ask (t, 10);
                  auto resSet = *parent.findResId ("r3"); // a resId's Set out now
                  resSet.requestSet ("{}", false, "ASCII", t + 2.0);
                  resSet.setSent (t + 2.0, 11);
                  auto resNoReply = *parent.findResId ("r4"); // a Get given up before
                  resNoReply.ask (t - 10.0, 13);
                  resNoReply.getRequest ().releaseIfTimedOut (t);
                  auto resSetNoReply = *parent.findResId ("r5"); // a Set given up before
                  resSetNoReply.requestSet ("{}", false, "ASCII", t - 10.0);
                  resSetNoReply.setSent (t - 10.0, 14);
                  resSetNoReply.setRequest ().releaseIfTimedOut (t);
                  auto subOut = props.deviceInfo.subscription (0x42, "Idle"); // a subscription's start out now
                  subOut.sent (t + 2.0, 12);

                  expectEquals (requests.inFlight (t + 2.5), 8);
                  std::set<int> taken;
                  for (int i = 0; i < 128 - 8; ++i)
                      taken.insert (requests.takeRequestId ());
                  for (int held : { 5, 6, 7, 9, 10, 11, 12, 15 })
                      expect (!taken.contains (held), "held: " + juce::String (held));
                  expectEquals ((int) taken.size (), 128 - 8, "every other ID, once each");

                  // half a second past the timeout of those asked at t: the ones sent at t + 2 are still in time
                  const double mid = t + kNoReplySeconds + 0.5;
                  expectEquals (requests.inFlight (mid), 6);
                  props.deviceInfo.recordTimeouts (mid);
                  expect (!getOld.getRequest ().isOut () && getOld.state (mid) == ResourceStatus::noReply);
                  expect (!resOld.getRequest ().isOut () && resOld.state (mid) == ResourceStatus::noReply);
                  expect (getFresh.getRequest ().isOut () && resGet.getRequest ().isOut () && setOut.setRequest ().isOut ());
                  expectEquals (props.deviceInfo.timedOut.get (), 4, "two Gets just now, a Get and a Set before");
                  expectEquals (props.deviceInfo.countTimedOut (mid), 4);

                  props.deviceInfo.recordTimeouts (late + 2.0);
                  expectEquals (requests.inFlight (late + 2.0), 0);
                  expect (!setWaiting.setRequest ().isPending (), "never sent: given up");
                  expect (setWaiting.setStatus (late + 2.0) == SetStatus::notSent);
                  expectEquals (props.deviceInfo.timedOut.get (), 11, "the list's, the nine resources' and the subscription's");
                  expect (idle.state (late + 2.0) == ResourceStatus::data);
              });

        test ("a request of a new Property Exchange kind is in the record with nothing else to change",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block    = props.deviceInfo.functionBlock (0);
                  auto requests = block.peRequests ();
                  auto future   = Request::of (block.resource ("A"), "future", true);
                  const int id  = requests.takeRequestId ();
                  future.sent (10.0, id);
                  expectEquals (requests.inFlight (10.5), 1);
                  expect (requests.takeRequestId () != id);
                  expect (requests.find (id).has_value ());
                  props.deviceInfo.recordTimeouts (10.0 + kNoReplySeconds + 1.0);
                  expect (!future.isOut ());
                  expectEquals (props.deviceInfo.countTimedOut (20.0), 1);
              });

        test ("discovery inquiries and profile switches take no request ID and are not in the PE record",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.discoveryRequest ().sent (10.0);
                  block.profileRequest ().sent (10.0);
                  block.capabilitiesRequest ().sent (10.0);
                  block.profile ({ 0x7E, 0, 1, 2, 3 }, 1).switchRequest ().sent (10.0);
                  auto requests = block.peRequests ();
                  expectEquals (requests.inFlight (10.5), 0);
                  expectEquals (requests.takeRequestId (), 0);
                  expectEquals (props.deviceInfo.countTimedOut (20.0), 4, "they still time out");
              });

        test ("a late reply whose request ID a newer request holds answers the newer one; a replaced one matches nothing",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block      = props.deviceInfo.functionBlock (0);
                  auto requests   = block.peRequests ();
                  const double late = 10.0 + kNoReplySeconds + 1.0;
                  auto a = block.resource ("A");
                  a.ask (10.0, 5);
                  props.deviceInfo.recordTimeouts (late);

                  // nothing newer holds 5: a reply with it is A's late answer
                  const auto ownerOf = [&] (int id) { auto r = requests.find (id); return r ? r->owner () : juce::ValueTree {}; };
                  expect (ownerOf (5) == static_cast<juce::ValueTree> (a));

                  auto b = block.resource ("B");
                  b.ask (late, 5);
                  expect (ownerOf (5) == static_cast<juce::ValueTree> (b), "the one waiting wins");

                  // A asked again: its old Get is replaced, so 5 is B's alone; once B is answered nothing has it
                  a.ask (late + 1.0, 6);
                  b.getRequest ().answered ();
                  expect (!requests.find (5).has_value ());
                  expect (ownerOf (6) == static_cast<juce::ValueTree> (a));
              });

        test ("a timed-out request is not answered by a reply whose ID a newer request has used since, even one answered",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block        = props.deviceInfo.functionBlock (0);
                  auto requests     = block.peRequests ();
                  const double late = 10.0 + kNoReplySeconds + 1.0;
                  block.resource ("A").ask (10.0, 5);
                  props.deviceInfo.recordTimeouts (late);
                  auto b = block.resource ("B");
                  b.ask (late, 5);
                  b.getRequest ().answered ();
                  expect (!requests.find (5).has_value ());
              });

        test ("a Get asked to be read again while it is out keeps its ID held and counts as in flight until it goes again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block    = props.deviceInfo.functionBlock (0);
                  auto requests = block.peRequests ();
                  auto a        = block.resource ("A");
                  a.ask (10.0, requests.takeRequestId ());
                  const int id = a.getRequest ().requestId ();
                  a.readAgain ();
                  expect (a.wantsRead ());
                  expectEquals (requests.inFlight (10.5), 1);
                  for (int i = 0; i < 127; ++i)
                      expect (requests.takeRequestId () != id);
                  expect (!requests.find (id).has_value (), "its reply now matches nothing");
                  a.ask (11.0, requests.takeRequestId ());
                  expect (a.getRequest ().requestId () != id);
                  expectEquals (requests.inFlight (11.5), 1, "the new Get, not both");
              });

        test ("our subscriptions to a device are in its block's record, and in one by MUID while the block is unknown",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x42;
                  props.deviceInfo.subscription (0x42, "Mine").sent (10.0, 3);
                  props.deviceInfo.subscription (0x99, "Another device's").sent (10.0, 4);
                  expectEquals (block.peRequests ().inFlight (10.5), 1);
                  expect (block.peRequests ().find (3).has_value ());
                  expect (!block.peRequests ().find (4).has_value ());

                  props.deviceInfo.forgetWhatWeKnow ();
                  auto found = props.deviceInfo.peRequests (0x42).find (3);
                  expect (found.has_value () && found->kind () == SubscriptionInfo::subscribeKind);
                  expect (props.deviceInfo.peRequests (0x42).find (3, SubscriptionInfo::subscribeKind).has_value ());
                  expect (!props.deviceInfo.peRequests (0x42).find (3, ResourceInfo::setKind).has_value (),
                          "a reply of another kind does not answer it");
              });

        test ("the resources to read are those that want a read, in the block's order; those to set have a Set waiting",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.resource ("ResourceList");
                  block.resource ("A");
                  block.resource ("Read").ask (1.0, 1);
                  auto noGet   = block.resource ("NoGet");
                  noGet.canGet = false;
                  auto parent  = block.resource ("Parent");
                  parent.requireResId = true;
                  for (int i = 0; i < 5; ++i)
                      parent.addLinkedResId ("r" + juce::String (i), {});
                  parent.findResId ("r3")->want ();
                  parent.findResId ("r1")->want ();
                  block.resource ("B");
                  auto again = block.resource ("Again"); // read, then asked to be read again
                  again.ask (1.0, 2);
                  again.getRequest ().answered ();
                  again.readAgain ();

                  juce::StringArray names;
                  for (auto& r : block.resourcesToRead ())
                  {
                      expect (r.wantsRead ());
                      names.add (r.resource.get () + "/" + r.resId.get ());
                  }
                  expectEquals (names.joinIntoString (" "), juce::String ("A/ Parent/r1 Parent/r3 B/ Again/"));

                  expect (block.resourcesToSet ().empty ());
                  parent.findResId ("r4")->requestSet ("{}", false, "ASCII", 1.0);
                  block.findResource ("A")->requestSet ("{}", false, "ASCII", 1.0);
                  names.clear ();
                  for (auto& r : block.resourcesToSet ())
                      names.add (r.resource.get () + "/" + r.resId.get ());
                  expectEquals (names.joinIntoString (" "), juce::String ("A/ Parent/r4"));
              });

        test ("requests that read as no reply hold no request ID and are not in flight; their IDs come round again last",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block    = props.deviceInfo.functionBlock (0);
                  auto requests = block.peRequests ();
                  block.listRequest ().sent (10.0, requests.takeRequestId ());
                  auto r = block.resource ("A");
                  r.ask (10.0, requests.takeRequestId ());
                  const int rId = r.getRequest ().requestId ();
                  expectEquals (requests.inFlight (11.0), 2);

                  const double late = 10.0 + kNoReplySeconds + 1.0;
                  expectEquals (requests.inFlight (late), 0, "not in flight once they read as no reply");
                  props.deviceInfo.recordTimeouts (late);
                  expect (!r.getRequest ().isOut ());
                  expect (!block.listRequest ().isOut ());
                  expect (r.state (late) == ResourceStatus::noReply);
                  expect (block.propertiesStatus (late) != FeatureStatus::waiting);
                  expectEquals (props.deviceInfo.timedOut.get (), 2);

                  // both IDs are free again, but are handed out only after the 126 others
                  std::vector<int> ids;
                  for (int i = 0; i < 128; ++i)
                  {
                      auto other = block.resource ("R" + juce::String (i));
                      other.ask (late, requests.takeRequestId ());
                      ids.push_back (other.getRequest ().requestId ());
                  }
                  expectEquals ((int) std::set<int> (ids.begin (), ids.end ()).size (), 128);
                  expectEquals (ids[126], 0);
                  expectEquals (ids[127], rId);
              });

        test ("a resource asked for again after no reply is waiting, not still timed out",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r      = props.deviceInfo.functionBlock (0).resource ("A");
                  r.ask (10.0, 4);
                  props.deviceInfo.recordTimeouts (20.0);
                  expect (r.state (20.0) == ResourceStatus::noReply);
                  r.ask (30.0, 5);
                  expect (r.state (30.5) == ResourceStatus::waiting);
                  expectEquals (r.getRequest ().requestId (), 5);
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
                  expectEquals (r.setRequest ().requestId (), 7);
                  expect (!r.requestSet ("{}", false, "ASCII", 11.5));

                  r.setAnswered (200, {});
                  expect (r.setStatus (12.0) == SetStatus::ok);
                  expect (r.requestSet ("{}", true, "Mcoded7", 12.0), "a new Set after the last was answered");
                  expect (r.setPartial.get ());
                  expectEquals (r.setEncoding.get (), juce::String ("Mcoded7"));

                  r.setSent (13.0, 8);
                  r.setAnswered (400, "Bad value");
                  expect (r.setStatus (13.5) == SetStatus::rejected);
                  expectEquals (r.setRequest ().failure (), juce::String ("Status 400: Bad value"));

                  expect (r.requestSet ("{}", false, "ASCII", 14.0));
                  r.setSent (14.0, 9);
                  expect (r.setStatus (20.0) == SetStatus::noReply);
                  expect (r.requestSet ("{}", false, "ASCII", 20.0), "a Set with no reply can be tried again");

                  r.setSent (21.0, 10);
                  r.setAnswered (200, {});
                  r.setDone ();
                  expect (r.setStatus (22.0) == SetStatus::idle, "the value it set has been read");
              });

        // a block that has answered Discovery with this MUID, and one resource of it
        const auto subscribable = [] (MidiEndpointProperties& props, int muid = 0x1234)
        {
            auto block   = props.deviceInfo.functionBlock (0);
            block.ciMuid = muid;
            auto r       = block.resource ("CurrentMode");
            r.canSubscribe = true;
            return r;
        };

        test ("a subscription: asked, sent, waiting, on under the device's name for it, then ended; one request at a time",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  expect (!r.isSubscribed ());
                  expect (!r.requestSubscribe (false, 1.0), "nothing to end");

                  expect (r.requestSubscribe (true, 10.0));
                  auto sub = r.subscription ();
                  expect (sub.has_value ());
                  if (!sub)
                      return;
                  expectEquals (sub->muid.get (), 0x1234);
                  expectEquals (sub->resource.get (), juce::String ("CurrentMode"));
                  expect (sub->status (10.5) == SwitchStatus::pending);
                  expect (!r.requestSubscribe (false, 10.5), "one request at a time");

                  sub->sent (11.0, 5);
                  expect (sub->status (11.5) == SwitchStatus::waiting);
                  expectEquals (sub->subscribeRequest ().requestId (), 5);
                  expect (!r.isSubscribed ());

                  sub->answered (200, {}, "sub328");
                  expect (sub->status (12.0) == SwitchStatus::idle);
                  expect (r.isSubscribed ());
                  expectEquals (sub->subscribeId.get (), juce::String ("sub328"));
                  expect (!r.requestSubscribe (true, 12.0), "already on");

                  expect (r.requestSubscribe (false, 13.0));
                  sub->sent (13.0, 6);
                  expect (r.isSubscribed (), "on until the device says the end is done");
                  sub->answered (200, {}, {});
                  expect (!r.isSubscribed ());
                  expect (sub->status (14.0) == SwitchStatus::idle);
              });

        test ("a refused start leaves the subscription off and says why; a start with no reply times out",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  r.requestSubscribe (true, 10.0);
                  auto sub = *r.subscription ();
                  sub.sent (10.0, 1);
                  sub.answered (405, "Not now", {});
                  expect (sub.status (11.0) == SwitchStatus::rejected);
                  expectEquals (sub.subscribeRequest ().failure (), juce::String ("Status 405: Not now"));
                  expect (!r.isSubscribed ());

                  expect (r.requestSubscribe (true, 12.0), "a refused start can be tried again");
                  expect (sub.subscribeRequest ().failure ().isEmpty ());
                  sub.sent (12.0, 2);
                  expect (sub.status (20.0) == SwitchStatus::noReply);
                  expect (r.requestSubscribe (true, 21.0));
              });

        test ("a NAK: the request is over and says why",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  r.requestSubscribe (true, 10.0);
                  auto sub = *r.subscription ();
                  sub.sent (10.0, 1);
                  sub.failed ("Busy");
                  expect (sub.status (10.5) == SwitchStatus::rejected);
                  expect (!sub.subscribeRequest ().isPending ());
                  expect (!r.isSubscribed ());
              });

        test ("a start the send path refused is not sent, is over, and can be asked again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  r.requestSubscribe (true, 10.0);
                  auto sub = *r.subscription ();
                  sub.sent (10.0, 1);
                  sub.subscribeRequest ().notSent ();
                  expect (sub.status (10.5) == SwitchStatus::notSent);
                  expect (!sub.subscribeRequest ().isOpen ());
                  expect (!r.isSubscribed ());
                  expect (r.requestSubscribe (true, 11.0));
              });

        test ("subscriptions outlast forgetWhatWeKnow, and the resource finds its own again once it is back",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  r.requestSubscribe (true, 10.0);
                  r.subscription ()->sent (10.0, 1);
                  r.subscription ()->answered (200, {}, "s1");

                  props.deviceInfo.forgetWhatWeKnow ();
                  expect (props.deviceInfo.functionBlocks ().empty ());
                  expectEquals (static_cast<int> (props.deviceInfo.subscriptions ().size ()), 1);
                  expect (props.deviceInfo.status (20.0) != DeviceInfo::Status::data,
                          "a subscription is not something the device told us");

                  auto again = subscribable (props);
                  expect (again.isSubscribed ());
              });

        test ("a subscription belongs to the device's MUID: another device's resource of the same name is not subscribed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props, 0x1234);
                  r.requestSubscribe (true, 10.0);
                  r.subscription ()->sent (10.0, 1);
                  r.subscription ()->answered (200, {}, "s1");

                  expect (props.deviceInfo.findSubscriptionById (0x1234, "s1").has_value ());
                  expect (!props.deviceInfo.findSubscriptionById (0x5678, "s1").has_value ());
                  expect (!props.deviceInfo.findSubscriptionById (0x1234, "s2").has_value ());

                  props.deviceInfo.functionBlock (0).ciMuid = 0x5678;
                  expect (!r.isSubscribed ());
                  expect (!r.subscription ().has_value ());
              });

        test ("the device ending a subscription turns it off and says so, until it is started again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  r.requestSubscribe (true, 10.0);
                  auto sub = *r.subscription ();
                  sub.sent (10.0, 1);
                  sub.answered (200, {}, "s1");
                  sub.endByDevice ();
                  expect (!r.isSubscribed ());
                  expect (sub.endedByDevice.get ());
                  expect (!props.deviceInfo.findSubscriptionById (sub.muid.get (), "s1").has_value (),
                          "an ended subscription's ID is free for the device to use again");
                  expect (r.requestSubscribe (true, 11.0));
                  expect (!sub.endedByDevice.get ());
              });

        test ("the device ending a subscription cancels an end of ours that is waiting to go out or for its reply",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  r.requestSubscribe (true, 10.0);
                  auto sub = *r.subscription ();
                  sub.sent (10.0, 1);
                  sub.answered (200, {}, "s1");
                  r.requestSubscribe (false, 11.0);
                  sub.endByDevice ();
                  expect (!sub.subscribeRequest ().isOpen (), "nothing left to send");
                  expect (sub.status (11.5) == SwitchStatus::idle);

                  r.requestSubscribe (true, 12.0);
                  sub.sent (12.0, 2);
                  sub.answered (200, {}, "s2");
                  r.requestSubscribe (false, 13.0);
                  sub.sent (13.0, 3);
                  sub.endByDevice ();
                  expect (!sub.subscribeRequest ().awaitsReply ());
                  expect (sub.status (13.5) == SwitchStatus::idle);
              });

        test ("a start the device accepts without naming the subscription is not on: it could never be ended",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  r.requestSubscribe (true, 10.0);
                  auto sub = *r.subscription ();
                  sub.sent (10.0, 1);
                  sub.answered (200, {}, {});
                  expect (!r.isSubscribed ());
                  expect (sub.status (11.0) == SwitchStatus::rejected);
              });

        // a subscription the device accepted as "s1"
        const auto on = [] (ResourceInfo& r, double at = 10.0)
        {
            r.requestSubscribe (true, at);
            auto sub = *r.subscription ();
            sub.sent (at, 1);
            sub.answered (200, {}, "s1");
            return sub;
        };

        test ("after a Refresh, a subscription to a resource the same device still lists as subscribable is kept",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r   = subscribable (props);
                  auto sub = on (r);
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto again = subscribable (props);
                  props.deviceInfo.matchSubscriptions (props.deviceInfo.functionBlock (0));
                  expect (again.isSubscribed ());
                  expect (!sub.subscribeRequest ().isOpen (), "nothing to send");
              });

        test ("after a Refresh, a subscription to a device that came back with a new MUID is lost, and says so",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props, 0x1234);
                  on (r);
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto again = subscribable (props, 0x5678);
                  props.deviceInfo.matchSubscriptions (props.deviceInfo.functionBlock (0));
                  expect (!again.isSubscribed ());
                  auto sub = again.subscription ();
                  expect (sub.has_value (), "found under the new MUID, to say what happened");
                  if (!sub)
                      return;
                  expect (sub->lost.get ());
                  expect (!sub->subscribeRequest ().isOpen (), "nothing is sent to a device that has forgotten it");
                  expect (again.requestSubscribe (true, 20.0));
                  expect (!sub->lost.get ());
              });

        test ("after a Refresh, a subscription to a resource that is gone or no longer subscribable is ended",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r   = subscribable (props);
                  auto sub = on (r);
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x1234;
                  props.deviceInfo.matchSubscriptions (block);
                  expect ((sub.subscribeRequest ().isPending () && !sub.isStart ()), "an end to send");
                  expect (sub.dropWhenEnded.get ());

                  MidiEndpointProperties other { juce::ump::EndpointId {} };
                  auto r2  = subscribable (other);
                  auto sub2 = on (r2);
                  r2.canSubscribe = false;
                  other.deviceInfo.matchSubscriptions (other.deviceInfo.functionBlock (0));
                  expect ((sub2.subscribeRequest ().isPending () && !sub2.isStart ()));
              });

        test ("a subscription that is not on and whose resource is gone is simply dropped",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  on (r).endByDevice ();
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x1234;
                  props.deviceInfo.matchSubscriptions (block);
                  expect (props.deviceInfo.subscriptions ().empty ());
              });

        test ("a start still waiting for its answer is left alone when its resource is gone: the device may take it",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  r.requestSubscribe (true, 10.0);
                  r.subscription ()->sent (10.0, 1);
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x1234;
                  props.deviceInfo.matchSubscriptions (block, 10.5);
                  expectEquals ((int) props.deviceInfo.subscriptions ().size (), 1);
              });

        test ("another block's ResourceList does not touch this block's subscriptions",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r   = subscribable (props);
                  auto sub = on (r);
                  auto other   = props.deviceInfo.functionBlock (1);
                  other.ciMuid = 0x9999;
                  props.deviceInfo.matchSubscriptions (other);
                  expect (r.isSubscribed ());
                  expect (!sub.subscribeRequest ().isOpen ());
              });

        test ("a reconnect drops the subscriptions, and starts nothing again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = subscribable (props);
                  on (r);
                  props.deviceInfo.markReconnected ();
                  expect (props.deviceInfo.subscriptions ().empty ());
              });

        test ("a suspended subscription is off and says so; resuming starts it again and reads its resource again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r   = subscribable (props);
                  r.ask (9.0, 1);
                  r.getRequest ().answered ();
                  auto sub = on (r);
                  sub.suspend ();
                  expect (!r.isSubscribed ());
                  expect (sub.suspended.get ());
                  expect (sub.status (11.0) == SwitchStatus::idle);

                  props.deviceInfo.resumeSubscriptions (12.0);
                  expect (sub.subscribeRequest ().isPending () && sub.isStart (), "a start to send");
                  expect (!sub.suspended.get ());
                  expect (r.wantsRead (), "read again: what changed while paused was not heard");

                  auto plain = props.deviceInfo.functionBlock (0).resource ("Other");
                  plain.ask (9.0, 2);
                  plain.getRequest ().answered ();
                  props.deviceInfo.resumeSubscriptions (13.0);
                  expect (!plain.wantsRead (), "a resource with no suspended subscription is left alone");
              });

        test ("a reconnect starts the request IDs again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  block.peRequests ().takeRequestId ();
                  block.peRequests ().takeRequestId ();
                  props.deviceInfo.markReconnected ();
                  expectEquals (block.peRequests ().takeRequestId (), 0);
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
                  block.discoveryRequest ().sent (1.0);
                  expect (block.propertiesStatus (100.0) == FeatureStatus::discoveryNoReply);

                  // it answers, with Profiles only: Properties are not supported, which is not an error
                  block.hasCiReply   = true;
                  block.ciCategories = scope::CiCategory::profileConfiguration;
                  expect (block.propertiesStatus (100.0) == FeatureStatus::notSupported);

                  block.ciCategories = scope::CiCategory::propertyExchange;
                  expect (block.propertiesStatus (100.0) == FeatureStatus::notAsked);
                  block.capabilitiesRequest ().sent (100.0);
                  expect (block.propertiesStatus (101.0) == FeatureStatus::waiting);
                  expect (block.propertiesStatus (200.0) == FeatureStatus::noReply);

                  block.hasPeReply = true;
                  expect (block.propertiesStatus (101.0) == FeatureStatus::notAsked);
                  block.listRequest ().sent (101.0, 0);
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
                  block.capabilitiesRequest ().sent (1.0);
                  block.hasPeReply = true;
                  block.listRequest ().sent (1.0, 0);
                  block.hasResourceList = true;
                  props.deviceInfo.markReconnected ();
                  expectEquals ((int) block.resources ().size (), 0);
                  expect (!block.capabilitiesRequest ().wentOut () && !block.hasPeReply.get ());
                  expect (!block.listRequest ().wentOut () && !block.hasResourceList.get ());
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

                  info.recordTimeouts (10.0 + kNoReplySeconds - 1.0);
                  expectEquals (heard, 0);
                  expectEquals (info.timedOut.get (), 0);

                  info.recordTimeouts (10.0 + kNoReplySeconds + 1.0);
                  expectEquals (heard, 1);
                  expectEquals (info.timedOut.get (), 1);

                  // nothing new has timed out: nothing is written
                  info.recordTimeouts (10.0 + kNoReplySeconds + 2.0);
                  expectEquals (heard, 1);
              });

        /// A block whose X-Program needs a resId.
        const auto programs = [] (MidiEndpointProperties& props)
        {
            auto block   = props.deviceInfo.functionBlock (0);
            block.ciMuid = 0x1234;
            auto r          = block.resource ("X-Program");
            r.requireResId  = true;
            r.canSet        = "partial";
            r.canSubscribe  = true;
            r.encodings     = juce::StringArray { "ASCII", "Mcoded7" };
            return r;
        };

        test ("a resId is a child of its resource: each once, linked ones in the order found, typed ones after",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r     = programs (props);
                  auto block = props.deviceInfo.functionBlock (0);
                  block.resource ("DeviceInfo");
                  expect (r.needsResId ());

                  r.addTypedResId ("mine");
                  r.addLinkedResId ("p02", "Bright Lead");
                  r.addLinkedResId ("p01", "Warm Pad");
                  r.addLinkedResId ("p02", "again");

                  juce::StringArray ids;
                  for (auto& child : r.resIds ())
                      ids.add (child.resId.get ());
                  expectEquals (ids.joinIntoString (","), juce::String ("p02,p01,mine"));
                  auto p02 = r.findResId ("p02");
                  expect (p02.has_value ());
                  if (!p02)
                      return;
                  expectEquals (p02->title.get (), juce::String ("Bright Lead"), "the first link's title");
                  expectEquals (p02->resource.get (), juce::String ("X-Program"));
                  expect (!p02->needsResId ());
                  expectEquals (p02->canSet.get (), juce::String ("partial"), "its ResourceList entry is its resource's");
                  expect (p02->canSubscribe.get ());
                  expect (p02->encodings.get ().contains ("Mcoded7"));
                  expect (p02->linked.get () && !p02->typed.get ());
                  expect (r.findResId ("mine")->typed.get ());

                  // every resource, each resId after its own, for request IDs, timeouts and replies
                  juce::StringArray all;
                  for (auto& each : block.resources ())
                      all.add (each.resource.get () + "/" + each.resId.get ());
                  expectEquals (all.joinIntoString (","), juce::String ("X-Program/,X-Program/p02,X-Program/p01,X-Program/mine,DeviceInfo/"));
                  expectEquals ((int) block.listedResources ().size (), 2);
                  expect (block.findResource ("X-Program", "p01").has_value ());
                  expect (!block.findResource ("X-Program", "p09").has_value ());
              });

        test ("a typed resId is any text up to 36 characters; one that exists is the same row",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = programs (props);
                  expect (!r.addTypedResId ("").has_value ());
                  expect (!r.addTypedResId (juce::String::repeatedString ("a", 37)).has_value ());
                  expect (r.addTypedResId (juce::String::repeatedString ("a", 36)).has_value ());
                  auto odd = r.addTypedResId ("Not Valid!");
                  expect (odd.has_value (), "still added");
                  r.addLinkedResId ("p01", "Warm Pad");
                  auto again = r.addTypedResId ("p01");
                  expect (again.has_value () && again->linked.get ());
                  expectEquals ((int) r.resIds ().size (), 3);

                  expect (isValidResId ("p01_x9"));
                  expect (!isValidResId ("Not Valid!"));
                  expect (!isValidResId ("P01"));
              });

        test ("typed resIds and expanded rows outlast a Refresh while the resource still needs a resId; links are found again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = programs (props);
                  r.addLinkedResId ("p01", "Warm Pad");
                  r.addTypedResId ("mine");
                  r.setExpanded (true);
                  expect (r.isExpanded ());

                  props.deviceInfo.forgetWhatWeKnow ();
                  auto again = programs (props);
                  expect (again.isExpanded ());
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  juce::StringArray ids;
                  for (auto& child : again.resIds ())
                      ids.add (child.resId.get ());
                  expectEquals (ids.joinIntoString (","), juce::String ("mine"));
                  expect (again.findResId ("mine")->getRequest ().status (0.0) == RequestStatus::none, "values are forgotten");

                  // a link found again goes ahead of the typed ones
                  again.addLinkedResId ("p01", "Warm Pad");
                  expectEquals (again.resIds ()[0].resId.get (), juce::String ("p01"));

                  // no longer needing a resId: the typed ones go
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto plain = props.deviceInfo.functionBlock (0).resource ("X-Program");
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  expect (plain.resIds ().empty ());
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto back = programs (props);
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  expect (back.resIds ().empty (), "forgotten, not kept for later");

                  back.addTypedResId ("mine");
                  props.deviceInfo.markReconnected ();
                  auto fresh = programs (props);
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  expect (fresh.resIds ().empty ());
                  expect (!fresh.isExpanded (), "a reconnect clears everything");
              });

        test ("a wanted resId is wanted again when its row is back after a ResourceList rebuild, and forgotten with its resource",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = programs (props);
                  r.addLinkedResId ("p01", "Warm Pad");
                  r.addLinkedResId ("p02", "Bass");
                  r.findResId ("p02")->want ();

                  props.deviceInfo.forgetWhatWeKnow ();
                  auto again = programs (props);
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  expect (!again.findResId ("p02").has_value (), "no row until the device links it again");
                  again.addLinkedResId ("p01", "Warm Pad");
                  again.addLinkedResId ("p02", "Bass");
                  expect (again.findResId ("p02")->wanted.get (), "wanted again once it is back");
                  expect (!again.findResId ("p01")->wanted.get ());

                  props.deviceInfo.forgetWhatWeKnow ();
                  props.deviceInfo.functionBlock (0).resource ("X-Program");
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto back = programs (props);
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  back.addLinkedResId ("p02", "Bass");
                  expect (!back.findResId ("p02")->wanted.get (), "forgotten once its resource no longer needed a resId");
              });

        test ("a resource answers what Sets it takes: none, full, or partial too, and in which encodings",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("X-Thing");
                  expect (!r.isSettable ());
                  expect (!r.canSetPartial ());
                  r.canSet = "full";
                  expect (r.isSettable ());
                  expect (!r.canSetPartial ());
                  r.canSet = "partial";
                  expect (r.isSettable ());
                  expect (r.canSetPartial ());

                  r.encodings = juce::StringArray { "ASCII", "zlib+Mcoded7", "Base64", "Mcoded7", "Mcoded7" };
                  expectEquals (r.setEncodings ().joinIntoString (","), juce::String ("zlib+Mcoded7,Mcoded7"),
                                "the ones the app can send, besides ASCII, once each");
              });

        test ("a resource that needs a resId gets nothing read; a resId is read only once it is wanted",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r     = programs (props);
                  auto child = *r.addLinkedResId ("p01", "Warm Pad");
                  expect (!r.wantsRead ());
                  expect (!child.wantsRead ());
                  child.want ();
                  expect (child.wantsRead ());
                  child.ask (10.0, 3);
                  expect (!child.wantsRead (), "asked already");
                  auto plain = props.deviceInfo.functionBlock (0).resource ("DeviceInfo");
                  expect (plain.wantsRead (), "an ordinary resource is read without being wanted");
                  plain.canGet = false;
                  expect (!plain.wantsRead ());
                  expect (!props.deviceInfo.functionBlock (0).resource ("ResourceList").wantsRead ());
              });

        test ("a resId's subscription is its own: found by resource and resId",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r  = programs (props);
                  auto p1 = *r.addLinkedResId ("p01", {});
                  auto p2 = *r.addLinkedResId ("p02", {});
                  expect (!r.requestSubscribe (true, 10.0), "the resource itself cannot be subscribed to");
                  expect (p1.requestSubscribe (true, 10.0));
                  auto sub = *p1.subscription ();
                  expectEquals (sub.resId.get (), juce::String ("p01"));
                  sub.sent (10.0, 1);
                  sub.answered (200, {}, "s1");
                  expect (p1.isSubscribed ());
                  expect (!p2.isSubscribed ());
                  expect (!p2.subscription ().has_value ());
                  expect (!r.subscription ().has_value ());
              });

        test ("after a Refresh, a resId's subscription is kept, with its row, while its resource needs a resId and is subscribable",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r   = programs (props);
                  auto p1  = *r.addLinkedResId ("p01", {});
                  auto sub = on (p1);
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto again = programs (props);
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  props.deviceInfo.matchSubscriptions (props.deviceInfo.functionBlock (0));
                  auto row = again.findResId ("p01");
                  expect (row.has_value (), "a subscribed row is kept");
                  if (!row)
                      return;
                  expect (row->isSubscribed ());
                  expect (!sub.subscribeRequest ().isOpen (), "nothing to send");

                  // no longer needing a resId: ended and dropped
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x1234;
                  block.resource ("X-Program").canSubscribe = true;
                  props.deviceInfo.matchSubscriptions (block);
                  expect ((sub.subscribeRequest ().isPending () && !sub.isStart ()), "an end to send");
                  expect (sub.dropWhenEnded.get ());
              });

        test ("after a Refresh, a resId whose subscription is ended because its resource is no longer subscribable has no row left",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r  = programs (props);
                  auto p1 = *r.addLinkedResId ("p01", {});
                  auto sub = on (p1);
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto again         = programs (props);
                  again.canSubscribe = false;
                  props.deviceInfo.matchSubscriptions (props.deviceInfo.functionBlock (0));
                  expect ((sub.subscribeRequest ().isPending () && !sub.isStart ()), "an end to send");
                  expect (again.resIds ().empty (), "nothing keeps its row");
              });

        test ("typed resIds keep the order typed through a Refresh, one with a subscription too",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = programs (props);
                  r.addTypedResId ("a");
                  auto b = *r.addTypedResId ("b");
                  r.addTypedResId ("c");
                  on (b);
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto again = programs (props);
                  props.deviceInfo.matchSubscriptions (props.deviceInfo.functionBlock (0));
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  juce::StringArray ids;
                  for (auto& child : again.resIds ())
                      ids.add (child.resId.get ());
                  expectEquals (ids.joinIntoString (","), juce::String ("a,b,c"));
              });

        test ("typing a resId whose row is there only for its subscription makes it typed, so it outlasts the subscription",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = programs (props);
                  auto p1 = *r.addLinkedResId ("p01", {});
                  on (p1);
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto again = programs (props);
                  props.deviceInfo.matchSubscriptions (props.deviceInfo.functionBlock (0));
                  auto row = again.addTypedResId ("p01");
                  expect (row.has_value () && row->typed.get ());

                  props.deviceInfo.removeSubscription (*row->subscription ());
                  props.deviceInfo.forgetWhatWeKnow ();
                  auto back = programs (props);
                  props.deviceInfo.restoreResIds (props.deviceInfo.functionBlock (0));
                  expect (back.findResId ("p01").has_value ());
              });

        test ("resuming a resId's subscription reads that resId again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r  = programs (props);
                  auto p1 = *r.addLinkedResId ("p01", {});
                  p1.ask (9.0, 1);
                  p1.getRequest ().answered ();
                  on (p1).suspend ();
                  props.deviceInfo.resumeSubscriptions (12.0);
                  expect (p1.getRequest ().isPending ());
              });

        /// A list resource of block 0 that the device reads in pages.
        auto pagedList = [&] (MidiEndpointProperties& props)
        {
            auto r        = props.deviceInfo.functionBlock (0).resource ("X-ProgramList");
            r.canPaginate = true;
            return r;
        };
        /// The range a resource's next Get asks for, as "offset+limit", or "whole".
        auto rangeOf = [] (ResourceInfo& r)
        {
            const auto range = r.pageToRead ();
            return range ? juce::String (range->offset) + "+" + juce::String (range->limit) : juce::String ("whole");
        };

        test ("a list the device reads in pages asks for its first page; any other resource for the whole of it",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto list = pagedList (props);
                  expectEquals (rangeOf (list), juce::String ("0+50"));
                  list.ask (1.0, 3);
                  expectEquals (list.askedOffset.get (), 0);
                  expectEquals (list.askedLimit.get (), 50);

                  auto plain = props.deviceInfo.functionBlock (0).resource ("DeviceInfo");
                  expectEquals (rangeOf (plain), juce::String ("whole"));
                  plain.ask (1.0, 4);
                  expectEquals (plain.askedLimit.get (), 0, "no limit: the whole of it");
              });

        test ("Read more asks for the next page; reading again asks for as many entries as were read, in one Get",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto list = pagedList (props);
                  expect (!list.canReadMore (), "nothing read yet");
                  list.ask (1.0, 3);
                  list.getRequest ().answered ();
                  list.recordPage (50, 128);
                  expect (list.isPartlyRead ());
                  expectEquals (list.entriesRead.get (), 50);
                  expectEquals (list.totalCount.get (), 128);

                  expect (list.canReadMore ());
                  expect (list.requestReadMore ());
                  expect (list.wantsRead (), "the next page is read");
                  expectEquals (rangeOf (list), juce::String ("50+50"));
                  list.ask (2.0, 4);
                  list.hasReply = true;
                  list.status   = 200;
                  expectEquals (props.deviceInfo.functionBlock (0).peRequests ().inFlight (2.5), 1,
                                "a page counts against the requests the block takes at once, though data is shown");
                  expect (!list.canReadMore (), "a page is on its way");
                  expect (!list.requestReadMore ());
                  list.getRequest ().answered ();
                  list.recordPage (50, 128);
                  expectEquals (list.entriesRead.get (), 100);

                  list.readAgain ();
                  expect (list.wantsRead ());
                  expectEquals (rangeOf (list), juce::String ("0+100"));
                  list.ask (3.0, 5);
                  list.getRequest ().answered ();
                  list.recordPage (100, 128);
                  expectEquals (list.entriesRead.get (), 100, "the same extent, not more");

                  list.requestReadMore ();
                  list.ask (4.0, 6);
                  list.getRequest ().answered ();
                  list.recordPage (28, 128);
                  expectEquals (list.entriesRead.get (), 128);
                  expect (!list.isPartlyRead ());
                  expect (!list.canReadMore (), "every entry is read");
                  expect (!list.requestReadMore ());
              });

        test ("a re-read asked for while Read more waits to go out reads to the same extent instead",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto list = pagedList (props);
                  list.ask (1.0, 3);
                  list.getRequest ().answered ();
                  list.recordPage (50, 128);
                  list.requestReadMore ();
                  list.readAgain ();
                  expectEquals (rangeOf (list), juce::String ("0+50"));
              });

        test ("without a totalCount, a full page means there may be more and a short page is the end",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto list = pagedList (props);
                  list.ask (1.0, 3);
                  list.getRequest ().answered ();
                  list.recordPage (50, std::nullopt);
                  expect (list.isPartlyRead ());
                  expectEquals (list.totalCount.get (), -1, "unknown");

                  list.requestReadMore ();
                  list.ask (2.0, 4);
                  list.getRequest ().answered ();
                  list.recordPage (20, std::nullopt);
                  expect (!list.isPartlyRead ());
                  expectEquals (list.totalCount.get (), 70, "a short page is the end, so the total is known");
              });

        test ("a later page that gets no reply keeps what was read and says so; Read more asks for that page again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto list = pagedList (props);
                  list.ask (1.0, 3);
                  list.getRequest ().answered ();
                  list.hasReply = true;
                  list.status   = 200;
                  list.recordPage (50, 128);
                  list.requestReadMore ();
                  list.ask (2.0, 4);
                  props.deviceInfo.recordTimeouts (2.0 + kNoReplySeconds + 1.0);
                  expectEquals (list.readMoreError (10.0), juce::String ("No reply"));
                  expect (list.state (10.0) == ResourceStatus::data, "what was read stays");
                  expectEquals (list.entriesRead.get (), 50);
                  expect (list.requestReadMore ());
                  expectEquals (rangeOf (list), juce::String ("50+50"));
                  list.ask (11.0, 5);
                  list.getRequest ().answered ();
                  list.recordPage (50, 128);
                  expectEquals (list.readMoreError (12.0), juce::String (), "the page came this time");
              });

        test ("a list whose device ignored paging is read whole from then on",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto list = pagedList (props);
                  list.ask (1.0, 3);
                  list.getRequest ().answered ();
                  list.readWholeFromNowOn ();
                  expect (!list.isPartlyRead ());
                  expect (!list.canReadMore ());
                  expectEquals (rangeOf (list), juce::String ("whole"));
              });

        test ("a full value from the device makes a paged list all read",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto list = pagedList (props);
                  list.ask (1.0, 3);
                  list.getRequest ().answered ();
                  list.recordPage (50, 128);
                  list.recordWholeList (130);
                  expect (!list.isPartlyRead ());
                  expectEquals (list.entriesRead.get (), 130);
                  expectEquals (list.totalCount.get (), 130);
                  list.readAgain ();
                  expectEquals (rangeOf (list), juce::String ("0+130"));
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
                  block.capabilitiesRequest ().sent (1.0);
                  expect (heard > 0, "a change in a request, a child of the block");
                  heard = 0;
                  block.resource ("DeviceInfo");
                  expect (heard > 0);
              });

        // a block on group 2 that claims MIDI-CI and has answered Discovery as 0x1234, Profiles and PE, of a device
        // that has been asked about itself
        const auto discovered = [] (MidiEndpointProperties& props)
        {
            props.deviceInfo.markQueried (1.0);
            props.deviceInfo.gotReply ();
            auto block          = props.deviceInfo.functionBlock (0);
            block.hasInfo       = true;
            block.active        = true;
            block.firstGroup    = 2;
            block.numGroups     = 1;
            block.midiCiVersion = 2;
            block.discoveryRequest ().sent (1.0);
            block.recordDiscovery (0x1234, 2, scope::CiCategory::profileConfiguration | scope::CiCategory::propertyExchange, 512);
            block.profileRequest ().sent (2.0);
            block.hasProfileReply = true;
            block.profile ({ 0x7E, 1, 2, 3, 4 }, 0x7F).enabled = true;
            block.capabilitiesRequest ().sent (2.0);
            block.hasPeReply      = true;
            block.hasResourceList = true;
            auto r          = block.resource ("CurrentMode");
            r.canSubscribe  = true;
            return block;
        };

        test ("a device's MUID invalidated: its block has left MIDI-CI, forgets what it said, and its subscriptions end",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = discovered (props);
                  auto r     = *block.findResource ("CurrentMode");
                  auto sub   = on (r);
                  r.ask (3.0, 5);

                  expect (!props.deviceInfo.leaveCi (0x9999), "another MUID is not this device");
                  expect (props.deviceInfo.leaveCi (0x1234));
                  expect (block.ciStatus (99.0) == CiStatus::left);
                  expect (block.profileStatus (99.0) == FeatureStatus::discoveryLeft);
                  expect (block.propertiesStatus (99.0) == FeatureStatus::discoveryLeft);
                  expect (!block.hasCiReply.get ());
                  expect (block.profiles ().empty ());
                  expect (block.resources ().empty ());
                  expectEquals (block.peRequests ().inFlight (3.5), 0, "nothing in flight");
                  expect (!sub.active.get (), "its subscription is over");
                  expect (sub.lost.get ());
                  expect (!sub.subscribeRequest ().isOpen (), "nothing is sent to end it");

                  const auto statuses = props.deviceInfo.statuses (99.0);
                  expect (statuses.size () == 1 && statuses.front ().text == "Left MIDI-CI"
                              && statuses.front ().level == StatusLevel::warning,
                          "said once, as a warning, for the tabs and the screen reader");
              });

        test ("the device's own Discovery after it left brings its block back under the new MUID",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = discovered (props);
                  auto r     = *block.findResource ("CurrentMode");
                  auto sub   = on (r);
                  props.deviceInfo.leaveCi (0x1234);

                  expect (!props.deviceInfo.deviceDiscovered (3, 0x5678, 2, scope::CiCategory::propertyExchange, 1024),
                          "not the group the block's MIDI-CI is on");
                  expect (props.deviceInfo.deviceDiscovered (2, 0x5678, 2, scope::CiCategory::propertyExchange, 1024));
                  expect (block.ciStatus (99.0) == CiStatus::replied);
                  expectEquals (block.ciMuid.get (), 0x5678);
                  expectEquals (block.ciMaxSysex.get (), 1024);
                  expect (block.supportsPropertyExchange ());
                  expect (block.capabilitiesRequest ().status (99.0) == RequestStatus::none, "to be asked again");
                  expect (!props.deviceInfo.deviceDiscovered (2, 0x5678, 2, 0, 512), "a MUID it knows is nothing new");
              });

        test ("a device's own Discovery with a new MUID, without leaving first, is the device starting again",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = discovered (props);
                  auto r     = *block.findResource ("CurrentMode");
                  auto sub   = on (r);
                  expect (props.deviceInfo.deviceDiscovered (2, 0x5678, 2, scope::CiCategory::propertyExchange, 512));
                  expectEquals (block.ciMuid.get (), 0x5678);
                  expect (!sub.active.get () && sub.lost.get (), "its subscription went with its old MUID");
                  expect (block.profiles ().empty (), "what it said under the old MUID is gone");
                  expect (!block.hasPeReply.get ());

                  MidiEndpointProperties unasked { juce::ump::EndpointId {} };
                  discovered (unasked);
                  unasked.deviceInfo.markReconnected ();
                  expect (!unasked.deviceInfo.deviceDiscovered (2, 0x5678, 2, 0, 512), "a device nobody follows");
              });

        test ("our MUID changed: every block is asked Discovery again and the subscriptions are lost",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = discovered (props);
                  auto r     = *block.findResource ("CurrentMode");
                  auto sub   = on (r);
                  props.deviceInfo.forgetCiTransactions ();
                  expect (block.ciStatus (1.0) == CiStatus::notAsked);
                  expect (block.profiles ().empty ());
                  expect (sub.lost.get ());
                  expect (!sub.subscribeRequest ().isOpen ());
                  expect (props.deviceInfo.queried.get (), "the device itself is not asked again");
              });
    }
};

static Test_DeviceInfo test_DeviceInfo;
