// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <memory>

#include <JuceHeader.h>

#include "controller/captureGuard.h"

/**
 * @brief The dialogs a CaptureGuard asks through: the prompt about an unsaved capture, and where to save it (with
 * the message shown when that fails). It must live as long as the guard does.
 */
class CaptureDialogs
{
public:
    /// The prompts are shown over the window of \c theOwner.
    explicit CaptureDialogs (juce::Component& theOwner)
    : owner { theOwner }
    {
    }

    CaptureGuard::Dialogs functions ();

private:
    void ask (CaptureGuard::Reason reason, std::function<void (CaptureGuard::Answer)> reply);
    void save (CaptureGuard::Writer write, std::function<void (bool)> done);

    juce::Component& owner;
    /// The name dialog, kept until the next save: it can't be destroyed from its own callback.
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_WEAK_REFERENCEABLE (CaptureDialogs)
    JUCE_DECLARE_NON_COPYABLE (CaptureDialogs)
};

