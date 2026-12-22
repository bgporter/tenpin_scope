// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "panelCloseButton.h"
#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

/**
 * @brief The detail panel for the app's own endpoint: the publish switch, the name, why publishing isn't available,
 * and the identity it is published with (manufacturer, family, model, revision, Product Instance ID, MUID and its one
 * block). It reads AppEndpointSettings and AppEndpointState only.
 */
class AppEndpointPanel : public juce::Component
{
public:
    explicit AppEndpointPanel (AppContext& theAppContext);

    void paint (juce::Graphics& g) override;
    void resized () override;
    void lookAndFeelChanged () override;

private:
    /// Shows the settings and the state as they stand.
    void update ();
    /// Saves what is in the name field, as far as the settings take it, and shows what they kept.
    void commitName ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppEndpointPanel)
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    AppEndpointSettings settings;
    AppEndpointState state;
    juce::Label titleLabel;
    PanelCloseButton closeButton;
    juce::ToggleButton publishToggle { "Publish this app as a MIDI 2.0 endpoint" };
    juce::Label nameLabel { {}, "Name" };
    juce::TextEditor nameEditor;
    juce::Label reasonLabel;
    /// The identity, one field to a label pair.
    juce::OwnedArray<juce::Label> fieldLabels;
    juce::OwnedArray<juce::Label> fieldValues;
};
