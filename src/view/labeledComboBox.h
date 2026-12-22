// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/**
 * @brief A label + combo box pair laid out in a single row.
 *
 * The label occupies a fixed-width strip on the left; the combo box fills
 * the remainder. Font and colour are sourced from _10PinLookAndFeel and
 * updated automatically when the look and feel changes.
 *
 * comboBox is public so callers can populate items and wire up callbacks
 * without this class needing to know about the app context.
 */
class LabeledComboBox : public juce::Component
{
public:
    LabeledComboBox (juce::StringRef labelText, int labelWidth = 120);

    void resized () override;
    void lookAndFeelChanged () override;
    /// The pair is no more than its combo box to a screen reader.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

    juce::ComboBox comboBox;

private:
    static constexpr int kGap { 4 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabeledComboBox)
    juce::Label label;
    int labelWidth;
};
