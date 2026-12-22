// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "ciTestHelpers.h"

class Test_CiPropertyExchange : public TestSuite
{
public:
    Test_CiPropertyExchange ()
    : TestSuite ("CI Property Exchange", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        const int srcMuid = 0x0654321;
        const int dstMuid = 0x01234567;
        const std::string header { R"({"resource":"DeviceInfo"})" };
        const std::string body { R"({"name":"x"})" };
        auto tail = [] (const std::vector<uint8_t>& b) { return std::vector<uint8_t> (b.begin () + 13, b.end ()); };
        auto str  = [] (std::span<const uint8_t> b) { return std::string (b.begin (), b.end ()); };

        test ("capabilities: version bytes only at format 2",
              [&] ()
              {
                  const auto v1 = CiPeCapabilitiesInquiry::make (1, srcMuid, dstMuid, 4, 0, 1);
                  expect (tail (v1) == std::vector<uint8_t> { 0x04 });
                  const auto m1 = ciView<CiPeCapabilitiesInquiry> (v1);
                  expectEquals (m1.simultaneousRequests (), 4);
                  expect (!m1.hasVersion ());

                  const auto v2 = CiPeCapabilitiesReply::make (2, srcMuid, dstMuid, 2, 0, 1);
                  expect (tail (v2) == std::vector<uint8_t> { 0x02, 0x00, 0x01 });
                  const auto m2 = ciView<CiPeCapabilitiesReply> (v2);
                  expectEquals (m2.ciType (), CiType::peCapabilitiesReply);
                  expect (m2.hasVersion ());
                  expectEquals (m2.majorVersion (), 0);
                  expectEquals (m2.minorVersion (), 1);
              });

        test ("get inquiry wire layout: fixed chunk fields, no property data",
              [&] ()
              {
                  const std::string h { "{}" };
                  const auto bytes = CiPeGetPropertyDataInquiry::make (1, srcMuid, dstMuid, 3, h);
                  expect (tail (bytes) == std::vector<uint8_t> { 0x03, 0x02, 0x00, '{', '}', 0x01, 0x00, 0x01, 0x00, 0x00, 0x00 });
                  const auto m = ciView<CiPeGetPropertyDataInquiry> (bytes);
                  expectEquals (m.ciType (), CiType::peGetPropertyDataInquiry);
                  expectEquals (m.requestId (), 3);
                  expect (str (m.headerData ()) == h);
                  expectEquals (m.numberOfChunks (), 1);
                  expectEquals (m.chunkNumber (), 1);
                  expect (m.propertyData ().empty ());
              });

        test ("get reply: chunk fields and property data",
              [&] ()
              {
                  const auto bytes = CiPeGetPropertyDataReply::make (1, srcMuid, dstMuid, 7, header, 256, 2, body);
                  const size_t chunkAt = 16 + header.size ();
                  expect (std::vector<uint8_t> (bytes.begin () + (long) chunkAt, bytes.begin () + (long) chunkAt + 6)
                          == std::vector<uint8_t> { 0x00, 0x02, 0x02, 0x00, (uint8_t) body.size (), 0x00 });
                  const auto m = ciView<CiPeGetPropertyDataReply> (bytes);
                  expectEquals (m.requestId (), 7);
                  expect (str (m.headerData ()) == header);
                  expectEquals (m.numberOfChunks (), 256);
                  expectEquals (m.chunkNumber (), 2);
                  expect (str (m.propertyData ()) == body);
              });

        test ("set inquiry and reply",
              [&] ()
              {
                  const auto inquiry = CiPeSetPropertyDataInquiry::make (1, srcMuid, dstMuid, 1, header, 1, 1, body);
                  expect (str (ciView<CiPeSetPropertyDataInquiry> (inquiry).propertyData ()) == body);
                  const auto reply = CiPeSetPropertyDataReply::make (1, srcMuid, dstMuid, 1, R"({"status":200})");
                  const auto r     = ciView<CiPeSetPropertyDataReply> (reply);
                  expectEquals (r.ciType (), CiType::peSetPropertyDataReply);
                  expect (str (r.headerData ()) == R"({"status":200})");
                  expectEquals (r.numberOfChunks (), 1);
                  expect (r.propertyData ().empty ());
              });

        test ("subscription and notify",
              [&] ()
              {
                  const auto sub    = CiPeSubscriptionInquiry::make (1, srcMuid, dstMuid, 4, header, 1, 1, body);
                  const auto reply  = CiPeSubscriptionReply::make (1, srcMuid, dstMuid, 4, header, 1, 1, {});
                  const auto notify = CiPeNotify::make (1, srcMuid, dstMuid, 4, header, 1, 1, {});
                  expectEquals (ciView<CiPeSubscriptionInquiry> (sub).ciType (), CiType::peSubscriptionInquiry);
                  expect (str (ciView<CiPeSubscriptionInquiry> (sub).propertyData ()) == body);
                  expectEquals (ciView<CiPeSubscriptionReply> (reply).ciType (), CiType::peSubscriptionReply);
                  expectEquals (ciView<CiPeNotify> (notify).ciType (), CiType::peNotify);
                  expectEquals (ciView<CiPeNotify> (notify).requestId (), 4);
              });

        test ("a header length past the end is clamped",
              [&] ()
              {
                  auto bytes = CiPeGetPropertyDataInquiry::make (1, srcMuid, dstMuid, 3, header);
                  bytes.resize (20);
                  const auto m = ciView<CiPeGetPropertyDataInquiry> (bytes);
                  expectEquals ((int) m.headerData ().size (), 4);
                  expectEquals (m.numberOfChunks (), 0);
                  expect (m.propertyData ().empty ());
              });
    }
};

static Test_CiPropertyExchange testCiPropertyExchange;
