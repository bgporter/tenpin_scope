// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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

void tell (const juce::String& title, const juce::String& message, const juce::String& button,
           std::function<void ()> done)
{
    juce::MessageManager::callAsync (
        [title, message, button, done = std::move (done)]
        {
            const auto application = juce::JUCEApplicationBase::getInstance ()->getApplicationName ();
            const TASKDIALOG_BUTTON buttons[] { { IDCANCEL, button.toWideCharPointer () } };

            TASKDIALOGCONFIG config {};
            config.cbSize             = sizeof (config);
            config.dwFlags            = TDF_ALLOW_DIALOG_CANCELLATION;
            config.pszWindowTitle     = application.toWideCharPointer ();
            config.pszMainIcon        = TD_ERROR_ICON;
            config.pszMainInstruction = title.toWideCharPointer ();
            config.pszContent         = message.toWideCharPointer ();
            config.pButtons           = buttons;
            config.cButtons           = static_cast<UINT> (std::size (buttons));
            TaskDialogIndirect (&config, nullptr, nullptr, nullptr);
            done ();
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

