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

#include <JuceHeader.h>

#include "controller/streamResponder.h"
#include "model/appEndpointSettings.h"
#include "model/appEndpointState.h"

/// 16 random hex digits: a new Product Instance ID.
juce::String randomProductInstanceId ();

/**
 * @brief Publishes the app as a virtual MIDI 2.0 endpoint while its saved setting is on and the system can, and keeps
 * AppEndpointState up to date for the views.
 *
 * Before each publish it chooses the Product Instance ID: the saved one, or a new one saved on the first run. It uses
 * a fresh one for this run, unsaved, if another instance of the app on this machine holds the saved one (the first
 * to publish holds it until it quits), or if another endpoint the system lists has the app's identity and that ID.
 *
 * It says only what the user didn't do: publishing failing at launch, being lost with the system's service, and
 * coming back with it. Turning the switch by hand is not announced; the switch is the feedback. Message thread only.
 */
class AppEndpoint
{
public:
    /// The system: whether it can publish, and the virtual endpoint itself.
    struct Publisher
    {
        virtual ~Publisher () = default;
        /// Why the system can't publish now; available if it can.
        virtual PublishReason availability () const = 0;
        /// Creates the endpoint, as described; false if the system didn't.
        virtual bool publish (const StreamDescription& description) = 0;
        /// Takes the endpoint away; nothing if there is none.
        virtual void unpublish () = 0;
        /**
         * @brief Claims the saved Product Instance ID for this instance, among the app's instances running on this
         * machine (they share the saved settings); false if another one holds it. A claim is kept until the app
         * quits, even while this instance publishes a fresh ID or nothing: a later instance then uses a fresh one.
         */
        virtual bool claimSavedProductInstanceId () = 0;
        /// True if an endpoint the system lists, other than the app's own, has this identity and Product Instance ID.
        virtual bool isTaken (const scope::CiDeviceIdentity& identity, const juce::String& productInstanceId) const = 0;
    };

    struct Hooks
    {
        /// Says something to a screen reader.
        std::function<void (const juce::String&)> say;
        /// The endpoint was published, as described, or taken away.
        std::function<void (const StreamDescription&)> published;
        std::function<void ()> unpublished;
        /// The published endpoint was taken away, to stay away or to be published afresh: called while there is
        /// none, so nothing more can arrive at the old one.
        std::function<void ()> withdrawn;
    };

    /**
     * @param identity The app's Device Identity, which the endpoint is published with.
     */
    AppEndpoint (AppEndpointSettings settings, AppEndpointState state, Publisher& publisher,
                 scope::CiDeviceIdentity identity, Hooks hooks);
    ~AppEndpoint ();

    /// At launch: publishes if the setting is on, saying so if it can't.
    void start ();
    /// The system's virtual MIDI 2.0 service started or stopped: publishes or unpublishes to match, saying so.
    void serviceChanged ();
    /**
     * @brief What the app's own discovery learned about another endpoint: its identity and Product Instance ID. If it
     * has the published endpoint's manufacturer, family, model and ID and was listed before it was published (the
     * newcomer yields), this run takes a fresh ID, unsaved, and publishes again. The system can't always show
     * another app's identity (macOS lists an endpoint published by a process started earlier as two one-way halves),
     * so the check at publishing can miss it.
     */
    void heardOf (const scope::CiDeviceIdentity& other, const juce::String& productInstanceId, bool listedBeforeOurs);
    /// Unpublishes, without a word: the app is quitting. Call it while the publisher is still there.
    void stop ();

    /// What the endpoint says about itself, published or not.
    StreamDescription description () const;

private:
    /// Why a publish is being tried, which decides what is said.
    enum class Cause
    {
        launch,
        user,
        service
    };
    /// Publishes or unpublishes to match the setting and the system.
    void update (Cause cause);
    /// The Product Instance ID for a publish now.
    juce::String chooseProductInstanceId ();
    /// A new Product Instance ID, unsaved: not \c avoiding, and not one a listed endpoint with the app's identity has.
    juce::String freshProductInstanceId (const juce::String& avoiding) const;
    void say (const juce::String& text);

    AppEndpointSettings settings;
    AppEndpointState state;
    Publisher& publisher;
    scope::CiDeviceIdentity identity;
    Hooks hooks;
};
