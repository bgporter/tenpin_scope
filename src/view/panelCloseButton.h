// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>
#include <ImageData.h>

#include "panelIconButton.h"
#include "model/appContext.h"
#include "model/detailChoice.h"

/**
 * @brief The close icon at the right-hand end of the detail panel's header: hides the panel, whatever it shows.
 */
class PanelCloseButton : public PanelIconButton
{
public:
    explicit PanelCloseButton (AppContext& theAppContext)
    : PanelIconButton { "Hide the detail panel", ImageData::close_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
                        ImageData::close_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize }
    , appContext { theAppContext }
    {
        setTooltip ("Hide the detail panel");
        onClick = [this] { DetailChoice { appContext }.hide (); };
    }

private:
    AppContext appContext;
};
