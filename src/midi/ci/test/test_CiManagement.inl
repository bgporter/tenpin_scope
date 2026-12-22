// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "ciTestHelpers.h"

class Test_CiManagement : public TestSuite
{
public:
    Test_CiManagement ()
    : TestSuite ("CI Management", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        const int srcMuid = 0x0654321;
        const int dstMuid = 0x01234567;

        test ("ACK wire layout",
              [&] ()
              {
                  const auto bytes = CiAck::make (1, srcMuid, dstMuid, CiType::peSetPropertyDataInquiry,
                                                  CiAckStatus::timeout, 5, { 1, 2, 3, 4, 5 }, "ok");
                  const std::vector<uint8_t> expected { 0x7E, 0x7F, 0x0D, 0x7D, 0x01, 0x21, 0x06, 0x15, 0x03,
                                                        0x67, 0x0A, 0x0D, 0x09, 0x36, 0x10, 0x05, 0x01, 0x02,
                                                        0x03, 0x04, 0x05, 0x02, 0x00, 'o',  'k' };
                  expect (bytes == expected);
              });

        test ("ACK and NAK fields read back",
              [&] ()
              {
                  const auto bytes = CiNak::make (1, srcMuid, dstMuid, CiType::profileSetOn,
                                                  CiNakStatus::profileNotSupported, 0, { 9, 8, 7, 6, 5 },
                                                  "no such\nprofile\x01");
                  const auto m = ciView<CiNak> (bytes);
                  expectEquals (m.ciType (), CiType::nak);
                  expectEquals (m.sourceMuid (), srcMuid);
                  expectEquals (m.destMuid (), dstMuid);
                  expectEquals (m.originalSubId (), CiType::profileSetOn);
                  expectEquals (m.statusCode (), CiNakStatus::profileNotSupported);
                  expectEquals (m.statusData (), 0);
                  expectEquals (m.detail (0), 9);
                  expectEquals (m.detail (4), 5);
                  // control characters other than line feed are dropped
                  expect (m.messageText () == "no such\nprofile");
              });

        test ("a text length of 128 is two 7-bit bytes",
              [&] ()
              {
                  const std::string text (128, 'x');
                  const auto bytes = CiAck::make (1, srcMuid, dstMuid, 0, 0, 0, {}, text);
                  expectEquals ((int) bytes[21], 0x00);
                  expectEquals ((int) bytes[22], 0x01);
                  expectEquals ((int) ciView<CiAck> (bytes).messageText ().size (), 128);
              });

        test ("endpoint inquiry and reply",
              [&] ()
              {
                  const auto inquiry = CiEndpointInquiry::make (1, srcMuid, dstMuid, 0);
                  expectEquals ((int) inquiry.size (), 14);
                  expectEquals (ciView<CiEndpointInquiry> (inquiry).status (), 0);

                  const auto reply = CiEndpointReply::make (1, srcMuid, dstMuid, 0, "SN-1234");
                  const std::vector<uint8_t> tail { 0x00, 0x07, 0x00, 'S', 'N', '-', '1', '2', '3', '4' };
                  expect (std::vector<uint8_t> (reply.begin () + 13, reply.end ()) == tail);
                  const auto m = ciView<CiEndpointReply> (reply);
                  expectEquals (m.ciType (), CiType::endpointReply);
                  expect (m.productInstanceId () == "SN-1234");
              });

        test ("endpoint reply drops unprintable characters and keeps at most 42",
              [&] ()
              {
                  const auto bytes = CiEndpointReply::make (1, srcMuid, dstMuid, 0, std::string (50, 'a') + "\x01");
                  expectEquals ((int) ciView<CiEndpointReply> (bytes).productInstanceId ().size (), 42);
                  const auto withControl = CiEndpointReply::make (1, srcMuid, dstMuid, 0, "a\x01" "b");
                  expect (ciView<CiEndpointReply> (withControl).productInstanceId () == "ab");
              });

        test ("invalidate MUID goes to broadcast and carries the target",
              [&] ()
              {
                  const auto bytes = CiInvalidateMuid::make (1, srcMuid, dstMuid);
                  const std::vector<uint8_t> tail { 0x7F, 0x7F, 0x7F, 0x7F, 0x67, 0x0A, 0x0D, 0x09 };
                  expect (std::vector<uint8_t> (bytes.begin () + 9, bytes.end ()) == tail);
                  const auto m = ciView<CiInvalidateMuid> (bytes);
                  expectEquals (m.ciType (), CiType::invalidateMuid);
                  expect (m.isBroadcast ());
                  expectEquals (m.targetMuid (), dstMuid);
              });
    }
};

static Test_CiManagement testCiManagement;
