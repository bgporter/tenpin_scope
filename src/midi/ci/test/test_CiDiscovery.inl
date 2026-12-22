// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "ciTestHelpers.h"

class Test_CiDiscovery : public TestSuite
{
public:
    Test_CiDiscovery ()
    : TestSuite ("CI Discovery", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        const int srcMuid = 0x0654321;
        const int dstMuid = 0x01234567;
        const CiDeviceIdentity identity { { 0x41, 0x00, 0x00 }, 0x42, 0x12, { 1, 2, 3, 4 } };
        const int categories = CiCategory::profileConfiguration | CiCategory::propertyExchange;

        test ("inquiry wire layout, format 1",
              [&] ()
              {
                  const auto bytes = CiDiscoveryInquiry::make (1, srcMuid, identity, categories, 512);
                  const std::vector<uint8_t> expected {
                      0x7E, 0x7F, 0x0D, 0x70, 0x01,           // header
                      0x21, 0x06, 0x15, 0x03,                 // source MUID, LSB first
                      0x7F, 0x7F, 0x7F, 0x7F,                 // broadcast
                      0x41, 0x00, 0x00, 0x42, 0x00, 0x12, 0x00, // manufacturer, family, model
                      0x01, 0x02, 0x03, 0x04, 0x0C,           // revision, categories
                      0x00, 0x04, 0x00, 0x00                  // max sysex size 512
                  };
                  expect (bytes == expected);
              });

        test ("inquiry fields read back",
              [&] ()
              {
                  const auto bytes = CiDiscoveryInquiry::make (1, srcMuid, identity, categories, 512);
                  const auto m     = ciView<CiDiscoveryInquiry> (bytes);
                  expectEquals (m.ciType (), CiType::discoveryInquiry);
                  expectEquals (m.deviceId (), CiDeviceId::functionBlock);
                  expectEquals (m.messageFormat (), 1);
                  expectEquals (m.sourceMuid (), srcMuid);
                  expect (m.isBroadcast ());
                  const auto id = m.identity ();
                  expect (id.manufacturer == identity.manufacturer);
                  expectEquals (id.family, 0x42);
                  expectEquals (id.model, 0x12);
                  expect (id.revision == identity.revision);
                  expectEquals (m.ciCategories (), categories);
                  expectEquals (m.maxSysexSize (), 512);
                  expect (!m.hasOutputPathId ());
                  expect (m.extraData ().empty ());
              });

        test ("format 2 adds the output path ID",
              [&] ()
              {
                  const auto v1 = CiDiscoveryInquiry::make (1, srcMuid, identity, categories, 512, 5);
                  const auto v2 = CiDiscoveryInquiry::make (2, srcMuid, identity, categories, 512, 5);
                  expectEquals ((int) v1.size (), 29);
                  expectEquals ((int) v2.size (), 30);
                  const auto m = ciView<CiDiscoveryInquiry> (v2);
                  expect (m.hasOutputPathId ());
                  expectEquals (m.outputPathId (), 5);
              });

        test ("reply: format 2 adds output path ID and function block",
              [&] ()
              {
                  const auto v1 = CiDiscoveryReply::make (1, srcMuid, dstMuid, identity, categories, 1024, 3, 7);
                  expectEquals ((int) v1.size (), 29);
                  const auto bytes = CiDiscoveryReply::make (2, srcMuid, dstMuid, identity, categories, 1024, 3, 7);
                  expectEquals ((int) bytes.size (), 31);
                  const auto m = ciView<CiDiscoveryReply> (bytes);
                  expectEquals (m.ciType (), CiType::discoveryReply);
                  expectEquals (m.destMuid (), dstMuid);
                  expectEquals (m.maxSysexSize (), 1024);
                  expectEquals (m.outputPathId (), 3);
                  expect (m.hasFunctionBlock ());
                  expectEquals (m.functionBlock (), 7);
              });

        test ("bytes past the known fields are extra data",
              [&] ()
              {
                  auto bytes = CiDiscoveryReply::make (2, srcMuid, dstMuid, identity, categories, 1024, 3, 7);
                  bytes.push_back (0x11);
                  bytes.push_back (0x22);
                  const auto extra = ciView<CiDiscoveryReply> (bytes).extraData ();
                  expect (std::vector<uint8_t> (extra.begin (), extra.end ()) == std::vector<uint8_t> { 0x11, 0x22 });
              });

        test ("a truncated message reads zeros",
              [&] ()
              {
                  auto bytes = CiDiscoveryInquiry::make (1, srcMuid, identity, categories, 512);
                  bytes.resize (20);
                  const auto m = ciView<CiDiscoveryInquiry> (bytes);
                  expectEquals (m.sourceMuid (), srcMuid);
                  expectEquals (m.maxSysexSize (), 0);
              });
    }
};

static Test_CiDiscovery testCiDiscovery;
