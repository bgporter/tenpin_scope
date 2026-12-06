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

class Test_PeSet : public TestSuite
{
public:
    Test_PeSet ()
    : TestSuite ("PE Set", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;

        const auto text = [] (const std::vector<uint8_t>& bytes)
        { return juce::String::fromUTF8 (reinterpret_cast<const char*> (bytes.data ()), static_cast<int> (bytes.size ())); };
        // "Café 🎹": an e with an acute accent (two UTF-8 bytes) and a piano keyboard (four, outside the BMP)
        const auto accented = juce::String::fromUTF8 ("{\"name\":\"Caf\xc3\xa9 \xf0\x9f\x8e\xb9\"}");

        test ("text that is not JSON cannot be sent, and says why",
              [&] ()
              {
                  const auto body = peSetBody ("{\"x\":", PeEncoding::ascii);
                  expect (body.error.isNotEmpty ());
                  expect (body.bytes.empty ());
                  expect (peSetBody ("", PeEncoding::ascii).error.isNotEmpty (), "empty text is not JSON either");
                  expect (peSetBody ("{} junk", PeEncoding::ascii).error.isNotEmpty (), "nothing may follow the value");
                  expect (peSetBody ("{'x':1}", PeEncoding::ascii).error.isNotEmpty (), "strings take double quotes");
                  expect (peSetBody ("[1,]", PeEncoding::ascii).error.isNotEmpty (), "no trailing commas");
                  expect (peSetBody ("01", PeEncoding::ascii).error.isNotEmpty (), "no leading zeros");
                  expect (peSetBody ("\"a\tb\"", PeEncoding::ascii).error.isNotEmpty (), "control characters are escaped");
              });

        test ("JSON goes out as typed, spacing and all",
              [&] ()
              {
                  const auto body = peSetBody ("{ \"x\" : 1 }", PeEncoding::ascii);
                  expect (body.error.isEmpty (), body.error);
                  expectEquals (text (body.bytes), juce::String ("{ \"x\" : 1 }"));
              });

        test ("a value that is not an object or array is JSON too",
              [&] ()
              {
                  expect (peSetBody ("\"Synth Piano\"", PeEncoding::ascii).error.isEmpty ());
                  expect (peSetBody ("42", PeEncoding::ascii).error.isEmpty ());
                  expect (peSetBody ("null", PeEncoding::ascii).error.isEmpty ());
                  expect (peSetBody (" [true, false, -1.5e3, \"\\u00e9\\n\", {}] ", PeEncoding::ascii).error.isEmpty ());
              });

        test ("under ASCII, characters past 7 bits are written as \\u escapes, so the data stays 7-bit and means the same",
              [&] ()
              {
                  const auto body = peSetBody (accented, PeEncoding::ascii);
                  expect (body.error.isEmpty (), body.error);
                  for (const auto b : body.bytes)
                      expect (b < 0x80, "byte " + juce::String (b));
                  expect (text (body.bytes).contains ("\\u00e9"), text (body.bytes));
                  expect (text (body.bytes).contains ("\\ud83c\\udfb9"), "a surrogate pair past the BMP");
                  expectEquals (juce::JSON::parse (text (body.bytes)).getProperty ("name", {}).toString (),
                                juce::JSON::parse (accented).getProperty ("name", {}).toString ());
              });

        test ("under Mcoded7 and zlib the data is the UTF-8 as typed",
              [&] ()
              {
                  for (const auto encoding : { PeEncoding::mcoded7, PeEncoding::zlibMcoded7 })
                  {
                      const auto body = peSetBody (accented, encoding);
                      expect (body.error.isEmpty ());
                      expectEquals (text (body.bytes), accented);
                  }
              });

        test ("each encoding round-trips: what the device decodes is what was typed",
              [&] ()
              {
                  for (const auto* name : { "ASCII", "Mcoded7", "zlib+Mcoded7" })
                  {
                      const auto encoding = peEncodingNamed (name);
                      const auto body     = peSetBody (accented, encoding);
                      const auto header   = peSetHeader ("X-Patch", false, name);
                      auto payload        = PeMessage::make (header.toStdString (), body.bytes, encoding);
                      const PeMessage message { 0, { CiType::peSetPropertyDataInquiry, 2, 0x7F, 1, 2, 3 }, payload };
                      const auto decoded = message.decodedData ();
                      expect (decoded.error.isEmpty (), name);
                      expectEquals (juce::JSON::parse (text (decoded.bytes)).getProperty ("name", {}).toString (),
                                    juce::JSON::parse (accented).getProperty ("name", {}).toString (), name);
                  }
              });

        test ("the header names the resource, says setPartial only for a partial Set, and gives a non-ASCII encoding",
              [&] ()
              {
                  const auto full = juce::JSON::parse (peSetHeader ("ChannelList", false, "ASCII"));
                  expectEquals (full.getProperty ("resource", {}).toString (), juce::String ("ChannelList"));
                  expect (!full.hasProperty ("setPartial"));
                  expect (!full.hasProperty ("mutualEncoding"), "ASCII is the default");

                  const auto partial = juce::JSON::parse (peSetHeader ("X-Patch", true, "Mcoded7"));
                  expect (static_cast<bool> (partial.getProperty ("setPartial", false)));
                  expectEquals (partial.getProperty ("mutualEncoding", {}).toString (), juce::String ("Mcoded7"));
              });

        test ("encodings are known by name, whatever their case",
              [&] ()
              {
                  expect (peEncodingNamed ("ascii") == PeEncoding::ascii);
                  expect (peEncodingNamed ("") == PeEncoding::ascii);
                  expect (peEncodingNamed ("MCODED7") == PeEncoding::mcoded7);
                  expect (peEncodingNamed ("zlib+Mcoded7") == PeEncoding::zlibMcoded7);
                  expect (peEncodingNamed ("gzip") == PeEncoding::unknown);
              });
    }
};

static Test_PeSet test_PeSet;
