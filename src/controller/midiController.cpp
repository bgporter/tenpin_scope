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

#include "midiController.h"

#include "model/device.h"
#include "model/endpointPairing.h"

#include "appEndpointSource.h"
#include "deviceSource.h"
#include "streamResponder.h"
#include "endpoint.h"
#if JUCE_DEBUG
#include "scriptSource.h"
#include "syntheticDeviceSource.h"
#include "syntheticScript.h"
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
, conversations { [this] (const Device& device) { return startConversation (device); },
                  [this] (int endpointIndex) { return isPaused (endpointIndex); },
                  [this] (int endpointIndex, int firstGroup, int numGroups)
                  { capture->ingest.profileTracker ().forget (endpointIndex, firstGroup, numGroups); } }
, responder { { [this] (int endpointIndex, const scope::Message& message) { return sendReply (endpointIndex, message); },
                [this]
                {
                    // rare, and every device is asked about again: news
                    runtimeContext.appEndpoint.muid = appMuid ();
                    conversations.muidChanged ();
                    announcer.say ("MIDI-CI: this app's MUID changed. Asking every device again.",
                                   Announcer::Priority::medium);
                },
                [this] (int muid) { conversations.deviceLeft (muid); },
                [this] (int endpointIndex, const scope::CiDiscoveryInquiry& discovery)
                { conversations.deviceDiscovered (endpointIndex, discovery); } } }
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

    // the app's own row is always listed, first. The devices come once the endpoint list has settled (see
    // applyEndpointList).
    addAppEndpoint ();

    // a function block profile covers every group of its function block, which only the device's info knows
    capture->ingest.profileTracker ().setFunctionBlockGroups (
        [this] (int endpointIndex, int group) -> std::pair<int, int>
        {
            if (auto device = deviceFor (midiProperties, endpointIndex); device && device->info)
                if (auto block = device->info->functionBlockForGroup (group))
                    return { block->firstGroup.get (), block->numGroups.get () };
            return { group, 1 };
        });

    endpoints->addListener (*this);
    startTimer (33); // 30 times per second (30 Hz)
#if JUCE_DEBUG
    addScriptEndpoint ();
    addSyntheticDeviceEndpoint ();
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

    runtimeContext.showAllEndpoints.onPropertyChange ([this] (const juce::Identifier&) { showAllEndpoints (); });

    // the summary setting has its own handler, so the filter handler above does not hear of it
    auto& announceTraffic = persistentContext.eventViewContext.announceTraffic;
    announcer.setSummaryOn (announceTraffic.get ());
    announceTraffic.onPropertyChange ([this, &announceTraffic] (const juce::Identifier&)
                                      { announcer.setSummaryOn (announceTraffic.get ()); });
    capture->view.addListener (this);

    midiProperties.pause.onPropertyChange (
        [this, wasPaused = midiProperties.pause.get ()] (const juce::Identifier&) mutable
        {
            const bool paused = midiProperties.pause.get ();
            if (paused != wasPaused)
                announcer.say (paused ? "Capture paused" : "Capture resumed", Announcer::Priority::low);
            wasPaused = paused;
            conversations.pauseChanged (DeviceInfo::now ());
        });

}

MidiController::~MidiController ()
{
    stopTimer ();
    // while its source, which the row owns, is still there
    appEndpoint->stop ();
    appEndpoint.reset ();
    capture->view.removeListener (this);
    capture->view.setFilter ({}); // the filter refers to this object
    capture->ingest.profileTracker ().setFunctionBlockGroups ({}); // so does this
    endpoints->removeListener (*this);
    recordedEndpoints.clear ();
}

void MidiController::quitCi ()
{
    conversations.quit ();
}

bool MidiController::sendReply (int endpointIndex, const scope::Message& message)
{
    // an unpaired or ambiguous MIDI 1.0 port can't be answered, as it can't be asked
    const auto device = deviceFor (midiProperties, endpointIndex);
    if (!device || device->askingEndpoint < 0)
        return false;
    return send (device->askingEndpoint, message);
}

void MidiController::endpointsChanged ()
{
    // a new endpoint comes in a burst of changes, some of which show it half-built: acted on once they stop
    endpointList.changed (DeviceInfo::now ());
}

void MidiController::applyEndpointList ()
{
    INFO_ ("Endpoint list settled");

    const auto available = endpoints->getEndpoints ();
    const auto isAvailable = [&] (juce::ump::EndpointId id)
    { return std::find (available.begin (), available.end (), id) != available.end (); };

    // a device we know about that the session no longer lists has been disconnected. We mark it as such but
    // keep it: its records stay in the capture.
    for (auto& endpoint : recordedEndpoints)
    {
        if (auto* device = deviceOf (*endpoint); device != nullptr && !isAvailable (device->getEndpointId ()))
        {
            auto& properties = endpoint->getMidiEndpointProperties ();
            INFO_ ({
                { "msg",                  "Endpoint disconnected"},
                {"name",                 properties.name.get ()},
                {  "id", properties.endpointIdString.get ()}
            });
            device->disconnect ();
            // this runs for every change to the list, and the device may have gone long ago
            if (properties.isAlive.get ())
                announcer.say (properties.name.get () + " disconnected", Announcer::Priority::medium);
            properties.isInputAlive  = false;
            properties.isOutputAlive = false;
        }
    }

    // a device was added, or one we know about was modified
    std::vector<int> changed;
    for (const auto& endpointId : available)
    {
        // the app never opens or asks its own endpoint
        if (isOwnEndpoint (endpointId))
            continue;
        const auto known = std::find_if (recordedEndpoints.begin (), recordedEndpoints.end (),
                                         [&] (const auto& endpoint)
                                         {
                                             auto* device = deviceOf (*endpoint);
                                             return device != nullptr && device->getEndpointId () == endpointId;
                                         });
        if (known != recordedEndpoints.end ())
        {
            auto& endpoint = **known;
            // an input that has to be opened or closed loses what arrives meanwhile
            const auto gap = [this, &endpoint]
            {
                endpoint.missed ();
                responder.missed (endpoint.getEndpointIndex ());
            };
            if (connect (endpoint, *deviceOf (endpoint), gap))
                changed.push_back (endpoint.getEndpointIndex ());
        }
        else
            addDeviceEndpoint (endpointId);
    }

    // endpoints came and went, so who is paired with whom may have changed
    updatePairings ();
    // what these told us before may no longer hold
    conversations.reconnect (changed);
}

void MidiController::virtualMidiServiceActiveChanged ()
{
    INFO_ ("Virtual MIDI service changed");
    appEndpoint->serviceChanged ();
}

void MidiController::addAppEndpoint ()
{
    auto source = std::make_unique<AppEndpointSource> (session);
    appSource   = source.get ();
    auto& row   = addEndpoint (std::move (source), { {}, appRowName (), true });
    ownIndex    = row.getEndpointIndex ();
    auto& state         = runtimeContext.appEndpoint;
    state.endpointIndex = ownIndex;
    state.muid          = appMuid ();

    // the app answers MIDI-CI on it as block 0, and its Stream messages itself (some platforms don't)
    responder.setOwnEndpoint (ownIndex);
    responder.setProductInstanceId (persistentContext.appEndpoint.productInstanceId.get ());
    row.setTap (
        [this] (int endpointIndex, const scope::Packet& packet)
        {
            responder.receive (endpointIndex, packet);
            if (packet.messageType () == MessageTypes::stream)
                streamArrived.push_back (packet);
        });

    auto& properties  = row.getMidiEndpointProperties ();
    const auto online = [&properties] (bool on)
    {
        properties.isInputAlive  = on;
        properties.isOutputAlive = on;
    };
    appEndpoint = std::make_unique<AppEndpoint> (
        persistentContext.appEndpoint, runtimeContext.appEndpoint, *appSource, appIdentity (),
        AppEndpoint::Hooks { [this] (const juce::String& text) { announcer.say (text, Announcer::Priority::medium); },
                             [this, online] (const StreamDescription& published)
                             {
                                 responder.setProductInstanceId (published.productInstanceId);
                                 // what was listed before now came first: if one has this identity and ID, ours yields
                                 listedBeforePublish.clear ();
                                 for (auto& endpoint : recordedEndpoints)
                                     if (endpoint->getEndpointIndex () != ownIndex)
                                         listedBeforePublish.insert (endpoint->getEndpointIndex ());
                                 online (true);
                             },
                             [online] { online (false); },
                             // what was on its way to it is cut off, as for a device that reconnects
                             [this, &row]
                             {
                                 row.missed ();
                                 responder.missed (ownIndex);
                             } });

    persistentContext.appEndpoint.name.onPropertyChange ([this, &row] (const juce::Identifier&)
                                                         { row.setName (appRowName ()); });
}

void MidiController::checkForOurIdentity ()
{
    if (!runtimeContext.appEndpoint.published.get ())
        return;
    const auto byte = [] (int packed, int shift) { return static_cast<uint8_t> ((packed >> shift) & 0xFF); };
    for (auto& endpoint : recordedEndpoints)
    {
        const int index = endpoint->getEndpointIndex ();
        if (index == ownIndex)
            continue;
        auto info = endpoint->getMidiEndpointProperties ().deviceInfo;
        if (!info.hasDeviceIdentity.get () || info.productInstanceId.get ().isEmpty ())
            continue;
        const int mfr = info.manufacturerId.get ();
        scope::CiDeviceIdentity identity;
        identity.manufacturer = { byte (mfr, 16), byte (mfr, 8), byte (mfr, 0) };
        identity.family       = info.deviceFamily.get ();
        identity.model        = info.modelNumber.get ();
        appEndpoint->heardOf (identity, info.productInstanceId.get (), listedBeforePublish.count (index) > 0);
    }
}

juce::String MidiController::appRowName () const
{
    return persistentContext.appEndpoint.name.get () + " (this app)";
}

bool MidiController::isOwnEndpoint (juce::ump::EndpointId endpointId) const
{
    return appSource != nullptr && appSource->isOwn (endpointId);
}

void MidiController::answerStream ()
{
    if (streamArrived.empty ())
        return;
    const StreamResponder stream { appEndpoint->description () };
    for (const auto& packet : std::exchange (streamArrived, {}))
        if (const auto answer = stream.answer (packet); !answer.empty ())
            send (ownIndex, std::span<const scope::Packet> { answer });
}

DeviceSource* MidiController::deviceOf (Endpoint& endpoint)
{
    return dynamic_cast<DeviceSource*> (&endpoint.getSource ());
}

Endpoint& MidiController::addEndpoint (std::unique_ptr<TrafficSource> source, const Endpoint::Identity& identity)
{
    jassert (juce::MessageManager::getInstance ()->isThisTheMessageThread ());
    auto endpoint = std::make_unique<Endpoint> (std::move (source), identity, midiProperties, appContext, clock,
                                                [this] { processPackets (); });
    watchMute (endpoint->getMidiEndpointProperties (), endpoint->getEndpointIndex ());
    // the app answers MIDI-CI whether or not recording is paused
    endpoint->setTap ([this] (int endpointIndex, const scope::Packet& packet) { responder.receive (endpointIndex, packet); });
    announcedEndpoints.push_back (std::make_unique<AnnouncedEndpoint> (announcer, midiProperties, endpoint->getMidiEndpointProperties ()));
    // what its device had enabled goes with a connection, paused or not
    profileForgetters.push_back (std::make_unique<ProfileForgetter> (
        endpoint->getMidiEndpointProperties (),
        [this] (int endpointIndex) { capture->ingest.profileTracker ().forget (endpointIndex); }));
    // a device's conversation pauses with its asking endpoint
    auto& properties = endpoint->getMidiEndpointProperties ();
    properties.pause.onPropertyChange ([this] (const juce::Identifier&)
                                       { conversations.pauseChanged (DeviceInfo::now ()); });
    recordedEndpoints.push_back (std::move (endpoint));
    // during a solo a new endpoint is listed like any other, but muted by it
    showSolo ();
    // a new endpoint may be a device of its own, or the other half of one
    updatePairings ();
    return *recordedEndpoints.back ();
}

void MidiController::addDeviceEndpoint (juce::ump::EndpointId endpointId)
{
    auto found = endpoints->getEndpoint (endpointId);
    const juce::String name { found ? found->getName () : juce::String () };
    INFO_ ({
        {   "msg",                          "Device found" },
        {  "name",                                    name },
        { "srcId", endpointId.get (juce::ump::IOKind::src) },
        { "dstId", endpointId.get (juce::ump::IOKind::dst) }
    });

    auto source  = std::make_unique<DeviceSource> (endpointId);
    auto& device = *source;
    auto& endpoint = addEndpoint (std::move (source), { endpointId, name });
    if (connect (endpoint, device))
    {
        // the name may have changed, and a port may have just appeared: paired again before its device is asked
        updatePairings ();
        conversations.reconnect ({ endpoint.getEndpointIndex () });
    }
}

bool MidiController::connect (Endpoint& endpoint, DeviceSource& device, const std::function<void ()>& betweenInputs)
{
    const auto found = device.connect (session, betweenInputs);
    if (!found)
        return false;
    const auto& connection = *found;
    auto& properties       = endpoint.getMidiEndpointProperties ();
    const bool wasAlive    = properties.isAlive.get ();
    if (connection.name.isNotEmpty ())
        endpoint.setName (connection.name);
    properties.isInputAlive  = connection.inputAlive;
    properties.isOutputAlive = connection.outputAlive;
    // connect () runs for every known device whenever the list changes: only one that was not there is news
    if (announcing && !wasAlive && properties.isAlive.get ())
        announcer.say (properties.name.get () + " connected", Announcer::Priority::low);

    // nothing to say about one left as it was; one that has never opened is still reported
    if (!connection.changed && wasAlive)
        return false;

    INFO_ ({
        {   "msg",                       "Connected endpoint"},
        {  "name",                    properties.name.get ()},
        {    "id",        properties.endpointIdString.get ()},
        { "input",  connection.inputAlive ? "alive" : "dead"},
        { "transport", connection.umpTransport ? "ump" : "bytestream"},
        {"output", connection.outputAlive ? "alive" : "dead"}
    });
    return connection.changed;
}

void MidiController::updatePairings ()
{
    std::vector<endpointPairing::Summary> summaries;
    for (auto& endpoint : recordedEndpoints)
    {
        auto& properties = endpoint->getMidiEndpointProperties ();
        const auto id    = properties.endpointId.get ();
        summaries.push_back ({ endpoint->getEndpointIndex (), properties.name.get (),
                               id.get (juce::ump::IOKind::src).isNotEmpty (),
                               id.get (juce::ump::IOKind::dst).isNotEmpty () });
    }
    for (auto& endpoint : recordedEndpoints)
    {
        const auto result = endpointPairing::pair (summaries, endpoint->getEndpointIndex ());
        auto& properties  = endpoint->getMidiEndpointProperties ();
        properties.deviceKind      = static_cast<int> (result.kind);
        properties.partnerEndpoint = result.partner;
    }
    // every endpoint's pairing is stored before any device is looked up
    std::vector<Device> devices;
    for (auto& endpoint : recordedEndpoints)
        if (auto device = deviceFor (midiProperties, endpoint->getEndpointIndex ()))
            devices.push_back (std::move (*device));
    conversations.update (devices);
}

std::unique_ptr<CiConversation> MidiController::startConversation (const Device& device)
{
    jassert (device.info);
    const int asking = device.askingEndpoint;
    const int holder = device.infoEndpoint;
    CiConversation::Outbound outbound {
        [this, asking] (std::span<const scope::Packet> packets) { return send (asking, packets); },
        [this, asking] (const scope::Message& message) { return send (asking, message); },
        [this, asking] (const scope::PeMessage& message, int maxChunkBytes)
        { return send (asking, message, maxChunkBytes); },
        [this, asking] (const scope::Message& message)
        { return withEndpoint (asking, [&] (Endpoint& endpoint) { return endpoint.sendClosing (message); }); },
        [this, holder]
        {
            const auto found = deviceFor (midiProperties, holder);
            return found && found->canSend ();
        }
    };
    // a MIDI 1.0 device has no Stream messages to be asked with
    return std::make_unique<CiConversation> (*device.info, holder, device.kind != DeviceKind::midi1Paired,
                                             std::move (outbound));
}

bool MidiController::isPaused (int endpointIndex)
{
    auto* endpoint = findEndpoint (endpointIndex);
    return endpoint != nullptr && endpoint->isPaused ();
}

Endpoint* MidiController::findEndpoint (int endpointIndex)
{
    for (auto& endpoint : recordedEndpoints)
        if (endpoint->getEndpointIndex () == endpointIndex)
            return endpoint.get ();
    return nullptr;
}

#if JUCE_DEBUG
void MidiController::addScriptEndpoint ()
{
    auto source  = std::make_unique<ScriptSource> (syntheticScript ());
    auto& script = *source;
    auto& endpoint = addEndpoint (std::move (source), { {}, "Synthetic Input", false, true });
    auto& properties        = endpoint.getMidiEndpointProperties ();
    properties.isInputAlive = true;
    properties.playRequested.onPropertyChange (
        [&properties, &script] (const juce::Identifier&)
        {
            if (properties.playRequested.get ())
            {
                script.play ();
                properties.playRequested = false;
            }
        });
}

void MidiController::addSyntheticDeviceEndpoint ()
{
    auto source  = std::make_unique<SyntheticDeviceSource> ();
    auto& device = *source;
    auto& endpoint = addEndpoint (std::move (source), { {}, "Synthetic Device" });
    auto& properties         = endpoint.getMidiEndpointProperties ();
    properties.isInputAlive  = true;
    properties.isOutputAlive = true;
    properties.isRestartable = true;
    properties.restartRequested.onPropertyChange (
        [&properties, &device] (const juce::Identifier&)
        {
            if (properties.restartRequested.get ())
            {
                device.restart ();
                properties.restartRequested = false;
            }
        });
}
#endif

void MidiController::processPackets ()
{
    for (auto& endpoint : recordedEndpoints)
        endpoint->processPackets ();
}

template <typename Fn> bool MidiController::withEndpoint (int endpointIndex, Fn&& fn)
{
    jassert (juce::MessageManager::getInstance ()->isThisTheMessageThread ());
    if (auto* endpoint = findEndpoint (endpointIndex))
        return fn (*endpoint);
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
    if (endpointList.takeSettled (DeviceInfo::now ()))
    {
        applyEndpointList ();
        if (!announcing)
        {
            // the endpoints found so far were there when the app started: only what comes and goes from here on is
            // news. Published only now, so it can see whether another instance has its Product Instance ID.
            announcing = true;
            appEndpoint->start ();
        }
    }
    processPackets ();
    // after what came in is recorded, so each inquiry is in the log ahead of its answer
    answerStream ();
    responder.answerAll ();
    // after what came in is recorded, so each conversation hears it this tick
    conversations.tick (capture->log, DeviceInfo::now ());

    // once per tick: counts into the endpoint properties, new rows to the filtered view
    for (auto& endpoint : recordedEndpoints)
        endpoint->updateCounts ();
    if (refilterPending)
        refilter ();
    capture->view.update ();
    runtimeContext.shownRecords = static_cast<int> (capture->view.size ());
    runtimeContext.totalRecords = static_cast<int> (capture->log.size ());

    const auto now = DeviceInfo::now ();
    if (now - statusesCheckedAt >= statusCheckInterval)
    {
        statusesCheckedAt = now;
        for (auto& announced : announcedEndpoints)
            announced->checkStatuses (now);
        checkForOurIdentity ();
    }
    announcer.tick (now);
}

void MidiController::rowsAppended (size_t firstRow, size_t count)
{
    if (!announcer.isSummaryOn ())
        return;
    std::map<int, int> perEndpoint;
    for (auto row = firstRow; row < firstRow + count; ++row)
        ++perEndpoint[capture->log.endpointIndex (capture->view.sequence (row))];
    for (const auto& [index, rows] : perEndpoint)
        announcer.countRows (index, juce::String (std::string (capture->endpointName (index))), rows);
}

void MidiController::watchMute (MidiEndpointProperties& properties, int endpointIndex)
{
    // a new endpoint is never muted by its own button
    properties.mute     = false;
    const auto toFilter = [this, &properties, endpointIndex] (const juce::Identifier&)
    {
        eventFilter.setEndpointMuted (endpointIndex, properties.isMuted ());
        refilterSoon ();
    };
    properties.onPropertyChange (properties.mute,
                                 [this, &properties, endpointIndex, toFilter] (const juce::Identifier& id)
                                 {
                                     // muting a soloed endpoint takes it out of the solo
                                     if (properties.mute.get ())
                                         if (const auto event = solo.endpointMuted (endpointIndex))
                                             soloChanged (*event, endpointIndex);
                                     toFilter (id);
                                 });
    properties.onPropertyChange (properties.solo, toFilter);
    properties.onPropertyChange (properties.mutedBySolo, toFilter);
    properties.onPropertyChange (properties.soloRequested,
                                 [this, &properties, endpointIndex] (const juce::Identifier&)
                                 {
                                     if (!properties.soloRequested.get ())
                                         return;
                                     properties.soloRequested = false;
                                     const auto event              = solo.toggle (endpointIndex);
                                     // soloing a muted endpoint unmutes it
                                     if (solo.isSoloed (endpointIndex))
                                         properties.mute = false;
                                     soloChanged (event, endpointIndex);
                                 });
    properties.onPropertyChange (properties.soloOnlyRequested,
                                 [this, &properties, endpointIndex] (const juce::Identifier&)
                                 {
                                     if (!properties.soloOnlyRequested.get ())
                                         return;
                                     properties.soloOnlyRequested = false;
                                     const auto event                  = solo.only (endpointIndex);
                                     properties.mute                   = false;
                                     soloChanged (event, endpointIndex);
                                 });
}

juce::String MidiController::endpointNameFor (int endpointIndex) const
{
    for (const auto& endpoint : recordedEndpoints)
        if (endpoint->getEndpointIndex () == endpointIndex)
            return endpoint->getMidiEndpointProperties ().name.get ();
    return {};
}

void MidiController::showAllEndpoints ()
{
    const bool endedSolo = solo.clear ();
    for (const auto& endpoint : recordedEndpoints)
        endpoint->getMidiEndpointProperties ().mute = false;
    showSolo ();
    if (endedSolo)
        announcer.soloChanged (EndpointSolo::Event::ended, {});
}

void MidiController::soloChanged (EndpointSolo::Event event, int endpointIndex)
{
    showSolo ();
    announcer.soloChanged (event, endpointNameFor (endpointIndex));
}

void MidiController::showSolo ()
{
    for (const auto& endpoint : recordedEndpoints)
    {
        auto& properties       = endpoint->getMidiEndpointProperties ();
        properties.solo        = solo.isSoloed (endpoint->getEndpointIndex ());
        properties.mutedBySolo = solo.mutedBySolo (endpoint->getEndpointIndex ());
    }
}

void MidiController::refilter ()
{
    refilterPending = false;
    eventFilter.setSettings (FilterSettings::from (persistentContext.eventViewContext));
    runtimeContext.filterNarrowed = eventFilter.isNarrowed ();
    capture->view.setFilter ([this] (const scope::CaptureLog& log, uint64_t sequence)
                             { return eventFilter.accepts (log, sequence); });
}
