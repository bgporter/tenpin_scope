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
#include <optional>
#include <vector>

#include "labeledValue.h"
#include "row.h"
#include "rowLayout.h"
#include "model/appContext.h"

class Palette;

class EventView : public juce::Component
{
public:
    EventView (AppContext& theAppContext);

    void paint (juce::Graphics& g) override;
    void resized () override;

    /**
     * @brief Return this view to a clean state so it can be reused from the pool.
     */
    void reset ();

    /**
     * @brief Show a rendered record: its colours, time, endpoint, name and fields.
     * Call on a view that is fresh from the pool (after reset ()).
     */
    void show (const Row& row);

    void sizeToWidth (int width) { setSize (width, getContentHeight (width)); }

    /// Called when an expandable row's icon is clicked: it asks the detail panel for the row's record.
    std::function<void ()> onExpand;
    /// The sequence number of an expandable row's record, which its icon offers to the detail panel; 0 otherwise.
    uint64_t sequence { 0 };

    /// The sequence number of the record the row shows; none while the view is in the pool.
    std::optional<uint64_t> record;
    /// Called when a screen reader moves onto the row: the row becomes the selected row.
    std::function<void ()> onScreenReaderSelect;
    /// Called when a screen reader turns the row's selection on or off.
    std::function<void ()> onScreenReaderToggle;
    /// Draws the row as the selected row (see GLOSSARY.md), and tells assistive technology it is selected.
    void setSelected (bool shouldBeSelected);

    /// Highlights an expandable row's icon while its record is in the detail panel.
    void setDetailShown (bool shown);

    /// A list item to assistive technology, titled with the spoken text of the Row it shows (see spokenText ()).
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override;

    /**
     * @brief Re-run layout and repaint without changing bounds. Called during
     * column drag to reposition child components against updated column widths
     * while leaving the event's Y position and height stable.
     */
    void refreshLayout ()
    {
        resized ();
        repaint ();
    }

    /**
     * @brief Calculate the height this view needs at the given width.
     *
     * Line breaks always start a new line. When width >= rowLayout::minWrapWidth, data values also wrap onto
     * further lines as needed; below it, values that overflow clip off-screen. See rowLayout::place ().
     */
    int getContentHeight (int width) const;

private:
    void setColors (juce::Colour bg, juce::Colour label, juce::Colour value, juce::Colour outline)
    {
        bgColor       = bg;
        labelColour   = label;
        valueColour   = value;
        outlineColour = outline;
    }
    void setTime (const juce::String& value);
    void setEndpoint (const juce::String& value);
    void setEvent (const juce::String& value);
    void addValue (const juce::String& label, const juce::String& value);
    /// Adds a data field of a Row, coloured as what it reports: a spec problem, an incomplete message, bits, or
    /// anything else.
    void addField (const Field& field, const Palette& palette);
    /// Adds a data value already built.
    void addValue (std::unique_ptr<LabeledValue> value);
    /// Adds a value to the row, hidden from assistive technology: the row's title speaks for it.
    void addUnspokenValue (LabeledValue& value);
    /// A row put on the list tells assistive technology its title: a pooled view shows a different record each time.
    void parentHierarchyChanged () override;
    /// An empty LabeledValue, which has no width, so the layout reads it as a line break.
    void addLine () { addValue ("", ""); }

    /// Each data value's natural width or line break, in order.
    std::vector<rowLayout::ValueWidth> valueWidths () const;

    /** @brief Compute the pixel height of one row from the timestamp label's natural height. */
    int getLineHeight () const;

    /// The room the first line keeps for the icon: none unless the row is expandable.
    int iconReserve () const;
    /// Shows the outlined icon, or the filled one while the record is in the detail panel.
    void updateIcon ();

    AppContext appContext;
    std::unique_ptr<LabeledValue> timeValue;
    std::unique_ptr<LabeledValue> endpointValue;
    std::unique_ptr<LabeledValue> eventValue;
    std::vector<std::unique_ptr<LabeledValue>> dataValues;
    /// rowLayout::spacingFor () the Row shown.
    std::vector<rowLayout::Spacing> spacing;
    /// The expandable row's icon; hidden on other rows.
    juce::ImageButton expandButton;
    bool expandable { false };
    bool detailShown { false };
    /// True while the row it shows reports a spec problem, which a mark under its time shows.
    bool specProblem { false };
    bool selected { false };

    // colors
    juce::Colour bgColor;
    juce::Colour labelColour;
    juce::Colour valueColour;
    juce::Colour outlineColour;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EventView)
};
