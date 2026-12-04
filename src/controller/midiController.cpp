/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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

#include "midiController.h"

#include "endpointController.h"
#if JUCE_DEBUG
#include "syntheticEndpointController.h"
#endif
#include "utility/logger.h"

MidiController::MidiController (juce::StringRef sessionName, AppContext& appContext)
: appContext { appContext }
, persistentContext { appContext }
, runtimeContext { appContext }
, midiProperties { runtimeContext }
, capture { appContext.capture }
, endpoints { juce::ump::Endpoints::getInstance () }
, session { endpoints->makeSession (sessionName) }
{
    if (!endpoints)
    {
        ERROR_ ("Endpoints not initialized");
        return;
        // !!! We should throw an exception here
    }

    if (!session.isAlive ())
    {
        ERROR_ ("Failed to create session");
        return;
        // !!! We should throw an exception here
    }

    int i = 0;
    for (const auto& endpointId : endpoints->getEndpoints ())
    {
        if (auto endpoint = endpoints->getEndpoint (endpointId))
        {
            addEndpointController (endpointId);
            ++i;
        }
    }
    INFO_ ({
        {   "msg", "Found MIDI endpoints" },
        { "count",                      i }
    });

    endpoints->addListener (*this);
    startTimer (33); // 30 times per second (30 Hz)
#if JUCE_DEBUG
    syntheticController = std::make_unique<SyntheticEndpointController> (
        midiProperties, "Synthetic Input", appContext, clock, [this] { processPackets (); });
    watchHide (syntheticController->getMidiEndpointProperties (), syntheticController->getEndpointIndex ());
#endif

    refilter ();
    // only a filter setting changes which records are shown; EventListView handles the display settings
    persistentContext.eventViewContext.onPropertyChange (
        [this] (const juce::Identifier& id)
        {
            if (isFilterSetting (id))
                refilterSoon ();
        });

    runtimeContext.clearEvents.onPropertyChange ([this] (const juce::Identifier&)
                                                 {
                                                     capture->ingest.clear ();
                                                     clock.reset ();
                                                 });
}

MidiController::~MidiController ()
{
    stopTimer ();
    capture->view.setFilter ({}); // the filter refers to this object
    endpoints->removeListener (*this);
    endpointControllers.clear ();
}

void MidiController::endpointsChanged ()
{
    INFO_ ("Endpoints changed");

    // posibilities:
    // an endpoint was disconnected
    const auto availableEndpoints = endpoints->getEndpoints ();
    for (const auto& endpointController : endpointControllers)
    {
        // any endpoints IDs that we know about but are no longer present in the
        // vector of connected endpoints has been disconnected. We set it
        // as such but do NOT delete it.
        if (std::find_if (availableEndpoints.begin (), availableEndpoints.end (), [&] (const auto& endpointId)
                          { return endpointController->getEndpointId () == endpointId; }) == availableEndpoints.end ())
            endpointController->disconnected ();
    }
    // an endpoint was added or otherwise modified.
    for (const auto& endpointId : availableEndpoints)
    {
        if (auto ec = std::find_if (endpointControllers.begin (), endpointControllers.end (),
                                    [&] (const auto& endpointController)
                                    { return endpointController->getEndpointId () == endpointId; });
            ec != endpointControllers.end ())
            updateEndpointController (endpointId);
        else
            addEndpointController (endpointId);
    }
}

void MidiController::addEndpointController (juce::ump::EndpointId endpointId)
{
    DEBUG_ ("Adding endpoint controller");
    jassert (juce::MessageManager::getInstance ()->isThisTheMessageThread ());
    auto endpoint = endpoints->getEndpoint (endpointId);
    INFO_ ({
        {   "msg",                          "Device found" },
        {  "name",                    endpoint->getName () },
        { "srcId", endpointId.get (juce::ump::IOKind::src) },
        { "dstId", endpointId.get (juce::ump::IOKind::dst) }
    });
    auto endpointController = std::make_unique<EndpointController> (endpointId, midiProperties, appContext,
                                                                      clock, [this] { processPackets (); });
    endpointController->connectEndpoint (&session);
    watchHide (endpointController->getMidiEndpointProperties (), endpointController->getEndpointIndex ());

    // we keep track of two things:
    // 1. the EndpointController object (which only we here inside the MidiController
    //    have direct access to)
    // 2. the MidiEndpointProperties object (which we use to track the state of the
    //    endpoint and is shared with the rest of the app, available via the RuntimeContext/MidiProperties object)
    endpointControllers.push_back (std::move (endpointController));
}

void MidiController::updateEndpointController (juce::ump::EndpointId endpointId)
{
    // 1. find the endpoint controller in our list of endpoint controllers
    auto endpointController =
        std::find_if (endpointControllers.begin (), endpointControllers.end (),
                      [&] (const auto& controller) { return controller->getEndpointId () == endpointId; });
    if (endpointController == endpointControllers.end ())
    {
        ERROR_ ({
            { "msg",                                                         "Endpoint controller not found" },
            {  "id", endpointId.get (juce::ump::IOKind::src) + "-" + endpointId.get (juce::ump::IOKind::dst) }
        });
        return;
    }
    // 2. update the endpoint controller
    (*endpointController)->connectEndpoint (&session);
}

void MidiController::processPackets ()
{
    for (auto& endpointController : endpointControllers)
        endpointController->processPackets ();
#if JUCE_DEBUG
    if (syntheticController)
        syntheticController->processPackets ();
#endif
}

template <typename Fn> bool MidiController::withEndpoint (int endpointIndex, Fn&& fn)
{
    jassert (juce::MessageManager::getInstance ()->isThisTheMessageThread ());
    for (auto& endpointController : endpointControllers)
        if (endpointController->getEndpointIndex () == endpointIndex)
            return fn (*endpointController);
#if JUCE_DEBUG
    if (syntheticController && syntheticController->getEndpointIndex () == endpointIndex)
        return fn (*syntheticController);
#endif
    WARN_ ({
        {     "msg", "Send to an unknown endpoint"},
        {"endpoint",                 endpointIndex}
    });
    return false;
}

bool MidiController::send (int endpointIndex, const scope::Message& message)
{
    return withEndpoint (endpointIndex, [&] (auto& endpoint) { return endpoint.send (message); });
}

bool MidiController::send (int endpointIndex, std::span<const scope::Packet> packets)
{
    return withEndpoint (endpointIndex, [&] (auto& endpoint) { return endpoint.send (packets); });
}

bool MidiController::send (int endpointIndex, const scope::PeMessage& message, int maxChunkBytes)
{
    return withEndpoint (endpointIndex, [&] (auto& endpoint) { return endpoint.send (message, maxChunkBytes); });
}

void MidiController::timerCallback ()
{
    processPackets ();

    // once per tick: counts into the endpoint properties, new rows to the filtered view
    for (auto& endpointController : endpointControllers)
        endpointController->updateCounts ();
#if JUCE_DEBUG
    if (syntheticController)
        syntheticController->updateCounts ();
#endif
    if (refilterPending)
        refilter ();
    capture->view.update ();
    runtimeContext.shownRecords = static_cast<int> (capture->view.size ());
    runtimeContext.totalRecords = static_cast<int> (capture->log.size ());
}

void MidiController::watchHide (MidiEndpointProperties& properties, int endpointIndex)
{
    // a new endpoint is always shown, so this only matters once the user hides it.
    properties.hide = false;
    properties.onPropertyChange (properties.hide,
                                 [this, &properties, endpointIndex] (const juce::Identifier&)
                                 {
                                     eventFilter.setEndpointHidden (endpointIndex, properties.hide);
                                     refilterSoon ();
                                 });
}

void MidiController::refilter ()
{
    refilterPending = false;
    eventFilter.setSettings (FilterSettings::from (persistentContext.eventViewContext));
    runtimeContext.filterNarrowed = eventFilter.isNarrowed ();
    capture->view.setFilter ([this] (const scope::CaptureLog& log, uint64_t sequence)
                             { return eventFilter.accepts (log, sequence); });
}
