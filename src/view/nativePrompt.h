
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

