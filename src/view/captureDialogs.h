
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

#include <memory>

#include <JuceHeader.h>

#include "controller/captureGuard.h"

/**
 * @brief The dialogs a CaptureGuard asks through: the prompt about an unsaved capture, and where to save it (with
 * the message shown when that fails). It must live as long as the guard does.
 */
class CaptureDialogs
{
public:
    CaptureDialogs () = default;

    CaptureGuard::Dialogs functions ();

private:
    void ask (CaptureGuard::Reason reason, std::function<void (CaptureGuard::Answer)> reply);
    void save (CaptureGuard::Writer write, std::function<void (bool)> done);

    /// The checkbox in the quit prompt; outlives the window that shows it.
    juce::ToggleButton stopAsking { TRANS ("Don't ask again when quitting") };
    std::unique_ptr<juce::AlertWindow> prompt;
    /// The name dialog, kept until the next save: it can't be destroyed from its own callback.
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_WEAK_REFERENCEABLE (CaptureDialogs)
    JUCE_DECLARE_NON_COPYABLE (CaptureDialogs)
};

