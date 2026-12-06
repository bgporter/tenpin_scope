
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

class Test_PeDisplay : public TestSuite
{
public:
    Test_PeDisplay ()
    : TestSuite ("PE Display", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        const PeAddress address { CiType::peGetPropertyDataReply, 2, 0x7F, 0x0654321, 0x01234567, 9 };

        test ("JSON is pretty-printed",
              [&] ()
              {
                  auto payload = PeMessage::make (R"({"status":200})", std::string_view { R"({"a":1,"b":[true]})" });
                  const PeMessage message { 0, address, payload };
                  const auto view = peDataView (message);
                  expect (view.error.isEmpty ());
                  expect (view.text.contains ("\"a\": 1"), view.text);
                  expect (view.text.contains ("\n"));
                  expect (!view.truncated);
                  expectEquals ((int) view.decodedSize, 18);
              });

        test ("JSON that does not parse is shown as it is",
              [&] ()
              {
                  auto payload = PeMessage::make (R"({"status":200})", std::string_view { "{not json" });
                  const PeMessage message { 0, address, payload };
                  expectEquals (peDataView (message).text, juce::String ("{not json"));
              });

        test ("Mcoded7 and zlib+Mcoded7 data is decoded before it is shown",
              [&] ()
              {
                  for (const auto encoding : { PeEncoding::mcoded7, PeEncoding::zlibMcoded7 })
                  {
                      const juce::String name = encoding == PeEncoding::mcoded7 ? "Mcoded7" : "zlib+Mcoded7";
                      auto payload = PeMessage::make ("{\"status\":200,\"mutualEncoding\":\"" + std::string (name.toRawUTF8 ()) + "\"}",
                                                      std::string_view { R"({"name":"Piano"})" }, encoding);
                      const PeMessage message { 0, address, payload };
                      const auto view = peDataView (message);
                      expect (view.error.isEmpty (), name + ": " + view.error);
                      expect (view.text.contains ("\"name\": \"Piano\""), name + ": " + view.text);
                  }
              });

        test ("data that will not decompress says so",
              [&] ()
              {
                  auto payload = PeMessage::make (R"({"status":200,"mutualEncoding":"zlib+Mcoded7"})",
                                                  std::string_view { "\x01\x02" }, PeEncoding::ascii);
                  const PeMessage message { 0, address, payload };
                  const auto view = peDataView (message);
                  expect (view.error.isNotEmpty ());
                  expect (view.text.isEmpty ());
              });

        test ("other media types are a hex dump",
              [&] ()
              {
                  const std::vector<uint8_t> bytes { 0x00, 0x41, 0x7F, 0x10 };
                  auto payload = PeMessage::make (R"({"status":200,"mediaType":"application/octet-stream"})", bytes,
                                                  PeEncoding::ascii);
                  const PeMessage message { 0, address, payload };
                  const auto view = peDataView (message);
                  expect (view.text.startsWith ("00000000  00 41 7F 10"), view.text);
                  expect (view.text.contains (".A.."), view.text);
              });

        test ("a large property is cut off and says so",
              [&] ()
              {
                  const std::string body (5000, 'x');
                  auto payload = PeMessage::make (R"({"status":200,"mediaType":"text/plain"})", body);
                  const PeMessage message { 0, address, payload };
                  const auto view = peDataView (message, 1000);
                  expectEquals (view.text.length (), 1000);
                  expect (view.truncated);
                  expectEquals ((int) view.decodedSize, 5000);

                  const std::vector<uint8_t> bytes (5000, 0x55);
                  auto binary = PeMessage::make (R"({"status":200,"mediaType":"application/octet-stream"})", bytes,
                                                 PeEncoding::ascii);
                  const PeMessage binaryMessage { 0, address, binary };
                  const auto dump = peDataView (binaryMessage, 1000);
                  expect (dump.truncated);
                  expect (dump.text.length () < 1100);
              });
    }
};

static Test_PeDisplay testPeDisplay;
