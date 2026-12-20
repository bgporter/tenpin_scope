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
#include "model/filterToggles.h"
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
    void lookAndFeelChanged () override;
    void parentHierarchyChanged () override { lookAndFeelChanged (); }

    /**
     * @brief Tells the panel how wide the area it is shown over is. It picks one or two columns and resizes itself
     * to fit its controls.
     */
    void setAvailableWidth (int availableWidth);

#if RUN_UNIT_TESTS
    bool isTwoColumn () const { return twoColumns; }
#endif
    /// The narrowest available width that gets two columns.
    int twoColumnThreshold () { return twoColumnPanelWidth () + 2 * kSideMargin; }

private:
#if RUN_UNIT_TESTS
    friend class Test_EventListSettingsView;
#endif

    /**
     * @brief Places every control: the top block, then the Packets and Messages columns.
     *
     * @param apply false to measure only.
     * @return int the height the panel needs.
     */
    int layout (bool apply);

    /// Width of the two filter columns together: each as wide as its widest toggle at its indent, plus the gap.
    int filterColumnsWidth ()
    {
        return columnWidth (togglesOf (ToggleSection::packets)) + kColumnGap
               + columnWidth (togglesOf (ToggleSection::messages));
    }
    int twoColumnPanelWidth () { return std::max (kColumnWidth, filterColumnsWidth ()); }
    /// The panel's width in the current mode.
    int panelWidth () { return twoColumns ? twoColumnPanelWidth () : kColumnWidth; }
    /// The width a toggle button needs to show all of its text, as LookAndFeel_V4 draws it.
    static int toggleWidthToFit (const juce::ToggleButton& button);

    /// One filter toggle and how many steps it is indented under its parent.
    struct SectionToggle
    {
        juce::ToggleButton* button;
        int level;
    };
    /// One section's filter toggles, top to bottom, each indented by its depth in the toggle table.
    std::vector<SectionToggle> togglesOf (ToggleSection section);
    /// The width a column needs for these toggles: the widest one at its indent, plus margins.
    static int columnWidth (const std::vector<SectionToggle>& toggles);

    /// Greys out each filter toggle whose parent is not effectively on.
    void syncEnabled ();

    /// Sixteen toggles (groups or channels 1-16) bound to one bit each of an int mask, plus all/none buttons.
    struct MaskSelector
    {
        std::array<juce::TextButton, 16> buttons;
        juce::TextButton allButton { "all" };
        juce::TextButton noneButton { "none" };
        juce::Label label;
    };

    /// \c name labels the selector ("Groups"); \c itemName names one of its buttons to a screen reader ("group").
    void setupMaskSelector (MaskSelector& selector, const juce::String& name, const juce::String& itemName,
                            cello::Value<int>& mask);

    /**
     * @brief Connect the button to the cello::Value in the context.
     *
     * @param button
     * @param txt
     * @param valId
     * @param defaultValue what the button shows while the context has no value for valId yet.
     */
    void setupButton (juce::Button& button, const juce::StringRef txt, const juce::Identifier& valId,
                      bool defaultValue = false);

    /// The button for one filter toggle.
    juce::ToggleButton& button (Toggle toggle) { return toggleButtons[indexOf (toggle)]; }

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
    juce::ToggleButton showProfilesButton;
    juce::ToggleButton specProblemsButton;
    /// Turns on the screen reader's summary of new rows.
    juce::ToggleButton announceTrafficButton;

    LabeledComboBox octaveTypeComboBox { "Octave type" };
    LabeledComboBox valueFormatTypeComboBox { "Value format" };
    LabeledComboBox dataFormatComboBox { "Data format" };
    LabeledComboBox precisionDigitsComboBox { "Precision" };

    // filter section label
    juce::Label messageFiltersLabel;
    /// Turns every filter in this panel back on (muted endpoints stay muted).
    juce::TextButton showAllButton { "show all" };

    // group and channel filters
    MaskSelector groupSelector;
    MaskSelector channelSelector;

    /// One button per filter toggle, indexed by Toggle; see button ().
    std::array<juce::ToggleButton, toggleCount> toggleButtons;
};
