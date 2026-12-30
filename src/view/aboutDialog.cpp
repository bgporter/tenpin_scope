// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "aboutDialog.h"

#include "utility/logger.h"

namespace aboutDialog
{

juce::String versionText (const juce::String& version, int buildNumber)
{
    const auto build = buildNumber > 0 ? juce::String (buildNumber) : TRANS ("local build");
    return TRANS ("Version") + " " + version + " (" + build + ")";
}

juce::File noticesFile ()
{
#if JUCE_MAC
    const auto folder = juce::File::getSpecialLocation (juce::File::currentApplicationFile).getChildFile ("Contents/Resources");
#else
    const auto folder = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory ();
#endif
    return folder.getChildFile ("Third-Party Notices.txt");
}

void openNotices ()
{
    const auto file = noticesFile ();
    if (file.existsAsFile () && file.startAsProcess ())
        return;
    WARN_ ("Couldn't open " + file.getFullPathName ());
    juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                 TRANS ("Couldn't open the third-party notices"),
                                                 file.getFullPathName ());
}

// macOS has its own, in aboutDialog_mac.mm
#if !JUCE_MAC
void show (juce::Component& owner)
{
    constexpr int okResult { 0 };
    constexpr int noticesResult { 1 };
    const auto options = juce::MessageBoxOptions ()
                             .withIconType (juce::MessageBoxIconType::NoIcon)
                             .withTitle (JUCE_APPLICATION_NAME_STRING)
                             .withMessage (versionText () + "\n\n" + TENPIN_COPYRIGHT_STRING)
                             .withButton (TRANS ("OK"), okResult)
                             .withButton (TRANS ("Third-Party Notices"), noticesResult)
                             .withAssociatedComponent (&owner);
    juce::NativeMessageBox::showForOptionsAsync (options,
                                                 [] (int result)
                                                 {
                                                     if (result == noticesResult)
                                                         openNotices ();
                                                 });
}
#endif

} // namespace aboutDialog

#if RUN_UNIT_TESTS
#include "test/test_AboutDialog.inl"
#endif
