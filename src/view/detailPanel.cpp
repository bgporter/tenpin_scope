// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "detailPanel.h"

DetailPanel::DetailPanel (AppContext& theAppContext)
: runtimeContext { theAppContext }
, devicePanel { theAppContext }
, appEndpointPanel { theAppContext }
, recordPanel { theAppContext }
{
    setTitle ("Detail panel");
    addChildComponent (devicePanel);
    addChildComponent (appEndpointPanel);
    addChildComponent (recordPanel);
    runtimeContext.detailShowsRecord.onPropertyChange ([this] (const juce::Identifier&) { showChosen (); });
    // the app's own row has a panel of its own
    runtimeContext.selectedEndpoint.onPropertyChange ([this] (const juce::Identifier&) { showChosen (); });
    runtimeContext.midiProperties.savedCapture.onPropertyChange ([this] (const juce::Identifier&) { showChosen (); });
}

void DetailPanel::resized ()
{
    devicePanel.setBounds (getLocalBounds ());
    appEndpointPanel.setBounds (getLocalBounds ());
    recordPanel.setBounds (getLocalBounds ());
}

void DetailPanel::visibilityChanged ()
{
    showChosen ();
}

void DetailPanel::showChosen ()
{
    const bool record   = runtimeContext.detailShowsRecord.get ();
    const int selected  = runtimeContext.selectedEndpoint.get ();
    // a saved capture has a row for the app's own endpoint too, but its panel is about the one there is now
    const bool own      = selected >= 0 && !runtimeContext.midiProperties.isViewing ()
                     && selected == runtimeContext.appEndpoint.endpointIndex.get ();
    devicePanel.setVisible (isVisible () && !record && !own);
    appEndpointPanel.setVisible (isVisible () && !record && own);
    recordPanel.setVisible (isVisible () && record);
}

#if RUN_UNIT_TESTS
#include "test/test_DetailPanel.inl"
#endif
