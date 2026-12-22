// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "ciTestHelpers.h"

class Test_CiProfile : public TestSuite
{
public:
    Test_CiProfile ()
    : TestSuite ("CI Profile", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        const int srcMuid = 0x0654321;
        const int dstMuid = 0x01234567;
        const ProfileId standard { 0x7E, 0x00, 0x01, 0x02, 0x03 };
        const ProfileId vendor { 0x00, 0x21, 0x09, 0x10, 0x20 };
        auto tail = [] (const std::vector<uint8_t>& b) { return std::vector<uint8_t> (b.begin () + 13, b.end ()); };

        test ("inquiry is the header only",
              [&] ()
              {
                  const auto bytes = CiProfileInquiry::make (1, srcMuid, dstMuid);
                  expectEquals ((int) bytes.size (), 13);
                  expectEquals (ciView<CiProfileInquiry> (bytes).ciType (), CiType::profileInquiry);
              });

        test ("inquiry reply lists enabled then disabled profiles",
              [&] ()
              {
                  const std::vector<ProfileId> enabled { standard, vendor };
                  const std::vector<ProfileId> disabled { vendor };
                  const auto bytes = CiProfileInquiryReply::make (1, srcMuid, dstMuid, enabled, disabled);
                  const std::vector<uint8_t> expected { 0x02, 0x00, 0x7E, 0x00, 0x01, 0x02, 0x03, 0x00, 0x21,
                                                        0x09, 0x10, 0x20, 0x01, 0x00, 0x00, 0x21, 0x09, 0x10,
                                                        0x20 };
                  expect (tail (bytes) == expected);
                  const auto m = ciView<CiProfileInquiryReply> (bytes);
                  expectEquals (m.enabledCount (), 2);
                  expect (m.enabled (0) == standard);
                  expect (m.enabled (1) == vendor);
                  expectEquals (m.disabledCount (), 1);
                  expect (m.disabled (0) == vendor);
              });

        test ("inquiry reply with empty lists",
              [&] ()
              {
                  const auto bytes = CiProfileInquiryReply::make (1, srcMuid, dstMuid, {}, {});
                  const auto m     = ciView<CiProfileInquiryReply> (bytes);
                  expectEquals (m.enabledCount (), 0);
                  expectEquals (m.disabledCount (), 0);
              });

        test ("set on: channels requested only at format 2",
              [&] ()
              {
                  const auto v1 = CiProfileSetOn::make (1, srcMuid, dstMuid, standard, 3);
                  expectEquals ((int) v1.size (), 18);
                  expectEquals (ciView<CiProfileSetOn> (v1).numChannels (), 0);
                  const auto v2 = CiProfileSetOn::make (2, srcMuid, dstMuid, standard, 200);
                  expect (tail (v2) == std::vector<uint8_t> { 0x7E, 0x00, 0x01, 0x02, 0x03, 0x48, 0x01 });
                  const auto m = ciView<CiProfileSetOn> (v2);
                  expect (m.profile () == standard);
                  expectEquals (m.numChannels (), 200);
              });

        test ("set off: reserved bytes at format 2",
              [&] ()
              {
                  const auto v2 = CiProfileSetOff::make (2, srcMuid, dstMuid, vendor);
                  expectEquals ((int) v2.size (), 20);
                  expect (ciView<CiProfileSetOff> (v2).profile () == vendor);
              });

        test ("Set Profile On and Off address the CI device ID they are given, and default to the function block",
              [&] ()
              {
                  const auto on = CiProfileSetOn::make (2, srcMuid, dstMuid, standard, 1, 5);
                  expectEquals (ciView<CiProfileSetOn> (on).deviceId (), 5);
                  const auto off = CiProfileSetOff::make (2, srcMuid, dstMuid, standard, CiDeviceId::group);
                  expectEquals (ciView<CiProfileSetOff> (off).deviceId (), (int) CiDeviceId::group);
                  const auto dflt = CiProfileSetOff::make (2, srcMuid, dstMuid, standard);
                  expectEquals (ciView<CiProfileSetOff> (dflt).deviceId (), (int) CiDeviceId::functionBlock);
              });

        test ("enabled / disabled reports go to broadcast with channel counts",
              [&] ()
              {
                  const auto on  = CiProfileEnabled::make (2, srcMuid, standard, 16);
                  const auto off = CiProfileDisabled::make (2, srcMuid, vendor, 1);
                  const auto e   = ciView<CiProfileEnabled> (on);
                  const auto d   = ciView<CiProfileDisabled> (off);
                  expectEquals (e.ciType (), CiType::profileEnabled);
                  expect (e.isBroadcast ());
                  expect (e.profile () == standard);
                  expectEquals (e.numChannels (), 16);
                  expectEquals (d.ciType (), CiType::profileDisabled);
                  expect (d.profile () == vendor);
                  expectEquals (d.numChannels (), 1);
              });

        test ("inquiry replies and enabled / disabled reports carry the address they are given, and default to the "
              "function block",
              [&] ()
              {
                  const auto reply = CiProfileInquiryReply::make (2, srcMuid, dstMuid, {}, {}, 3);
                  expectEquals ((int) reply[1], 3);
                  const auto on = CiProfileEnabled::make (2, srcMuid, standard, 1, 0);
                  expectEquals ((int) on[1], 0);
                  const auto off = CiProfileDisabled::make (2, srcMuid, standard, 1, CiDeviceId::group);
                  expectEquals ((int) off[1], 0x7E);
                  expectEquals ((int) CiProfileInquiryReply::make (2, srcMuid, dstMuid, {}, {})[1], 0x7F);
                  expectEquals ((int) CiProfileEnabled::make (2, srcMuid, standard, 1)[1], 0x7F);
                  expectEquals ((int) CiProfileDisabled::make (2, srcMuid, standard, 1)[1], 0x7F);
              });

        test ("added / removed reports",
              [&] ()
              {
                  const auto added   = CiProfileAdded::make (1, srcMuid, standard);
                  const auto removed = CiProfileRemoved::make (1, srcMuid, vendor);
                  expectEquals ((int) added.size (), 18);
                  expect (ciView<CiProfileAdded> (added).isBroadcast ());
                  expect (ciView<CiProfileAdded> (added).profile () == standard);
                  expectEquals (ciView<CiProfileRemoved> (removed).ciType (), CiType::profileRemoved);
                  expect (ciView<CiProfileRemoved> (removed).profile () == vendor);
              });

        test ("details inquiry and reply",
              [&] ()
              {
                  const auto inquiry = CiProfileDetailsInquiry::make (1, srcMuid, dstMuid, standard, 0x41);
                  const auto i       = ciView<CiProfileDetailsInquiry> (inquiry);
                  expectEquals (i.inquiryTarget (), 0x41);
                  expect (!i.isRegisteredTarget ());

                  const std::vector<uint8_t> data { 1, 2, 3 };
                  const auto reply = CiProfileDetailsInquiryReply::make (srcMuid, dstMuid, standard, 0x01, data);
                  expectEquals ((int) reply[4], 2); // always format 2
                  expect (tail (reply)
                          == std::vector<uint8_t> { 0x7E, 0x00, 0x01, 0x02, 0x03, 0x01, 0x03, 0x00, 1, 2, 3 });
                  const auto r = ciView<CiProfileDetailsInquiryReply> (reply);
                  expect (r.isRegisteredTarget ());
                  const auto td = r.targetData ();
                  expect (std::vector<uint8_t> (td.begin (), td.end ()) == data);
              });

        test ("profile specific data has a 4-byte length",
              [&] ()
              {
                  const std::vector<uint8_t> data { 1, 2, 3, 4, 5, 6 };
                  const auto bytes = CiProfileSpecificData::make (1, srcMuid, dstMuid, vendor, data);
                  expect (std::vector<uint8_t> (bytes.begin () + 18, bytes.begin () + 22)
                          == std::vector<uint8_t> { 6, 0, 0, 0 });
                  const auto pd = ciView<CiProfileSpecificData> (bytes).profileData ();
                  expect (std::vector<uint8_t> (pd.begin (), pd.end ()) == data);
              });

        test ("a length past the end is clamped",
              [&] ()
              {
                  auto bytes = CiProfileSpecificData::make (1, srcMuid, dstMuid, vendor, std::vector<uint8_t> (6, 9));
                  bytes.resize (bytes.size () - 2);
                  expectEquals ((int) ciView<CiProfileSpecificData> (bytes).profileData ().size (), 4);
              });

        test ("standard-defined profile IDs start with 0x7E",
              [&] ()
              {
                  expect (standard.isStandardDefined ());
                  expect (!vendor.isStandardDefined ());
              });
    }
};

static Test_CiProfile testCiProfile;
