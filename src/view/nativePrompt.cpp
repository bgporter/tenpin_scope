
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

// ahead of JUCE, whose names would otherwise clash with those in the Windows headers
#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>

    #include <commctrl.h>
#endif

#include "nativePrompt.h"

// macOS has its own, in nativePrompt_mac.mm
#if JUCE_WINDOWS
namespace nativePrompt
{

namespace
{
constexpr int acceptId { 100 };
constexpr int alternativeId { 101 };

Reply showTaskDialog (HWND parent, const Question& question)
{
    const auto application = juce::JUCEApplicationBase::getInstance ()->getApplicationName ();
    const TASKDIALOG_BUTTON buttons[] { { acceptId, question.accept.toWideCharPointer () },
                                        { alternativeId, question.alternative.toWideCharPointer () },
                                        // the ID that Escape and the close box answer with
                                        { IDCANCEL, question.cancel.toWideCharPointer () } };

    TASKDIALOGCONFIG config {};
    config.cbSize             = sizeof (config);
    config.hwndParent         = parent;
    config.dwFlags            = TDF_ALLOW_DIALOG_CANCELLATION | TDF_POSITION_RELATIVE_TO_WINDOW;
    config.pszWindowTitle     = application.toWideCharPointer ();
    config.pszMainIcon        = TD_WARNING_ICON;
    config.pszMainInstruction = question.title.toWideCharPointer ();
    config.pszContent         = question.message.toWideCharPointer ();
    config.pButtons           = buttons;
    config.cButtons           = static_cast<UINT> (std::size (buttons));
    config.nDefaultButton     = acceptId;
    if (question.suppression.isNotEmpty ())
        config.pszVerificationText = question.suppression.toWideCharPointer ();

    int chosen { IDCANCEL };
    BOOL ticked { FALSE };
    if (FAILED (TaskDialogIndirect (&config, &chosen, nullptr, &ticked)))
        return {};

    return { chosen == acceptId        ? Button::accept
             : chosen == alternativeId ? Button::alternative
                                       : Button::cancel,
             ticked != FALSE };
}
} // namespace

void ask (juce::Component& owner, const Question& question, std::function<void (Reply)> reply)
{
    // the dialog blocks its caller while running its own message loop, so it is not shown from inside one
    juce::MessageManager::callAsync (
        [safeOwner = juce::Component::SafePointer<juce::Component> (&owner), question, reply = std::move (reply)]
        {
            if (safeOwner == nullptr)
                return;
            auto* peer = safeOwner->getPeer ();
            if (peer != nullptr && peer->isMinimised ())
                peer->setMinimised (false);
            const auto answer =
                showTaskDialog (peer != nullptr ? static_cast<HWND> (peer->getNativeHandle ()) : nullptr, question);
            reply (answer);
        });
}

} // namespace nativePrompt
#elif !JUCE_MAC
namespace nativePrompt
{

void ask (juce::Component& owner, const Question& question, std::function<void (Reply)> reply)
{
    const auto options = juce::MessageBoxOptions ()
                             .withIconType (juce::MessageBoxIconType::WarningIcon)
                             .withTitle (question.title)
                             .withMessage (question.message)
                             .withButton (question.accept)
                             .withButton (question.alternative)
                             .withButton (question.cancel)
                             .withAssociatedComponent (&owner);
    // three buttons answer 1, 2 and 0
    juce::NativeMessageBox::showAsync (options,
                                       [reply = std::move (reply)] (int result)
                                       {
                                           reply ({ result == 1   ? Button::accept
                                                    : result == 2 ? Button::alternative
                                                                  : Button::cancel,
                                                    false });
                                       });
}

} // namespace nativePrompt
#endif

