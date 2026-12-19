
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

#include "captureDialogs.h"

#include "utility/logger.h"
#include "view/nativePrompt.h"

CaptureGuard::Dialogs CaptureDialogs::functions ()
{
    return { [this] (auto reason, auto reply) { ask (reason, std::move (reply)); },
             [this] (auto write, auto done) { save (std::move (write), std::move (done)); } };
}

void CaptureDialogs::ask (CaptureGuard::Reason reason, std::function<void (CaptureGuard::Answer)> reply)
{
    const bool quitting = reason == CaptureGuard::Reason::quit;
    nativePrompt::Question question;
    question.title =
        quitting ? TRANS ("Save the capture before quitting?") : TRANS ("Save the capture before clearing it?");
    question.message     = TRANS ("It has not been saved, and it can't be brought back.");
    question.accept      = TRANS ("Save");
    question.alternative = quitting ? TRANS ("Don't Save") : TRANS ("Clear");
    question.cancel      = TRANS ("Cancel");
    question.suppression =
        quitting ? TRANS ("Don't ask again when quitting") : TRANS ("Don't ask again when clearing");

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

void CaptureDialogs::save (CaptureGuard::Writer write, std::function<void (bool)> done)
{
    const auto folder =
        juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("10-Pin Scope");
    // the dialog still opens without it, and the name can be chosen somewhere else
    if (const auto made = folder.createDirectory (); made.failed ())
        WARN_ ("Couldn't create " + folder.getFullPathName () + ": " + made.getErrorMessage ());
    const auto suggested = folder.getNonexistentChildFile (
        "10-Pin Capture " + juce::Time::getCurrentTime ().formatted ("%Y-%m-%d %H%M%S"), {});

    chooser = std::make_unique<juce::FileChooser> ("Save Capture", suggested);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [write = std::move (write), done = std::move (done)] (const juce::FileChooser& fc)
                          {
                              const auto directory = fc.getResult ();
                              if (directory == juce::File {})
                                  return done (false);
                              const auto result = write (directory);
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

