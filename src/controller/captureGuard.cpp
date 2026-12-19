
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

#include "captureGuard.h"

CaptureGuard::CaptureGuard (AppContext& context, Dialogs theDialogs)
: appContext { context }
, persistentContext { appContext }
, runtimeContext { appContext }
, dialogs { std::move (theDialogs) }
{
    // the record count follows the capture, once per tick
    runtimeContext.totalRecords.onPropertyChange ([this] (const juce::Identifier&) { refresh (); });
}

bool CaptureGuard::isUnsaved () const
{
    // only packets are saved, so a message recorded after a save is nothing lost
    const auto& log = appContext.capture->log;
    for (auto seq = log.endSequence (); seq > std::max (savedEnd, log.firstSequence ()); --seq)
        if (log.kind (seq - 1) == scope::RecordKind::packet)
            return true;
    return false;
}

void CaptureGuard::save ()
{
    if (!busy)
        save (Snapshot::now, [] (bool) {});
}

void CaptureGuard::save (Snapshot when, std::function<void (bool)> done)
{
    busy = true;

    struct Taken
    {
        scope::SavedCapture packets;
        uint64_t end;
    };
    const auto take = [capture = appContext.capture]
    { return Taken { scope::snapshotOf (*capture), capture->log.endSequence () }; };

    std::shared_ptr<const Taken> early;
    if (when == Snapshot::now)
        early = std::make_shared<const Taken> (take ());

    auto end = std::make_shared<uint64_t> (0);
    dialogs.save (
        [take, early, end] (const juce::File& directory)
        {
            const auto taken = early != nullptr ? early : std::make_shared<const Taken> (take ());
            *end             = taken->end;
            return scope::write (taken->packets, directory);
        },
        [this, end, done = std::move (done)] (bool written)
        {
            busy = false;
            if (written)
                savedEnd = *end;
            refresh ();
            done (written);
        });
}

void CaptureGuard::clear ()
{
    if (busy)
        return;
    if (!isUnsaved () || !persistentContext.askToSaveOnClear.get ())
        return discard ();

    busy = true;
    dialogs.ask (Reason::clear,
                 [this] (Answer answer)
                 {
                     busy = false;
                     if (answer.choice == Choice::cancel)
                         return;
                     // only once the capture is really cleared: a cancelled save leaves it asking
                     const auto go = [this, stopAsking = answer.stopAsking]
                     {
                         if (stopAsking)
                             persistentContext.askToSaveOnClear = false;
                         discard ();
                     };
                     if (answer.choice == Choice::discard)
                         go ();
                     else
                         save (Snapshot::whenWritten,
                               [go] (bool written)
                               {
                                   if (written)
                                       go ();
                               });
                 });
}

void CaptureGuard::quit (std::function<void ()> proceed)
{
    // nothing to ask, whatever else is open
    if (!isUnsaved () || !persistentContext.askToSaveOnQuit.get ())
        return proceed ();
    if (busy)
        return;

    busy = true;
    dialogs.ask (Reason::quit,
                 [this, proceed = std::move (proceed)] (Answer answer)
                 {
                     busy = false;
                     if (answer.choice == Choice::cancel)
                         return;
                     // only once the app is really quitting: a cancelled save leaves it asking
                     const auto go = [this, proceed, stopAsking = answer.stopAsking]
                     {
                         if (stopAsking)
                             persistentContext.askToSaveOnQuit = false;
                         proceed ();
                     };
                     if (answer.choice == Choice::discard)
                         go ();
                     else
                         save (Snapshot::whenWritten,
                               [go] (bool written)
                               {
                                   if (written)
                                       go ();
                               });
                 });
}

void CaptureGuard::discard ()
{
    // the controller clears the log as it hears this
    ++runtimeContext.clearEvents;
    refresh ();
}

void CaptureGuard::refresh ()
{
    if (const bool now = isUnsaved (); now != unsaved)
    {
        unsaved = now;
        if (onUnsavedChanged)
            onUnsavedChanged (unsaved);
    }
}

#if RUN_UNIT_TESTS
#include "test/test_CaptureGuard.inl"
#endif

