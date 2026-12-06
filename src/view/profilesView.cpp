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

#include "profilesView.h"

#include "lookAndFeel.h"

namespace
{
/// The Profiles table's column widths, in pixels: ID, target, state.
constexpr int kColumnWidths[] { 150, 220, 90 };
constexpr int kMargin { 8 };
constexpr int kIndent { 16 };
constexpr int kGap { 10 };

int tableWidth ()
{
    int total = kIndent;
    for (const auto w : kColumnWidths)
        total += w;
    return total;
}
} // namespace

void ProfilesView::update (std::optional<DeviceInfo> info)
{
    std::vector<Section> newSections;
    juce::String newEmpty;
    if (info)
    {
        const auto now = DeviceInfo::now ();
        for (auto& block : info->functionBlocks ())
        {
            // a block only known by name has no groups and nothing to say yet
            if (!block.hasInfo.get ())
                continue;
            Section section;
            section.title = block.ciAssumed.get () ? juce::String ("MIDI 1.0 device")
                                                   : "Function block " + juce::String (block.number.get ());
            if (block.name.get ().isNotEmpty ())
                section.title += ": " + block.name.get ();

            const auto status = block.profileStatus (now);
            section.status    = deviceInfoText::profileStatusText (status);
            section.warn      = status == FeatureStatus::noReply || status == FeatureStatus::discoveryNoReply;
            for (auto& profile : block.profiles ())
                section.rows.push_back (deviceInfoText::profileRow (profile));
            // profiles are the answer when there are some, even if the block has not answered everything
            if (!section.rows.empty ())
            {
                section.status.clear ();
                section.warn = false;
            }
            else if (status == FeatureStatus::data)
                section.status = "No profiles";
            newSections.push_back (std::move (section));
        }
        if (newSections.empty ())
            newEmpty = "No function blocks reported yet.";
    }

    if (newSections == sections && newEmpty == emptyMessage)
        return;
    sections     = std::move (newSections);
    emptyMessage = newEmpty;
    repaint ();
}

int ProfilesView::layoutForWidth (int width)
{
    int height = kMargin;
    if (sections.empty () && emptyMessage.isNotEmpty ())
        height += kRowHeight;
    for (const auto& section : sections)
    {
        height += kRowHeight; // the title, with the status beside it
        if (!section.rows.empty ())
            height += static_cast<int> (section.rows.size () + 1) * kRowHeight;
        height += kGap;
    }
    height += kMargin;
    setSize (juce::jmax (width, tableWidth () + 2 * kMargin), height);
    return height;
}

void ProfilesView::paint (juce::Graphics& g)
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette  = laf->getPalette ();
    const auto labelFont = laf->getLabelFont ();
    const auto valueFont = laf->getValueFont ();

    int y = kMargin;
    if (sections.empty () && !emptyMessage.isEmpty ())
    {
        g.setFont (valueFont);
        g.setColour (palette.secondaryText.get ());
        g.drawText (emptyMessage, kMargin, y, getWidth () - 2 * kMargin, kRowHeight, juce::Justification::centredLeft);
        return;
    }

    for (const auto& section : sections)
    {
        g.setFont (labelFont.boldened ());
        g.setColour (palette.defaultText.get ());
        const int titleWidth = juce::GlyphArrangement::getStringWidthInt (labelFont.boldened (), section.title) + 12;
        g.drawText (section.title, kMargin, y, titleWidth, kRowHeight, juce::Justification::centredLeft);
        if (section.status.isNotEmpty ())
        {
            g.setFont (valueFont);
            g.setColour (section.warn ? palette.midi1Value.get () : palette.secondaryText.get ());
            g.drawText (section.status, kMargin + titleWidth, y, getWidth () - titleWidth - 2 * kMargin, kRowHeight,
                        juce::Justification::centredLeft, true);
        }
        y += kRowHeight;

        if (!section.rows.empty ())
        {
            auto drawRow = [&] (const std::vector<juce::String>& cells, juce::Colour colour, const juce::Font& font)
            {
                int x = kMargin + kIndent;
                g.setFont (font);
                g.setColour (colour);
                for (size_t c = 0; c < cells.size () && c < std::size (kColumnWidths); ++c)
                {
                    g.drawText (cells[c], x, y, kColumnWidths[c] - 6, kRowHeight, juce::Justification::centredLeft, true);
                    x += kColumnWidths[c];
                }
                y += kRowHeight;
            };
            drawRow (deviceInfoText::profileColumns (), palette.secondaryText.get (), labelFont);
            g.setColour (palette.divider.get ());
            g.drawHorizontalLine (y - 1, static_cast<float> (kMargin + kIndent),
                                  static_cast<float> (kMargin + tableWidth ()));
            for (const auto& row : section.rows)
                drawRow (row, palette.defaultText.get (), valueFont);
        }
        y += kGap;
    }
}
