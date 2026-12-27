// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
, mutes { eventFilter, announcer, [this] { refilterSoon (); } }
, viewer { appContext }
, capture { appContext.capture }
, endpoints { juce::ump::Endpoints::getInstance () }
, session { endpoints->makeSession (sessionName) }
, conversations { [this] (const Device& device) { return startConversation (device); },
                  [this] (int endpointIndex) { return isPaused (endpointIndex); },
                  [this] (int endpointIndex, int firstGroup, int numGroups)
                  { capture->ingest.forgetProfiles (endpointIndex, firstGroup, numGroups); } }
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
        [this] (int endpointIndex, int group)
        { return functionBlockGroups (viewer.devices (), endpointIndex, group); });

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

    runtimeContext.showAllEndpoints.onPropertyChange ([this] (const juce::Identifier&) { mutes.showAll (); });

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
            // opening a saved capture says so itself
            if (paused != wasPaused && !viewer.isViewing ())
                announcer.say (paused ? "Capture paused" : "Capture resumed", Announcer::Priority::low);
            wasPaused = paused;
            conversations.pauseChanged (DeviceInfo::now ());
        });
    // towards the devices, viewing a saved capture acts like a pause
    midiProperties.savedCapture.onPropertyChange ([this] (const juce::Identifier&)
                                                  { conversations.pauseChanged (DeviceInfo::now ()); });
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

void MidiController::openCapture (const scope::SavedCapture& saved, const juce::String& name)
{
    mutes.startOver ();
    viewer.open (saved, name);
    for (const auto& endpoint : viewer.endpoints ())
        mutes.add (*endpoint);
    announcer.say ("Opened saved capture " + name, Announcer::Priority::medium);
}

void MidiController::closeCapture ()
{
    if (!viewer.isViewing ())
        return;
    mutes.startOver ();
    viewer.close ();
    for (const auto& endpoint : recordedEndpoints)
        mutes.add (endpoint->getMidiEndpointProperties ());
    announcer.say ("Closed the saved capture. Recording.", Announcer::Priority::medium);
}

void MidiController::quitCi ()
{
    conversations.quit ();
}

bool MidiController::sendReply (int endpointIndex, const scope::Message& message)
{
    // an unpaired or ambiguous MIDI 1.0 port can't be answered, as it can't be asked
    const auto device = deviceFor (viewer.devices (), endpointIndex);
    if (!device || device->askingEndpoint < 0)
        return false;
    return withEndpoint (device->askingEndpoint, [&] (Endpoint& endpoint) { return endpoint.send (message); });
}

void MidiController::endpointsChanged ()
{
    // a new endpoint comes in a burst of changes, some of which show it half-built: acted on once they stop
    endpointList.changed (DeviceInfo::now ());
}

void MidiController::applyEndpointList ()
{
    INFO_ ("Endpoint list settled");

    const auto entries  = arrangeListed ();
    const auto isListed = [&] (const Endpoint& endpoint)
    {
        return std::any_of (entries.begin (), entries.end (), [&] (const endpointPairing::Entry& entry)
                            { return entry.endpointIndex == endpoint.getEndpointIndex (); });
    };

    // a device we know about that the session no longer lists has been disconnected. We mark it as such but
    // keep it: its records stay in the capture.
    for (auto& endpoint : recordedEndpoints)
    {
        if (auto* device = deviceOf (*endpoint); device != nullptr && !isListed (*endpoint))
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
    for (const auto& entry : entries)
    {
        if (auto* known = findEndpoint (entry.endpointIndex))
        {
            auto& endpoint = *known;
            auto& device   = *deviceOf (endpoint);
            // a port may have gained its partner
            device.setPorts (entry.id, entry.twoPorts);
            endpoint.getMidiEndpointProperties ().endpointId = entry.id;
            if (entry.name.isNotEmpty ())
                endpoint.setName (entry.name);
            // an input that has to be opened or closed loses what arrives meanwhile
            const auto gap = [this, &endpoint]
            {
                endpoint.missed ();
                responder.missed (endpoint.getEndpointIndex ());
            };
            if (connect (endpoint, device, gap))
                changed.push_back (endpoint.getEndpointIndex ());
        }
        else
            addDeviceEndpoint (entry);
    }

    // endpoints came and went, so who is paired with whom may have changed
    updatePairings ();
    // what these told us before may no longer hold
    conversations.reconnect (changed);
}

std::vector<endpointPairing::Entry> MidiController::arrangeListed ()
{
    std::vector<endpointPairing::Listed> listed;
    for (const auto& id : endpoints->getEndpoints ())
    {
        // the app never opens or asks its own endpoint
        if (isOwnEndpoint (id))
            continue;
        const auto found = endpoints->getEndpoint (id);
        listed.push_back ({ id, found ? found->getName () : juce::String () });
    }
    std::vector<endpointPairing::Recorded> recorded;
    for (auto& endpoint : recordedEndpoints)
        if (auto* device = deviceOf (*endpoint))
            recorded.push_back ({ endpoint->getEndpointIndex (), device->getEndpointId () });
    return endpointPairing::arrange (listed, recorded);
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
            withEndpoint (ownIndex, [&] (Endpoint& endpoint) { return endpoint.send (std::span { answer }); });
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
    // the app answers MIDI-CI whether or not recording is paused
    endpoint->setTap ([this] (int endpointIndex, const scope::Packet& packet) { responder.receive (endpointIndex, packet); });
    announcedEndpoints.push_back (std::make_unique<AnnouncedEndpoint> (announcer, midiProperties, endpoint->getMidiEndpointProperties ()));
    // what its device had enabled goes with a connection, paused or not
    profileForgetters.push_back (std::make_unique<ProfileForgetter> (
        endpoint->getMidiEndpointProperties (),
        [this] (int endpointIndex) { capture->ingest.forgetProfiles (endpointIndex); }));
    // a device's conversation pauses with its asking endpoint
    auto& properties = endpoint->getMidiEndpointProperties ();
    properties.pause.onPropertyChange ([this] (const juce::Identifier&)
                                       { conversations.pauseChanged (DeviceInfo::now ()); });
    recordedEndpoints.push_back (std::move (endpoint));
    mutes.add (properties);
    // a new endpoint may be a device of its own, or the other half of one
    updatePairings ();
    return *recordedEndpoints.back ();
}

void MidiController::addDeviceEndpoint (const endpointPairing::Entry& entry)
{
    INFO_ ({
        {   "msg",                          "Device found" },
        {  "name",                              entry.name },
        { "srcId",   entry.id.get (juce::ump::IOKind::src) },
        { "dstId",   entry.id.get (juce::ump::IOKind::dst) }
    });

    auto source  = std::make_unique<DeviceSource> (entry.id, entry.twoPorts);
    auto& device = *source;
    auto& endpoint = addEndpoint (std::move (source), { entry.id, entry.name });
    if (connect (endpoint, device))
    {
        // which ways it goes is known now: what sort of device it is, is looked at again before it is asked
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
        { "transport", device.isByteStream () ? "bytestream" : "ump"},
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
        const auto* source = deviceOf (*endpoint);
        summaries.push_back ({ endpoint->getEndpointIndex (), properties.name.get (), id,
                               source != nullptr && source->isByteStream (),
                               source != nullptr && source->hasTwoPorts () });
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
        if (auto device = deviceFor (viewer.devices (), endpoint->getEndpointIndex ()))
            devices.push_back (std::move (*device));
    // every device is asked what it is as it connects
    for (auto& device : devices)
        if (device.info && device.canBeAsked ())
            device.info->identify = true;
    conversations.update (devices);
}

void MidiController::updateProtocols ()
{
    for (auto& endpoint : recordedEndpoints)
        if (const auto device = deviceFor (viewer.devices (), endpoint->getEndpointIndex ()))
            endpoint->getMidiEndpointProperties ().protocol = static_cast<int> (device->protocol);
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
            if (viewer.isViewing ())
                return false;
            const auto found = deviceFor (viewer.devices (), holder);
            return found && found->canSend ();
        }
    };
    auto* endpoint      = findEndpoint (holder);
    const auto* source  = endpoint != nullptr ? deviceOf (*endpoint) : nullptr;
    const bool twoPorts = source != nullptr && source->hasTwoPorts ();
    return std::make_unique<CiConversation> (*device.info, holder, streamSupportOf (device.kind, twoPorts),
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

template <typename Fn> bool MidiController::sendWhileLive (int endpointIndex, Fn&& fn)
{
    return !viewer.isViewing () && withEndpoint (endpointIndex, std::forward<Fn> (fn));
}

bool MidiController::send (int endpointIndex, const scope::Message& message)
{
    return sendWhileLive (endpointIndex, [&] (auto& endpoint) { return endpoint.send (message); });
}

bool MidiController::send (int endpointIndex, std::span<const scope::Packet> packets)
{
    return sendWhileLive (endpointIndex, [&] (auto& endpoint) { return endpoint.send (packets); });
}

bool MidiController::send (int endpointIndex, const scope::PeMessage& message, int maxChunkBytes)
{
    return sendWhileLive (endpointIndex, [&] (auto& endpoint) { return endpoint.send (message, maxChunkBytes); });
}

void MidiController::timerCallback ()
{
    // what the devices do waits for the return to live, but for the MIDI-CI messages they are owed an answer to
    const bool live = !viewer.isViewing ();
    if (live && endpointList.takeSettled (DeviceInfo::now ()))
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
    if (live)
        conversations.tick (capture->log, DeviceInfo::now ());

    // once per tick: counts into the endpoint properties, new rows to the filtered view
    for (auto& endpoint : recordedEndpoints)
        endpoint->updateCounts ();
    // what follows the capture reads the new records before the event limit can drop any
    runtimeContext.recordsEnd = static_cast<juce::int64> (capture->log.endSequence ());
    // a saved capture is shown whole
    if (const auto most = maxRecords (persistentContext.eventViewContext.eventLimit.get ()); live && most)
        capture->ingest.limitTo (*most);
    if (refilterPending)
        refilter ();
    capture->view.update ();
    runtimeContext.shownRecords = static_cast<int> (capture->view.size ());
    runtimeContext.totalRecords = static_cast<int> (capture->log.size ());
    runtimeContext.recordsDropped = capture->log.hasDropped ();

    const auto now = DeviceInfo::now ();
    if (live && now - statusesCheckedAt >= statusCheckInterval)
    {
        statusesCheckedAt = now;
        updateProtocols ();
        for (auto& announced : announcedEndpoints)
            announced->checkStatuses (now);
        checkForOurIdentity ();
    }
    announcer.tick (now);
}

void MidiController::rowsAppended (size_t firstRow, size_t count)
{
    // a saved capture's rows are not traffic
    if (!announcer.isSummaryOn () || viewer.isViewing ())
        return;
    std::map<int, int> perEndpoint;
    for (auto row = firstRow; row < firstRow + count; ++row)
        ++perEndpoint[capture->log.endpointIndex (capture->view.sequence (row))];
    for (const auto& [index, rows] : perEndpoint)
        announcer.countRows (index, juce::String (std::string (capture->endpointName (index))), rows);
}

void MidiController::refilter ()
{
    refilterPending = false;
    eventFilter.setSettings (FilterSettings::from (persistentContext.eventViewContext));
    runtimeContext.filterNarrowed = eventFilter.isNarrowed ();
    capture->view.setFilter ([this] (const scope::CaptureLog& log, uint64_t sequence)
                             { return eventFilter.accepts (log, sequence); });
}
