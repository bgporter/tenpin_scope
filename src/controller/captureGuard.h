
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
#include <memory>

#include <JuceHeader.h>

#include "midi/capture/savedCapture.h"
#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

/**
 * @brief Decides whether the capture can be discarded: knows whether it holds packets that have not been saved,
 * and asks about them before a Clear or a quit throws them away.
 *
 * The dialogs are passed in. Message thread only.
 */
class CaptureGuard
{
public:
    /// What would discard the capture.
    enum class Reason
    {
        clear,
        quit
    };
    enum class Choice
    {
        save,
        discard,
        cancel
    };
    struct Answer
    {
        Choice choice { Choice::cancel };
        /// Stops this prompt being shown again; not heeded with cancel.
        bool stopAsking { false };
    };
    /// Writes the capture to the directory the user chose.
    using Writer = std::function<juce::Result (const juce::File&)>;
    struct Dialogs
    {
        /// Asks what to do with the unsaved packets; answers once.
        std::function<void (Reason, std::function<void (Answer)>)> ask;
        /// Has the user choose where and writes there with the Writer, showing any failure; reports once whether it
        /// was written.
        std::function<void (Writer, std::function<void (bool)>)> save;
    };

    CaptureGuard (AppContext& context, Dialogs theDialogs);

    /// True while the capture holds a packet that no successful save includes.
    bool isUnsaved () const;
    /// Called when isUnsaved () changes.
    std::function<void (bool)> onUnsavedChanged;

    /// True while the capture holds any packet, which is all a save writes.
    bool hasSomethingToSave () const;
    /// Called when hasSomethingToSave () changes.
    std::function<void ()> onSaveAvailabilityChanged;

    /// Saves the capture as it is now.
    void save ();
    /// Clears the capture, asking first if it is unsaved (unless told to stop asking).
    void clear ();
    /// Calls \c proceed when the app may quit: at once, or after asking. Not at all if the user cancels.
    void quit (std::function<void ()> proceed);

private:
    /// Which capture a save writes: as it is when asked for, or as it is once the user has chosen where. The second
    /// is for a save that the capture is discarded after, so that nothing which arrived in between is lost.
    enum class Snapshot
    {
        now,
        whenWritten
    };
    /// Saves, then reports whether it worked.
    void save (Snapshot when, std::function<void (bool)> done);
    /// Does \c action, which loses the capture: at once, or if it is unsaved, after asking. Not at all if the user
    /// cancels.
    void askThen (Reason reason, std::function<void ()> action);
    void discard ();
    void refresh ();
    /// True if there is a packet from this sequence number on.
    bool hasPacketFrom (uint64_t sequence) const;

    AppContext appContext;
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    Dialogs dialogs;
    /// The capture log's end as of the last successful save: records from here on are not on disk.
    uint64_t savedEnd { 0 };
    bool unsaved { false };
    bool saveAvailable { false };
    /// True while a prompt or a save dialog is open, when another request is ignored.
    bool busy { false };
};

