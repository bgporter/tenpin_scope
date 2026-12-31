// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_StagingFolder : public TestSuite
{
public:
    Test_StagingFolder ()
    : TestSuite ("StagingFolder", "utility")
    {
    }

    void runTest () override
    {
        test ("a file can be written there, and what the system made is gone afterwards",
              [this]
              {
                  const juce::TemporaryFile destination;
                  const auto beside = destination.getFile ().getParentDirectory ();
                  juce::File folder;
                  {
                      const StagingFolder staging { destination.getFile () };
                      folder = staging.folder ();
                      const juce::TemporaryFile part { destination.getFile (), folder.getChildFile ("part") };
                      expect (part.getFile ().replaceWithText ("whole"));
                      expect (part.overwriteTargetFileWithTemporary ());
                  }
                  expectEquals (destination.getFile ().loadFileAsString (), juce::String ("whole"));
#if JUCE_MAC
                  expect (folder != beside);
                  expect (!folder.exists ());
#else
                  expect (folder == beside);
                  expect (folder.isDirectory ());
#endif
              });
    }
};

static Test_StagingFolder testStagingFolder;
