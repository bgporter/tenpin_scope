// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "paletteChoice.h"

#include "paletteSpec.h"

namespace paletteChoice
{
Shown shownPalette (bool systemWantsMoreContrast, const juce::String& savedName, bool contrastOverrideOff)
{
    if (systemWantsMoreContrast && savedName == PaletteSpec::defaultName && !contrastOverrideOff)
        return { PaletteSpec::highContrastName, true };
    return { savedName, false };
}
} // namespace paletteChoice

#if RUN_UNIT_TESTS
#include "test/test_PaletteChoice.inl"
#endif
