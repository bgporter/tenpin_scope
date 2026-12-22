// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "appEndpointPanel.h"
#include "devicePanel.h"
#include "recordPanel.h"
#include "model/appContext.h"
#include "model/runtimeContext.h"

/**
 * @brief The panel under the event list that shows more about one thing than a row or the sidebar can: the
 * device of the endpoint selected in the sidebar (DevicePanel), the app's own endpoint when its row is selected
 * (AppEndpointPanel), or one record in full (RecordPanel). What it shows is chosen through DetailChoice.
 */
class DetailPanel : public juce::Component
{
public:
    explicit DetailPanel (AppContext& theAppContext);

    void resized () override;
    void visibilityChanged () override;

private:
    /// Shows the device, the app's endpoint or the record, as chosen; none while the panel is hidden, so none works
    /// unseen.
    void showChosen ();

    RuntimeContext runtimeContext;
    DevicePanel devicePanel;
    AppEndpointPanel appEndpointPanel;
    RecordPanel recordPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetailPanel)
};
