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

#include "deviceInfoText.h"
#include "lookAndFeel.h"

namespace
{
/// The Profiles table's column widths, in pixels: ID, target, state.
constexpr int kColumnWidths[] { 150, 270, 220, 90 }; // ID, name, target, state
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

void ProfilesView::update (std::optional<DeviceInfo> info, SendReason theSendReason)
{
    lastInfo.reset ();
    if (info)
        lastInfo.emplace (*info);
    sendReason = theSendReason;
    ProfilesSnapshot snap;
    if (info)
        snap = profilesSnapshot (*info, sendReason, DeviceInfo::now ());

    if (snap.sections == sections && snap.emptyMessage == emptyMessage)
        return;
    sections     = std::move (snap.sections);
    emptyMessage = snap.emptyMessage;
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
        if (!section.profiles.empty ())
            height += static_cast<int> (section.profiles.size () + 1) * kRowHeight;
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
        count += section.profiles.size ();
    while (switches.size () > count)
        switches.pop_back ();
    while (switches.size () < count)
    {
        auto button       = std::make_unique<juce::TextButton> ();
        const auto index = switches.size ();
        // looks up the profile when clicked, so the button stays the same while its profile changes
        button->onClick = [this, index]
        {
            // a copy: asking rebuilds the sections
            if (const auto* profile = profileAt (index))
                requestSwitch (Profile { *profile });
        };
        addAndMakeVisible (*button);
        switches.push_back (std::move (button));
    }
    size_t index = 0;
    for (const auto& section : sections)
    {
        for (const auto& profile : section.profiles)
        {
            auto& button = *switches[index];
            button.setButtonText (profile.switchLabel);
            // what it adds to its label: why it can't be pressed, or what its last request came to
            button.setTooltip (profile.switchDescription);
            button.setDescription (profile.switchDescription);
            // a focused switch that can't be used for now would pass the focus to the next usable one, another
            // profile's: this view holds it instead, until the switch can be used again
            if (!profile.switchUsable && button.isEnabled () && button.hasKeyboardFocus (false))
            {
                heldSwitch = index;
                setWantsKeyboardFocus (true);
            }
            button.setEnabled (profile.switchUsable);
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

const ProfilesView::Profile* ProfilesView::profileAt (size_t index) const
{
    for (const auto& section : sections)
    {
        if (index < section.profiles.size ())
            return &section.profiles[index];
        index -= section.profiles.size ();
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
                   section.status.text.isEmpty () ? section.title : section.title + ", " + section.status.text);
        y += kRowHeight;
        if (section.profiles.empty ())
        {
            y += kGap;
            continue;
        }
        y += kRowHeight; // the column titles, which each row says for itself
        for (const auto& profile : section.profiles)
        {
            // the switch speaks for itself; it sits a pixel below its row, so a screen reader reads it next
            juce::StringArray parts { deviceInfoText::spokenRow (columns, profile.cells), profile.note.text };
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
        if (section.status.text.isNotEmpty ())
        {
            g.setFont (valueFont);
            g.setColour (palette.statusColour (section.status.level, palette.secondaryText.get ()));
            g.drawText (section.status.text, kMargin + titleWidth, y, getWidth () - titleWidth - 2 * kMargin, kRowHeight,
                        juce::Justification::centredLeft, true);
        }
        y += kRowHeight;

        if (!section.profiles.empty ())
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
            for (const auto& profile : section.profiles)
            {
                const int rowY = y;
                drawRow (profile.cells, palette.defaultText.get (), valueFont);

                // after the table's columns, the switch (a child button), then what the last try said
                const int x = switchColumnX ();
                if (profile.note.text.isNotEmpty ())
                {
                    g.setFont (valueFont);
                    g.setColour (palette.statusColour (profile.note.level, palette.warningText.get ()));
                    g.drawText (profile.note.text, x + kSwitchWidth, rowY, kNoteWidth - 6, kRowHeight, juce::Justification::centredLeft, true);
                }
            }
        }
        y += kGap;
    }
}

void ProfilesView::requestSwitch (const Profile& profile)
{
    if (lastInfo
        && requestProfileSwitch (*lastInfo, profile.block, profile.profileId, profile.address, sendReason,
                                 DeviceInfo::now ()))
        update (lastInfo, sendReason);
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_ProfilesView.inl"
#endif
