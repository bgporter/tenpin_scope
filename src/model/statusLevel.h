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

#include <JuceHeader.h>

/// How much a status line says something went wrong, which decides its colour. Declared least to most, so the
/// greater of two levels is the worse.
enum class StatusLevel
{
    /// Nothing wrong: an ordinary status.
    none,
    /// The device did not answer: drawn in the palette's warningText.
    warning,
    /// The device answered with a failure, or was asked for something PE does not allow: drawn in errorText.
    error
};

/// One status line: what it says, and how much it says went wrong. Worded and levelled in one place, so the two agree.
struct StatusLine
{
    juce::String text;
    StatusLevel level { StatusLevel::none };
    bool operator== (const StatusLine&) const = default;
};

/// One thing about a device that can go wrong, as its status line says it now (see DeviceInfo::statuses).
struct StatusItem
{
    /// Which status this is, the same from one look to the next: "block 0/properties".
    juce::String key;
    StatusLevel level { StatusLevel::none };
    /// What it says: "Property Exchange, no reply".
    juce::String text;
};
