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
constexpr int kFieldColumnWidth { 340 };
constexpr int kFieldLabelWidth { 140 };
constexpr int kGap { 14 };
constexpr int kMargin { 8 };
} // namespace

std::vector<ColumnSet::Spec> EndpointInfoView::columnSpecs ()
{
    // one for each of deviceInfoText::functionBlockColumns (); the last, Supports, takes what is left
    return { { "#", 36, 24, true },           { "Name", 160, 40, true },        { "Direction", 110, 40, true },
             { "Groups", 70, 40, true },      { "Active", 60, 40, true },       { "MIDI 1.0 port", 120, 40, true },
             { "Sysex8 streams", 110, 40, true }, { "MIDI-CI", 80, 40, true },  { "MUID", 110, 40, true },
             { "Supports", 200, 100, false } };
}

EndpointInfoView::EndpointInfoView (std::shared_ptr<ColumnSet> theColumns)
: columns { std::move (theColumns) }
, table { columns }
{
    setTitle ("Endpoint info");
    heading.setText ("Function Blocks", juce::dontSendNotification);
    heading.setAccessible (false);
    heading.setInterceptsMouseClicks (false, false);
    // lines up with the text in the table's cells
    heading.setBorderSize ({ 0, 4, 0, 0 });
    heading.setJustificationType (juce::Justification::centredLeft);
    addChildComponent (heading);
    addChildComponent (headingItem);
    addChildComponent (table);
    columns->addChangeListener (this);
}

EndpointInfoView::~EndpointInfoView ()
{
    columns->removeChangeListener (this);
}

void EndpointInfoView::changeListenerCallback (juce::ChangeBroadcaster*)
{
    if (onColumnsChanged)
        onColumnsChanged ();
}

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
    const bool newShowHeading = showEndpointFields && !newRows.empty ();
    const bool changed = newShowHeading != showHeading || newRows != rows || newFields.size () != fields.size ()
                         || !std::equal (newFields.begin (), newFields.end (), fields.begin (), sameField);
    if (!changed)
        return;

    fields = std::move (newFields);
    rows   = std::move (newRows);
    showHeading = newShowHeading;

    fieldParts.clear ();
    for (const auto& field : fields)
    {
        auto parts = std::make_unique<FieldParts> ();
        for (auto* label : { &parts->label, &parts->value })
        {
            label->setAccessible (false);
            label->setInterceptsMouseClicks (false, false);
            label->setBorderSize ({ 0, 0, 0, 0 });
            label->setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (label);
        }
        parts->label.setText (field.label, juce::dontSendNotification);
        parts->value.setText (field.value, juce::dontSendNotification);
        parts->item = std::make_unique<AccessibleItem> (juce::AccessibilityRole::staticText,
                                                        field.label + ": " + field.value);
        addAndMakeVisible (*parts->item);
        fieldParts.push_back (std::move (parts));
    }

    const auto titles = deviceInfoText::functionBlockColumns ();
    std::vector<DetailTable::Row> tableRows;
    for (const auto& row : rows)
    {
        DetailTable::Row tableRow;
        for (const auto& text : row)
            // a block that claims MIDI-CI and does not answer is worth noticing
            tableRow.cells.push_back (
                { text, text == deviceInfoText::noReply ? StatusLevel::warning : StatusLevel::none });
        tableRow.spoken = deviceInfoText::spokenRow (titles, row);
        tableRows.push_back (std::move (tableRow));
    }
    // after the fields' items, so a screen reader reads them in the order they are shown
    heading.setVisible (showHeading);
    headingItem.setVisible (showHeading);
    headingItem.toFront (false);
    table.toFront (false);
    table.setVisible (!tableRows.empty ());
    table.setRows (std::move (tableRows));
    style ();
    placeFields ();
}

int EndpointInfoView::fieldColumns (int width) const
{
    return juce::jmax (1, (width - 2 * kMargin) / kFieldColumnWidth);
}

int EndpointInfoView::layoutForWidth (int width)
{
    const int contentWidth = juce::jmax (width - 2 * kMargin, columns->minTotalWidth ());
    fieldsWidth            = width;
    const int across       = fieldColumns (fieldsWidth);
    const int fieldRows    = (static_cast<int> (fields.size ()) + across - 1) / across;
    int height             = kMargin + fieldRows * kRowHeight;
    if (!fields.empty ())
        height += kGap;
    if (showHeading)
    {
        heading.setBounds (kMargin, height, contentWidth, kRowHeight);
        headingItem.setBounds (heading.getBounds ());
        height += kRowHeight;
    }
    const int tableY = height;
    if (!rows.empty ())
        height += table.getIdealHeight ();
    height += kMargin;
    table.setBounds (kMargin, tableY, contentWidth, table.getIdealHeight ());
    setSize (contentWidth + 2 * kMargin, height);
    placeFields ();
    return height;
}

void EndpointInfoView::resized ()
{
    placeFields ();
}

void EndpointInfoView::placeFields ()
{
    const int across = fieldColumns (fieldsWidth);
    const int cellW  = juce::jmax (0, fieldsWidth - 2 * kMargin) / across;
    for (size_t i = 0; i < fieldParts.size (); ++i)
    {
        const int col = static_cast<int> (i) % across;
        const int row = static_cast<int> (i) / across;
        const juce::Rectangle<int> cell { kMargin + col * cellW, kMargin + row * kRowHeight, cellW, kRowHeight };
        auto& parts = *fieldParts[i];
        parts.label.setBounds (cell.withWidth (juce::jmin (kFieldLabelWidth, cellW)));
        parts.value.setBounds (cell.withTrimmedLeft (kFieldLabelWidth + 6));
        parts.item->setBounds (cell);
    }
}

void EndpointInfoView::style ()
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette = laf->getPalette ();
    heading.setFont (laf->getLabelFont ());
    heading.setColour (juce::Label::textColourId, palette.defaultText.get ());
    for (auto& parts : fieldParts)
    {
        parts->label.setFont (laf->getLabelFont ());
        parts->label.setColour (juce::Label::textColourId, palette.secondaryText.get ());
        parts->value.setFont (laf->getValueFont ());
        parts->value.setColour (juce::Label::textColourId, palette.defaultText.get ());
    }
}

void EndpointInfoView::lookAndFeelChanged ()
{
    style ();
}

void EndpointInfoView::parentHierarchyChanged ()
{
    style ();
}
