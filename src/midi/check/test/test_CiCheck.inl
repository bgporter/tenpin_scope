// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ci/management.h"
#include "midi/ci/processInquiry.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"

class Test_CiCheck : public TestSuite
{
public:
    Test_CiCheck ()
    : TestSuite ("CiCheck", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;

        constexpr int app    = 0x100;
        constexpr int device = 0x200;
        const CiDeviceIdentity identity { { 0x41, 0, 0 }, 1, 2, { 1, 0, 0, 0 } };
        const ProfileId profile { 0x7E, 0x00, 0x01, 0x01, 0x01 };
        const std::vector<ProfileId> one { profile };
        const std::vector<uint8_t> channelCounts { 0, 0, 8, 0 };
        const std::vector<uint8_t> someData { 1, 2, 3 };

        // each problem as "what [section]", one M2-102 has as "what [102 section]"
        const auto problemsOf = [] (const std::vector<uint8_t>& bytes)
        {
            juce::StringArray found;
            for (const auto& p : ciSpecProblems (scope::Message { MessageType::ci, 0, bytes }))
                found.add (p.what + " [" + (p.document == "M2-102" ? "102 " : "") + p.section + "]");
            return found.joinIntoString (" / ");
        };
        const auto passes = [this, problemsOf] (const std::vector<uint8_t>& bytes)
        {
            expectEquals (problemsOf (bytes), juce::String (), juce::String::toHexString (bytes.data (), (int) bytes.size ()));
        };
        const auto fails = [this, problemsOf] (const std::vector<uint8_t>& bytes, const char* expected)
        {
            expectEquals (problemsOf (bytes), juce::String (expected),
                          juce::String::toHexString (bytes.data (), (int) bytes.size ()));
        };
        const auto with = [] (std::vector<uint8_t> bytes, size_t at, int value)
        {
            bytes[at] = static_cast<uint8_t> (value);
            return bytes;
        };
        // the destination MUID made an ordinary one
        const auto notBroadcast = [] (std::vector<uint8_t> bytes)
        {
            const auto ordinary = CiProfileInquiry::make (2, app, device);
            std::copy (ordinary.begin () + 9, ordinary.begin () + 13, bytes.begin () + 9);
            return bytes;
        };
        const auto longer = [] (std::vector<uint8_t> bytes)
        {
            bytes.push_back (0);
            return bytes;
        };
        const auto shorter = [] (std::vector<uint8_t> bytes)
        {
            bytes.pop_back ();
            return bytes;
        };

        const auto discovery = CiDiscoveryInquiry::make (2, app, identity, 0x0C, 512);
        const auto answer    = CiDiscoveryReply::make (2, device, app, identity, 0x0C, 512, 0, 0x7F);
        const auto inquiry   = CiProfileInquiry::make (2, app, device);
        const auto setOn     = CiProfileSetOn::make (2, app, device, profile, 1, 0);
        const auto setOff    = CiProfileSetOff::make (2, app, device, profile, 0);

        test ("messages that follow the rules have no problem",
              [&] ()
              {
                  for (const auto& bytes :
                       { discovery, answer, CiDiscoveryInquiry::make (1, app, identity, 0x0E, 128),
                         CiDiscoveryReply::make (1, device, app, identity, 0, 128),
                         CiEndpointInquiry::make (2, app, device, 0), CiEndpointReply::make (2, device, app, 0, "SN-1"),
                         CiInvalidateMuid::make (2, device, app),
                         CiAck::make (2, device, app, 0x34, 0x10, 50, { 1, 2, 0, 0, 0 }, "wait"),
                         CiNak::make (2, device, app, 0x22, 0x04, 0, { 0x7E, 0, 1, 1, 1 }, "no"),
                         CiNak::make (2, device, app, 0x34, 0x20, 1, {}, ""), inquiry,
                         CiProfileInquiryReply::make (2, device, app, one, one, 0), setOn, setOff,
                         CiProfileSetOn::make (1, app, device, profile, 0), CiProfileSetOff::make (1, app, device, profile),
                         CiProfileEnabled::make (2, device, profile, 0), CiProfileDisabled::make (1, device, profile, 0),
                         CiProfileAdded::make (2, device, profile), CiProfileRemoved::make (2, device, profile),
                         CiProfileDetailsInquiry::make (2, app, device, profile, 0x00),
                         CiProfileDetailsInquiry::make (2, app, device, profile, 0x40),
                         CiProfileDetailsInquiryReply::make (device, app, profile, 0x00, channelCounts),
                         CiProfileSpecificData::make (2, app, device, profile, someData) })
                      passes (bytes);
                  // version 1 of a NAK is the header alone
                  passes (CiWriter { CiType::nak, 1, device, app }.take ());
              });

        test ("the header every message shares",
              [&] ()
              {
                  passes (with (inquiry, 1, 0x0F));
                  passes (with (inquiry, 1, 0x7E));
                  fails (with (inquiry, 1, 0x10), "reserved device ID [5.2.1]");
                  fails (with (inquiry, 4, 0), "MIDI-CI version 0 is not allowed [5.4]");
                  // nothing else can be trusted in such a version
                  fails (with (with (inquiry, 4, 0x12), 1, 0x10), "reserved bits set in MIDI-CI version [5.2.1]");
                  fails (with (inquiry, 3, 0x2A), "reserved message type [Appendix E]");
                  fails (with (inquiry, 3, 0x74), "reserved message type [Appendix E]");
                  fails (with (inquiry, 3, 0x0F), "reserved message type [Appendix E]");
                  fails (CiProfileInquiry::make (2, 0x0FFFFF00, device), "reserved source MUID [3.3]");
                  fails (CiProfileInquiry::make (2, ciBroadcastMuid, device), "source MUID is the broadcast MUID [3.3.3]");
                  fails (CiProfileInquiry::make (2, app, 0x0FFFFFFE), "reserved destination MUID [3.3]");
                  fails (CiProfileInquiry::make (2, app, ciBroadcastMuid), "destination MUID is the broadcast MUID [3.3.3]");
              });

        test ("a later version may define what is reserved and append fields",
              [&] ()
              {
                  passes (longer (with (with (discovery, 4, 3), 24, 0x0D)));
                  passes (with (with (inquiry, 4, 3), 1, 0x10));
                  passes (with (with (inquiry, 4, 3), 3, 0x2A));
                  fails (shorter (with (discovery, 4, 3)), "output path ID is missing [5.5]");
                  fails (notBroadcast (with (discovery, 4, 3)), "destination MUID is not the broadcast MUID [5.5]");
              });

        test ("Discovery and its reply",
              [&] ()
              {
                  fails (with (discovery, 1, 0), "device ID is not 0x7F [5.5]");
                  fails (notBroadcast (discovery), "destination MUID is not the broadcast MUID [5.5]");
                  fails (with (discovery, 24, 0x0D), "reserved bits set in CI categories [5.5.2]");
                  fails (with (discovery, 24, 0x2C), "reserved bits set in CI categories [5.5.2]");
                  fails (with (answer, 24, 0x4C), "reserved bits set in CI categories [5.5.2]");
                  fails (CiDiscoveryInquiry::make (2, app, identity, 0x0C, 127), "maximum size below 128 [5.5.3]");
                  passes (CiDiscoveryReply::make (2, device, app, identity, 0x0C, 512, 0, 31));
                  fails (CiDiscoveryReply::make (2, device, app, identity, 0x0C, 512, 0, 32),
                         "function block above 31 [5.6.2]");
                  fails (longer (answer), "1 extra byte after the function block [5.6]");
                  // version 1 ends at the SysEx size
                  fails (with (discovery, 4, 1), "1 extra byte after the maximum size [5.5]");
              });

        test ("Endpoint Information",
              [&] ()
              {
                  fails (CiEndpointInquiry::make (2, app, device, 1), "reserved status [5.7.1]");
                  fails (with (CiEndpointInquiry::make (2, app, device, 0), 1, 0x7E), "device ID is not 0x7F [5.7]");
                  const auto reply = CiEndpointReply::make (2, device, app, 0, "SN-1");
                  fails (with (reply, 16, 0x1F), "product instance ID is not printable ASCII [5.8.3.1]");
                  fails (longer (reply), "1 extra byte after the product instance ID [5.8]");
                  auto longId = CiEndpointReply::make (2, device, app, 0, std::string (42, 'x'));
                  passes (longId);
                  longId.push_back ('x');
                  longId[14] = 43;
                  fails (longId, "product instance ID longer than 42 bytes [5.8.3.1]");
              });

        test ("Invalidate MUID",
              [&] ()
              {
                  fails (CiInvalidateMuid::make (2, device, 0x0FFFFF80), "reserved target MUID [3.3]");
                  fails (notBroadcast (CiInvalidateMuid::make (2, device, app)), "destination MUID is not the broadcast MUID [5.9]");
              });

        test ("ACK and NAK",
              [&] ()
              {
                  const auto ack = [&] (int original, int status, int data, CiAck::Details details)
                  { return CiAck::make (2, device, app, original, status, data, details, ""); };
                  const auto nak = [&] (int original, int status, int data, CiNak::Details details)
                  { return CiNak::make (2, device, app, original, status, data, details, ""); };

                  fails (ack (0x34, 0x00, 1, {}), "bits set in unused status data [5.10.2]");
                  fails (ack (0x34, 0x10, 5, { 1, 1, 0, 0, 1 }), "reserved bits set in details [5.10.3]");
                  fails (ack (0x42, 0x00, 0, { 1, 0, 0, 0, 0 }), "reserved bits set in details [5.10.3]");
                  passes (ack (0x22, 0x00, 0, { 0x7E, 1, 1, 1, 1 }));
                  fails (nak (0x34, 0x41, 1, {}), "bits set in unused status data [5.11.2]");
                  fails (nak (0x34, 0x20, 2, {}), "reserved status data [5.11.2]");
                  passes (nak (0x34, 0x43, 0x7F, {}));
                  passes (nak (0x34, 0x05, 9, {}));
                  fails (nak (0x34, 0x60, 0, {}), "reserved NAK status [5.11.2]");
                  fails (nak (0x34, 0x00, 0, { 0, 0, 0, 1, 0 }), "reserved bits set in details [5.11.3]");
                  // version 1 has no fields
                  fails (with (nak (0x34, 0x00, 0, {}), 4, 1), "10 extra bytes after the header [5.11]");
              });

        test ("Profile Configuration",
              [&] ()
              {
                  const auto counted = CiProfileInquiryReply::make (2, device, app, one, one, 0);
                  fails (longer (counted), "1 extra byte after the disabled profile list [7.3]");
                  fails (longer (inquiry), "1 extra byte after the header [7.2]");

                  fails (CiProfileSetOn::make (2, app, device, profile, 1),
                         "channel count bits set for a group or function block [7.8]");
                  fails (CiProfileEnabled::make (2, device, profile, 1, CiDeviceId::group),
                         "channel count bits set for a group or function block [7.10]");
                  fails (CiProfileDisabled::make (2, device, profile, 16),
                         "channel count bits set for a group or function block [7.11]");
                  fails (with (setOff, 18, 1), "reserved bits set after the profile ID [7.9]");
                  fails (with (setOn, 4, 1), "2 extra bytes after the profile ID [7.8]");

                  const auto added = CiProfileAdded::make (2, device, profile);
                  fails (notBroadcast (added), "destination MUID is not the broadcast MUID [7.4]");
                  fails (notBroadcast (CiProfileRemoved::make (2, device, profile)), "destination MUID is not the broadcast MUID [7.5]");
                  fails (notBroadcast (CiProfileEnabled::make (2, device, profile, 0)),
                         "destination MUID is not the broadcast MUID [7.10]");
                  fails (notBroadcast (CiProfileDisabled::make (2, device, profile, 0)),
                         "destination MUID is not the broadcast MUID [7.11]");

                  fails (CiProfileDetailsInquiry::make (2, app, device, profile, 0x01), "reserved inquiry target [102 2.5]");
                  fails (CiProfileDetailsInquiry::make (2, app, device, profile, 0x3F), "reserved inquiry target [102 2.5]");
                  fails (CiProfileDetailsInquiryReply::make (device, app, profile, 0x00, someData),
                         "channel count data is not 4 bytes [102 2.5.1]");
                  passes (CiProfileDetailsInquiryReply::make (device, app, profile, 0x40, someData));

                  const auto specific = CiProfileSpecificData::make (2, app, device, profile, someData);
                  passes (CiProfileSpecificData::make (2, app, ciBroadcastMuid, profile, someData));
              });

        test ("Property Exchange capabilities",
              [&] ()
              {
                  passes (CiPeCapabilitiesInquiry::make (2, app, device, 4, 0, 0));
                  passes (CiPeCapabilitiesReply::make (1, device, app, 4, 0, 0));
                  fails (longer (CiPeCapabilitiesReply::make (2, device, app, 4, 0, 0)),
                         "1 extra byte after the PE minor version [8.6]");
                  fails (shorter (CiPeCapabilitiesInquiry::make (2, app, device, 4, 0, 0)),
                         "PE minor version is missing [8.5]");
              });

        test ("a Property Exchange message goes to or from the whole Function Block",
              [&] ()
              {
                  const auto reply = CiPeCapabilitiesReply::make (2, device, app, 4, 0, 0);
                  // 8.2 names this one
                  fails (with (reply, 1, 0x0F), "device ID is not 0x7F [5.2.1]");
                  fails (with (reply, 1, 0x7E), "device ID is not 0x7F [5.2.1]");
                  fails (with (CiPeGetPropertyDataInquiry::make (2, app, device, 1, "{}"), 1, 0),
                         "device ID is not 0x7F [5.2.1]");
                  // said once
                  fails (with (reply, 1, 0x10), "reserved device ID [5.2.1]");
              });

        test ("a chunk of a Property Exchange message",
              [&] ()
              {
                  const char* header = "{}";
                  const auto get     = CiPeGetPropertyDataInquiry::make (2, app, device, 1, header);
                  const auto set     = [&] (int chunks, int number, const char* head, const char* data)
                  { return CiPeSetPropertyDataInquiry::make (2, app, device, 1, head, chunks, number, data); };

                  passes (get);
                  passes (set (1, 1, header, "1"));
                  passes (set (3, 1, header, "1"));
                  passes (set (3, 3, "", "1"));
                  // a total not known yet, and the last chunk of data that may be incomplete
                  passes (set (0, 2, "", "1"));
                  passes (set (3, 0, "", ""));
                  passes (CiPeSetPropertyDataReply::make (2, device, app, 1, header));

                  fails (set (3, 2, header, "1"), "header data in a chunk after the first [8.3.1]");
                  fails (set (2, 3, "", "1"), "chunk number is above the number of chunks [8.3]");

                  // the header is two bytes: the number of chunks is at 18, the chunk number at 20
                  fails (with (get, 18, 2), "number of chunks is not 1 [8.3.2]");
                  fails (with (get, 20, 2), "chunk number is not 1 [8.3.2]");
                  auto withData = get;
                  withData[22]  = 1;
                  withData.push_back ('1');
                  fails (withData, "property data in a message that carries none [8.7]");
                  withData[3] = static_cast<uint8_t> (CiType::peSetPropertyDataReply);
                  fails (withData, "property data in a message that carries none [8.10]");

                  fails (shorter (get), "property data length is cut short [8.7]");
                  fails (shorter (set (1, 1, header, "1")), "property data is missing [8.9]");
                  fails (longer (get), "1 extra byte after the property data [8.7]");
                  passes (longer (with (get, 4, 3)));
              });

        test ("Process Inquiry",
              [&] ()
              {
                  const auto inquiry = [&] (int control, const CiPiMessageBitmaps& bitmaps, int deviceId = 0x7F)
                  { return CiPiMessageReportInquiry::make (2, app, device, deviceId, control, bitmaps); };
                  const auto report = [&] (const CiPiMessageBitmaps& bitmaps)
                  { return CiPiMessageReportReply::make (2, device, app, 0x7F, bitmaps); };

                  passes (CiPiCapabilitiesInquiry::make (2, app, device));
                  passes (CiPiCapabilitiesReply::make (2, device, app, 0x01));
                  passes (inquiry (0x7F, { 0x07, 0, 0x3F, 0x1F }));
                  passes (inquiry (0x00, { 0, 0, 0x3F, 0x1F }, 3));
                  passes (report ({ 0x07, 0, 0x3F, 0x1F }));
                  passes (CiPiMessageReportEnd::make (2, device, app, 3));

                  fails (with (CiPiCapabilitiesInquiry::make (2, app, device), 1, 0), "device ID is not 0x7F [9.2]");
                  fails (CiPiCapabilitiesReply::make (2, device, app, 0x03), "reserved bits set in features [9.3]");
                  fails (inquiry (0x02, {}), "reserved data control value [9.5.1]");
                  fails (inquiry (0x7E, {}), "reserved data control value [9.5.1]");
                  fails (inquiry (0x01, { 0x01, 0, 0, 0 }, 3), "device ID is not 0x7F for system messages [9.5]");
                  fails (inquiry (0x01, { 0x08, 0, 0, 0 }), "reserved bits set in system messages [9.5]");
                  fails (inquiry (0x01, { 0, 1, 0, 0 }), "bits set in the reserved system byte [9.5]");
                  fails (inquiry (0x01, { 0, 0, 0x40, 0 }), "reserved bits set in channel messages [9.5]");
                  fails (report ({ 0, 0, 0, 0x20 }), "reserved bits set in note messages [9.6]");
                  fails (shorter (inquiry (0x01, {})), "note bitmap is missing [9.5]");
                  fails (longer (CiPiMessageReportEnd::make (2, device, app, 3)), "1 extra byte after the header [9.8]");
              });

        test ("a message that is not MIDI-CI has none",
              [&] ()
              {
                  expect (ciSpecProblems (scope::Message { MessageType::sysex7, 0, with (inquiry, 1, 0x10) }).empty ());
                  const std::vector<uint8_t> short_ { 0x7E, 0x10, 0x0D };
                  expect (ciSpecProblems (scope::Message { MessageType::ci, 0, short_ }).empty ());
              });

        test ("a message that is too short names the first field that is not all there",
              [&] ()
              {
                  // the message cut to this many bytes
                  const auto cutTo = [] (std::vector<uint8_t> bytes, size_t size)
                  {
                      bytes.resize (size);
                      return bytes;
                  };
                  fails (cutTo (discovery, 13), "manufacturer ID is missing [5.5]");
                  fails (cutTo (discovery, 18), "device model is missing [5.5]");
                  fails (cutTo (discovery, 19), "device model is cut short [5.5]");
                  fails (cutTo (discovery, 29), "output path ID is missing [5.5]");
                  fails (cutTo (answer, 30), "function block is missing [5.6]");
                  fails (cutTo (CiEndpointReply::make (2, device, app, 0, "SN-1"), 18),
                         "product instance ID is cut short [5.8]");
                  fails (cutTo (CiInvalidateMuid::make (2, device, app), 13), "target MUID is missing [5.9]");
                  fails (shorter (CiNak::make (2, device, app, 0x34, 0, 0, {}, "no")), "message text is cut short [5.11]");
                  const auto counted = CiProfileInquiryReply::make (2, device, app, one, one, 0);
                  fails (cutTo (counted, 14), "enabled count is cut short [7.3]");
                  fails (shorter (counted), "disabled profile list is cut short [7.3]");
                  fails (cutTo (setOn, 18), "channel count is missing [7.8]");
                  fails (cutTo (setOff, 19), "reserved field is cut short [7.9]");
                  fails (cutTo (CiProfileSpecificData::make (2, app, device, profile, someData), 18),
                         "data length is missing [7.12]");
              });

        test ("a citation names the document and section",
              [&] ()
              {
                  const auto cited = [] (const char* section, const char* document)
                  { return SpecProblem { "bad", section, document }.cited (); };
                  expectEquals (cited ("5.2.1", "M2-101"), juce::String::fromUTF8 ("bad (M2-101 \xc2\xa7""5.2.1)"));
                  expectEquals (cited ("Appendix E", "M2-101"), juce::String ("bad (M2-101 Appendix E)"));
              });
    }
};

static Test_CiCheck testCiCheck;
