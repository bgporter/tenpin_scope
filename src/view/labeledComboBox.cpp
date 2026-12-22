// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "labeledComboBox.h"

#include "lookAndFeel.h"

LabeledComboBox::LabeledComboBox (juce::StringRef labelText, int labelWidth)
: labelWidth { labelWidth }
{
    label.setText (labelText, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (label);
    addAndMakeVisible (comboBox);
    // a screen reader finds the combo box named by the label, and not the label again on its own
    comboBox.setTitle (labelText);
    label.setAccessible (false);
    lookAndFeelChanged ();
}

void LabeledComboBox::resized ()
{
    auto bounds = getLocalBounds ();
    label.setBounds (bounds.removeFromLeft (labelWidth));
    bounds.removeFromLeft (kGap);
    comboBox.setBounds (bounds);
}

void LabeledComboBox::lookAndFeelChanged ()
{
    if (auto* lnf = _10PinLookAndFeel::getFrom (*this))
    {
        label.setFont (lnf->getLabelFont ());
        label.setColour (juce::Label::textColourId, lnf->getPalette ().menuText.get ());
    }
}
