// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

class DataViewHeader : public juce::Component
{
public:
    DataViewHeader (AppContext& context);

    void paint (juce::Graphics& g) override;
    void resized () override;
    /// Only holds the column titles, which a screen reader finds as text.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

    static constexpr int kHeaderHeight { 32 };

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DataViewHeader)
    AppContext appContext;
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    juce::Label endpointsLabel;
    juce::Label timeLabel;
    juce::Label endpointLabel;
    juce::Label eventLabel;
    juce::Label dataLabel;
};
