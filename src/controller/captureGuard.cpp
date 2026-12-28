// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "captureGuard.h"

#include "model/device.h"
#include "model/savedEndpoints.h"

CaptureGuard::CaptureGuard (AppContext& context, Dialogs theDialogs)
: appContext { context }
, persistentContext { appContext }
, runtimeContext { appContext }
, midiProperties { runtimeContext }
, dialogs { std::move (theDialogs) }
, ownDiscovery { [this] (int endpointIndex)
                 {
                     const auto device = deviceFor (midiProperties, endpointIndex);
                     return device && device->infoEndpoint >= 0 ? device->infoEndpoint : endpointIndex;
                 } }
{
    // these follow the capture, once per tick: the end every new record, the count a clear
    runtimeContext.recordsEnd.onPropertyChange ([this] (const juce::Identifier&) { refresh (); });
    runtimeContext.totalRecords.onPropertyChange ([this] (const juce::Identifier&) { refresh (); });
    midiProperties.savedCapture.onPropertyChange ([this] (const juce::Identifier&) { refresh (); });
}

bool CaptureGuard::isUnsaved () const
{
    // only packets are saved, so a message recorded after a save is nothing lost
    return !midiProperties.isViewing () && ownDiscovery.hasOtherPacketFrom (appContext.capture->log, savedEnd);
}

bool CaptureGuard::hasSomethingToSave () const
{
    return !midiProperties.isViewing () && hasPacketFrom (0);
}

bool CaptureGuard::hasPacketFrom (uint64_t sequence) const
{
    const auto& log = appContext.capture->log;
    for (auto seq = log.endSequence (); seq > std::max (sequence, log.firstSequence ()); --seq)
        if (log.kind (seq - 1) == scope::RecordKind::packet)
            return true;
    return false;
}

void CaptureGuard::open ()
{
    if (busy)
        return;
    dialogs.choose (
        [this] (const juce::File& file)
        {
            auto saved = std::make_shared<scope::SavedCapture> ();
            if (const auto result = scope::read (file, *saved); result.failed ())
                return dialogs.refuse (file, result.getErrorMessage ());
            askThen (Reason::open,
                     [this, saved, name = file.getFileName ()]
                     {
                         if (onOpen)
                             onOpen (*saved, name);
                         refresh ();
                     });
        });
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
        scope::SavedCapture saved;
        uint64_t end;
    };
    const auto take = [this]
    {
        const auto& capture = *appContext.capture;
        return Taken { scope::snapshotOf (capture, savedEndpoints (midiProperties)), capture.log.endSequence () };
    };

    std::shared_ptr<const Taken> early;
    if (when == Snapshot::now)
        early = std::make_shared<const Taken> (take ());

    auto end = std::make_shared<uint64_t> (0);
    dialogs.save (
        [take, early, end] (const juce::File& file)
        {
            const auto taken = early != nullptr ? early : std::make_shared<const Taken> (take ());
            *end             = taken->end;
            return scope::write (taken->saved, file);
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
    if (!busy)
        askThen (Reason::clear, [this] { discard (); });
}

void CaptureGuard::quit (std::function<void ()> proceed)
{
    askThen (Reason::quit, std::move (proceed));
}

void CaptureGuard::askThen (Reason reason, std::function<void ()> action)
{
    auto& asking = reason == Reason::quit ? persistentContext.askToSaveOnQuit : persistentContext.askToSaveOnClear;
    // nothing to ask, whatever else is open
    if (!isUnsaved () || !asking.get ())
        return action ();
    if (busy)
        return;

    busy = true;
    dialogs.ask (reason,
                 [this, &asking, action = std::move (action)] (Answer answer)
                 {
                     busy = false;
                     if (answer.choice == Choice::cancel)
                         return;
                     // only once the capture is really going: a cancelled save leaves it asking
                     const auto go = [&asking, action, stopAsking = answer.stopAsking]
                     {
                         if (stopAsking)
                             asking = false;
                         action ();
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
    if (const bool now = hasSomethingToSave (); now != saveAvailable)
    {
        saveAvailable = now;
        if (onSaveAvailabilityChanged)
            onSaveAvailabilityChanged ();
    }
    if (const bool now = isUnsaved (); now != unsaved)
    {
        unsaved = now;
        if (onUnsavedChanged)
            onUnsavedChanged (unsaved);
    }
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_CaptureGuard.inl"
#endif

