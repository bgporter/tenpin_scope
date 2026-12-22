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
    Endpoints endpoints;
};