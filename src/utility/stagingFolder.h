// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/**
 * @brief Somewhere to write a file whole before moving it over \c destination, on the same volume so that the move
 * can't leave part of one. On macOS it is a folder the system makes for this and is deleted with the object: in the
 * App Sandbox the user's choice of a file doesn't let the app write beside it. Elsewhere it is the destination's folder.
 */
class StagingFolder
{
public:
    explicit StagingFolder (const juce::File& destination);
    ~StagingFolder ();

    const juce::File& folder () const { return staging; }

private:
    /// The system's folder for replacing \c destination, or an invalid File when there is none.
    static juce::File makeSystemFolder (const juce::File& destination);

    const juce::File made;
    const juce::File staging;

    JUCE_DECLARE_NON_COPYABLE (StagingFolder)
};
