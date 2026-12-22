// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "panelIconButton.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/midiProperties.h"
#include "model/runtimeContext.h"

/**
 * @brief The button in the "Endpoints" header: condenses every card if any is full size, and otherwise expands them
 * all. Its icon and title say which the next press will do, worked out from the endpoints' own condensed values.
 */
class CondenseAllButton : public PanelIconButton,
                          private juce::ValueTree::Listener
{
public:
    explicit CondenseAllButton (AppContext& theAppContext);
    ~CondenseAllButton () override;

private:
    bool anyFullSize () const;
    /// The icon, title and tooltip for what a press would do now.
    void update ();

    void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& property) override;
    void valueTreeChildAdded (juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved (juce::ValueTree& parent, juce::ValueTree& child, int index) override;

    RuntimeContext runtimeContext;
    MidiProperties midiProperties;
    /// The endpoints' tree, listened to for cards changing size and endpoints coming and going.
    juce::ValueTree endpoints;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CondenseAllButton)
};
