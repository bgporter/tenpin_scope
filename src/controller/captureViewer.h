// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <memory>
#include <string>
#include <vector>

#include <JuceHeader.h>

#include "midi/capture/savedCapture.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "model/runtimeContext.h"

/**
 * @brief Switches the app between live and viewing a saved capture (see docs/adr/0008), in the one window: the views
 * go on showing the same capture and endpoint list, whose contents are changed under them.
 *
 * While viewing, the app's endpoint list and the capture hold what was saved. The real endpoints are kept aside in a
 * list of their own (devices ()), as nothing that is about them may take a saved endpoint for one: the endpoint
 * indexes of the two mean different endpoints. MidiController owns it, and does what the switch means for the devices.
 */
class CaptureViewer
{
public:
    explicit CaptureViewer (AppContext& context);

    bool isViewing () const { return shown.isViewing (); }

    /// Shows a saved capture, from the file called \c name, in place of the live capture or the one shown now. The live
    /// capture is cleared.
    void open (const scope::SavedCapture& saved, const juce::String& name);
    /// Goes back to live: an empty capture, the real endpoints as they are now, and recording not paused.
    void close ();

    /// The list the real endpoints are in: the app's own while live, the one they are kept in while viewing.
    MidiProperties& devices () { return isViewing () ? aside : shown; }

    /// The endpoints of the saved capture, in the order they are listed; none while live.
    const std::vector<std::unique_ptr<MidiEndpointProperties>>& endpoints () const { return savedEndpoints; }

private:
    /// Clears the capture, as the user does, and leaves nothing selected or paused.
    void startOver ();
    /// Lists the endpoints of \c saved, with new mutes and solos.
    void list (const scope::SavedCapture& saved);
    void unlistSaved ();
    /// Records the saved packets into the capture log.
    void replay (const scope::SavedCapture& saved);

    AppContext appContext;
    RuntimeContext runtimeContext;
    MidiProperties shown;
    MidiProperties aside;
    std::vector<std::unique_ptr<MidiEndpointProperties>> savedEndpoints;
    /// What the live capture called its endpoints, and which was selected.
    std::vector<std::string> liveNames;
    int liveSelection { -1 };
};
