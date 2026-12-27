// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <set>

#include <JuceHeader.h>

#include "captureViewer.h"
#include "endpointMutes.h"
#include "eventFilter.h"
#include "controller/announcer.h"
#include "controller/appEndpoint.h"
#include "controller/appResponder.h"
#include "controller/ciConversations.h"
#include "controller/endpoint.h"
#include "controller/pendingPackets.h"
#include "controller/profileForgetter.h"
#include "controller/settling.h"
#include "midi/message/message.h"
#include "model/appContext.h"
#include "model/endpointPairing.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

class AppEndpointSource;
class DeviceSource;

class MidiController : public juce::ump::EndpointsListener,
                       public juce::Timer,
                       private scope::FilteredView::Listener
{
public:
    MidiController (juce::StringRef sessionName, AppContext& appContext);

    ~MidiController () override;

    /**
     * @brief This controller owns the one Session object that
     * manages all MIDI connections for the lifetime of the app.
     *
     * @return juce::ump::Session*
     */
    juce::ump::Session* getSession () { return &session; }

    /// The endpoint list changed: it is looked at once it has settled (see applyEndpointList).
    void endpointsChanged () override;

    /// The system's virtual MIDI 2.0 service started or stopped: the app's own endpoint is published or not to match.
    void virtualMidiServiceActiveChanged () override;

    void timerCallback () override;

    /**
     * @brief Sends a message to an endpoint: it is split into packets by type, and recorded as TX (the message,
     * then its packets) unless the capture is paused. Message thread only.
     *
     * @param endpointIndex The endpoint index records carry, so an answer can go to `record.endpointIndex`.
     * @return false if there is no such endpoint, the message is incomplete, a saved capture is being viewed, or the
     * output did not take it.
     */
    bool send (int endpointIndex, const scope::Message& message);

    /// A raw send: the packets go out unchanged and are recorded as TX packets only.
    bool send (int endpointIndex, std::span<const scope::Packet> packets);

    /**
     * @brief Sends a Property Exchange message as MIDI-CI chunks of at most \c maxChunkBytes property data bytes.
     * Recorded as the PE message, then each chunk's CI message and its packets. False as for send (message).
     */
    bool send (int endpointIndex, const scope::PeMessage& message, int maxChunkBytes);

    /// Shows a saved capture, from the file called \c name, in place of the live capture (which is lost) or the saved
    /// one shown now. Nothing is recorded or sent until closeCapture (), but the app goes on answering MIDI-CI.
    void openCapture (const scope::SavedCapture& saved, const juce::String& name);
    /// Goes back to live, with an empty capture; does nothing if no saved capture is open.
    void closeCapture ();

    /// Closes the MIDI-CI conversation with every device: "end" goes out for each Property Exchange subscription,
    /// without waiting for replies, then an Invalidate MUID for the app's MUID to every device that can be asked.
    /// For quitting: call it before this controller is destroyed.
    void quitCi ();

private:
    /// Marks devices the session no longer lists as disconnected, (re)connects those it lists that need it, and adds
    /// new ones. Called once the list has been quiet for Settling::kQuietPeriod, including the first time.
    void applyEndpointList ();
    /// Tells the app's endpoint the identity and Product Instance ID each device told us, so it can tell when one
    /// listed before ours was published has both (see AppEndpoint::heardOf).
    void checkForOurIdentity ();
    /// Adds the app's own endpoint's row, always listed, and what publishes it (not yet: see AppEndpoint::start).
    void addAppEndpoint ();
    /// The name the app's own row shows: the endpoint's, as other apps see it, with " (this app)".
    juce::String appRowName () const;
    /// True for the app's own published endpoint, as the system lists it: never a device to open and ask.
    bool isOwnEndpoint (juce::ump::EndpointId endpointId) const;
    /// Answers the UMP Stream messages that reached the app's own endpoint, through it.
    void answerStream ();
    /// The endpoints to have for what the system lists now, the app's own left out (see endpointPairing::arrange).
    std::vector<endpointPairing::Entry> arrangeListed ();
    /// Adds an endpoint for a device the session can see, and connects it.
    void addDeviceEndpoint (const endpointPairing::Entry& entry);
    /// Brings a device endpoint's connections up to date, and its properties with what that found. True if an input
    /// or output was opened or closed; false if they were left as they were, or the device was not found. See
    /// DeviceSource::connect for betweenInputs.
    bool connect (Endpoint& endpoint, DeviceSource& device, const std::function<void ()>& betweenInputs = {});
    /// Adds an endpoint on this source to the list, keeping the filter in step with its mute and solo.
    Endpoint& addEndpoint (std::unique_ptr<TrafficSource> source, const Endpoint::Identity& identity);
#if JUCE_DEBUG
    /// Adds the synthetic endpoint, which plays syntheticScript () when its Play button is pressed.
    void addScriptEndpoint ();
    /// Adds the Synthetic Device endpoint, a made-up MIDI 2.0 device that answers Property Exchange (see
    /// SyntheticDevice); its Restart button switches it off and on.
    void addSyntheticDeviceEndpoint ();
#endif
    /// The device source of an endpoint; null for one that is not a device.
    static DeviceSource* deviceOf (Endpoint& endpoint);
    /// Stores what sort of device each endpoint is part of (see endpointPairing) in the endpoints' properties, and
    /// keeps one MIDI-CI conversation for each device there is then.
    void updatePairings ();
    /// Keeps what each device's answers say it speaks in its endpoints' properties, where the sidebar reads it.
    void updateProtocols ();
    /// Sends the app's answer to a MIDI-CI message that arrived at this endpoint, through the asking endpoint of its
    /// device (unrecorded while recording is paused or a saved capture is being viewed). False if nothing can ask the
    /// device.
    bool sendReply (int endpointIndex, const scope::Message& message);
    /// Starts the MIDI-CI conversation with a device, reaching it through its asking endpoint.
    std::unique_ptr<CiConversation> startConversation (const Device& device);
    /// True while recording is paused for this endpoint (or for every one).
    bool isPaused (int endpointIndex);
    /// The endpoint with this index; null if there is none.
    Endpoint* findEndpoint (int endpointIndex);
    /// Records the waiting received packets of every endpoint.
    void processPackets ();
    /// Calls `fn` with the endpoint for an endpoint index; false if there is none.
    template <typename Fn> bool withEndpoint (int endpointIndex, Fn&& fn);
    /// The same for a send the app chose to make, which is refused while a saved capture is being viewed; the answers
    /// and subscription ends a device is owed go through withEndpoint.
    template <typename Fn> bool sendWhileLive (int endpointIndex, Fn&& fn);
    /// Rebuilds the filtered view from the whole capture log with the current filter settings.
    void refilter ();
    /// Refilters on the next tick, so a burst of setting changes (such as "show all") rebuilds the view once.
    void refilterSoon () { refilterPending = true; }

    /// Counts the new rows of the filtered view for the traffic summary.
    void rowsAppended (size_t firstRow, size_t count) override;
    /// A rebuilt view has no new rows to speak of.
    void rowsDropped (size_t) override {}
    void rowsReset () override {}

    AppContext appContext;
    /// Speaks to a screen reader; outlives the endpoints, whose changes it is told about.
    Announcer announcer;
    /// False until the first settled endpoint list is applied: the endpoints there already are, which are not news.
    bool announcing { false };
    /// The endpoints listed when the app's endpoint was last published.
    std::set<int> listedBeforePublish;
    /// Waits for each burst of endpoint list changes to end.
    Settling endpointList { DeviceInfo::now () };
    /// How often, in seconds, the device statuses are looked at: a status is news to a listener, not to a tick.
    static constexpr double statusCheckInterval { 0.5 };
    /// When the device statuses were last looked at, on DeviceInfo::now ().
    double statusesCheckedAt { 0.0 };
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    MidiProperties midiProperties;
    EventFilter eventFilter;
    /// The mutes and solos of the endpoints listed now.
    EndpointMutes mutes;
    /// Which capture is shown; the list the devices are in is its devices ().
    CaptureViewer viewer;
    bool refilterPending { false };
    std::shared_ptr<scope::Capture> capture;
    /// Every endpoint times its records on this clock; restarted by a clear. Message thread only.
    CaptureClock clock;
    juce::ump::Endpoints* endpoints;
    juce::ump::Session session;
    /// Every endpoint the app records: the devices, and in Debug builds the synthetic one.
    std::vector<std::unique_ptr<Endpoint>> recordedEndpoints;
    /// One for each of recordedEndpoints, in the same order.
    std::vector<std::unique_ptr<AnnouncedEndpoint>> announcedEndpoints;
    /// One for each of recordedEndpoints: forgets its profiles as it disconnects and reconnects.
    std::vector<std::unique_ptr<ProfileForgetter>> profileForgetters;
    /// The MIDI-CI conversation with each device.
    CiConversations conversations;
    /// The app as a MIDI-CI Responder: hears every endpoint, paused or not, through its tap.
    AppResponder responder;
    /// The app's own endpoint: its row's source, which publishes it (owned by the row's Endpoint), and what decides
    /// when it is published.
    AppEndpointSource* appSource { nullptr };
    std::unique_ptr<AppEndpoint> appEndpoint;
    /// The endpoint index of the app's own row.
    int ownIndex { -1 };
    /// The UMP Stream messages that reached the app's own endpoint since the last tick, to answer.
    std::vector<scope::Packet> streamArrived;
};