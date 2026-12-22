// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "ciTestHelpers.h"

class Test_CiProcessInquiry : public TestSuite
{
public:
    Test_CiProcessInquiry ()
    : TestSuite ("CI Process Inquiry", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        const int srcMuid = 0x0654321;
        const int dstMuid = 0x01234567;

        test ("capabilities inquiry is the header only, to the function block",
              [&] ()
              {
                  const auto bytes = CiPiCapabilitiesInquiry::make (1, srcMuid, dstMuid);
                  expectEquals ((int) bytes.size (), (int) ciHeaderSize);
                  const auto m = ciView<CiPiCapabilitiesInquiry> (bytes);
                  expectEquals (m.ciType (), CiType::piCapabilitiesInquiry);
                  expectEquals (m.deviceId (), CiDeviceId::functionBlock);
                  expectEquals (m.sourceMuid (), srcMuid);
                  expectEquals (m.destMuid (), dstMuid);
              });

        test ("capabilities reply carries the features bitmap, reserved bits included",
              [&] ()
              {
                  const auto bytes = CiPiCapabilitiesReply::make (1, srcMuid, dstMuid, CiPiFeature::messageReport);
                  expectEquals ((int) bytes.size (), (int) ciHeaderSize + 1);
                  expectEquals ((int) bytes[13], 0x01);
                  const auto m = ciView<CiPiCapabilitiesReply> (bytes);
                  expectEquals (m.ciType (), CiType::piCapabilitiesReply);
                  expectEquals (m.features (), CiPiFeature::messageReport);

                  const auto reserved = CiPiCapabilitiesReply::make (1, srcMuid, dstMuid, 0x41);
                  expectEquals (ciView<CiPiCapabilitiesReply> (reserved).features (), 0x41);
              });

        test ("message report inquiry wire layout",
              [&] ()
              {
                  const CiPiMessageBitmaps b { CiPiSystem::songPosition, 0,
                                               CiPiChannel::controlChange | CiPiChannel::programChange,
                                               CiPiNote::notes };
                  const auto bytes =
                      CiPiMessageReportInquiry::make (1, srcMuid, dstMuid, 0x00, CiPiDataControl::nonDefault, b);
                  const std::vector<uint8_t> tail { 0x01, 0x02, 0x00, 0x12, 0x01 };
                  expect (std::vector<uint8_t> (bytes.begin () + 13, bytes.end ()) == tail);

                  const auto m = ciView<CiPiMessageReportInquiry> (bytes);
                  expectEquals (m.ciType (), CiType::piMessageReportInquiry);
                  expectEquals (m.deviceId (), 0x00);
                  expectEquals (m.dataControl (), CiPiDataControl::nonDefault);
                  expect (m.bitmaps () == b);
              });

        test ("message report reply carries the bitmaps right after the header",
              [&] ()
              {
                  const CiPiMessageBitmaps b { 0, 0, CiPiChannel::controlChange | CiPiChannel::programChange, 0 };
                  const auto bytes = CiPiMessageReportReply::make (1, srcMuid, dstMuid, CiDeviceId::group, b);
                  const std::vector<uint8_t> tail { 0x00, 0x00, 0x12, 0x00 };
                  expect (std::vector<uint8_t> (bytes.begin () + 13, bytes.end ()) == tail);

                  const auto m = ciView<CiPiMessageReportReply> (bytes);
                  expectEquals (m.ciType (), CiType::piMessageReportReply);
                  expectEquals (m.deviceId (), CiDeviceId::group);
                  expect (m.bitmaps () == b);
              });

        test ("reserved bits and a non-zero reserved byte survive the round trip",
              [&] ()
              {
                  const CiPiMessageBitmaps b { 0x41, 0x05, 0x40, 0x60 };
                  const auto inquiry = CiPiMessageReportInquiry::make (1, srcMuid, dstMuid, CiDeviceId::functionBlock,
                                                                       0x10, b);
                  const auto mi      = ciView<CiPiMessageReportInquiry> (inquiry);
                  expectEquals (mi.dataControl (), 0x10);
                  expect (mi.bitmaps () == b);

                  const auto reply = CiPiMessageReportReply::make (1, srcMuid, dstMuid, CiDeviceId::functionBlock, b);
                  expect (ciView<CiPiMessageReportReply> (reply).bitmaps () == b);
              });

        test ("message report end is the header only, with the device ID",
              [&] ()
              {
                  const auto bytes = CiPiMessageReportEnd::make (1, srcMuid, dstMuid, 0x03);
                  expectEquals ((int) bytes.size (), (int) ciHeaderSize);
                  const auto m = ciView<CiPiMessageReportEnd> (bytes);
                  expectEquals (m.ciType (), CiType::piMessageReportEnd);
                  expectEquals (m.deviceId (), 0x03);
              });

        test ("a short message reads its missing fields as 0",
              [&] ()
              {
                  const auto header = CiPiMessageReportEnd::make (1, srcMuid, dstMuid, 0x00);
                  expectEquals (ciView<CiPiCapabilitiesReply> (header).features (), 0);
                  expectEquals (ciView<CiPiMessageReportInquiry> (header).dataControl (), 0);
                  expect (ciView<CiPiMessageReportInquiry> (header).bitmaps () == CiPiMessageBitmaps {});

                  auto truncated = CiPiMessageReportReply::make (1, srcMuid, dstMuid, 0x00, { 0x07, 0, 0x3F, 0x1F });
                  truncated.resize (15);
                  const auto b = ciView<CiPiMessageReportReply> (truncated).bitmaps ();
                  expectEquals (b.system, 0x07);
                  expectEquals (b.channel, 0);
                  expectEquals (b.note, 0);
              });
    }
};

static Test_CiProcessInquiry testCiProcessInquiry;
