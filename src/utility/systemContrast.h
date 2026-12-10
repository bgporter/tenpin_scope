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

#include <juce_core/juce_core.h>

#include <functional>
#include <memory>

/**
 * @brief The operating system's increased-contrast setting: on macOS, Accessibility > Display > Increase contrast.
 * Other platforms report it off for now (Windows contrast themes are #65).
 */
namespace systemContrast
{
/// True while the system asks apps for more contrast.
bool wantsMore ();

/// How the palette menu names the setting that put High Contrast on show, e.g. "System: Increase contrast".
juce::String settingName ();

/// Calls back on the message thread each time the setting may have changed, for as long as it lives.
class Watcher
{
public:
    explicit Watcher (std::function<void ()> onChange);
    ~Watcher ();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    JUCE_DECLARE_NON_COPYABLE (Watcher)
};
} // namespace systemContrast
