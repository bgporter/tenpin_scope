// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
