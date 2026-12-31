// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "captureDialogs.h"

#include "utility/logger.h"
#include "view/nativePrompt.h"

#if TENPIN_APP_STORE
#include <pwd.h>
#include <unistd.h>
#endif

CaptureGuard::Dialogs CaptureDialogs::functions ()
{
    return { [this] (auto reason, auto reply) { ask (reason, std::move (reply)); },
             [this] (auto write, auto done) { save (std::move (write), std::move (done)); },
             [this] (auto chosen) { choose (std::move (chosen)); },
             [] (const auto& file, const auto& why) { refuse (file, why); } };
}

void CaptureDialogs::ask (CaptureGuard::Reason reason, std::function<void (CaptureGuard::Answer)> reply)
{
    const bool quitting = reason == CaptureGuard::Reason::quit;
    const bool clearing = reason == CaptureGuard::Reason::clear;
    nativePrompt::Question question;
    question.title = quitting   ? TRANS ("Save the capture before quitting?")
                     : clearing ? TRANS ("Save the capture before clearing it?")
                                : TRANS ("Save the capture before opening another?");
    question.message     = TRANS ("It has not been saved, and it can't be brought back.");
    question.accept      = TRANS ("Save");
    question.alternative = clearing ? TRANS ("Clear") : TRANS ("Don't Save");
    question.cancel      = TRANS ("Cancel");
    question.suppression =
        quitting   ? TRANS ("Don't ask again when quitting")
        : clearing ? TRANS ("Don't ask again when clearing")
                   : TRANS ("Don't ask again when clearing or opening");

    // the app can close with the prompt open, taking these dialogs and their guard with it
    nativePrompt::ask (owner, question,
                       [self  = juce::WeakReference<CaptureDialogs> (this),
                        reply = std::move (reply)] (nativePrompt::Reply answer)
                       {
                           if (self == nullptr)
                               return;
                           const auto choice = answer.button == nativePrompt::Button::accept ? CaptureGuard::Choice::save
                                               : answer.button == nativePrompt::Button::alternative
                                                   ? CaptureGuard::Choice::discard
                                                   : CaptureGuard::Choice::cancel;
                           reply ({ choice, answer.suppress });
                       });
}

juce::File CaptureDialogs::folder ()
{
#if TENPIN_APP_STORE
    // In the sandbox, JUCE's Documents is a folder hidden in the app's container. The app can suggest the real one, but
    // make nothing in it
    if (const auto* user = getpwuid (getuid ()))
        return juce::File (juce::String::fromUTF8 (user->pw_dir)).getChildFile ("Documents");
#endif
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("10-Pin Scope");
}

void CaptureDialogs::choose (std::function<void (const juce::File&)> chosen)
{
    chooser = std::make_unique<juce::FileChooser> ("Open Capture", folder (),
                                                   juce::String ("*") + scope::SavedCapture::fileExtension);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [self = juce::WeakReference<CaptureDialogs> (this),
                           chosen = std::move (chosen)] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult ();
                              if (file == juce::File {})
                                  return;
                              // once this dialog is done with, as another may follow it
                              juce::MessageManager::callAsync (
                                  [self, chosen, file]
                                  {
                                      if (self != nullptr)
                                          chosen (file);
                                  });
                          });
}

void CaptureDialogs::refuse (const juce::File& file, const juce::String& why)
{
    WARN_ ("Couldn't open " + file.getFullPathName () + ": " + why);
    juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                 TRANS ("Couldn't open") + " " + file.getFileName (), why);
}

void CaptureDialogs::save (CaptureGuard::Writer write, std::function<void (bool)> done)
{
    const auto folder = CaptureDialogs::folder ();
    // the dialog still opens without it, and the name can be chosen somewhere else
    if (const auto made = folder.createDirectory (); made.failed ())
        WARN_ ("Couldn't create " + folder.getFullPathName () + ": " + made.getErrorMessage ());
    const auto suggested = folder.getNonexistentChildFile (
        "10-Pin Capture " + juce::Time::getCurrentTime ().formatted ("%Y-%m-%d %H%M%S"),
        scope::SavedCapture::fileExtension);

    chooser = std::make_unique<juce::FileChooser> ("Save Capture", suggested,
                                                   juce::String ("*") + scope::SavedCapture::fileExtension);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [write = std::move (write), done = std::move (done)] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult ();
                              if (file == juce::File {})
                                  return done (false);
                              const auto result = write (file);
                              if (result.failed ())
                              {
                                  WARN_ ("Couldn't save the capture: " + result.getErrorMessage ());
                                  juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                                          TRANS ("Save Capture"),
                                                                          result.getErrorMessage ());
                              }
                              done (result.wasOk ());
                          });
}

