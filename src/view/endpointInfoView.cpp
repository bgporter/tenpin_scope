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

#include "endpointInfoView.h"

#include "lookAndFeel.h"

namespace
{
/// The function block table's column widths, in pixels, one for each of deviceInfoText::functionBlockColumns ().
constexpr int kColumnWidths[] { 36, 160, 110, 70, 60, 120, 110, 80, 110, 200 };
constexpr int kFieldColumnWidth { 340 };
constexpr int kGap { 14 };
constexpr int kMargin { 8 };
} // namespace

void EndpointInfoView::update (std::optional<DeviceInfo> info, bool showEndpointFields)
{
    std::vector<deviceInfoText::Field> newFields;
    std::vector<std::vector<juce::String>> newRows;
    if (info)
    {
        if (showEndpointFields)
            newFields = deviceInfoText::endpointFields (*info);
        for (auto& block : info->functionBlocks ())
            newRows.push_back (deviceInfoText::functionBlockRow (block));
    }

    const auto sameField = [] (const deviceInfoText::Field& a, const deviceInfoText::Field& b)
    { return a.label == b.label && a.value == b.value; };
    const bool changed = newRows != rows || newFields.size () != fields.size ()
                         || !std::equal (newFields.begin (), newFields.end (), fields.begin (), sameField);
    if (!changed)
        return;

    fields = std::move (newFields);
    rows   = std::move (newRows);
    rebuildItems ();
    repaint ();
}

int EndpointInfoView::fieldColumns (int width) const
{
    return juce::jmax (1, (width - 2 * kMargin) / kFieldColumnWidth);
}

int EndpointInfoView::tableWidth () const
{
    int total = 0;
    for (const auto w : kColumnWidths)
        total += w;
    return total;
}

int EndpointInfoView::layoutForWidth (int width)
{
    const int columns   = fieldColumns (width);
    const int fieldRows = (static_cast<int> (fields.size ()) + columns - 1) / columns;
    int height          = kMargin + fieldRows * kRowHeight;
    if (!fields.empty ())
        height += kGap;
    // the table's header row, then a row for each block
    if (!rows.empty ())
        height += (static_cast<int> (rows.size ()) + 1) * kRowHeight;
    height += kMargin;
    const int oldWidth = getWidth ();
    setSize (juce::jmax (width, tableWidth () + 2 * kMargin), height);
    // made again only when they would move: one a screen reader is on stays while nothing it says changes
    if (getWidth () != oldWidth)
        rebuildItems ();
    return height;
}

void EndpointInfoView::rebuildItems ()
{
    // where paint puts each field and row
    items.clear ();
    const int columns = fieldColumns (getWidth ());
    const int cellW   = (getWidth () - 2 * kMargin) / columns;
    int y             = kMargin;
    for (size_t i = 0; i < fields.size (); ++i)
    {
        const int col = static_cast<int> (i) % columns;
        const int row = static_cast<int> (i) / columns;
        items.add ({ kMargin + col * cellW, y + row * kRowHeight, cellW, kRowHeight },
                   juce::AccessibilityRole::staticText, fields[i].label + ": " + fields[i].value);
    }
    if (!fields.empty ())
        y += ((static_cast<int> (fields.size ()) + columns - 1) / columns) * kRowHeight + kGap;
    if (rows.empty ())
        return;

    y += kRowHeight; // the column titles, which each row says for itself
    const auto titles = deviceInfoText::functionBlockColumns ();
    for (const auto& row : rows)
    {
        items.add ({ kMargin, y, tableWidth (), kRowHeight }, juce::AccessibilityRole::staticText,
                   deviceInfoText::spokenRow (titles, row));
        y += kRowHeight;
    }
}

void EndpointInfoView::paint (juce::Graphics& g)
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette = laf->getPalette ();
    const auto labelFont = laf->getLabelFont ();
    const auto valueFont = laf->getValueFont ();

    const int columns = fieldColumns (getWidth ());
    const int cellW   = (getWidth () - 2 * kMargin) / columns;
    int y             = kMargin;

    for (size_t i = 0; i < fields.size (); ++i)
    {
        const int col = static_cast<int> (i) % columns;
        const int row = static_cast<int> (i) / columns;
        const juce::Rectangle<int> cell { kMargin + col * cellW, y + row * kRowHeight, cellW, kRowHeight };
        auto labelArea = cell.withWidth (140);
        g.setFont (labelFont);
        g.setColour (palette.secondaryText.get ());
        g.drawText (fields[i].label, labelArea, juce::Justification::centredLeft, true);
        g.setFont (valueFont);
        g.setColour (palette.defaultText.get ());
        g.drawText (fields[i].value, cell.withTrimmedLeft (146), juce::Justification::centredLeft, true);
    }
    if (!fields.empty ())
        y += ((static_cast<int> (fields.size ()) + columns - 1) / columns) * kRowHeight + kGap;

    if (rows.empty ())
        return;

    const auto titles = deviceInfoText::functionBlockColumns ();
    auto drawRow = [&] (const std::vector<juce::String>& cells, juce::Colour colour, const juce::Font& font)
    {
        int x = kMargin;
        g.setFont (font);
        for (size_t c = 0; c < cells.size () && c < std::size (kColumnWidths); ++c)
        {
            // a block that claims MIDI-CI and does not answer is worth noticing
            g.setColour (cells[c] == deviceInfoText::noReply ? palette.warningText.get () : colour);
            g.drawText (cells[c], x, y, kColumnWidths[c] - 6, kRowHeight, juce::Justification::centredLeft, true);
            x += kColumnWidths[c];
        }
        y += kRowHeight;
    };

    drawRow (std::vector<juce::String> (titles.begin (), titles.end ()), palette.secondaryText.get (), labelFont);
    g.setColour (palette.divider.get ());
    g.drawHorizontalLine (y - 1, static_cast<float> (kMargin), static_cast<float> (kMargin + tableWidth ()));
    for (const auto& row : rows)
        drawRow (row, palette.defaultText.get (), valueFont);
}
