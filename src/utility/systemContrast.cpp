// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "systemContrast.h"

#if !JUCE_MAC

// Only macOS reports the setting so far: elsewhere it is always off, and never changes.
namespace systemContrast
{
bool wantsMore ()
{
    return false;
}

juce::String settingName ()
{
    return {};
}

struct Watcher::Impl
{
};

Watcher::Watcher (std::function<void ()>) {}

Watcher::~Watcher () = default;
} // namespace systemContrast

#endif
