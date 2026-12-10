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
/// The switch button, and the note beside it.
constexpr int kSwitchWidth { 90 };
constexpr int kNoteWidth { 280 };
constexpr int kMargin { 8 };
constexpr int kIndent { 16 };
constexpr int kGap { 10 };

int tableWidth ()
{
    int total = kIndent;
    for (const auto w : kColumnWidths)
        total += w;
    return total + kSwitchWidth + kNoteWidth;
}

/// Where the switch column starts: after the table's columns.
int switchColumnX ()
{
    int x = kMargin + kIndent;
    for (const auto w : kColumnWidths)
        x += w;
    return x;
}
} // namespace

ProfilesView::ProfilesView ()
{
    setTitle ("Profiles");
}

void ProfilesView::update (std::optional<DeviceInfo> info, bool theCanSend)
{
    lastInfo.reset ();
    if (info)
        lastInfo.emplace (*info);
    const bool sendChanged = theCanSend != canSend;
    canSend                = theCanSend;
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
            section.level     = deviceInfoText::featureStatusLevel (status);
            for (auto& profile : block.profiles ())
            {
                Row row;
                row.cells       = deviceInfoText::profileRow (profile);
                row.block       = block.number.get ();
                row.profileId   = profile.profileId.get ();
                row.address     = profile.address.get ();
                row.enabled     = profile.enabled.get ();
                row.switchLabel = deviceInfoText::profileSwitchLabel (profile, now);
                row.note        = deviceInfoText::profileSwitchNote (profile, now);
                row.noteLevel   = deviceInfoText::profileSwitchNoteLevel (profile, now);
                row.switchUsable = canSend && profile.canRequestSwitch (now);
                section.rows.push_back (std::move (row));
            }
            // profiles are the answer when there are some, even if the block has not answered everything
            if (!section.rows.empty ())
            {
                section.status.clear ();
                section.level = StatusLevel::none;
            }
            else if (status == FeatureStatus::data)
                section.status = "No profiles";
            newSections.push_back (std::move (section));
        }
        if (newSections.empty ())
            newEmpty = "No function blocks reported yet.";
    }

    if (newSections == sections && newEmpty == emptyMessage)
    {
        if (sendChanged)
            repaint ();
        return;
    }
    sections     = std::move (newSections);
    emptyMessage = newEmpty;
    updateSwitches ();
    rebuildItems ();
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
    const int oldWidth = getWidth ();
    setSize (juce::jmax (width, tableWidth () + 2 * kMargin), height);
    // made again only when they would move: one a screen reader is on stays while nothing it says changes
    if (getWidth () != oldWidth)
        rebuildItems ();
    return height;
}

void ProfilesView::updateSwitches ()
{
    size_t count = 0;
    for (const auto& section : sections)
        count += section.rows.size ();
    while (switches.size () > count)
        switches.pop_back ();
    while (switches.size () < count)
    {
        auto button       = std::make_unique<juce::TextButton> ();
        const auto index = switches.size ();
        // looks up the row when clicked, so the button stays the same while its row changes
        button->onClick = [this, index]
        {
            // a copy: asking rebuilds the rows
            if (const auto* row = rowAt (index))
                requestSwitch (Row { *row });
        };
        addAndMakeVisible (*button);
        switches.push_back (std::move (button));
    }
    size_t index = 0;
    for (const auto& section : sections)
    {
        for (const auto& row : section.rows)
        {
            auto& button = *switches[index];
            button.setButtonText (row.switchLabel);
            // a focused switch that can't be used for now would pass the focus to the next usable one, another
            // profile's: this view holds it instead, until the switch can be used again
            if (!row.switchUsable && button.isEnabled () && button.hasKeyboardFocus (false))
            {
                heldSwitch = index;
                setWantsKeyboardFocus (true);
            }
            button.setEnabled (row.switchUsable);
            ++index;
        }
    }
    if (heldSwitch && *heldSwitch < switches.size () && switches[*heldSwitch]->isEnabled () && hasKeyboardFocus (false))
        switches[*heldSwitch]->grabKeyboardFocus ();
}

void ProfilesView::focusLost (FocusChangeType)
{
    // given back to the switch, or gone elsewhere: no longer a stop of its own
    heldSwitch.reset ();
    setWantsKeyboardFocus (false);
}

const ProfilesView::Row* ProfilesView::rowAt (size_t index) const
{
    for (const auto& section : sections)
    {
        if (index < section.rows.size ())
            return &section.rows[index];
        index -= section.rows.size ();
    }
    return nullptr;
}

void ProfilesView::rebuildItems ()
{
    // where layoutForWidth and paint put each line
    items.clear ();
    const int lineWidth = getWidth () - 2 * kMargin;
    int y               = kMargin;
    const auto line     = [&] { return juce::Rectangle<int> { kMargin, y, lineWidth, kRowHeight }; };
    if (sections.empty () && emptyMessage.isNotEmpty ())
        items.add (line (), juce::AccessibilityRole::staticText, emptyMessage);

    const auto columns = deviceInfoText::profileColumns ();
    const int switchX  = switchColumnX ();
    size_t switchIndex = 0;
    for (const auto& section : sections)
    {
        items.add (line (), juce::AccessibilityRole::staticText,
                   section.status.isEmpty () ? section.title : section.title + ", " + section.status);
        y += kRowHeight;
        if (section.rows.empty ())
        {
            y += kGap;
            continue;
        }
        y += kRowHeight; // the column titles, which each row says for itself
        for (const auto& row : section.rows)
        {
            // the switch speaks for itself; it sits a pixel below its row, so a screen reader reads it next
            juce::StringArray parts { deviceInfoText::spokenRow (columns, row.cells), row.note };
            parts.removeEmptyStrings ();
            items.add (line (), juce::AccessibilityRole::staticText, parts.joinIntoString (", "));
            if (switchIndex < switches.size ())
                switches[switchIndex++]->setBounds (switchX, y + 1, kSwitchWidth - 8, kRowHeight - 2);
            y += kRowHeight;
        }
        y += kGap;
    }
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
        g.setFont (labelFont);
        g.setColour (palette.defaultText.get ());
        const int titleWidth = juce::GlyphArrangement::getStringWidthInt (labelFont, section.title) + 12;
        g.drawText (section.title, kMargin, y, titleWidth, kRowHeight, juce::Justification::centredLeft);
        if (section.status.isNotEmpty ())
        {
            g.setFont (valueFont);
            g.setColour (palette.statusColour (section.level, palette.secondaryText.get ()));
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
            {
                const int rowY = y;
                drawRow (row.cells, palette.defaultText.get (), valueFont);

                // after the table's columns, the switch (a child button), then what the last try said
                const int x = switchColumnX ();
                if (row.note.isNotEmpty ())
                {
                    g.setFont (valueFont);
                    g.setColour (palette.statusColour (row.noteLevel, palette.warningText.get ()));
                    g.drawText (row.note, x + kSwitchWidth, rowY, kNoteWidth - 6, kRowHeight, juce::Justification::centredLeft, true);
                }
            }
        }
        y += kGap;
    }
}

void ProfilesView::requestSwitch (const Row& row)
{
    if (!lastInfo || !canSend)
        return;
    // only asks: the profile's state changes when the device reports it
    auto block = lastInfo->findFunctionBlock (row.block);
    if (!block)
        return;
    for (auto& profile : block->profiles ())
    {
        if (profile.profileId.get () == row.profileId && profile.address.get () == row.address)
        {
            // a screen reader's press may come after the switch stopped being usable
            const auto now = DeviceInfo::now ();
            if (!profile.canRequestSwitch (now))
                return;
            profile.requestSwitch (!profile.enabled.get (), now);
            update (lastInfo, canSend);
            return;
        }
    }
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_ProfilesView.inl"
#endif
