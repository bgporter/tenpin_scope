// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <juce_core/juce_core.h>

#include <functional>
#include <memory>

/**
 * @brief The operating system's increased-contrast setting: on macOS, Accessibility > Display > Increase contrast.
 * Other platforms report it off for now (Windows contrast themes are #65).
 */
namespace systemContrast
{
/// True while the system asks apps for more contrast.
bool wantsMore ();

/// How the palette menu names the setting that put High Contrast on show, e.g. "System: Increase contrast".
juce::String settingName ();

/// Calls back on the message thread each time the setting may have changed, for as long as it lives.
class Watcher
{
public:
    explicit Watcher (std::function<void ()> onChange);
    ~Watcher ();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    JUCE_DECLARE_NON_COPYABLE (Watcher)
};
} // namespace systemContrast
