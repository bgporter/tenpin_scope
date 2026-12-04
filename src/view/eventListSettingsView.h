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

#pragma once

#include <JuceHeader.h>

#include "labeledComboBox.h"
#include "model/appContext.h"
#include "model/displayFormat.h"
#include "model/persistentContext.h"

/**
 * @brief The display and filter settings panel.
 *
 * The display settings and the direction, group and channel filters form a block kColumnWidth wide, centred at
 * the top. Below it, the Packets and Messages filters are one column (Messages under Packets) or, when the space
 * the panel is given is wide enough, two columns side by side, each just wide enough for its own labels. The
 * panel sizes itself; see setAvailableWidth ().
 */
class EventListSettingsView : public juce::Component
{
public:
    /// Width of the top block, and of the whole panel in one column.
    static constexpr int kColumnWidth = 400;
    /// Space between the Packets and Messages columns.
    static constexpr int kColumnGap = 16;
    /// Space kept free on each side of a two-column panel.
    static constexpr int kSideMargin = 16;

    EventListSettingsView (AppContext& theAppContext);
    void paint (juce::Graphics& g) override;
    void resized () override;

    /**
     * @brief Tells the panel how wide the area it is shown over is. It picks one or two columns and resizes itself
     * to fit its controls.
     */
    void setAvailableWidth (int availableWidth);

    bool isTwoColumn () const { return twoColumns; }
    /// The narrowest available width that gets two columns.
    int twoColumnThreshold () { return twoColumnPanelWidth () + 2 * kSideMargin; }

private:
    friend class Test_EventListSettingsView;

    /**
     * @brief Places every control: the top block, then the Packets and Messages columns.
     *
     * @param apply false to measure only.
     * @return int the height the panel needs.
     */
    int layout (bool apply);

    /// Width of the two filter columns together: each as wide as its widest toggle at its indent, plus the gap.
    int filterColumnsWidth () { return columnWidth (packetRows ()) + kColumnGap + columnWidth (messageRows ()); }
    int twoColumnPanelWidth () { return std::max (kColumnWidth, filterColumnsWidth ()); }
    /// The panel's width in the current mode.
    int panelWidth () { return twoColumns ? twoColumnPanelWidth () : kColumnWidth; }
    /// The width a toggle button needs to show all of its text, as LookAndFeel_V4 draws it.
    static int toggleWidthToFit (const juce::ToggleButton& button);

    /// One filter toggle and how many steps it is indented under its parent.
    struct FilterRow
    {
        juce::ToggleButton* button;
        int level;
    };
    /// The Packets and Messages filter toggles, top to bottom.
    std::vector<FilterRow> packetRows ();
    std::vector<FilterRow> messageRows ();
    /// The width a column needs for these rows: the widest toggle at its indent, plus margins.
    static int columnWidth (const std::vector<FilterRow>& rows);

    /// Greys out each filter toggle whose parent toggle is off.
    void syncEnabled ();

    /// Sixteen toggles (groups or channels 1-16) bound to one bit each of an int mask, plus all/none buttons.
    struct MaskSelector
    {
        std::array<juce::TextButton, 16> buttons;
        juce::TextButton allButton { "all" };
        juce::TextButton noneButton { "none" };
        juce::Label label;
    };

    void setupMaskSelector (MaskSelector& selector, const juce::String& name, cello::Value<int>& mask);

    /**
     * @brief Connect the button to the cello::Value in the context.
     *
     * @param button
     * @param txt
     * @param valId
     */
    void setupButton (juce::Button& button, const juce::StringRef txt, const juce::Identifier& valId);

    /**
     * @brief Initialize and populate a combo box, connecting it to a
     * typed cello::Value in the context. T must be castable to/from int
     * and match the combo box item IDs (1-based).
     */
    template <typename T>
    void setupCombobox (LabeledComboBox& labeledComboBox, const juce::Identifier& valId, juce::StringArray& options,
                        T defaultValue)
    {
        addAndMakeVisible (labeledComboBox);
        auto& comboBox = labeledComboBox.comboBox;
        comboBox.addItemList (options, 1);

        auto setFromContext = [this, &comboBox, valId, defaultValue] ()
        {
            T value = persistentContext.eventViewContext.getattr<T> (valId, defaultValue);
            comboBox.setSelectedId (static_cast<int> (value), juce::dontSendNotification);
        };

        setFromContext ();

        comboBox.onChange = [this, &comboBox, valId] ()
        { persistentContext.eventViewContext.setattr<T> (valId, static_cast<T> (comboBox.getSelectedId ())); };

        persistentContext.eventViewContext.onPropertyChange (valId, [setFromContext] (const juce::Identifier&)
                                                             { setFromContext (); });
    }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EventListSettingsView)
    bool twoColumns { false };
    AppContext appContext;
    PersistentContext persistentContext;
    EventViewContext eventViewContext;

    // buttons & controls:
    juce::ToggleButton showParsedDataButton;
    juce::ToggleButton showRawDataButton;

    LabeledComboBox octaveTypeComboBox { "Octave type" };
    LabeledComboBox valueFormatTypeComboBox { "Value format" };
    LabeledComboBox dataFormatComboBox { "Data format" };
    LabeledComboBox precisionDigitsComboBox { "Precision" };

    // filter section label
    juce::Label messageFiltersLabel;
    /// Turns every filter in this panel back on (hidden endpoints stay hidden).
    juce::TextButton showAllButton { "show all" };

    // direction, group and channel filters
    juce::ToggleButton showRxButton;
    juce::ToggleButton showTxButton;
    MaskSelector groupSelector;
    MaskSelector channelSelector;

    // master switches for packet and message records
    juce::ToggleButton showPacketsButton;
    juce::ToggleButton showMessagesButton;

    // message type toggles (indented under Messages)
    juce::ToggleButton showSysex7MessageButton;
    juce::ToggleButton showSysex8MessageButton;
    juce::ToggleButton showMixedDataSetMessageButton;
    juce::ToggleButton showFlexDataTextMessageButton;
    juce::ToggleButton showStreamTextMessageButton;
    juce::ToggleButton showMidiCiButton;
    juce::ToggleButton showPeChunksButton;
    juce::ToggleButton showPeMessagesButton;

    // packet type toggles (indented under Packets)
    juce::ToggleButton showUtilityButton;
    juce::ToggleButton showSystemCommonRealtimeButton;
    juce::ToggleButton showChannelVoiceButton;
    juce::ToggleButton showSysex7Button;
    juce::ToggleButton showSysex8Button;
    juce::ToggleButton showFlexDataButton;
    juce::ToggleButton showStreamDataButton;
    juce::ToggleButton showUndefinedButton;

    // channel voice sub-filters (indented, disabled when parent is off)
    juce::ToggleButton showNoteOnOffButton;
    juce::ToggleButton showControlChangeButton;
    juce::ToggleButton showProgramChangeButton;
    juce::ToggleButton showChannelPressureButton;
    juce::ToggleButton showPitchBendButton;
    juce::ToggleButton showPerNoteEventsButton;

    // data8 sub-filters (indented, disabled when parent is off)
    juce::ToggleButton showSysex8PacketsButton;
    juce::ToggleButton showMixedDataButton;
};
