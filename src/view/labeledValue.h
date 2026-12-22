// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "model/appContext.h"

/**
 * @brief A component that displays a (label, value) pair as styled inline text.
 *
 * Uses juce::AttributedString and juce::TextLayout to render a bold, muted label
 * followed by a bright value on a single line. Font and colour constants are
 * hardcoded for now and will be driven by AppContext/PersistentContext in a
 * future iteration.
 */
class LabeledValue : public juce::Component
{
public:
    /**
     * @brief Construct a LabeledValue.
     *
     * @param ctx       Application context (reserved for future font/colour lookup).
     * @param label     Short label string; if non-empty, rendered as "label: ".
     * @param value     Value string rendered after the label.
     */
    LabeledValue (AppContext& ctx, juce::StringRef label, juce::Colour labelColor, juce::StringRef value,
                  juce::Colour valueColor);

    /// Text styled already, for a value that is not all one colour.
    explicit LabeledValue (const juce::AttributedString& styled);

    /** @return The natural rendered height of this component's text layout. */
    float getHeight () const { return text.getHeight (); }

    /** @return The natural rendered width of this component's text layout. */
    float getWidth () const { return text.getWidth (); }

    void paint (juce::Graphics& g) override;

private:
    juce::TextLayout text;
    float baselineBelowMiddle { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabeledValue)
};
