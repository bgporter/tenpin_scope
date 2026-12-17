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
#include "detailTable.h"
#include "lookAndFeel.h"

namespace
{
constexpr int kMargin { 8 };
constexpr int kIndent { 16 };
constexpr int kGap { 10 };
/// A profile's state, then its switch after it in the same cell: how far in the switch starts, and how wide it is.
constexpr int kSwitchOffset { 90 };
constexpr int kSwitchWidth { 82 };
} // namespace

/**
 * @brief One function block's part of the tab: its title with the status beside it, over its table.
 */
class SectionView : public juce::Component
{
public:
    explicit SectionView (std::shared_ptr<ColumnSet> columns)
    : table { std::move (columns) }
    {
        for (auto* label : { &titleLabel, &statusLabel })
        {
            label->setAccessible (false);
            label->setInterceptsMouseClicks (false, false);
            label->setBorderSize ({ 0, 0, 0, 0 });
            label->setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (label);
        }
        addAndMakeVisible (table);
    }

    /// Shows this section; \c rows are its profiles' rows.
    void set (const ProfilesSnapshot::Section& section, std::vector<DetailTable::Row> rows)
    {
        // read as one line: the title, then the status
        const auto spoken = section.status.text.isEmpty () ? section.title : section.title + ", " + section.status.text;
        if (spoken != item.title || section.status.level != statusLevel)
        {
            item.title  = spoken;
            statusLevel = section.status.level;
            item.component.reset ();
            item.component = std::make_unique<AccessibleItem> (juce::AccessibilityRole::staticText, spoken);
            // before the table, so a screen reader reads the title first
            addAndMakeVisible (*item.component);
            item.component->toBack ();
        }
        titleLabel.setText (section.title, juce::dontSendNotification);
        statusLabel.setText (section.status.text, juce::dontSendNotification);
        table.setVisible (!rows.empty ());
        table.setRows (std::move (rows));
        style ();
        resized ();
    }

    bool hasTable () const { return table.isVisible (); }

    /// How tall the section is.
    int height () const { return ProfilesView::kRowHeight + (hasTable () ? table.getIdealHeight () : 0); }

    void resized () override
    {
        titleLabel.setBounds (0, 0, titleWidth (), ProfilesView::kRowHeight);
        statusLabel.setBounds (titleWidth (), 0, juce::jmax (0, getWidth () - titleWidth ()), ProfilesView::kRowHeight);
        if (item.component != nullptr)
            item.component->setBounds (0, 0, getWidth (), ProfilesView::kRowHeight);
        table.setBounds (kIndent, ProfilesView::kRowHeight, juce::jmax (0, getWidth () - kIndent),
                         table.getIdealHeight ());
    }

    void lookAndFeelChanged () override { style (); }
    void parentHierarchyChanged () override { style (); }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

private:
    int titleWidth () const
    {
        const auto font = titleLabel.getFont ();
        return juce::GlyphArrangement::getStringWidthInt (font, titleLabel.getText ()) + 12;
    }

    void style ()
    {
        auto* laf = _10PinLookAndFeel::getFrom (*this);
        if (laf == nullptr)
            return;
        const auto& palette = laf->getPalette ();
        titleLabel.setFont (laf->getLabelFont ());
        titleLabel.setColour (juce::Label::textColourId, palette.defaultText.get ());
        statusLabel.setFont (laf->getValueFont ());
        statusLabel.setColour (juce::Label::textColourId,
                               palette.statusColour (statusLevel, palette.secondaryText.get ()));
    }

    struct Item
    {
        juce::String title;
        std::unique_ptr<AccessibleItem> component;
    };

    juce::Label titleLabel;
    juce::Label statusLabel;
    Item item;
    StatusLevel statusLevel { StatusLevel::none };
    DetailTable table;
};

std::vector<ColumnSet::Spec> ProfilesView::columnSpecs ()
{
    // the last column, State, holds the state, its switch, and what the last request said, and takes what is left
    return { { "Profile ID", 140, 60, true },
             { "Name", 280, 60, true },
             { "Target", 150, 60, true },
             { "State", 400, kSwitchOffset + kSwitchWidth + 100, false } };
}

ProfilesView::ProfilesView (std::shared_ptr<ColumnSet> theColumns)
: columns { std::move (theColumns) }
{
    setTitle ("Profiles");
    emptyLabel.setAccessible (false);
    emptyLabel.setInterceptsMouseClicks (false, false);
    emptyLabel.setBorderSize ({ 0, 0, 0, 0 });
    emptyLabel.setJustificationType (juce::Justification::centredLeft);
    addChildComponent (emptyLabel);
    columns->addChangeListener (this);
}

ProfilesView::~ProfilesView ()
{
    columns->removeChangeListener (this);
}

void ProfilesView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (onColumnsChanged)
        onColumnsChanged ();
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
    rebuildSections ();
}

void ProfilesView::rebuildSections ()
{
    while (sectionViews.size () > sections.size ())
        sectionViews.pop_back ();
    while (sectionViews.size () < sections.size ())
    {
        sectionViews.push_back (std::make_unique<SectionView> (columns));
        addAndMakeVisible (*sectionViews.back ());
    }

    const auto titles = deviceInfoText::profileColumns ();
    size_t switchIndex = 0;
    for (size_t s = 0; s < sections.size (); ++s)
    {
        std::vector<DetailTable::Row> rows;
        for (const auto& profile : sections[s].profiles)
        {
            DetailTable::Row row;
            for (const auto& cell : profile.cells)
                row.cells.push_back ({ cell });
            // the state's cell holds the switch after the state; the switch speaks for itself, in the row's next stop
            row.cells.resize (4);
            row.cells.back ().widget = switchIndex < switches.size () ? switches[switchIndex].get () : nullptr;
            row.cells.back ().widgetOffset = kSwitchOffset;
            row.cells.back ().widgetWidth  = kSwitchWidth;
            row.cells.back ().trailing      = profile.note.text;
            row.cells.back ().trailingLevel = profile.note.level;
            ++switchIndex;
            juce::StringArray parts { deviceInfoText::spokenRow (titles, profile.cells), profile.note.text };
            parts.removeEmptyStrings ();
            row.spoken = parts.joinIntoString (", ");
            rows.push_back (std::move (row));
        }
        sectionViews[s]->set (sections[s], std::move (rows));
    }

    items.clear ();
    emptyLabel.setText (emptyMessage, juce::dontSendNotification);
    const bool showEmpty = sections.empty () && emptyMessage.isNotEmpty ();
    emptyLabel.setVisible (showEmpty);
    if (showEmpty)
        items.add ({ kMargin, kMargin, juce::jmax (0, getWidth () - 2 * kMargin), kRowHeight },
                   juce::AccessibilityRole::staticText, emptyMessage);
    styleEmptyLabel ();
    layoutForWidth (getWidth ());
}

int ProfilesView::layoutForWidth (int width)
{
    const int contentWidth = juce::jmax (width - 2 * kMargin, columns->minTotalWidth () + kIndent);
    int y                  = kMargin;
    if (sections.empty () && emptyMessage.isNotEmpty ())
    {
        emptyLabel.setBounds (kMargin, y, contentWidth, kRowHeight);
        y += kRowHeight;
    }
    for (auto& view : sectionViews)
    {
        view->setBounds (kMargin, y, contentWidth, view->height ());
        y += view->height () + kGap;
    }
    const int height = y + kMargin;
    setSize (contentWidth + 2 * kMargin, height);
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
        auto button      = std::make_unique<juce::TextButton> ();
        const auto index = switches.size ();
        // looks up the profile when clicked, so the button stays the same while its profile changes
        button->onClick = [this, index]
        {
            // a copy: asking rebuilds the sections
            if (const auto* profile = profileAt (index))
                requestSwitch (Profile { *profile });
        };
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

void ProfilesView::styleEmptyLabel ()
{
    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        emptyLabel.setFont (laf->getValueFont ());
        emptyLabel.setColour (juce::Label::textColourId, laf->getPalette ().secondaryText.get ());
    }
}

void ProfilesView::lookAndFeelChanged ()
{
    styleEmptyLabel ();
}

void ProfilesView::parentHierarchyChanged ()
{
    styleEmptyLabel ();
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
