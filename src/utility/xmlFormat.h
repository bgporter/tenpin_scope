// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <juce_core/juce_core.h>

/// How the app writes XML that people read and edit: each attribute on its own line, lined up under the first.
inline juce::XmlElement::TextFormat oneAttributePerLine ()
{
    juce::XmlElement::TextFormat format;
    // JUCE starts a new line once the attributes on this one are longer than this, so any attribute is
    format.lineWrapLength = 0;
    return format;
}
