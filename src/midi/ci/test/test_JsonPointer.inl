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

class Test_JsonPointer : public TestSuite
{
public:
    Test_JsonPointer ()
    : TestSuite ("JSON Pointer update", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;

        const auto json = [] (const char* text) { return juce::JSON::parse (juce::String (text)); };
        const auto same = [] (const juce::var& a, const juce::var& b)
        { return juce::JSON::toString (a, true) == juce::JSON::toString (b, true); };

        // the spec's own example (PE 11.4)
        const auto program = json (R"({"name":"PIANO 4","lfoSpeed":10,"lfoWaveform":"triangle",
                                       "pitchEnvelope":{"rates":[80,67,95,60],"levels":[60,50,50,50]}})");

        test ("a pointer to a key replaces its value, and the rest stays as it was",
              [&] ()
              {
                  const auto result = applyJsonPointers (program, json (R"({"/lfoWaveform":"square"})"));
                  expect (result.has_value ());
                  if (!result)
                      return;
                  expect (same (*result, json (R"({"name":"PIANO 4","lfoSpeed":10,"lfoWaveform":"square",
                                                   "pitchEnvelope":{"rates":[80,67,95,60],"levels":[60,50,50,50]}})")),
                          juce::JSON::toString (*result, true));
              });

        test ("pointers go down through objects and arrays, several at once",
              [&] ()
              {
                  const auto result = applyJsonPointers (program, json (R"({"/lfoSpeed":70,"/pitchEnvelope/rates/2":1})"));
                  expect (result.has_value ());
                  if (!result)
                      return;
                  expectEquals (static_cast<int> (result->getProperty ("lfoSpeed", {})), 70);
                  expectEquals (static_cast<int> (result->getProperty ("pitchEnvelope", {})["rates"][2]), 1);
                  expectEquals (static_cast<int> (result->getProperty ("pitchEnvelope", {})["rates"][1]), 67);
              });

        test ("the document given is not changed",
              [&] ()
              {
                  const auto before = juce::JSON::toString (program, true);
                  applyJsonPointers (program, json (R"({"/lfoSpeed":70,"/pitchEnvelope/rates/0":1})"));
                  expectEquals (juce::JSON::toString (program, true), before);
              });

        test ("~1 stands for / and ~0 for ~ in a key",
              [&] ()
              {
                  const auto doc    = json (R"({"a/b":1,"m~n":2,"~1":3})");
                  const auto result = applyJsonPointers (doc, json (R"({"/a~1b":10,"/m~0n":20,"/~01":30})"));
                  expect (result.has_value ());
                  if (!result)
                      return;
                  expect (same (*result, json (R"({"a/b":10,"m~n":20,"~1":30})")), juce::JSON::toString (*result, true));
              });

        test ("a pointer that leads nowhere means no result",
              [&] ()
              {
                  expect (!applyJsonPointers (program, json (R"({"/missing":1})")).has_value (), "a key it lacks");
                  expect (!applyJsonPointers (program, json (R"({"/name/x":1})")).has_value (), "into a string");
                  expect (!applyJsonPointers (program, json (R"({"/pitchEnvelope/rates/4":1})")).has_value (),
                          "past the end of an array");
                  expect (!applyJsonPointers (program, json (R"({"/pitchEnvelope/rates/-":1})")).has_value (),
                          "- is the place after the end, which is not there");
                  expect (!applyJsonPointers (program, json (R"({"/pitchEnvelope/rates/01":1})")).has_value (),
                          "an index has no leading zero");
                  expect (!applyJsonPointers (program, json (R"({"lfoSpeed":1})")).has_value (), "a pointer starts with /");
                  expect (!applyJsonPointers (program, json (R"({"/lfoSpeed":1,"/nope":2})")).has_value (),
                          "one bad pointer spoils the update");
              });

        test ("an update that is not an object means no result",
              [&] ()
              {
                  expect (!applyJsonPointers (program, json ("[1]")).has_value ());
                  expect (!applyJsonPointers (program, juce::var ("text")).has_value ());
              });

        test ("a document that is not JSON data cannot be updated",
              [&] () { expect (!applyJsonPointers (juce::var (), json (R"({"/a":1})")).has_value ()); });
    }
};

static Test_JsonPointer test_JsonPointer;
