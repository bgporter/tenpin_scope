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

#include "eventListSettingsView.h"
#include "lookAndFeel.h"

namespace
{
juce::StringArray octaveTypeOptions { "Yamaha (middle C = C3)", "Roland (middle C = C4)" };
juce::StringArray valueFormatTypeOptions { "Decimal", "Hex", "Float (0..1 or -1..1)",
                                           "Midi (0..127 with fractional part)", "Percent (0..100)" };
juce::StringArray dataFormatOptions { "Hex", "Decimal" };
juce::StringArray precisionDigitsOptions { "1", "2", "3", "4" };

} // namespace

EventListSettingsView::EventListSettingsView (AppContext& theAppContext)
: appContext { theAppContext }
, persistentContext { appContext }
, eventViewContext { persistentContext }
, octaveTypeComboBox { "Octave type" }
, valueFormatTypeComboBox { "Value format" }
, dataFormatComboBox { "Data format" }
, precisionDigitsComboBox { "Precision" }
{
    setupButton (showParsedDataButton, "Show parsed event data", eventViewContext.umpShowParsedData.getId ());
    setupButton (showRawDataButton, "Show raw UMP data", eventViewContext.umpShowRawData.getId ());

    setupCombobox (octaveTypeComboBox, eventViewContext.octaveType.getId (), octaveTypeOptions, OctaveType::Yamaha);
    setupCombobox (valueFormatTypeComboBox, eventViewContext.valueFormatType.getId (), valueFormatTypeOptions,
                   ValueFormatType::Decimal);
    valueFormatTypeComboBox.comboBox.setTooltip (
        "How quantities such as velocity, controller values and pitch bend are shown");
    setupCombobox (dataFormatComboBox, eventViewContext.dataFormat.getId (), dataFormatOptions, DataFormat::Hex);
    dataFormatComboBox.comboBox.setTooltip ("How payload bytes such as sysex data are shown");
    setupCombobox (precisionDigitsComboBox, eventViewContext.precision.getId (), precisionDigitsOptions, 2);

    addAndMakeVisible (messageFiltersLabel);
    messageFiltersLabel.setText ("Filters", juce::dontSendNotification);
    messageFiltersLabel.setFont (juce::Font (13.f, juce::Font::bold));
    showAllButton.setTooltip ("Turn every filter in this panel back on. Hidden endpoints stay hidden.");
    showAllButton.onClick = [this] () { eventViewContext.showEverything (); };
    addAndMakeVisible (showAllButton);

    setupButton (showRxButton, "Received (RX)", eventViewContext.showRx.getId ());
    setupButton (showTxButton, "Sent (TX)", eventViewContext.showTx.getId ());
    setupMaskSelector (groupSelector, "Groups", eventViewContext.groupMask);
    setupMaskSelector (channelSelector, "Channels", eventViewContext.channelMask);

    setupButton (showPacketsButton, "Packets", eventViewContext.showUmpData.getId ());
    setupButton (showUtilityButton, "Utility", eventViewContext.showUtility.getId ());
    setupButton (showSystemCommonRealtimeButton, "System Common/Realtime",
                 eventViewContext.showSystemCommonRealtime.getId ());
    setupButton (showChannelVoiceButton, "Channel Voice (MIDI 1/2)", eventViewContext.showChannelVoice.getId ());
    setupButton (showNoteOnOffButton, "Note On/Off", eventViewContext.showNoteOnOff.getId ());
    setupButton (showControlChangeButton, "CC", eventViewContext.showControlChange.getId ());
    setupButton (showProgramChangeButton, "Program Change", eventViewContext.showProgramChange.getId ());
    setupButton (showChannelPressureButton, "Channel Pressure", eventViewContext.showChannelPressure.getId ());
    setupButton (showPitchBendButton, "Pitch Bend", eventViewContext.showPitchBend.getId ());
    setupButton (showPerNoteEventsButton, "Per-Note", eventViewContext.showPerNoteEvents.getId ());
    setupButton (showSysex7Button, "Data 7 (SysEx 7)", eventViewContext.showSysex7.getId ());
    setupButton (showSysex8Button, "Data 8", eventViewContext.showSysex8.getId ());
    setupButton (showSysex8PacketsButton, "SysEx 8", eventViewContext.showSysex8Packets.getId ());
    setupButton (showMixedDataButton, "Mixed Data", eventViewContext.showMixedData.getId ());
    setupButton (showFlexDataButton, "Flex Data", eventViewContext.showFlexData.getId ());
    setupButton (showStreamDataButton, "Stream Data", eventViewContext.showStreamData.getId ());
    setupButton (showUndefinedButton, "Undefined", eventViewContext.showUndefined.getId ());

    setupButton (showMessagesButton, "Messages", eventViewContext.showCombinedData.getId ());
    setupButton (showSysex7MessageButton, "SysEx 7", eventViewContext.showSysex7Message.getId ());
    setupButton (showSysex8MessageButton, "SysEx 8", eventViewContext.showSysex8Message.getId ());
    setupButton (showMixedDataSetMessageButton, "Mixed Data Set", eventViewContext.showMixedDataSetMessage.getId ());
    setupButton (showFlexDataTextMessageButton, "Flex Data Text", eventViewContext.showFlexDataTextMessage.getId ());
    setupButton (showStreamTextMessageButton, "Stream Text", eventViewContext.showStreamTextMessage.getId ());
    setupButton (showMidiCiButton, "MIDI-CI", eventViewContext.showMidiCI.getId ());
    setupButton (showPeChunksButton, "PE chunks", eventViewContext.showPeChunks.getId ());
    setupButton (showPeMessagesButton, "PE messages", eventViewContext.showPeMessages.getId ());

    // cello calls a generic handler only for properties without their own handler on the same wrapper; on this
    // one, only the group and channel masks have their own, and they don't affect which toggles are enabled.
    eventViewContext.onPropertyChange ([this] (const juce::Identifier&) { syncEnabled (); });
    syncEnabled ();

    setSize (panelWidth (), layout (false));
}

void EventListSettingsView::setAvailableWidth (int availableWidth)
{
    twoColumns = availableWidth >= twoColumnThreshold ();
    setSize (panelWidth (), layout (false));
}

void EventListSettingsView::syncEnabled ()
{
    const bool packets = eventViewContext.showUmpData;
    for (auto* btn : { &showUtilityButton, &showSystemCommonRealtimeButton, &showChannelVoiceButton,
                       &showSysex7Button, &showSysex8Button, &showFlexDataButton, &showStreamDataButton,
                       &showUndefinedButton })
        btn->setEnabled (packets);

    const bool channelVoice = packets && eventViewContext.showChannelVoice;
    for (auto* btn : { &showNoteOnOffButton, &showControlChangeButton, &showProgramChangeButton,
                       &showChannelPressureButton, &showPitchBendButton, &showPerNoteEventsButton })
        btn->setEnabled (channelVoice);

    const bool data8 = packets && eventViewContext.showSysex8;
    showSysex8PacketsButton.setEnabled (data8);
    showMixedDataButton.setEnabled (data8);

    const bool messages = eventViewContext.showCombinedData;
    for (auto* btn : { &showSysex7MessageButton, &showSysex8MessageButton, &showMixedDataSetMessageButton,
                       &showFlexDataTextMessageButton, &showStreamTextMessageButton, &showMidiCiButton })
        btn->setEnabled (messages);
    showPeChunksButton.setEnabled (messages && eventViewContext.showMidiCI);
    showPeMessagesButton.setEnabled (messages && eventViewContext.showMidiCI);
}

void EventListSettingsView::setupMaskSelector (MaskSelector& selector, const juce::String& name,
                                               cello::Value<int>& mask)
{
    selector.label.setText (name, juce::dontSendNotification);
    addAndMakeVisible (selector.label);

    auto syncFromMask = [&selector, &mask] ()
    {
        const int bits = mask.get ();
        for (size_t i = 0; i < selector.buttons.size (); ++i)
            selector.buttons[i].setToggleState (((bits >> i) & 1) != 0, juce::dontSendNotification);
    };

    for (size_t i = 0; i < selector.buttons.size (); ++i)
    {
        auto& button = selector.buttons[i];
        button.setButtonText (juce::String (static_cast<int> (i) + 1));
        button.setClickingTogglesState (true);
        button.setConnectedEdges (juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
        button.onClick = [&mask, &button, i] ()
        {
            const int bit = 1 << i;
            mask          = button.getToggleState () ? (mask.get () | bit) : (mask.get () & ~bit);
        };
        addAndMakeVisible (button);
    }
    selector.allButton.onClick  = [&mask] () { mask = 0xFFFF; };
    selector.noneButton.onClick = [&mask] () { mask = 0; };
    addAndMakeVisible (selector.allButton);
    addAndMakeVisible (selector.noneButton);

    syncFromMask ();
    mask.onPropertyChange ([syncFromMask] (const juce::Identifier&) { syncFromMask (); });
}

void EventListSettingsView::paint (juce::Graphics& g)
{
    const auto* lnf    = _10PinLookAndFeel::getFrom (*this);
    const auto palette = lnf->getPalette ();

    g.fillAll (palette.defaultFill.get ());
}

namespace
{
constexpr int margin     = 6;
constexpr int buttonH    = 20;
constexpr int comboH     = 24;
constexpr int gap        = 4;
constexpr int indent     = 16;
constexpr int sectionGap = 8;
} // namespace

void EventListSettingsView::resized ()
{
    layout (true);
}

int EventListSettingsView::layout (bool apply)
{
    // the top block is one column wide, centred; the columns below it start at the left edge
    const auto column = [] (int x) { return juce::Rectangle<int> { x, 0, kColumnWidth, 100000 }.reduced (margin); };
    auto bounds       = column ((panelWidth () - kColumnWidth) / 2);
    const int top     = bounds.getY ();
    auto place     = [apply] (juce::Component& c, juce::Rectangle<int> r)
    {
        if (apply)
            c.setBounds (r);
    };

    // Row 1: display mode toggles side by side
    auto buttonRow = bounds.removeFromTop (buttonH);
    bounds.removeFromTop (gap);
    const int halfWidth = (buttonRow.getWidth () - gap) / 2;
    place (showParsedDataButton, buttonRow.removeFromLeft (halfWidth));
    buttonRow.removeFromLeft (gap);
    place (showRawDataButton, buttonRow);

    // Combobox rows
    place (octaveTypeComboBox, bounds.removeFromTop (comboH));
    bounds.removeFromTop (gap);
    place (valueFormatTypeComboBox, bounds.removeFromTop (comboH));
    bounds.removeFromTop (gap);
    place (dataFormatComboBox, bounds.removeFromTop (comboH));
    bounds.removeFromTop (gap);
    place (precisionDigitsComboBox, bounds.removeFromTop (comboH));

    // Filters section
    bounds.removeFromTop (sectionGap);
    {
        auto row = bounds.removeFromTop (buttonH);
        bounds.removeFromTop (gap);
        place (showAllButton, row.removeFromRight (64));
        place (messageFiltersLabel, row);
    }

    auto placeAt = [&] (juce::Button& btn, int level)
    {
        auto row = bounds.removeFromTop (buttonH);
        row.removeFromLeft (indent * level);
        place (btn, row);
        bounds.removeFromTop (gap);
    };

    // RX / TX side by side
    {
        auto row = bounds.removeFromTop (buttonH);
        bounds.removeFromTop (gap);
        const int half = (row.getWidth () - gap) / 2;
        place (showRxButton, row.removeFromLeft (half));
        row.removeFromLeft (gap);
        place (showTxButton, row);
    }

    // group / channel selectors: a label row with all/none, then 16 toggles in one row
    auto placeSelector = [&] (MaskSelector& selector)
    {
        auto labelRow = bounds.removeFromTop (buttonH);
        bounds.removeFromTop (gap);
        constexpr int smallW = 44;
        place (selector.noneButton, labelRow.removeFromRight (smallW));
        labelRow.removeFromRight (gap);
        place (selector.allButton, labelRow.removeFromRight (smallW));
        place (selector.label, labelRow);

        auto row          = bounds.removeFromTop (buttonH);
        bounds.removeFromTop (gap);
        const int count   = static_cast<int> (selector.buttons.size ());
        const int cellW   = row.getWidth () / count;
        for (int i = 0; i < count; ++i)
            place (selector.buttons[static_cast<size_t> (i)],
                   i == count - 1 ? row : row.removeFromLeft (cellW));
    };
    placeSelector (groupSelector);
    placeSelector (channelSelector);

    // the filters: Packets in the left (or only) column, Messages in the right column or below the packets
    const int columnsTop = bounds.getY () + sectionGap - gap;
    const auto packets   = packetRows ();
    const auto messages  = messageRows ();
    const int packetsW   = columnWidth (packets);
    const int pairLeft   = (panelWidth () - filterColumnsWidth ()) / 2;
    const auto filterColumn = [&] (int x, int w)
    { return juce::Rectangle<int> { x, columnsTop, w, 100000 }.reduced (margin, 0); };

    bounds = twoColumns ? filterColumn (pairLeft, packetsW) : column (0).withTop (columnsTop);
    for (const auto& row : packets)
        placeAt (*row.button, row.level);

    const int packetsBottom = bounds.getY ();
    if (twoColumns)
        bounds = filterColumn (pairLeft + packetsW + kColumnGap, columnWidth (messages));
    else
        bounds.removeFromTop (sectionGap - gap);
    for (const auto& row : messages)
        placeAt (*row.button, row.level);

    // the last row's trailing gap stands in for the bottom margin's first pixels
    return std::max (packetsBottom, bounds.getY ()) - top - gap + 2 * margin;
}

void EventListSettingsView::setupButton (juce::Button& button, const juce::StringRef txt, const juce::Identifier& valId)
{
    addAndMakeVisible (button);
    button.setButtonText (txt);

    auto setButtonStateFromContext = [this, &button, valId] ()
    {
        bool newValue = persistentContext.eventViewContext.getattr<bool> (valId, false);
        button.setToggleState (newValue, juce::dontSendNotification);
    };

    setButtonStateFromContext ();

    // when the button is clicked, update the value in the context
    button.onClick = [this, &button, valId] ()
    { persistentContext.eventViewContext.setattr<bool> (valId, button.getToggleState ()); };

    // when the value in the context changes, update the button's toggle state
    persistentContext.eventViewContext.onPropertyChange (
        valId, [valId, setButtonStateFromContext] (const juce::Identifier& /*id*/) { setButtonStateFromContext (); });
}

std::vector<EventListSettingsView::FilterRow> EventListSettingsView::packetRows ()
{
    return { { &showPacketsButton, 0 },
             { &showUtilityButton, 1 },
             { &showSystemCommonRealtimeButton, 1 },
             { &showChannelVoiceButton, 1 },
             { &showNoteOnOffButton, 2 },
             { &showControlChangeButton, 2 },
             { &showProgramChangeButton, 2 },
             { &showChannelPressureButton, 2 },
             { &showPitchBendButton, 2 },
             { &showPerNoteEventsButton, 2 },
             { &showSysex7Button, 1 },
             { &showSysex8Button, 1 },
             { &showSysex8PacketsButton, 2 },
             { &showMixedDataButton, 2 },
             { &showFlexDataButton, 1 },
             { &showStreamDataButton, 1 },
             { &showUndefinedButton, 1 } };
}

std::vector<EventListSettingsView::FilterRow> EventListSettingsView::messageRows ()
{
    return { { &showMessagesButton, 0 },
             { &showSysex7MessageButton, 1 },
             { &showSysex8MessageButton, 1 },
             { &showMixedDataSetMessageButton, 1 },
             { &showFlexDataTextMessageButton, 1 },
             { &showStreamTextMessageButton, 1 },
             { &showMidiCiButton, 1 },
             { &showPeChunksButton, 2 },
             { &showPeMessagesButton, 2 } };
}

int EventListSettingsView::toggleWidthToFit (const juce::ToggleButton& button)
{
    // the same font and tick box size LookAndFeel_V4::drawToggleButton uses for a buttonH-high toggle
    const auto fontSize  = std::min (15.0f, static_cast<float> (buttonH) * 0.75f);
    const auto tickWidth = fontSize * 1.1f;
    const juce::Font font { button.getLookAndFeel ().withDefaultMetrics (juce::FontOptions { fontSize }) };
    // drawn from tickWidth + 10 to 2 short of the right edge
    return juce::GlyphArrangement::getStringWidthInt (font, button.getButtonText ()) + juce::roundToInt (tickWidth)
           + 12;
}

int EventListSettingsView::columnWidth (const std::vector<FilterRow>& rows)
{
    int widest = 0;
    for (const auto& row : rows)
        widest = std::max (widest, row.level * indent + toggleWidthToFit (*row.button));
    return widest + 2 * margin;
}

#if RUN_UNIT_TESTS
#include "test/test_EventListSettingsView.inl"
#endif
