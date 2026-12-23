// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

struct Endpoints : public cello::Object
{
public:
    static const inline juce::Identifier type { "Endpoints" };
    Endpoints (const cello::Object& parentOrSelf)
    : cello::Object { type.toString (), parentOrSelf }
    {
    }
};

class MidiProperties : public cello::Object
{
public:
    static const inline juce::Identifier type { "MidiProperties" };

    MidiProperties (const cello::Object& parentOrSelf)
    : cello::Object { type.toString (), parentOrSelf }
    , endpoints { *this }
    {
    }

    MAKE_VALUE_MEMBER (bool, pause, false);
    /// The name of the saved capture's file while one is being viewed, when the endpoints listed are the saved ones;
    /// empty while the app is live. The one place this is kept: only CaptureViewer changes it.
    MAKE_VALUE_MEMBER (juce::String, savedCapture, {});
    /// True while a saved capture is being viewed: nothing is recorded, and nothing is sent but the app's answers.
    bool isViewing () const { return savedCapture.get ().isNotEmpty (); }
    Endpoints endpoints;
};