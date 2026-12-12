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

#include <JuceHeader.h>

/// Whether the system can publish the app's own endpoint now, or why not.
enum class PublishReason
{
    available,
    /// macOS before 15 has no virtual MIDI 2.0 endpoints.
    needsNewerMacOs,
    /// Windows publishes MIDI 2.0 endpoints only through Windows MIDI Services.
    needsWindowsMidiServices,
    /// The platform has no virtual MIDI 2.0 endpoints.
    notSupported,
    /// The platform has them, but its virtual MIDI 2.0 service isn't running.
    serviceNotRunning,
    /// The system was asked to create the endpoint, and didn't.
    failed
};

/// The one wording of each reason, for the panel's reason line and the announcements; empty for available.
juce::String publishReasonText (PublishReason reason);

/**
 * @brief The app's own endpoint as it stands this run, kept by AppEndpoint for the views: whether it is published,
 * why it can't be, and the identity it is (or would be) published with. Runtime state.
 */
class AppEndpointState : public cello::Object
{
public:
    static const inline juce::Identifier type { "AppEndpointState" };

    AppEndpointState (const cello::Object& parentOrSelf)
    : cello::Object { type.toString (), parentOrSelf }
    {
    }

    /// True while other apps can find it.
    MAKE_VALUE_MEMBER (bool, published, false);
    /// Why it can't be published now (a PublishReason); available if it can.
    MAKE_VALUE_MEMBER (int, reason, static_cast<int> (PublishReason::available));
    /// The Product Instance ID it is published with this run; empty until it is first published.
    MAKE_VALUE_MEMBER (juce::String, productInstanceId, {});
    /// @name The Device Identity it is published with, packed as DeviceInfo packs it
    ///@{
    /// The three manufacturer ID bytes, first byte most significant.
    MAKE_VALUE_MEMBER (int, manufacturerId, 0);
    MAKE_VALUE_MEMBER (int, deviceFamily, 0);
    MAKE_VALUE_MEMBER (int, modelNumber, 0);
    /// The four software revision bytes, first byte most significant.
    MAKE_VALUE_MEMBER (int, softwareRevision, 0);
    ///@}
    /// The app's MUID, which its one Function Block answers MIDI-CI with.
    MAKE_VALUE_MEMBER (int, muid, 0);
    /// The endpoint index of its row in the endpoint list, or -1 before there is one.
    MAKE_VALUE_MEMBER (int, endpointIndex, -1);

    PublishReason publishReason () const { return static_cast<PublishReason> (reason.get ()); }
    /// The switch can be turned on, or is on (and can always be turned off).
    bool canSwitch (bool switchedOn) const { return switchedOn || publishReason () == PublishReason::available; }
};
