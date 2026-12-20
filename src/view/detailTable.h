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

#include <memory>
#include <vector>

#include <JuceHeader.h>

#include "accessibleItem.h"
#include "columnSet.h"
#include "resizeHandle.h"
#include "model/statusLevel.h"

/**
 * @brief A table in the detail panel: a row of column titles, then a row for each thing listed, laid out by a
 * ColumnSet that other tables of the same kind share.
 *
 * It is made of components: a Label for each title and each text cell, any control a cell holds (the owner makes it
 * and keeps it; the table only places it), and a ResizeHandle after each column that can be dragged, which is the
 * same handle, divider and hover as the event list's columns. The handles run the height of the table, so the
 * dividers are drawn by components and move and redraw with them.
 *
 * Cells hold text in the palette's text colours, or a status colour. A screen reader finds each row as one line of
 * text, spoken by the owner (an AccessibleItem), then the controls in it; the titles and cells are not read on their
 * own.
 *
 * Its width is the owner's to set, no less than minWidth (); the last column takes what the others leave.
 */
class DetailTable : public juce::Component,
                    private juce::ChangeListener
{
public:
    struct Cell
    {
        juce::String text;
        /// Which colour the text is in: none is the ordinary one.
        StatusLevel level { StatusLevel::none };
        /// A control placed in the cell; the owner keeps it alive while it is in a row. A cell with text as well
        /// shows the text first, in widgetOffset pixels, and the control after it, widgetWidth wide (0: to the
        /// cell's end); a cell with no text gives the control all of it.
        juce::Component* widget { nullptr };
        int widgetOffset { 0 };
        int widgetWidth { 0 };
        /// Text after the control, to the cell's end, in the colour of its own level.
        juce::String trailing;
        StatusLevel trailingLevel { StatusLevel::none };
        bool operator== (const Cell&) const = default;
    };

    struct Row
    {
        std::vector<Cell> cells;
        /// What a screen reader says for the row.
        juce::String spoken;
        bool operator== (const Row&) const = default;
    };

    explicit DetailTable (std::shared_ptr<ColumnSet> theColumns);
    ~DetailTable () override;

    /// Shows these rows, changing nothing when they are the ones shown.
    void setRows (std::vector<Row> newRows);
    const std::vector<Row>& getRows () const { return rows; }

    /// How tall the table is for the rows it has, header included.
    int getIdealHeight () const { return (static_cast<int> (rows.size ()) + 1) * kRowHeight; }
#if RUN_UNIT_TESTS
    /// The least width it can be drawn.
    int getMinWidth () const { return columns->minTotalWidth (); }
#endif

    void paint (juce::Graphics& g) override;
    void resized () override;
    void lookAndFeelChanged () override;
    void parentHierarchyChanged () override;
    /// A screen reader finds the rows and controls in the owner, which names the table's area.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

    static constexpr int kRowHeight { 20 };

private:
    /// The components of one row.
    struct RowParts
    {
        std::unique_ptr<AccessibleItem> item;
        /// One for each cell; none where the cell holds a control.
        std::vector<std::unique_ptr<juce::Label>> labels;
        /// The text after a cell's control, one for each cell; none where it has none.
        std::vector<std::unique_ptr<juce::Label>> trailing;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void rebuild ();
    void applyStyle ();
    void styleLabel (juce::Label& label, bool title, StatusLevel level);
    void layoutParts ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetailTable)
    std::shared_ptr<ColumnSet> columns;
    std::vector<Row> rows;
    std::vector<std::unique_ptr<juce::Label>> titles;
    std::vector<RowParts> parts;
    /// One for each column; none where it can't be dragged.
    std::vector<std::unique_ptr<ResizeHandle>> handles;
};
