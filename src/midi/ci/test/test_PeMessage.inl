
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

#include "ciTestHelpers.h"

class Test_PeMessage : public TestSuite
{
public:
    Test_PeMessage ()
    : TestSuite ("PE Message", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        auto bytesOf = [] (std::string_view s) { return std::vector<uint8_t> (s.begin (), s.end ()); };
        auto str     = [] (std::span<const uint8_t> b) { return std::string (b.begin (), b.end ()); };
        const PeAddress address { CiType::peGetPropertyDataReply, 2, 0x05, 0x0654321, 0x01234567, 9 };

        test ("Mcoded7 matches the spec's example for a short group",
              [&] ()
              {
                  // AAAAaaaa BBBBbbbb CCCCcccc -> 0ABC0000 0AAAaaaa 0BBBbbbb 0CCCcccc
                  const std::vector<uint8_t> in { 0x8A, 0x0B, 0x8C };
                  expect (mcoded7::encode (in) == std::vector<uint8_t> { 0x50, 0x0A, 0x0B, 0x0C });
              });

        test ("Mcoded7 round trips and every encoded byte is 7-bit",
              [&] ()
              {
                  for (size_t length : std::initializer_list<size_t> { 0, 1, 7, 8, 13 })
                  {
                      std::vector<uint8_t> in;
                      for (size_t i = 0; i < length; ++i)
                          in.push_back (static_cast<uint8_t> (0x7B + i * 37));
                      const auto encoded = mcoded7::encode (in);
                      expectEquals ((int) encoded.size (), (int) (length + (length + 6) / 7));
                      for (auto b : encoded)
                          expect (b < 0x80);
                      expect (mcoded7::decode (encoded) == in, "length " + juce::String ((int) length));
                  }
              });

        test ("fields and the uncertain flag are kept in meta",
              [&] ()
              {
                  const auto payload = PeMessage::make ("{}", "", PeEncoding::ascii);
                  const PeMessage m { 3, address, payload, true };
                  expect (m.type == MessageType::propertyExchange);
                  expectEquals (m.group, 3);
                  expectEquals (m.ciType (), CiType::peGetPropertyDataReply);
                  expectEquals (m.messageFormat (), 2);
                  expectEquals (m.deviceId (), 0x05);
                  expectEquals (m.sourceMuid (), 0x0654321);
                  expectEquals (m.destMuid (), 0x01234567);
                  expectEquals (m.requestId (), 9);
                  expect (m.isUncertain ());
                  expect (!PeMessage (3, address, payload).isUncertain ());
              });

        test ("header and body are parsed as JSON",
              [&] ()
              {
                  const auto payload = PeMessage::makePayload (bytesOf (R"({"status":200,"resource":"X"})"),
                                                               bytesOf (R"({"a":[1,2]})"), 3);
                  const PeMessage m { 0, address, payload };
                  expectEquals (m.chunkCount (), 3);
                  expect (str (m.headerData ()) == R"({"status":200,"resource":"X"})");
                  expect (str (m.propertyData ()) == R"({"a":[1,2]})");
                  expectEquals (static_cast<int> (m.header ()["status"]), 200);
                  expectEquals (m.headerProperty ("resource"), juce::String ("X"));
                  expect (m.encoding () == PeEncoding::ascii);
                  expect (m.isJson ());
                  expectEquals (m.body ()["a"].size (), 2);
              });

        test ("a body may be any JSON value",
              [&] ()
              {
                  const auto payload = PeMessage::make ("{}", R"("Synth Piano")");
                  expectEquals (PeMessage (0, address, payload).body ().toString (), juce::String ("Synth Piano"));
              });

        test ("bad JSON reads as void, with the raw text still there",
              [&] ()
              {
                  const auto payload = PeMessage::makePayload (bytesOf ("{status"), bytesOf ("[1,"), 1);
                  const PeMessage m { 0, address, payload };
                  expect (m.header ().isVoid ());
                  expect (m.headerText () == "{status");
                  expect (m.body ().isVoid ());
                  expect (str (m.decodedData ().bytes) == "[1,");
              });

        test ("Mcoded7 property data is decoded",
              [&] ()
              {
                  const std::vector<uint8_t> raw { 0x00, 0xFF, 0x80, 0x7F, 0x10 };
                  const auto payload = PeMessage::make (R"({"mutualEncoding":"Mcoded7","mediaType":"x/y"})", raw,
                                                        PeEncoding::mcoded7);
                  const PeMessage m { 0, address, payload };
                  expect (m.encoding () == PeEncoding::mcoded7);
                  expect (m.propertyData ().size () == 6);
                  const auto decoded = m.decodedData ();
                  expect (decoded.error.isEmpty ());
                  expect (decoded.bytes == raw);
                  expect (!m.isJson ());
                  expect (m.body ().isVoid ());
              });

        test ("zlib+Mcoded7 property data round trips",
              [&] ()
              {
                  std::string json { R"({"list":[)" };
                  for (int i = 0; i < 50; ++i)
                      json += R"({"resource":"ChannelList"},)";
                  json += "1]}";
                  const auto payload =
                      PeMessage::make (R"({"mutualEncoding":"zlib+Mcoded7"})", json, PeEncoding::zlibMcoded7);
                  const PeMessage m { 0, address, payload };
                  expect (m.encoding () == PeEncoding::zlibMcoded7);
                  expect (m.propertyData ().size () < json.size ());
                  for (auto b : m.propertyData ())
                      expect (b < 0x80);
                  const auto decoded = m.decodedData ();
                  expect (decoded.error.isEmpty ());
                  expect (str (decoded.bytes) == json);
                  expectEquals (m.body ()["list"].size (), 51);
              });

        test ("bad zlib data and unknown encodings report an error",
              [&] ()
              {
                  const auto badZlib = PeMessage::makePayload (bytesOf (R"({"mutualEncoding":"zlib+Mcoded7"})"),
                                                               mcoded7::encode (bytesOf ("not zlib")), 1);
                  const auto zlibResult = PeMessage (0, address, badZlib).decodedData ();
                  expect (zlibResult.error.isNotEmpty ());
                  expect (zlibResult.bytes.empty ());

                  const auto unknown = PeMessage::makePayload (bytesOf (R"({"mutualEncoding":"rot13"})"),
                                                               bytesOf ("abc"), 1);
                  const PeMessage m { 0, address, unknown };
                  expect (m.encoding () == PeEncoding::unknown);
                  expect (m.decodedData ().error.contains ("rot13"));
                  expect (m.body ().isVoid ());
              });

        test ("a short payload reads as empty",
              [&] ()
              {
                  const std::vector<uint8_t> shortPayload { 1, 0 };
                  const PeMessage m { 0, address, shortPayload };
                  expect (m.headerData ().empty ());
                  expect (m.propertyData ().empty ());
                  expectEquals (m.chunkCount (), 0);
                  expect (m.header ().isVoid ());
              });

        test ("a header-only message is one chunk, 1 of 1",
              [&] ()
              {
                  const auto payload = PeMessage::make (R"({"resource":"DeviceInfo"})", "");
                  const PeAddress inquiry { CiType::peGetPropertyDataInquiry, 2, CiDeviceId::functionBlock, 1, 2, 4 };
                  const auto chunks = splitPeChunks (PeMessage (0, inquiry, payload), 10);
                  expectEquals ((int) chunks.size (), 1);
                  const auto c = ciView<CiPeGetPropertyDataInquiry> (chunks[0]);
                  expectEquals (c.ciType (), CiType::peGetPropertyDataInquiry);
                  expectEquals (c.requestId (), 4);
                  expect (str (c.headerData ()) == R"({"resource":"DeviceInfo"})");
                  expectEquals (c.numberOfChunks (), 1);
                  expectEquals (c.chunkNumber (), 1);
                  expect (c.propertyData ().empty ());
              });

        test ("property data is split into numbered chunks, header in chunk 1 only",
              [&] ()
              {
                  const auto payload = PeMessage::make (R"({"status":200})", "0123456789abcdefghijk");
                  const auto chunks  = splitPeChunks (PeMessage (0, address, payload), 8);
                  expectEquals ((int) chunks.size (), 3);
                  std::string joined;
                  for (size_t i = 0; i < chunks.size (); ++i)
                  {
                      const auto c = ciView<CiPeGetPropertyDataReply> (chunks[i]);
                      expectEquals (c.deviceId (), 0x05);
                      expectEquals (c.messageFormat (), 2);
                      expectEquals (c.sourceMuid (), 0x0654321);
                      expectEquals (c.destMuid (), 0x01234567);
                      expectEquals (c.requestId (), 9);
                      expectEquals (c.numberOfChunks (), 3);
                      expectEquals (c.chunkNumber (), (int) i + 1);
                      expect (str (c.headerData ()) == (i == 0 ? R"({"status":200})" : ""));
                      joined += str (c.propertyData ());
                  }
                  expect (joined == "0123456789abcdefghijk");
              });

        test ("every PE data type splits and reads back",
              [&] ()
              {
                  for (int type : { CiType::peGetPropertyDataInquiry, CiType::peGetPropertyDataReply,
                                    CiType::peSetPropertyDataInquiry, CiType::peSetPropertyDataReply,
                                    CiType::peSubscriptionInquiry, CiType::peSubscriptionReply, CiType::peNotify })
                  {
                      expect (isPeDataType (type));
                      expect (juce::String (peTypeName (type)).startsWith ("PE "));
                      auto a              = address;
                      a.ciType            = type;
                      const auto payload  = PeMessage::make ("{}", "data");
                      const auto chunks   = splitPeChunks (PeMessage (0, a, payload), 100);
                      const auto c        = ciView<CiPeData> (chunks[0]);
                      expectEquals (c.ciType (), type);
                      expect (str (c.propertyData ()) == "data");
                  }
                  expect (!isPeDataType (CiType::peCapabilitiesInquiry));
                  expect (!isPeDataType (CiType::piCapabilitiesInquiry));
              });
    }
};

static Test_PeMessage testPeMessage;
