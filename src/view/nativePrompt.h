// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <functional>

#include <JuceHeader.h>

/// A question asked with the system's own dialog.
namespace nativePrompt
{

struct Question
{
    juce::String title;
    juce::String message;
    /// The button Return presses, the other choice, and the button Escape presses.
    juce::String accept;
    juce::String alternative;
    juce::String cancel;
    /// The label of a "don't ask again" checkbox; empty for none. Shown on macOS and Windows.
    juce::String suppression;
};

enum class Button
{
    accept,
    alternative,
    cancel
};

struct Reply
{
    Button button { Button::cancel };
    /// True if the checkbox was ticked.
    bool suppress { false };
};

/// Shows the question over \c owner's window, and calls \c reply once with the answer, on the message thread.
void ask (juce::Component& owner, const Question& question, std::function<void (Reply)> reply);

#if JUCE_WINDOWS
/// Tells the user why the app can't go on, with one button, \c button, and calls \c done on the message thread once
/// they have read it. It needs no window of the app's. Only Windows has such a reason.
/// Where \c linkText stands in the message, it is a link that opens \c linkAddress in the browser; empty for none.
void tell (const juce::String& title, const juce::String& message, const juce::String& linkText,
           const juce::String& linkAddress, const juce::String& button, std::function<void ()> done);
#endif

} // namespace nativePrompt

