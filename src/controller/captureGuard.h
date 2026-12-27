// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <functional>
#include <memory>

#include <JuceHeader.h>

#include "midi/capture/savedCapture.h"
#include "model/appContext.h"
#include "model/midiProperties.h"
#include "controller/ownDiscovery.h"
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
        quit,
        /// Another capture is about to be opened in its place.
        open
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
    /// Writes the capture to the file the user chose.
    using Writer = std::function<juce::Result (const juce::File&)>;
    struct Dialogs
    {
        /// Asks what to do with the unsaved packets; answers once.
        std::function<void (Reason, std::function<void (Answer)>)> ask;
        /// Has the user choose where and writes there with the Writer, showing any failure; reports once whether it
        /// was written.
        std::function<void (Writer, std::function<void (bool)>)> save;
        /// Has the user choose a saved capture to open; reports it once, or not at all if they cancel.
        std::function<void (std::function<void (const juce::File&)>)> choose;
        /// Says why a file can't be opened.
        std::function<void (const juce::File&, const juce::String& why)> refuse;
    };

    CaptureGuard (AppContext& context, Dialogs theDialogs);

    /// True while the capture holds a packet that no successful save includes, other than those of the app's own
    /// discovery (see OwnDiscovery); never for a saved capture being viewed.
    bool isUnsaved () const;
    /// Called when isUnsaved () changes.
    std::function<void (bool)> onUnsavedChanged;

    /// True while the capture holds any packet, which is all a save writes; not while a saved capture is being viewed.
    bool hasSomethingToSave () const;
    /// Called when hasSomethingToSave () changes.
    std::function<void ()> onSaveAvailabilityChanged;

    /// Has the user choose a saved capture, and calls onOpen with it once it has been read and the capture shown now
    /// may go: a live one that is unsaved is asked about first, as for a clear. If the file can't be opened the user is
    /// told why, and nothing else happens.
    void open ();
    std::function<void (const scope::SavedCapture& saved, const juce::String& name)> onOpen;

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
    MidiProperties midiProperties;
    Dialogs dialogs;
    /// The capture log's end as of the last successful save: records from here on are not on disk.
    uint64_t savedEnd { 0 };
    /// Reads the log as it is asked.
    mutable OwnDiscovery ownDiscovery;
    bool unsaved { false };
    bool saveAvailable { false };
    /// True while a prompt or the dialog to save is open, when another request is ignored.
    bool busy { false };
};

