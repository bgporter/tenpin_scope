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

} // namespace nativePrompt

