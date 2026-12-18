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

#include "midi/check/ciCheck.h"
#include "midi/ci/processInquiry.h"
#include "midi/ci/propertyExchange.h"

class Test_CiResponder : public TestSuite
{
public:
    Test_CiResponder ()
    : TestSuite ("CiResponder", "controller")
    {
    }

    static constexpr int us { 0x01020304 };
    static constexpr int them { 0x00405060 };

    /// The answer to these bytes, arriving on this group.
    CiResponder::Answer answer (const std::vector<uint8_t>& bytes, int group = 0)
    {
        bytesHeld = bytes;
        return CiResponder {}.answer ({ scope::MessageType::ci, group, bytesHeld }, us);
    }

    /// The one reply, read as a CI message (its bytes stay in \c replyHeld).
    scope::CiMessage onlyReply (const CiResponder::Answer& a)
    {
        expectEquals ((int) a.replies.size (), 1, "one reply");
        replyHeld = a.replies.empty () ? std::vector<uint8_t> {} : a.replies.front ().bytes;
        const scope::Message reply { scope::MessageType::ci, a.replies.empty () ? 0 : a.replies.front ().group, replyHeld };
        for (const auto& problem : scope::ciSpecProblems (reply))
            expect (false, "the app's reply: " + problem.cited ());
        return scope::CiMessage { reply };
    }

    /// A Discovery from them, to everyone, on Output Path 3.
    static std::vector<uint8_t> discovery (int source = them, scope::CiDeviceIdentity identity = {})
    {
        return scope::CiDiscoveryInquiry::make (2, source, identity, 0, 512, 3);
    }

    /// Checks that these bytes, on group 4, get a NAK with this status for this message type, carrying back the
    /// Device ID and these detail bytes.
    void expectNak (const std::vector<uint8_t>& bytes, int status, const scope::CiAckNak::Details& details = {})
    {
        const scope::CiMessage inquiry { scope::Message { scope::MessageType::ci, 4, bytes } };
        const auto a = answer (bytes, 4);
        const scope::CiNak nak { onlyReply (a) };
        expectEquals (nak.ciType (), scope::CiType::nak);
        expectEquals (nak.originalSubId (), inquiry.ciType ());
        expectEquals (nak.statusCode (), status);
        expectEquals (nak.deviceId (), inquiry.deviceId (), "the inquiry's Device ID");
        expectEquals (a.replies.empty () ? -1 : a.replies.front ().group, 4, "the inquiry's group");
        expectEquals (nak.sourceMuid (), us);
        expectEquals (nak.destMuid (), them);
        expectEquals (nak.messageFormat (), 2);
        for (int i = 0; i < 5; ++i)
            expectEquals (nak.detail (i), (int) details[(size_t) i], "detail byte " + juce::String (i));
    }

    std::vector<uint8_t> bytesHeld;
    std::vector<uint8_t> replyHeld;

    void runTest () override
    {
        using namespace scope;

        test ("the app's identity is 00 03 06, family 1, model 1, and the version as the software revision",
              [&] ()
              {
                  const auto id = appIdentity ("1.12.3");
                  expect (id.manufacturer == std::array<uint8_t, 3> { 0x00, 0x03, 0x06 });
                  expectEquals (id.family, 1);
                  expectEquals (id.model, 1);
                  expect (id.revision == std::array<uint8_t, 4> { 1, 12, 3, 0 });
                  expect (appIdentity ("200.0.0").revision[0] == 127, "each byte is 7 bits");
                  const auto self = appDescription ();
                  expectEquals (self.categories, 0);
                  expectEquals (self.maxSysex, 512);
                  expectEquals (self.format, 2);
              });

        test ("a Discovery to everyone gets a Reply to Discovery to its sender, on its group, with its Output Path ID",
              [&] ()
              {
                  const auto a = answer (discovery (), 5);
                  const CiDiscoveryReply reply { onlyReply (a) };
                  expectEquals (reply.ciType (), CiType::discoveryReply);
                  expectEquals (a.replies.front ().group, 5);
                  expectEquals (reply.sourceMuid (), us);
                  expectEquals (reply.destMuid (), them);
                  expectEquals (reply.messageFormat (), 2);
                  expect (reply.identity ().manufacturer == appIdentity ().manufacturer);
                  expect (reply.identity ().revision == appIdentity ().revision);
                  expectEquals (reply.ciCategories (), 0);
                  expectEquals (reply.maxSysexSize (), 512);
                  expectEquals (reply.outputPathId (), 3);
                  expectEquals (reply.functionBlock (), 0x7F, "the app declares no Function Blocks");
                  expect (a.deviceDiscovery, "a device's own Discovery");
                  expect (!a.renewMuid);
              });

        test ("on the app's own endpoint, the Reply to Discovery names its Function Block 0",
              [&] ()
              {
                  bytesHeld = discovery ();
                  const auto a = CiResponder {}.answer ({ MessageType::ci, 0, bytesHeld }, us, 0);
                  const CiDiscoveryReply reply { onlyReply (a) };
                  expectEquals (reply.functionBlock (), 0);
              });

        test ("a Discovery from a device with our MUID is a collision: it is invalidated, and the app takes a new MUID",
              [&] ()
              {
                  const auto a = answer (discovery (us), 2);
                  const CiInvalidateMuid invalidate { onlyReply (a) };
                  expectEquals (invalidate.ciType (), CiType::invalidateMuid);
                  expect (invalidate.isBroadcast ());
                  expectEquals (invalidate.targetMuid (), us);
                  expectEquals (a.replies.front ().group, 2);
                  expect (a.renewMuid);
                  expect (!a.deviceDiscovery);
              });

        test ("our own Discovery handed back (our MUID and our identity) is an echo, and is ignored",
              [&] ()
              {
                  const auto self = appDescription ();
                  const auto a    = answer (CiDiscoveryInquiry::make (2, us, self.identity, self.categories, self.maxSysex));
                  expect (a.replies.empty ());
                  expect (!a.renewMuid);
                  expect (!a.deviceDiscovery);
              });

        test ("a Reply to Discovery to us that carries our MUID is a collision too",
              [&] ()
              {
                  const auto a = answer (CiDiscoveryReply::make (2, us, us, {}, 0, 512));
                  expectEquals (CiInvalidateMuid { onlyReply (a) }.targetMuid (), us);
                  expect (a.renewMuid);
                  expect (answer (CiDiscoveryReply::make (2, them, us, {}, 0, 512)).replies.empty (),
                          "an ordinary reply is the conversation's to read");
              });

        test ("an Invalidate MUID for our MUID gets no reply, and the app takes a new MUID",
              [&] ()
              {
                  const auto a = answer (CiInvalidateMuid::make (2, them, us));
                  expect (a.replies.empty ());
                  expect (a.renewMuid);
                  expect (!a.deviceLeft);
              });

        test ("an Invalidate MUID for another device's MUID gets no reply: that device has left MIDI-CI",
              [&] ()
              {
                  const auto a = answer (CiInvalidateMuid::make (2, them, them));
                  expect (a.replies.empty ());
                  expect (!a.renewMuid);
                  expect (a.deviceLeft == std::optional<int> { them });
                  expect (answer (CiInvalidateMuid::make (2, us, us)).renewMuid,
                          "one from a device that collided with us, so it has our MUID too");
              });

        test ("a Profile Inquiry gets a Reply to Profile Inquiry listing no profiles, at its Device ID",
              [&] ()
              {
                  auto bytes = CiProfileInquiry::make (2, them, us);
                  bytes[1]   = 0x03; // channel 4
                  const auto a = answer (bytes, 6);
                  const CiProfileInquiryReply reply { onlyReply (a) };
                  expectEquals (reply.ciType (), CiType::profileInquiryReply);
                  expectEquals (reply.deviceId (), 0x03);
                  expectEquals (a.replies.front ().group, 6);
                  expectEquals (reply.destMuid (), them);
                  expectEquals (reply.enabledCount (), 0);
                  expectEquals (reply.disabledCount (), 0);
              });

        test ("Profile messages other than the inquiry get a NAK, message not supported, with the Profile ID",
              [&] ()
              {
                  const ProfileId id { 0x7E, 0x01, 0x02, 0x03, 0x04 };
                  const CiAckNak::Details details { 0x7E, 0x01, 0x02, 0x03, 0x04 };
                  expectNak (CiProfileSetOn::make (2, them, us, id, 1, 0x05), CiNakStatus::messageNotSupported, details);
                  expectNak (CiProfileSetOff::make (2, them, us, id, CiDeviceId::group), CiNakStatus::messageNotSupported, details);
                  expectNak (CiProfileDetailsInquiry::make (2, them, us, id, 0), CiNakStatus::messageNotSupported, details);
              });

        test ("Property Exchange inquiries get a NAK, message not supported, with the request ID and chunk number",
              [&] ()
              {
                  expectNak (CiPeCapabilitiesInquiry::make (2, them, us, 1, 1, 0), CiNakStatus::messageNotSupported);
                  expectNak (CiPeGetPropertyDataInquiry::make (2, them, us, 9, R"({"resource":"DeviceInfo"})"),
                             CiNakStatus::messageNotSupported, { 9, 1, 0, 0, 0 });
                  expectNak (CiPeSetPropertyDataInquiry::make (2, them, us, 10, R"({"resource":"X"})", 200, 130, {}),
                             CiNakStatus::messageNotSupported, { 10, 2, 1, 0, 0 });
                  expectNak (CiPeSubscriptionInquiry::make (2, them, us, 11, R"({"command":"start","resource":"X"})", 1, 1, {}),
                             CiNakStatus::messageNotSupported, { 11, 1, 0, 0, 0 });
              });

        test ("Process Inquiry inquiries get a NAK, message not supported",
              [&] ()
              {
                  expectNak (CiPiCapabilitiesInquiry::make (2, them, us), CiNakStatus::messageNotSupported);
                  expectNak (CiPiMessageReportInquiry::make (2, them, us, 0x02, 1, {}), CiNakStatus::messageNotSupported);
              });

        test ("without a Product Instance ID, Inquiry: Endpoint Information gets a NAK, message not supported",
              [&] () { expectNak (CiEndpointInquiry::make (2, them, us, 0), CiNakStatus::messageNotSupported); });

        test ("with a Product Instance ID, Inquiry: Endpoint Information gets a Reply carrying it (MIDI-CI 5.8)",
              [&] ()
              {
                  auto self              = appDescription ();
                  self.productInstanceId = "0123456789ABCDEF";
                  bytesHeld              = CiEndpointInquiry::make (2, them, us, 0);
                  const auto a = CiResponder { self }.answer ({ MessageType::ci, 6, bytesHeld }, us);
                  const CiEndpointReply reply { onlyReply (a) };
                  expectEquals (reply.ciType (), CiType::endpointReply);
                  expectEquals (a.replies.front ().group, 6);
                  expectEquals (reply.sourceMuid (), us);
                  expectEquals (reply.destMuid (), them);
                  expectEquals (reply.status (), 0);
                  expectEquals (juce::String (reply.productInstanceId ()), juce::String ("0123456789ABCDEF"));
              });

        test ("with a Product Instance ID, an Endpoint Information status it does not know still gets a NAK",
              [&] ()
              {
                  auto self              = appDescription ();
                  self.productInstanceId = "0123456789ABCDEF";
                  bytesHeld              = CiEndpointInquiry::make (2, them, us, 5);
                  const CiNak nak { onlyReply (CiResponder { self }.answer ({ MessageType::ci, 0, bytesHeld }, us)) };
                  expectEquals (nak.ciType (), CiType::nak);
                  expectEquals (nak.statusCode (), (int) CiNakStatus::messageNotSupported);
              });

        test ("an unknown message in a defined category gets a NAK, message not supported",
              [&] ()
              {
                  expectNak (CiWriter { 0x2A, 2, them, us }.take (), CiNakStatus::messageNotSupported);
                  expectNak (CiWriter { 0x45, 2, them, us }.take (), CiNakStatus::messageNotSupported);
                  expect (answer (CiWriter { 0x55, 2, them, us }.take ()).replies.empty (), "a reserved category is not answered");
              });

        test ("a message to us with reserved bits set in its format gets a NAK, version not supported",
              [&] ()
              {
                  expectNak (CiProfileInquiry::make (0x22, them, us), CiNakStatus::versionNotSupported);
                  auto discoveryBytes = discovery ();
                  discoveryBytes[4]   = 0x42;
                  expectNak (discoveryBytes, CiNakStatus::versionNotSupported);
              });

        test ("a malformed message to us gets a NAK, message was malformed",
              [&] ()
              {
                  auto shortDiscovery = discovery ();
                  shortDiscovery.resize (20);
                  expectNak (shortDiscovery, CiNakStatus::malformed);
                  auto shortSet = CiProfileSetOn::make (2, them, us, {}, 1);
                  shortSet.resize (15);
                  expectNak (shortSet, CiNakStatus::malformed);
                  auto shortGet = CiPeGetPropertyDataInquiry::make (2, them, us, 9, R"({"resource":"DeviceInfo"})");
                  shortGet.resize (20);
                  expectNak (shortGet, CiNakStatus::malformed, { 9, 0, 0, 0, 0 });
              });

        test ("replies, reports, ACKs and NAKs are never answered",
              [&] ()
              {
                  const std::vector<std::vector<uint8_t>> never {
                      CiProfileInquiryReply::make (2, them, us, {}, {}),
                      CiProfileEnabled::make (2, them, {}, 1, 0),
                      CiPeCapabilitiesReply::make (2, them, us, 1, 1, 0),
                      CiPeGetPropertyDataReply::make (2, them, us, 1, R"({"status":200})", 1, 1, {}),
                      CiPeSetPropertyDataReply::make (2, them, us, 1, R"({"status":200})"),
                      CiPeSubscriptionReply::make (2, them, us, 1, R"({"status":200})", 1, 1, {}),
                      CiPiCapabilitiesReply::make (2, them, us, 0),
                      CiEndpointReply::make (2, them, us, 0, "X"),
                      CiAck::make (2, them, us, 0x34, 0, 0, {}, ""),
                      CiNak::make (2, them, us, 0x34, 1, 0, {}, ""),
                  };
                  for (const auto& bytes : never)
                      expect (answer (bytes).replies.empty (), "type " + juce::String::toHexString ((int) bytes[3]));
              });

        test ("messages to another MUID, and broadcasts other than Discovery and Invalidate MUID, are never answered",
              [&] ()
              {
                  expect (answer (CiProfileInquiry::make (2, them, us + 1)).replies.empty ());
                  expect (answer (CiPeCapabilitiesInquiry::make (2, them, us + 1, 1, 1, 0)).replies.empty ());
                  expect (answer (CiProfileInquiry::make (2, them, ciBroadcastMuid)).replies.empty ());
                  expect (answer (CiProfileInquiry::make (0x22, them, us + 1)).replies.empty (),
                          "not even one with reserved bits");
              });

        test ("a Subscription message whose header is not JSON is malformed",
              [&] ()
              {
                  expectNak (CiPeSubscriptionInquiry::make (2, them, us, 12, "not json", 1, 1, {}), CiNakStatus::malformed,
                             { 12, 1, 0, 0, 0 });
              });

        test ("a device's Subscription message about one of our subscriptions is left to the conversation",
              [&] ()
              {
                  for (const char* header : { R"({"command":"full","subscribeId":"s1"})", R"({"command":"partial","subscribeId":"s1"})",
                                              R"({"command":"notify","subscribeId":"s1"})", R"({"command":"end","subscribeId":"s1"})" })
                      expect (answer (CiPeSubscriptionInquiry::make (2, them, us, 3, header, 1, 1, {})).replies.empty (), header);
              });
    }
};

static Test_CiResponder test_CiResponder;
