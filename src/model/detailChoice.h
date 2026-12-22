// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <cstdint>

#include "appContext.h"
#include "persistentContext.h"
#include "runtimeContext.h"

/**
 * @brief What the detail panel shows (a device, or one record in full) and whether it is showing.
 *
 * Whatever was asked for last is shown, and asking for what is already showing hides the panel. The menu's
 * Detail Panel item shows or hides it with what it last showed; until it has shown a record, that is the device
 * selected in the sidebar.
 */
class DetailChoice
{
public:
    explicit DetailChoice (AppContext& appContext);

    /// True while the panel is showing (whatever it shows).
    bool visible () const;
    /// True while the panel is showing the record with this sequence number.
    bool showsRecord (uint64_t sequence) const;
    /// True while the panel is showing the device of the endpoint with this index.
    bool showsDevice (int endpointIndex) const;

    /// An expandable row's button: shows its record, or hides the panel if it is showing it already.
    void toggleRecord (uint64_t sequence);
    /// An endpoint's info button: selects the endpoint and shows its device, or hides the panel if it is showing
    /// it already.
    void toggleDevice (int endpointIndex);
    /// The menu's Detail Panel item: shows or hides the panel, with what it last showed.
    void toggleVisible ();
    /// The panel's close button: hides it. Shown again, it shows what it showed.
    void hide ();

private:
    RuntimeContext runtimeContext;
    PersistentContext persistentContext;
};
