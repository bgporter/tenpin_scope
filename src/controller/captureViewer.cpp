// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "captureViewer.h"

#include <map>

#include "midi/capture/replay.h"
#include "model/device.h"

namespace
{
void moveEndpoints (juce::ValueTree from, juce::ValueTree to)
{
    while (from.getNumChildren () > 0)
    {
        const auto endpoint = from.getChild (from.getNumChildren () - 1);
        from.removeChild (endpoint, nullptr);
        to.addChild (endpoint, 0, nullptr);
    }
}

/// Which groups the function block that a group is in has, as a device said. Asked for every packet a profile covers,
/// so each answer is worked out once: the list it is about does not change.
scope::ProfileTracker::FunctionBlockGroups groupsIn (MidiProperties& midiProperties)
{
    return [&midiProperties, known = std::map<std::pair<int, int>, std::pair<int, int>> {}] (int endpointIndex,
                                                                                         int group) mutable
    {
        const auto [found, isNew] = known.try_emplace ({ endpointIndex, group }, group, 1);
        if (isNew)
            found->second = functionBlockGroups (midiProperties, endpointIndex, group);
        return found->second;
    };
}
} // namespace

CaptureViewer::CaptureViewer (AppContext& context)
: appContext { context }
, runtimeContext { appContext }
, shown { runtimeContext }
, aside { cello::Object { MidiProperties::type.toString (), nullptr } }
{
}

void CaptureViewer::open (const scope::SavedCapture& saved, const juce::String& name)
{
    const bool wasLive = !isViewing ();
    if (wasLive)
        liveSelection = runtimeContext.selectedEndpoint.get ();

    // first, so that whatever hears of the rest knows it is about a saved capture
    shown.savedCapture = name.isNotEmpty () ? name : juce::String ("Untitled");
    startOver ();
    if (wasLive)
        moveEndpoints (shown.endpoints, aside.endpoints);
    else
        unlistSaved ();
    list (saved);

    std::vector<std::string> names;
    for (const auto& endpoint : savedEndpoints)
    {
        const auto index = static_cast<size_t> (endpoint->endpointIndex.get ());
        names.resize (std::max (names.size (), index + 1));
        names[index] = endpoint->name.get ().toStdString ();
    }
    auto before = appContext.capture->replaceEndpointNames (std::move (names));
    if (wasLive)
        liveNames = std::move (before);
    replay (saved);
}

void CaptureViewer::close ()
{
    if (!isViewing ())
        return;
    // while still viewing, so that nothing saved is taken for something live
    startOver ();
    unlistSaved ();
    appContext.capture->replaceEndpointNames (std::exchange (liveNames, {}));
    // and before the real endpoints are listed, as their views are made for the mode they are in
    shown.savedCapture = juce::String ();
    moveEndpoints (aside.endpoints, shown.endpoints);
    // last, as the endpoint list may select one as it is filled
    runtimeContext.selectedEndpoint = liveSelection;
}

void CaptureViewer::startOver ()
{
    shown.pause                     = false;
    runtimeContext.selectedEndpoint = -1;
    // the controller clears the capture as it hears this
    ++runtimeContext.clearEvents;
}

void CaptureViewer::list (const scope::SavedCapture& saved)
{
    juce::ValueTree endpoints { shown.endpoints };
    const bool allPaused = static_cast<bool> (saved.endpoints[MidiProperties::pauseId]);
    for (const auto& endpoint : saved.endpoints)
    {
        auto& properties = *savedEndpoints.emplace_back (
            std::make_unique<MidiEndpointProperties> (endpoint.createCopy ()));
        properties.mute        = false;
        properties.solo        = false;
        properties.mutedBySolo = false;
        // the app itself is not paused now, so each card says that it was
        properties.pause = allPaused || properties.pause.get ();
        endpoints.appendChild (properties, nullptr);
    }
}

void CaptureViewer::unlistSaved ()
{
    juce::ValueTree endpoints { shown.endpoints };
    for (const auto& endpoint : savedEndpoints)
        endpoints.removeChild (*endpoint, nullptr);
    savedEndpoints.clear ();
}

void CaptureViewer::replay (const scope::SavedCapture& saved)
{
    // through an ingest of its own: what the real devices have enabled is still the live one's to know
    auto& capture = *appContext.capture;
    scope::Ingest ingest { capture.log, capture.ingest.profileRegistry () };
    ingest.profileTracker ().setFunctionBlockGroups (groupsIn (shown));
    scope::replay (saved, ingest);
    for (const auto& endpoint : savedEndpoints)
    {
        const auto counts = ingest.counts (endpoint->endpointIndex.get ());
        endpoint->rxCount = static_cast<int> (counts.received);
        endpoint->txCount = static_cast<int> (counts.transmitted);
    }
}

#if RUN_UNIT_TESTS
#include "controller/captureGuard.h"
#include "controller/eventFilter.h"
#include "midi/ci/profile.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/sysex7.h"
#include "model/savedEndpoints.h"
#include "test/test_CaptureViewer.inl"
#endif
