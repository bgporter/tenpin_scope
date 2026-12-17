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

#include "detailTable.h"

#include <algorithm>

#include "lookAndFeel.h"
#include "rowLayout.h"

namespace
{
constexpr int kTextInset { 4 };
constexpr int kControlGap { 8 };
} // namespace

DetailTable::DetailTable (std::shared_ptr<ColumnSet> theColumns)
: columns { std::move (theColumns) }
{
    auto* set = columns.get ();
    for (size_t i = 0; i < columns->size (); ++i)
    {
        auto title = std::make_unique<juce::Label> ();
        title->setText (columns->spec (i).title, juce::dontSendNotification);
        title->setAccessible (false);
        title->setInterceptsMouseClicks (false, false);
        addAndMakeVisible (*title);
        titles.push_back (std::move (title));

        std::unique_ptr<ResizeHandle> handle;
        // the last column ends at the table's edge, so nothing divides it from the next
        if (columns->spec (i).resizable && i + 1 < columns->size ())
        {
            handle = std::make_unique<ResizeHandle> (
                ResizeHandle::Binding { [set, i] { return set->width (i); },
                                        [set, i] (int width) { set->setWidth (i, width); },
                                        [set]
                                        {
                                            if (set->onCommit)
                                                set->onCommit (set->toString ());
                                        },
                                        [set] (bool dragging)
                                        {
                                            if (set->onDragging)
                                                set->onDragging (dragging);
                                        } });
            addAndMakeVisible (*handle);
        }
        handles.push_back (std::move (handle));
    }
    columns->addChangeListener (this);
    applyStyle ();
}

DetailTable::~DetailTable ()
{
    columns->removeChangeListener (this);
}

void DetailTable::setRows (std::vector<Row> newRows)
{
    if (newRows == rows)
        return;
    // a control that is in the rows still keeps its place in this table, and so its keyboard focus
    for (const auto& row : rows)
        for (const auto& cell : row.cells)
        {
            if (cell.widget == nullptr)
                continue;
            const auto stays = std::any_of (newRows.begin (), newRows.end (),
                                            [&] (const Row& r)
                                            {
                                                return std::any_of (r.cells.begin (), r.cells.end (),
                                                                    [&] (const Cell& c)
                                                                    { return c.widget == cell.widget; });
                                            });
            if (!stays)
                removeChildComponent (cell.widget);
        }
    rows = std::move (newRows);
    rebuild ();
}

void DetailTable::rebuild ()
{
    parts.clear ();
    for (const auto& row : rows)
    {
        RowParts p;
        p.item = std::make_unique<AccessibleItem> (juce::AccessibilityRole::staticText, row.spoken);
        addAndMakeVisible (*p.item);
        for (const auto& cell : row.cells)
        {
            if (cell.trailing.isNotEmpty ())
            {
                auto label = std::make_unique<juce::Label> ();
                label->setText (cell.trailing, juce::dontSendNotification);
                label->setAccessible (false);
                label->setInterceptsMouseClicks (false, false);
                addAndMakeVisible (*label);
                p.trailing.push_back (std::move (label));
            }
            else
                p.trailing.push_back (nullptr);
            if (cell.widget != nullptr)
                addAndMakeVisible (*cell.widget);
            if (cell.widget != nullptr && cell.text.isEmpty ())
            {
                p.labels.push_back (nullptr);
                continue;
            }
            auto label = std::make_unique<juce::Label> ();
            label->setText (cell.text, juce::dontSendNotification);
            label->setAccessible (false);
            label->setInterceptsMouseClicks (false, false);
            addAndMakeVisible (*label);
            p.labels.push_back (std::move (label));
        }
        parts.push_back (std::move (p));
    }
    // a divider drawn over the cells, as the event list's are
    for (auto& handle : handles)
        if (handle != nullptr)
            handle->toFront (false);
    applyStyle ();
    layoutParts ();
    repaint ();
}

void DetailTable::styleLabel (juce::Label& label, bool title, StatusLevel level)
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette = laf->getPalette ();
    label.setBorderSize ({ 0, kTextInset, 0, 2 });
    label.setJustificationType (juce::Justification::centredLeft);
    label.setFont (title ? laf->getLabelFont () : laf->getValueFont ());
    const auto ordinary = title ? palette.secondaryText.get () : palette.defaultText.get ();
    label.setColour (juce::Label::textColourId, palette.statusColour (level, ordinary));
}

void DetailTable::applyStyle ()
{
    for (auto& title : titles)
        styleLabel (*title, true, StatusLevel::none);
    for (size_t r = 0; r < parts.size (); ++r)
        for (size_t c = 0; c < parts[r].labels.size (); ++c)
        {
            if (parts[r].labels[c] != nullptr)
                styleLabel (*parts[r].labels[c], false, rows[r].cells[c].level);
            if (parts[r].trailing[c] != nullptr)
                styleLabel (*parts[r].trailing[c], false, rows[r].cells[c].trailingLevel);
        }
}

void DetailTable::lookAndFeelChanged ()
{
    applyStyle ();
}

void DetailTable::parentHierarchyChanged ()
{
    // the palette is found through the parents
    applyStyle ();
}

void DetailTable::changeListenerCallback (juce::ChangeBroadcaster*)
{
    layoutParts ();
    repaint ();
}

void DetailTable::paint (juce::Graphics& g)
{
    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        g.setColour (laf->getPalette ().divider.get ());
        g.drawHorizontalLine (kRowHeight - 1, 0.0f, static_cast<float> (getWidth ()));
    }
}

void DetailTable::resized ()
{
    layoutParts ();
}

void DetailTable::layoutParts ()
{
    const int width = getWidth ();
    for (size_t c = 0; c < columns->size (); ++c)
    {
        const int x = columns->xOf (c);
        const int w = columns->widthIn (c, width);
        titles[c]->setBounds (x, 0, w, kRowHeight);
        if (handles[c] != nullptr)
            handles[c]->setBounds (x + w, 0, rowLayout::dividerWidth, getHeight ());
    }
    for (size_t r = 0; r < parts.size (); ++r)
    {
        const int y = static_cast<int> (r + 1) * kRowHeight;
        parts[r].item->setBounds (0, y, width, kRowHeight);
        for (size_t c = 0; c < rows[r].cells.size () && c < columns->size (); ++c)
        {
            const int x = columns->xOf (c);
            const int w = columns->widthIn (c, width);
            const auto& cell = rows[r].cells[c];
            if (auto* widget = cell.widget)
            {
                const int left  = juce::jmin (cell.widgetOffset, w);
                const int room  = juce::jmax (0, w - left - kControlGap);
                widget->setBounds (x + left, y + 1, cell.widgetWidth > 0 ? juce::jmin (cell.widgetWidth, room) : room,
                                   kRowHeight - 2);
            }
            if (parts[r].labels[c] != nullptr)
                parts[r].labels[c]->setBounds (x, y, cell.widget != nullptr ? juce::jmin (cell.widgetOffset, w) : w,
                                               kRowHeight);
            if (parts[r].trailing[c] != nullptr)
            {
                const int from = juce::jmin (cell.widgetOffset + cell.widgetWidth + kControlGap, w);
                parts[r].trailing[c]->setBounds (x + from, y, w - from, kRowHeight);
            }
        }
    }
}

#if RUN_UNIT_TESTS
#include "test/test_DetailTable.inl"
#endif
