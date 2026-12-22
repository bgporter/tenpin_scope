// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <optional>

#include <JuceHeader.h>

namespace scope
{

/**
 * @brief A document with a partial update applied: an object whose keys are JSON Pointers (RFC 6901) into the
 * document and whose values replace what each one points to, as in a partial Set or a subscription's "partial"
 * update.
 *
 * Each pointer must lead to a place the document already has: a key of an object, or an index of an array. Nothing
 * comes back if the update is not an object or any pointer does not lead anywhere; the document is not changed.
 */
std::optional<juce::var> applyJsonPointers (const juce::var& document, const juce::var& update);

} // namespace scope
