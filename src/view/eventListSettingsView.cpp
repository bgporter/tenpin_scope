// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "eventListSettingsView.h"
#include "lookAndFeel.h"

namespace
{
juce::StringArray octaveTypeOptions { "Yamaha (middle C = C3)", "Roland (middle C = C4)" };
juce::StringArray valueFormatTypeOptions { "Decimal", "Hex", "Float (0..1 or -1..1)",
                                           "Midi (0..127 with fractional part)", "Percent (0..100)" };
juce::StringArray dataFormatOptions { "Hex", "Decimal" };
juce::StringArray precisionDigitsOptions { "1", "2", "3", "4" };
/// In the order of EventLimit.
juce::StringArray eventLimitOptions { "10,000", "50,000", "100,000", "500,000", "1,000,000", "Unlimited" };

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
    setTitle ("Display and filter settings");
    setupButton (showParsedDataButton, "Show parsed event data", eventViewContext.umpShowParsedData.getId ());
    setupButton (showRawDataButton, "Show raw UMP data", eventViewContext.umpShowRawData.getId ());
    setupButton (showProfilesButton, "Display interpreted profile data",
                 eventViewContext.showProfileInterpretation.getId (), true);
    showProfilesButton.setTooltip ("Add to each channel voice event what a profile enabled on its channel says it "
                                   "means. It only changes what is shown; nothing captured is lost.");
    setupButton (specProblemsButton, "Check for spec problems", eventViewContext.checkSpecProblems.getId ());
    specProblemsButton.setTooltip ("Mark what devices send that breaks the MIDI specs: reserved bits set, values "
                                   "out of range, and bad Property Exchange headers. It only changes what is shown; "
                                   "nothing captured is lost.");
    setupButton (announceTrafficButton, "Screen reader: summarise new events every 5 s",
                 eventViewContext.announceTraffic.getId ());
    announceTrafficButton.setTooltip ("With a screen reader on, say how many new events each endpoint added to the "
                                      "list, at most every 5 seconds. Filtered-out events are not counted.");

    setupCombobox (octaveTypeComboBox, eventViewContext.octaveType.getId (), octaveTypeOptions, OctaveType::Yamaha);
    setupCombobox (valueFormatTypeComboBox, eventViewContext.valueFormatType.getId (), valueFormatTypeOptions,
                   ValueFormatType::Decimal);
    valueFormatTypeComboBox.comboBox.setTooltip (
        "How quantities such as velocity, controller values and pitch bend are shown");
    setupCombobox (dataFormatComboBox, eventViewContext.dataFormat.getId (), dataFormatOptions, DataFormat::Hex);
    dataFormatComboBox.comboBox.setTooltip ("How payload bytes such as sysex data are shown");
    setupCombobox (precisionDigitsComboBox, eventViewContext.precision.getId (), precisionDigitsOptions, 2);
    setupCombobox (eventLimitComboBox, eventViewContext.eventLimit.getId (), eventLimitOptions,
                   EventLimit::TenThousand);
    eventLimitComboBox.comboBox.setTooltip (
        "How many events the capture keeps, counting those the filters hide. Past that, each new event drops the "
        "oldest one, saved or not. A smaller number drops the extra events at once.");

    addAndMakeVisible (messageFiltersLabel);
    messageFiltersLabel.setText ("Filters", juce::dontSendNotification);
    messageFiltersLabel.setFont (juce::Font (13.f, juce::Font::bold));
    showAllButton.setTooltip ("Turn every filter in this panel back on. Muted endpoints stay muted.");
    showAllButton.onClick = [this] () { showEverything (eventViewContext); };
    addAndMakeVisible (showAllButton);

    setupMaskSelector (groupSelector, "Groups", "group", eventViewContext.groupMask);
    setupMaskSelector (channelSelector, "Channels", "channel", eventViewContext.channelMask);

    for (const auto& spec : toggleTable)
    {
        setupButton (button (spec.toggle), spec.label, identifierOf (spec.toggle), spec.defaultOn);
        button (spec.toggle).setTitle (titleOf (spec.toggle));
    }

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
    const auto settings = FilterSettings::from (eventViewContext);
    for (const auto& spec : toggleTable)
        button (spec.toggle).setEnabled (!spec.parent || settings.isEffectivelyOn (*spec.parent));
}

void EventListSettingsView::setupMaskSelector (MaskSelector& selector, const juce::String& name,
                                               const juce::String& itemName, cello::Value<int>& mask)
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
        // "Show group 3": the number alone says nothing to a screen reader
        button.setTitle ("Show " + itemName + " " + button.getButtonText ());
        button.setClickingTogglesState (true);
        button.setConnectedEdges (juce::Button::ConnectedOnLeft | juce::Button::ConnectedOnRight);
        button.onClick = [&mask, &button, i] ()
        {
            const int bit = 1 << i;
            mask          = button.getToggleState () ? (mask.get () | bit) : (mask.get () & ~bit);
        };
        addAndMakeVisible (button);
    }
    selector.allButton.setTitle ("Show all " + name.toLowerCase ());
    selector.noneButton.setTitle ("Show no " + name.toLowerCase ());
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
    const auto& palette = lnf->getPalette ();

    g.fillAll (palette.defaultFill.get ());
}

void EventListSettingsViewport::paint (juce::Graphics& g)
{
    g.fillAll (_10PinLookAndFeel::paletteFor (*this).defaultFill.get ());
}

void EventListSettingsViewport::paintOverChildren (juce::Graphics& g)
{
    // the panel's own colour can be close to the event list's under it
    g.setColour (_10PinLookAndFeel::paletteFor (*this).divider.get ());
    g.drawRect (getLocalBounds (), kBorder);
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

void EventListSettingsView::lookAndFeelChanged ()
{
    // the panel is defaultFill, as are the toggles' text and the combo boxes' labels: menuText reads on it
    if (const auto* lnf = _10PinLookAndFeel::getFrom (*this))
        for (auto* label : { &messageFiltersLabel, &groupSelector.label, &channelSelector.label })
            label->setColour (juce::Label::textColourId, lnf->getPalette ().menuText.get ());
}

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
    bounds.removeFromTop (gap);
    place (eventLimitComboBox, bounds.removeFromTop (comboH));
    bounds.removeFromTop (gap);
    place (showProfilesButton, bounds.removeFromTop (buttonH));
    bounds.removeFromTop (gap);
    place (specProblemsButton, bounds.removeFromTop (buttonH));
    bounds.removeFromTop (gap);
    place (announceTrafficButton, bounds.removeFromTop (buttonH));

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

    // the direction toggles side by side
    {
        const auto direction = togglesOf (ToggleSection::direction);
        auto row             = bounds.removeFromTop (buttonH);
        bounds.removeFromTop (gap);
        const int count = static_cast<int> (direction.size ());
        const int cellW = (row.getWidth () - (count - 1) * gap) / count;
        for (int i = 0; i < count; ++i)
        {
            const bool last = i == count - 1;
            place (*direction[static_cast<size_t> (i)].button, last ? row : row.removeFromLeft (cellW));
            if (!last)
                row.removeFromLeft (gap);
        }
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
    const auto packets   = togglesOf (ToggleSection::packets);
    const auto messages  = togglesOf (ToggleSection::messages);
    const int packetsW   = columnWidth (packets);
    const int pairLeft   = (panelWidth () - filterColumnsWidth ()) / 2;
    const auto filterColumn = [&] (int x, int w)
    { return juce::Rectangle<int> { x, columnsTop, w, 100000 }.reduced (margin, 0); };

    bounds = twoColumns ? filterColumn (pairLeft, packetsW) : column (0).withTop (columnsTop);
    for (const auto& item : packets)
        placeAt (*item.button, item.level);

    const int packetsBottom = bounds.getY ();
    if (twoColumns)
        bounds = filterColumn (pairLeft + packetsW + kColumnGap, columnWidth (messages));
    else
        bounds.removeFromTop (sectionGap - gap);
    for (const auto& item : messages)
        placeAt (*item.button, item.level);

    // the last row's trailing gap stands in for the bottom margin's first pixels
    return std::max (packetsBottom, bounds.getY ()) - top - gap + 2 * margin;
}

void EventListSettingsView::setupButton (juce::Button& button, const juce::StringRef txt, const juce::Identifier& valId,
                                         bool defaultValue)
{
    addAndMakeVisible (button);
    button.setButtonText (txt);

    auto setButtonStateFromContext = [this, &button, valId, defaultValue] ()
    {
        bool newValue = persistentContext.eventViewContext.getattr<bool> (valId, defaultValue);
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

std::vector<EventListSettingsView::SectionToggle> EventListSettingsView::togglesOf (ToggleSection section)
{
    std::vector<SectionToggle> toggles;
    for (const auto& spec : toggleTable)
        if (spec.section == section)
            toggles.push_back ({ &button (spec.toggle), depthOf (spec.toggle) });
    return toggles;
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

int EventListSettingsView::columnWidth (const std::vector<SectionToggle>& toggles)
{
    int widest = 0;
    for (const auto& item : toggles)
        widest = std::max (widest, item.level * indent + toggleWidthToFit (*item.button));
    return widest + 2 * margin;
}

#if RUN_UNIT_TESTS
#include "test/test_EventListSettingsView.inl"
#endif
