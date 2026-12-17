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

#include <functional>
#include <vector>

#include <JuceHeader.h>

/**
 * @brief The widths of one table's columns in the detail panel, shared by every table of that kind and saved as one
 * string ("140,280,150,90,90,280").
 *
 * The same shape as the event list's columns: each column but the last has the width it was set to, a divider
 * (rowLayout::dividerWidth wide, dragged with a ResizeHandle) follows it, and the last column takes what is left of
 * the table's width. A table narrower than minTotalWidth () is made that wide and scrolled instead.
 *
 * Tables (DetailTable) listen for changes, so one drag moves the dividers of every table that shares the set.
 */
class ColumnSet : public juce::ChangeBroadcaster
{
public:
    struct Spec
    {
        juce::String title;
        int width { 100 };
        int minWidth { 20 };
        /// False for a column that holds a control: no divider to drag.
        bool resizable { true };
    };

    static constexpr int kMaxWidth { 1000 };

    explicit ColumnSet (std::vector<Spec> theSpecs);

    size_t size () const { return specs.size (); }
    const Spec& spec (size_t column) const { return specs[column]; }

    /// The width a column was set to. The last column's is only its width when the table is minTotalWidth () wide.
    int width (size_t column) const { return widths[column]; }
    /// Sets a column's width, held between its minimum and kMaxWidth, and tells the listeners if it changed.
    void setWidth (size_t column, int width);

    /// Where a column starts, from the left edge of the table.
    int xOf (size_t column) const;
    /// What a column is drawn this wide in a table this wide: the last takes the rest.
    int widthIn (size_t column, int tableWidth) const;
    /// The least width a table can be drawn: the columns before the last, their dividers, and the last's minimum.
    int minTotalWidth () const;

    /// The widths as "a,b,c", one for each column.
    juce::String toString () const;
    /// Takes widths from a string made by toString (); one that is missing, or not a number, keeps its width. Tells
    /// the listeners once, if any changed.
    void restore (const juce::String& text);

    /// Called when a drag of a divider ends, with toString (): the owner saves it.
    std::function<void (const juce::String&)> onCommit;
    /// Called when a drag starts (true) and ends (false): the owner holds off saving while one is going.
    std::function<void (bool)> onDragging;

private:
    int clamped (size_t column, int width) const;

    std::vector<Spec> specs;
    std::vector<int> widths;
};
