/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */


#include "appEndpointPanel.h"

#include "deviceInfoText.h"
#include "lookAndFeel.h"
#include "paletteContrast.h"

namespace
{
constexpr int kHeaderHeight { 28 };
constexpr int kRowHeight { 24 };
constexpr int kLabelWidth { 150 };
} // namespace

AppEndpointPanel::AppEndpointPanel (AppContext& theAppContext)
: persistentContext { theAppContext }
, runtimeContext { theAppContext }
, settings { persistentContext.appEndpoint }
, state { runtimeContext.appEndpoint }
, closeButton { theAppContext }
{
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);
    addAndMakeVisible (closeButton);

    publishToggle.setTitle (publishToggle.getButtonText ());
    publishToggle.setTooltip ("Other MIDI 2.0 apps and devices on this computer can find and talk to this app");
    publishToggle.onClick = [this] { settings.publish = publishToggle.getToggleState (); };
    addAndMakeVisible (publishToggle);

    nameLabel.attachToComponent (&nameEditor, true);
    nameEditor.setTitle ("Endpoint name");
    nameEditor.setTooltip ("Other apps see this name; it can be changed only while the app is not published");
    nameEditor.onReturnKey = [this] { commitName (); };
    nameEditor.onFocusLost = [this] { commitName (); };
    nameEditor.onEscapeKey = [this] { nameEditor.setText (settings.name.get (), juce::dontSendNotification); };
    addAndMakeVisible (nameEditor);

    addChildComponent (reasonLabel);

    for (const auto* label : { "Manufacturer", "Family", "Model", "Software revision", "Product Instance ID", "MUID",
                               "Function Block" })
    {
        auto* l = fieldLabels.add (new juce::Label ({}, label));
        auto* v = fieldValues.add (new juce::Label ());
        // a screen reader hears the value as "label: value"
        l->setAccessible (false);
        v->setTitle (label);
        addAndMakeVisible (l);
        addAndMakeVisible (v);
    }

    const auto refresh = [this] (const juce::Identifier&) { update (); };
    settings.publish.onPropertyChange (refresh);
    settings.name.onPropertyChange (refresh);
    state.published.onPropertyChange (refresh);
    state.reason.onPropertyChange (refresh);
    state.productInstanceId.onPropertyChange (refresh);
    state.muid.onPropertyChange (refresh);

    lookAndFeelChanged ();
    update ();
}

void AppEndpointPanel::update ()
{
    const bool on = settings.publish.get ();
    const auto name = settings.name.get ();
    titleLabel.setText (name + " (this app)", juce::dontSendNotification);
    publishToggle.setToggleState (on, juce::dontSendNotification);
    publishToggle.setEnabled (state.canSwitch (on));
    // the published block can't be renamed, and its name is the endpoint's
    nameEditor.setEnabled (!on);
    if (!nameEditor.hasKeyboardFocus (true))
        nameEditor.setText (name, juce::dontSendNotification);

    const auto reason = publishReasonText (state.publishReason ());
    reasonLabel.setText (reason, juce::dontSendNotification);
    reasonLabel.setVisible (reason.isNotEmpty ());

    const auto productId = state.productInstanceId.get ();
    const juce::String values[] {
        deviceInfoText::manufacturerText (state.manufacturerId.get ()),
        juce::String (state.deviceFamily.get ()),
        juce::String (state.modelNumber.get ()),
        deviceInfoText::revisionText (state.softwareRevision.get ()),
        productId.isNotEmpty () ? productId : juce::String ("Chosen when it is first published"),
        deviceInfoText::muidText (state.muid.get ()),
        "Block 0, groups 1-16, sends and receives, MIDI-CI " + deviceInfoText::ciVersionText (2),
    };
    for (int i = 0; i < fieldValues.size (); ++i)
        fieldValues[i]->setText (values[i], juce::dontSendNotification);
    resized ();
}

void AppEndpointPanel::commitName ()
{
    settings.rename (nameEditor.getText ());
    // what the settings kept: cut to length, or the default for an empty name
    nameEditor.setText (settings.name.get (), juce::dontSendNotification);
}

void AppEndpointPanel::lookAndFeelChanged ()
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette = laf->getPalette ();
    titleLabel.setFont (laf->getLabelFont ());
    titleLabel.setColour (juce::Label::textColourId, palette.defaultText.get ());
    reasonLabel.setFont (laf->getValueFont ());
    reasonLabel.setColour (juce::Label::textColourId, palette.warningText.get ());
    for (auto* l : fieldLabels)
    {
        l->setFont (laf->getLabelFont ());
        l->setColour (juce::Label::textColourId, palette.secondaryText.get ());
    }
    for (auto* v : fieldValues)
    {
        v->setFont (laf->getValueFont ());
        v->setColour (juce::Label::textColourId, palette.defaultText.get ());
    }
    nameLabel.setColour (juce::Label::textColourId, palette.secondaryText.get ());
    // the look and feel gives toggles menuText, for widgetBackground; this one sits straight on the panel
    publishToggle.setColour (juce::ToggleButton::textColourId, palette.defaultText.get ());
    publishToggle.setColour (juce::ToggleButton::tickColourId, palette.defaultText.get ());
    // the name field sits on widgetBackground, as the combo boxes and buttons do, so its text is theirs (as the
    // Properties tab's resId field)
    nameEditor.setColour (juce::TextEditor::backgroundColourId, palette.widgetBackground.get ());
    nameEditor.setColour (juce::TextEditor::textColourId, palette.menuText.get ());
    nameEditor.setColour (juce::TextEditor::highlightColourId, palette.highlightedFill.get ());
    nameEditor.setColour (juce::TextEditor::highlightedTextColourId, palette.highlightedText.get ());
    nameEditor.applyColourToAllText (palette.menuText.get ());
    nameEditor.setTextToShowWhenEmpty (appEndpoint::defaultName, palette.placeholderText.get ());
    repaint ();
}

void AppEndpointPanel::paint (juce::Graphics& g)
{
    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        const auto& palette = laf->getPalette ();
        g.fillAll (palette.surfaceMid.get ());
        g.setColour (palette.divider.get ());
        g.drawHorizontalLine (kHeaderHeight - 1, 0.0f, static_cast<float> (getWidth ()));
    }
}

void AppEndpointPanel::resized ()
{
    auto bounds = getLocalBounds ();
    auto header = bounds.removeFromTop (kHeaderHeight).reduced (6, 2);
    closeButton.setBounds (header.removeFromRight (PanelCloseButton::kSize).withSizeKeepingCentre (
        PanelCloseButton::kSize, PanelCloseButton::kSize));
    titleLabel.setBounds (header);

    bounds = bounds.reduced (8, 4);
    publishToggle.setBounds (bounds.removeFromTop (kRowHeight));
    auto nameRow = bounds.removeFromTop (kRowHeight + 4).reduced (0, 2);
    nameRow.removeFromLeft (kLabelWidth);
    nameEditor.setBounds (nameRow.removeFromLeft (std::min (nameRow.getWidth (), 320)));
    if (reasonLabel.isVisible ())
        reasonLabel.setBounds (bounds.removeFromTop (kRowHeight));
    bounds.removeFromTop (4);
    for (int i = 0; i < fieldLabels.size (); ++i)
    {
        auto row = bounds.removeFromTop (kRowHeight);
        fieldLabels[i]->setBounds (row.removeFromLeft (kLabelWidth));
        fieldValues[i]->setBounds (row);
    }
}

#if RUN_UNIT_TESTS
#include "test/test_AppEndpointPanel.inl"
#endif
