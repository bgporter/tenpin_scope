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

class Test_AppEndpointSettings : public TestSuite
{
public:
    Test_AppEndpointSettings ()
    : TestSuite ("AppEndpointSettings", "model")
    {
    }

    void runTest () override
    {
        test ("the endpoint starts unpublished, named 10-Pin Scope, with no Product Instance ID yet", [&] ()
              {
                  cello::Object root { "Root", nullptr };
                  AppEndpointSettings settings { root };
                  expect (!settings.publish.get ());
                  expectEquals (settings.name.get (), juce::String ("10-Pin Scope"));
                  expect (settings.productInstanceId.get ().isEmpty ());
              });

        test ("it can be renamed only while publishing is off", [&] ()
              {
                  cello::Object root { "Root", nullptr };
                  AppEndpointSettings settings { root };
                  expect (settings.rename ("Bench Scope"));
                  expectEquals (settings.name.get (), juce::String ("Bench Scope"));
                  settings.publish = true;
                  expect (!settings.rename ("Other"));
                  expectEquals (settings.name.get (), juce::String ("Bench Scope"));
              });

        test ("a name is cut to 98 UTF-8 bytes, never mid-character, and an empty one is the default", [&] ()
              {
                  cello::Object root { "Root", nullptr };
                  AppEndpointSettings settings { root };
                  settings.rename (juce::String::repeatedString ("x", 120));
                  expectEquals ((int) settings.name.get ().toStdString ().size (), 98);
                  // 97 bytes, then a 3-byte character that would end at byte 100
                  settings.rename (juce::String::repeatedString ("y", 97) + juce::String::fromUTF8 ("\xe2\x82\xac"));
                  expectEquals (settings.name.get (), juce::String::repeatedString ("y", 97));
                  settings.rename ("   ");
                  expectEquals (settings.name.get (), juce::String ("10-Pin Scope"));
              });
    }
};

static Test_AppEndpointSettings test_AppEndpointSettings;
