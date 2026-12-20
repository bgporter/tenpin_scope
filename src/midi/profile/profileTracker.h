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
#include <map>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "profileRegistry.h"

namespace scope
{

/**
 * @brief Which profiles each endpoint's device has enabled, as the MIDI-CI traffic recorded so far says, and what they
 * make of the channel voice records they cover.
 *
 * Ingest feeds it each received CI profile message as it records it (hear ()) and asks it about each channel voice
 * packet (interpret ()), in capture order, so the state at a packet is exactly what was reported before it. It
 * reads nothing but what it is given: not the app's model of the device, and not the controller's tick.
 *
 * Only profiles the registry knows are tracked. A report changes what is enabled; a request to switch a profile on
 * or off does not (the device's report says whether it did), and neither does a profile being added or removed
 * from the ones a device offers, unless it was enabled.
 */
class ProfileTracker
{
public:
    explicit ProfileTracker (const ProfileRegistry& theRegistry = ProfileRegistry::standard ())
    : registry { theRegistry }
    {
    }

    /// The first group of the function block \c group is in, and how many groups it spans; given the endpoint index.
    using FunctionBlockGroups = std::function<std::pair<int, int> (int endpointIndex, int group)>;
    /// Says where function blocks are, so a function block profile covers all of its groups. Without it, such a
    /// profile covers only the group its report came on.
    void setFunctionBlockGroups (FunctionBlockGroups groups) { functionBlockGroups = std::move (groups); }

    /// Hears a MIDI-CI message that was received (a MessageType::ci message). Only the profile messages that say
    /// what is enabled matter: Profile Inquiry Reply, Profile Enabled, Disabled and Removed reports.
    void hear (const Message& ci);

#if RUN_UNIT_TESTS
    /// The enabled profiles of this endpoint that cover a channel (zero-based) of a group, in the order they were
    /// enabled.
    std::vector<EnabledProfile> covering (int endpointIndex, int group, int channel) const;
#endif

    /// What the profiles that cover a channel voice packet make of it. Every covering profile sees it, so each
    /// builds its state; the first that has something to say gives the result.
    std::optional<Interpretation> interpret (const Packet& packet);

    /// The profiles it knows, which is where the words for what it interpreted come from.
    const ProfileRegistry& profileRegistry () const { return registry; }

    /// Forgets everything heard.
    void forget () { endpoints.clear (); }
    /// Forgets everything an endpoint's device reported: it disconnected, or came back.
    void forget (int endpointIndex) { endpoints.erase (endpointIndex); }
    /// Forgets what was reported on these groups of an endpoint: the MUID of the function block there went or
    /// changed. A dropped profile's interpreter goes with it.
    void forget (int endpointIndex, int firstGroup, int numGroups);

private:
    struct Active
    {
        EnabledProfile profile;
        std::unique_ptr<ProfileInterpreter> interpreter;
    };

    /// Where a report is, as the profile keeps it: the group, or for a function block profile the function block.
    EnabledProfile spotOf (int endpointIndex, const ProfileId& id, int address, int group, int channels) const;
    /// An enabled profile with its function block's span as it is known now.
    EnabledProfile spanned (int endpointIndex, const EnabledProfile& profile) const;
    static bool sameSpot (const EnabledProfile& a, const EnabledProfile& b);
    void enable (int endpointIndex, const EnabledProfile& profile);
    void disable (int endpointIndex, const EnabledProfile& profile);

    const ProfileRegistry& registry;
    FunctionBlockGroups functionBlockGroups;
    std::map<int, std::vector<Active>> endpoints;
};

} // namespace scope
