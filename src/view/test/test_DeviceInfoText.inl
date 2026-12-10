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

class Test_DeviceInfoText : public TestSuite
{
public:
    Test_DeviceInfoText ()
    : TestSuite ("DeviceInfoText", "view")
    {
    }

    static juce::String valueOf (const std::vector<deviceInfoText::Field>& fields, const juce::String& label)
    {
        for (const auto& f : fields)
            if (f.label == label)
                return f.value;
        return "<missing " + label + ">";
    }

    void runTest () override
    {
        using namespace deviceInfoText;

        test ("a device we know nothing about shows no values",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  const auto fields = endpointFields (props.deviceInfo);
                  for (const auto& f : fields)
                      expectEquals (f.value, unknown);
              });

        test ("endpoint info and identity read as text",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto& info                = props.deviceInfo;
                  info.hasEndpointInfo      = true;
                  info.umpVersionMajor      = 1;
                  info.umpVersionMinor      = 1;
                  info.midi1Protocol        = true;
                  info.midi2Protocol        = true;
                  info.txJrTimestamp        = true;
                  info.numFunctionBlocks    = 3;
                  info.staticFunctionBlocks = true;
                  info.hasDeviceIdentity    = true;
                  info.manufacturerId       = 0x002109;
                  info.deviceFamily         = 0x1234;
                  info.modelNumber          = 0x0155;
                  info.softwareRevision     = 0x01020304;
                  info.name                 = "Synth";
                  info.productInstanceId    = "SN-1";

                  const auto fields = endpointFields (info);
                  expectEquals (valueOf (fields, "Name"), juce::String ("Synth"));
                  expectEquals (valueOf (fields, "Product instance ID"), juce::String ("SN-1"));
                  expectEquals (valueOf (fields, "UMP version"), juce::String ("1.1"));
                  expectEquals (valueOf (fields, "Protocols"), juce::String ("MIDI 1.0, MIDI 2.0"));
                  expectEquals (valueOf (fields, "JR timestamps"), juce::String ("Tx: Yes, Rx: No"));
                  expectEquals (valueOf (fields, "Function blocks"), juce::String ("3 (static)"));
                  expectEquals (valueOf (fields, "Manufacturer"), juce::String ("00 21 09"));
                  expectEquals (valueOf (fields, "Device family"), juce::String ("0x1234"));
                  expectEquals (valueOf (fields, "Model"), juce::String ("0x155"));
                  expectEquals (valueOf (fields, "Software revision"), juce::String ("1.2.3.4"));
              });

        test ("a function block row reads its info; a block known only by name shows unknowns",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto named = props.deviceInfo.functionBlock (0);
                  named.name = "Keys";
                  const auto namedRow = functionBlockRow (named);
                  expectEquals ((int) namedRow.size (), (int) functionBlockColumns ().size ());
                  expectEquals (namedRow[1], juce::String ("Keys"));
                  expectEquals (namedRow[2], unknown);

                  auto block             = props.deviceInfo.functionBlock (1);
                  block.hasInfo          = true;
                  block.name             = "Pads";
                  block.active           = true;
                  block.direction        = FunctionBlockInfo::directionBidirectional;
                  block.firstGroup       = 1;
                  block.numGroups        = 3;
                  block.midi1            = FunctionBlockInfo::midi1Restricted;
                  block.maxSysex8Streams = 8;
                  const auto row         = functionBlockRow (block);
                  expectEquals (row[0], juce::String ("1"));
                  expectEquals (row[1], juce::String ("Pads"));
                  expectEquals (row[2], juce::String ("Bidirectional"));
                  expectEquals (row[3], juce::String ("2-4"));
                  expectEquals (row[4], juce::String ("Yes"));
                  expectEquals (row[5], juce::String ("Yes, 31.25 kbps"));
                  expectEquals (row[6], juce::String ("8"));
                  // it claims no MIDI-CI, so nothing to say about its Discovery
                  expectEquals (row[7], juce::String ("No"));
                  expectEquals (row[8], unknown);
                  expectEquals (row[9], unknown);
              });

        test ("a block's MIDI-CI cells follow its Discovery: not asked, waiting, no reply, replied",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block          = props.deviceInfo.functionBlock (0);
                  block.hasInfo       = true;
                  block.numGroups     = 1;
                  block.midiCiVersion = 2;
                  expectEquals (functionBlockRow (block, 1.0)[7], juce::String ("1.2"));
                  expectEquals (functionBlockRow (block, 1.0)[8], juce::String ("Not asked"));

                  block.ciQueried   = true;
                  block.ciAwaiting  = true;
                  block.ciQueryTime = 10.0;
                  expectEquals (functionBlockRow (block, 10.5)[8], juce::String ("Waiting..."));
                  expectEquals (functionBlockRow (block, 10.0 + kDeviceInfoNoReplySeconds + 1)[8], noReply);

                  block.hasCiReply   = true;
                  block.ciMuid       = 0x0ABCDEF;
                  block.ciCategories = scope::CiCategory::profileConfiguration | scope::CiCategory::propertyExchange;
                  const auto row     = functionBlockRow (block, 99.0);
                  expectEquals (row[8], juce::String ("0x0ABCDEF"));
                  expectEquals (row[9], juce::String ("Profiles, Properties"));
              });

        test ("a block we made up shows that its MIDI-CI is assumed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block      = props.deviceInfo.functionBlock (0);
                  block.hasInfo   = true;
                  block.numGroups = 1;
                  block.ciAssumed = true;
                  expectEquals (functionBlockRow (block, 1.0)[7], juce::String ("Assumed"));
              });

        test ("MIDI-CI versions, categories and MUIDs read as people write them",
              [&] ()
              {
                  expectEquals (ciVersionText (0), juce::String ("No"));
                  expectEquals (ciVersionText (1), juce::String ("1.1"));
                  expectEquals (ciVersionText (5), juce::String ("v5"));
                  expectEquals (ciCategoriesText (0), juce::String ("None"));
                  expectEquals (ciCategoriesText (scope::CiCategory::processInquiry), juce::String ("Process Inquiry"));
                  expectEquals (muidText (0x42), juce::String ("0x0000042"));
              });

        test ("a block on one group shows just that group",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block       = props.deviceInfo.functionBlock (0);
                  block.hasInfo    = true;
                  block.firstGroup = 0;
                  block.numGroups  = 1;
                  expectEquals (functionBlockRow (block)[3], juce::String ("1"));
              });

        test ("a profile reads as its ID, where it is and whether it is on",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block = props.deviceInfo.functionBlock (0);
                  auto p     = block.profile ({ 0x7E, 0x00, 0x01, 0x02, 0x0A }, 2);
                  expectEquals (profileRow (p)[0], juce::String ("7E 00 01 02 0A"));
                  expectEquals (profileRow (p)[1], juce::String ("Channel 3"));
                  expectEquals (profileRow (p)[2], juce::String ("Disabled"));

                  p.enabled  = true;
                  p.address  = ProfileInfo::addressFunctionBlock;
                  p.channels = 4;
                  expectEquals (profileRow (p)[1], juce::String ("Function block (4 channels)"));
                  expectEquals (profileRow (p)[2], juce::String ("Enabled"));

                  p.address  = ProfileInfo::addressGroup;
                  p.channels = 1;
                  expectEquals (profileTargetText (p), juce::String ("Group (1 channel)"));
                  p.address = 0x30;
                  p.channels = 0;
                  expectEquals (profileTargetText (p), juce::String ("Device ID 0x30"));
                  expectEquals ((int) profileColumns ().size (), (int) profileRow (p).size ());
              });

        test ("every Profiles state but data has something to say",
              [&] ()
              {
                  for (auto s : { FeatureStatus::noCi, FeatureStatus::discoveryWaiting, FeatureStatus::discoveryNoReply,
                                  FeatureStatus::notSupported, FeatureStatus::notAsked, FeatureStatus::waiting,
                                  FeatureStatus::noReply })
                      expect (profileStatusText (s).isNotEmpty ());
                  expect (profileStatusText (FeatureStatus::data).isEmpty ());
                  expectEquals (profileStatusText (FeatureStatus::notSupported), juce::String ("Profiles not supported"));
              });

        test ("only data needs no status line",
              [&] ()
              {
                  expect (statusText (DeviceInfo::Status::data).isEmpty ());
                  expect (statusText (DeviceInfo::Status::waiting).isNotEmpty ());
                  expect (statusText (DeviceInfo::Status::noReply).isNotEmpty ());
                  expect (statusText (DeviceInfo::Status::stale).isNotEmpty ());
              });

        test ("a block's Properties status reads as why there is nothing to list, and \"not supported\" is not an error",
              [&] ()
              {
                  expectEquals (propertiesStatusText (FeatureStatus::notSupported), juce::String ("Property Exchange not supported"));
                  expectEquals (propertiesStatusText (FeatureStatus::noCi), juce::String ("No MIDI-CI"));
                  expectEquals (propertiesStatusText (FeatureStatus::waiting), juce::String ("Waiting for a reply..."));
                  expectEquals (propertiesStatusText (FeatureStatus::noReply), juce::String ("No reply"));
                  expectEquals (propertiesStatusText (FeatureStatus::data), juce::String ());
                  expect (featureStatusLevel (FeatureStatus::noReply) == StatusLevel::warning);
                  expect (featureStatusLevel (FeatureStatus::discoveryNoReply) == StatusLevel::warning);
                  expect (featureStatusLevel (FeatureStatus::notSupported) == StatusLevel::none);
              });

        test ("a resource says what it is waiting for, or what went wrong, beside its name",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expectEquals (resourceStatusText (r, 1.0), juce::String ());
                  r.awaiting  = true;
                  r.queryTime = 1.0;
                  expectEquals (resourceStatusText (r, 2.0), juce::String ("Waiting..."));
                  expect (resourceStatusLevel (r, 2.0) == StatusLevel::none);
                  expectEquals (resourceStatusText (r, 100.0), juce::String ("No reply"));
                  expect (resourceStatusLevel (r, 100.0) == StatusLevel::warning, "no reply warns");
                  r.hasReply = true;
                  r.status   = 404;
                  expectEquals (resourceStatusText (r, 2.0), juce::String ("Status 404"));
                  expect (resourceStatusLevel (r, 2.0) == StatusLevel::error, "an error reply is an error");
                  r.status = 200;
                  expectEquals (resourceStatusText (r, 2.0), juce::String ());
                  expect (resourceStatusLevel (r, 2.0) == StatusLevel::none);
              });

        test ("a resource that needs a resId says so beside its name until it has some, then counts them",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r         = props.deviceInfo.functionBlock (0).resource ("X-Patch");
                  r.requireResId = true;
                  expectEquals (resourceStatusText (r, 1.0), juce::String ("Needs a resId"));
                  expectEquals (resourceRowText (r), juce::String ("X-Patch"));
                  r.addLinkedResId ("p01", "Warm Pad");
                  r.addTypedResId ("p02");
                  expectEquals (resourceStatusText (r, 1.0), juce::String ());
                  expectEquals (resourceRowText (r), juce::String ("X-Patch  (2)"));

                  auto plain = props.deviceInfo.functionBlock (0).resource ("DeviceInfo");
                  expectEquals (resourceRowText (plain), juce::String ("DeviceInfo"));
              });

        test ("a resId reads as itself and its link's title; it says it has not been read, and warns when it is not valid",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r         = props.deviceInfo.functionBlock (0).resource ("X-Patch");
                  r.requireResId = true;
                  r.canSet       = "full";
                  auto p01       = *r.addLinkedResId ("p01", "Warm Pad");
                  auto odd       = *r.addTypedResId ("Odd One");
                  expectEquals (resourceRowText (p01), juce::String ("p01  Warm Pad"));
                  expectEquals (resourceRowText (odd), juce::String ("Odd One"));
                  expectEquals (resourceStatusText (p01, 1.0), juce::String ("Not read yet"));
                  expect (resourceStatusLevel (p01, 1.0) == StatusLevel::none);
                  expectEquals (resourceStatusText (odd, 1.0), juce::String ("Not a valid resId (a-z, 0-9, _)"));
                  expect (resourceStatusLevel (odd, 1.0) == StatusLevel::error, "an invalid resId is an error");
                  odd.hasReply = true;
                  odd.status   = 404;
                  expectEquals (resourceStatusText (odd, 1.0), juce::String ("Not a valid resId (a-z, 0-9, _); Status 404"),
                                "what the device said shows too");

                  p01.ask (1.0, 2);
                  expectEquals (resourceStatusText (p01, 2.0), juce::String ("Waiting..."));
                  p01.hasReply = true;
                  p01.status   = 404;
                  expectEquals (resourceStatusText (p01, 2.0), juce::String ("Status 404"));
                  expect (resourceStatusLevel (p01, 2.0) == StatusLevel::error);
                  expectEquals (editUnavailableText (p01), juce::String (), "a resId can be edited");
              });

        test ("a resource's capabilities line says what its ResourceList entry allows",
              [&] ()
              {
                  const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expectEquals (resourceCapabilitiesText (r), "Get" + dot + "application/json" + dot + "ASCII");

                  r.canGet       = false;
                  r.canSet       = "partial";
                  r.canSubscribe = true;
                  r.requireResId = true;
                  r.canPaginate  = true;
                  r.fcOnGet      = true;
                  r.fcOnSet      = true;
                  r.mediaTypes   = juce::StringArray { "application/json", "image/png" };
                  r.encodings    = juce::StringArray { "ASCII", "Mcoded7" };
                  r.schema       = R"({"type":"object"})";
                  r.columns      = R"([{"property":"name"}])";
                  expectEquals (resourceCapabilitiesText (r),
                                "No Get" + dot + "Set: partial" + dot + "Subscribe" + dot + "Needs a resId" + dot
                                    + "Paginates" + dot + "Flow control on Get, Set" + dot + "application/json, image/png"
                                    + dot + "ASCII, Mcoded7" + dot + "Schema" + dot + "Columns");
              });

        test ("a Set says where it stands: sending, OK, no reply, or why it failed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expectEquals (setStatusText (r, 1.0), juce::String ());
                  r.requestSet ("{}", false, "ASCII", 1.0);
                  expectEquals (setStatusText (r, 1.5), juce::String ("Setting..."));
                  r.setSent (1.5, 3);
                  expectEquals (setStatusText (r, 2.0), juce::String ("Setting..."));
                  expectEquals (setStatusText (r, 100.0), juce::String ("Set: no reply"));
                  r.setAnswered (200, {});
                  expectEquals (setStatusText (r, 2.0), juce::String ("Set OK"));
                  r.requestSet ("{}", false, "ASCII", 3.0);
                  r.setSent (3.0, 4);
                  r.setAnswered (400, "Bad value");
                  expectEquals (setStatusText (r, 3.5), juce::String ("Set failed: Status 400: Bad value"));
              });

        test ("a subscription says where it stands: subscribing, subscribed, ending, ended by the device, no reply, or why it failed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto block   = props.deviceInfo.functionBlock (0);
                  block.ciMuid = 0x42;
                  auto r       = block.resource ("A");
                  expectEquals (subscribeStatusText (r, 1.0), juce::String ());

                  r.requestSubscribe (true, 1.0);
                  expectEquals (subscribeStatusText (r, 1.5), juce::String ("Subscribing..."));
                  auto sub = *r.subscription ();
                  sub.sent (1.5, 3);
                  expectEquals (subscribeStatusText (r, 2.0), juce::String ("Subscribing..."));
                  expectEquals (subscribeStatusText (r, 100.0), juce::String ("Subscribe: no reply"));
                  sub.answered (200, {}, "s1");
                  expectEquals (subscribeStatusText (r, 2.0), juce::String ("Subscribed"));

                  r.requestSubscribe (false, 3.0);
                  expectEquals (subscribeStatusText (r, 3.0), juce::String ("Unsubscribing..."));
                  sub.sent (3.0, 4);
                  sub.answered (400, "No", {});
                  expectEquals (subscribeStatusText (r, 3.5), juce::String ("Unsubscribe failed: Status 400: No"));

                  sub.endByDevice ();
                  expectEquals (subscribeStatusText (r, 4.0), juce::String ("Ended by device"));

                  r.requestSubscribe (true, 5.0);
                  sub.sent (5.0, 5);
                  sub.answered (405, {}, {});
                  expectEquals (subscribeStatusText (r, 5.5), juce::String ("Subscribe failed: Status 405"));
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
                  expectEquals (subscribeStatusText (r, 2.0), juce::String ("Suspended"));

                  sub.request (true, 3.0);
                  sub.sent (3.0, 4);
                  sub.answered (200, {}, "s1");
                  block.ciMuid = 0x43;
                  props.deviceInfo.matchSubscriptions (block, 4.0);
                  expectEquals (subscribeStatusText (r, 4.0), juce::String ("Lost: device restarted"));
              });

        test ("a resource that cannot be edited says why; one that can says nothing",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expectEquals (editUnavailableText (r), juce::String ("This resource cannot be set"));
                  r.canSet = "full";
                  expectEquals (editUnavailableText (r), juce::String ());
                  r.canSet = "partial";
                  expectEquals (editUnavailableText (r), juce::String ());

                  r.requireResId = true;
                  expectEquals (editUnavailableText (r), juce::String ("Needs a resId"));
                  r.requireResId = false;

                  // what it says it holds, until a reply says what it does
                  r.mediaTypes = juce::StringArray { "image/png" };
                  expectEquals (editUnavailableText (r), juce::String ("Only JSON can be edited (this is image/png)"));
                  r.hasReply  = true;
                  r.status    = 200;
                  r.mediaType = "application/json";
                  expectEquals (editUnavailableText (r), juce::String ());
              });

        /// A list read in pages, its first page of 50 in.
        auto partlyRead = [] (MidiEndpointProperties& props, std::optional<int> total)
        {
            auto r        = props.deviceInfo.functionBlock (0).resource ("X-ProgramList");
            r.canPaginate = true;
            r.ask (1.0, 3);
            r.awaiting  = false;
            r.hasReply  = true;
            r.status    = 200;
            r.mediaType = "application/json";
            r.dataSize  = 312;
            r.recordPage (50, total);
            return r;
        };

        test ("a list read in pages says how much of it is read, or that the total is unknown",
              [&] ()
              {
                  const auto dot = juce::String::fromUTF8 (" \xc2\xb7 ");
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = partlyRead (props, 128);
                  expectEquals (resourceSummaryText (r), "Status 200" + dot + "application/json" + dot + "312 bytes" + dot
                                                             + "50 of 128 entries");
                  r.requestReadMore ();
                  r.ask (2.0, 4);
                  r.awaiting = false;
                  r.recordPage (50, 128);
                  expectEquals (pageCountText (r), juce::String ("100 of 128 entries"));
                  r.requestReadMore ();
                  r.ask (3.0, 5);
                  r.awaiting = false;
                  r.recordPage (28, 128);
                  expectEquals (pageCountText (r), juce::String ("128 of 128 entries"));

                  MidiEndpointProperties other { juce::ump::EndpointId {} };
                  auto unknownTotal = partlyRead (other, std::nullopt);
                  expectEquals (pageCountText (unknownTotal), juce::String ("50 read, total unknown"));

                  auto plain = props.deviceInfo.functionBlock (0).resource ("DeviceInfo");
                  expectEquals (pageCountText (plain), juce::String (), "one read whole");
              });

        test ("a page on its way, or one that failed, shows beside the list's name",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = partlyRead (props, 128);
                  expectEquals (resourceStatusText (r, 2.0), juce::String ());
                  r.requestReadMore ();
                  r.ask (2.0, 4);
                  expectEquals (resourceStatusText (r, 2.5), juce::String ("Reading more..."));
                  r.awaiting  = false;
                  r.pageError = "Status 500: Busy";
                  expectEquals (resourceStatusText (r, 2.5), juce::String ("Read more failed: Status 500: Busy"));
                  expect (resourceStatusLevel (r, 2.5) == StatusLevel::error, "a failed page is an error");
              });

        test ("while a list is partly read, a full Set is not offered, and one that takes only full Sets cannot be edited",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r   = partlyRead (props, 128);
                  r.canSet = "partial";
                  expectEquals (fullSetUnavailableText (r), juce::String ("Read the whole list to send a full Set: 50 of 128 read"));
                  expectEquals (editUnavailableText (r), juce::String (), "partial Sets can still be sent");
                  r.canSet = "full";
                  expectEquals (editUnavailableText (r), juce::String ("Read the whole list to send a full Set: 50 of 128 read"));

                  MidiEndpointProperties other { juce::ump::EndpointId {} };
                  auto unknownTotal = partlyRead (other, std::nullopt);
                  expectEquals (fullSetUnavailableText (unknownTotal), juce::String ("Read the whole list to send a full Set: 50 read"));

                  r.requestReadMore ();
                  r.ask (2.0, 4);
                  r.awaiting = false;
                  r.recordPage (78, 128);
                  expectEquals (fullSetUnavailableText (r), juce::String (), "all read");
                  expectEquals (editUnavailableText (r), juce::String ());
              });

        test ("a resource's summary line gives its status, type, encoding and size",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto r = props.deviceInfo.functionBlock (0).resource ("A");
                  expectEquals (resourceSummaryText (r), juce::String ());
                  r.hasReply  = true;
                  r.status    = 200;
                  r.mediaType = "application/json";
                  r.encoding  = "zlib+Mcoded7";
                  r.dataSize  = 1536;
                  r.truncated = true;
                  expectEquals (resourceSummaryText (r),
                                juce::String::fromUTF8 ("Status 200 \xc2\xb7 application/json \xc2\xb7 zlib+Mcoded7 \xc2\xb7 1.5 KB \xc2\xb7 shown in part"));
                  r.status        = 404;
                  r.statusMessage = "No such resource";
                  expectEquals (resourceSummaryText (r), juce::String ("Status 404 (No such resource)"));
              });

        test ("a profile's switch offers the opposite of what it is, and says what is in progress or went wrong",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto p = props.deviceInfo.functionBlock (0).profile ({ 0x7E, 0, 1, 2, 3 }, 1);
                  expectEquals (profileSwitchLabel (p, 1.0), juce::String ("Turn on"));
                  p.enabled = true;
                  expectEquals (profileSwitchLabel (p, 1.0), juce::String ("Turn off"));
                  expectEquals (profileSwitchNote (p, 1.0), juce::String ());

                  p.requestSwitch (false, 1.0);
                  expectEquals (profileSwitchLabel (p, 1.0), juce::String ("Sending..."));
                  expectEquals (profileSwitchNote (p, 100.0), juce::String ("Not sent"));
                  p.switchRequest  = 0;
                  p.switchAwaiting = true;
                  p.switchTarget   = false;
                  p.switchTime     = 1.0;
                  expectEquals (profileSwitchLabel (p, 2.0), juce::String ("Waiting..."));
                  expectEquals (profileSwitchLabel (p, 100.0), juce::String ("Retry"));
                  expectEquals (profileSwitchNote (p, 100.0), juce::String ("No reply: the device did not report it off"));

                  p.switchAwaiting  = false;
                  p.switchRejection = "Busy";
                  expectEquals (profileSwitchLabel (p, 100.0), juce::String ("Retry"));
                  expectEquals (profileSwitchNote (p, 100.0), juce::String ("Rejected: Busy"));
              });

        test ("byte sizes read in bytes, KB and MB",
              [&] ()
              {
                  expectEquals (byteSizeText (1), juce::String ("1 byte"));
                  expectEquals (byteSizeText (312), juce::String ("312 bytes"));
                  expectEquals (byteSizeText (2048), juce::String ("2.0 KB"));
                  expectEquals (byteSizeText (3 * 1024 * 1024), juce::String ("3.0 MB"));
              });

        test ("a table row reads as each column's title and value, leaving out empty cells",
              [&] ()
              {
                  expectEquals (spokenRow ({ "ID", "Target", "State" }, { "0x7E", "Group 1", "On" }),
                                juce::String ("ID: 0x7E, Target: Group 1, State: On"));
                  expectEquals (spokenRow ({ "ID", "Target", "State" }, { "0x7E", "", "Off" }),
                                juce::String ("ID: 0x7E, State: Off"));
                  // a cell without a column title reads as it is; titles without cells are not read
                  expectEquals (spokenRow ({ "ID" }, { "0x7E", "extra" }), juce::String ("ID: 0x7E, extra"));
                  expectEquals (spokenRow ({ "ID", "Target" }, { "0x7E" }), juce::String ("ID: 0x7E"));
              });
    }
};

static Test_DeviceInfoText test_DeviceInfoText;
