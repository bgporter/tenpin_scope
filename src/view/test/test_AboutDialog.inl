// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_AboutDialog : public TestSuite
{
public:
    Test_AboutDialog ()
    : TestSuite ("AboutDialog", "view")
    {
    }

    void runTest () override
    {
        test ("the version is shown with its build number",
              [this] { expectEquals (aboutDialog::versionText ("1.2.3", 57), juce::String ("Version 1.2.3 (57)")); });

        test ("a build without a build number is shown as local",
              [this]
              { expectEquals (aboutDialog::versionText ("1.2.3", 0), juce::String ("Version 1.2.3 (local build)")); });

        test ("the notices ship with the app, with the licence texts",
              [this]
              {
                  juce::MemoryBlock data;
                  expect (aboutDialog::noticesFile ().loadFileAsData (data));
                  expect (juce::CharPointer_UTF8::isValidString (static_cast<const char*> (data.getData ()),
                                                                 static_cast<int> (data.getSize ())));
                  const auto text = data.toString ();
                  for (const auto* expected :
                       { "Apache License", "SIL OPEN FONT LICENSE Version 1.1", "Brett g Porter", "Google Inc.",
                         "Samuel Ugochukwu", "Khaled Hosny", "The FreeType Project LICENSE",
                         "this software is based in part on the work of the Independent JPEG Group" })
                      expect (text.contains (expected), juce::String ("missing: ") + expected);
              });
    }
};

static Test_AboutDialog testAboutDialog;
