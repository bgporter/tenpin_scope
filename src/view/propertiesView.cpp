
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

#include "propertiesView.h"

#include "lookAndFeel.h"

namespace
{
constexpr int kMargin { 8 };
constexpr int kSummaryHeight { 24 };
} // namespace

PropertiesView::PropertiesView ()
{
    list.setRowHeight (kRowHeight);
    list.setOutlineThickness (0);
    addAndMakeVisible (list);

    capabilitiesLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (capabilitiesLabel);
    summaryLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (summaryLabel);

    viewer.setMultiLine (true, false);
    viewer.setReadOnly (true);
    viewer.setCaretVisible (false);
    viewer.setScrollbarsShown (true);
    viewer.setPopupMenuEnabled (true);
    addAndMakeVisible (viewer);
}

void PropertiesView::lookAndFeelChanged ()
{
    applyColours ();
}

void PropertiesView::parentHierarchyChanged ()
{
    // the look and feel is not there until the view is in the window
    applyColours ();
}

void PropertiesView::applyColours ()
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette = laf->getPalette ();
    for (auto* label : { &capabilitiesLabel, &summaryLabel })
    {
        label->setFont (laf->getValueFont ());
        label->setColour (juce::Label::textColourId, palette.secondaryText.get ());
    }
    list.setColour (juce::ListBox::backgroundColourId, palette.surfaceMid.get ());
    viewer.setFont (palette.monospaceFont.get ().withHeight (13.0f));
    viewer.setColour (juce::TextEditor::backgroundColourId, palette.deepBackground.get ());
    viewer.setColour (juce::TextEditor::textColourId, palette.defaultText.get ());
    viewer.setColour (juce::TextEditor::highlightColourId, palette.highlightedFill.get ());
    viewer.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    viewer.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    // the font applies to text already there only when it is set again
    viewer.setText (detail.text, false);
}

void PropertiesView::resized ()
{
    auto bounds = getLocalBounds ();
    list.setBounds (bounds.removeFromLeft (kListWidth));
    bounds.removeFromLeft (kMargin);
    capabilitiesLabel.setBounds (bounds.removeFromTop (kSummaryHeight));
    summaryLabel.setBounds (bounds.removeFromTop (kSummaryHeight));
    viewer.setBounds (bounds);
}

void PropertiesView::paint (juce::Graphics& g)
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette = laf->getPalette ();
    if (rows.empty () && emptyMessage.isNotEmpty ())
    {
        g.setFont (laf->getValueFont ());
        g.setColour (palette.secondaryText.get ());
        g.drawText (emptyMessage, kMargin, kMargin, getWidth () - 2 * kMargin, kRowHeight, juce::Justification::centredLeft);
    }
    g.setColour (palette.divider.get ());
    g.drawVerticalLine (kListWidth + kMargin / 2, 0.0f, static_cast<float> (getHeight ()));
}

void PropertiesView::update (std::optional<DeviceInfo> info)
{
    lastInfo.reset ();
    if (info)
        lastInfo.emplace (*info);
    std::vector<Row> newRows;
    juce::String newEmpty;
    Detail newDetail { "Select a resource", {} };
    bool selectionFound = false;

    if (info)
    {
        const auto now = DeviceInfo::now ();
        for (auto& block : info->functionBlocks ())
        {
            // a block only known by name has no groups and nothing to say yet
            if (!block.hasInfo.get ())
                continue;
            Row title;
            title.kind  = Row::Kind::block;
            title.block = block.number.get ();
            title.text  = block.ciAssumed.get () ? juce::String ("MIDI 1.0 device")
                                                 : "Function block " + juce::String (block.number.get ());
            if (block.name.get ().isNotEmpty ())
                title.text += ": " + block.name.get ();

            const auto status = block.propertiesStatus (now);
            title.status      = deviceInfoText::propertiesStatusText (status);
            title.warn        = status == FeatureStatus::noReply || status == FeatureStatus::discoveryNoReply;
            const auto resources = block.resources ();
            newRows.push_back (title);

            if (status != FeatureStatus::data)
                continue;
            if (block.listError.get ().isNotEmpty () && !block.hasResourceList.get ())
            {
                newRows.push_back ({ Row::Kind::note, block.number.get (), {}, "ResourceList: " + block.listError.get (), {}, true });
                continue;
            }
            if (resources.empty ())
            {
                newRows.push_back ({ Row::Kind::note, block.number.get (), {}, "No resources", {}, false });
                continue;
            }
            for (auto resource : resources)
            {
                Row row;
                row.kind     = Row::Kind::resource;
                row.block    = block.number.get ();
                row.resource = resource.resource.get ();
                row.text     = resource.resource.get ();
                row.status   = deviceInfoText::resourceStatusText (resource, now);
                row.warn     = resource.state (now) == ResourceStatus::noReply || resource.state (now) == ResourceStatus::error;
                newRows.push_back (row);

                if (row.block == selectedBlock && row.resource == selectedResource)
                {
                    selectionFound = true;
                    newDetail.capabilities = deviceInfoText::resourceCapabilitiesText (resource);
                    newDetail.summary      = deviceInfoText::resourceSummaryText (resource);
                    if (newDetail.summary.isEmpty ())
                        newDetail.summary = row.status.isEmpty () ? (resource.canGet.get () ? "Not asked for yet" : "This resource cannot be read")
                                                                  : row.status;
                    newDetail.text = resource.text.get ();
                }
            }
        }
        if (newRows.empty ())
            newEmpty = "No function blocks reported yet.";
    }

    const bool rowsChanged = newRows != rows;
    if (rowsChanged || newEmpty != emptyMessage)
    {
        rows         = std::move (newRows);
        emptyMessage = newEmpty;
        rebuilding   = true;
        list.updateContent ();
        // the list box keeps a row number; the selection is a resource, which may be on another row now
        list.deselectAllRows ();
        for (size_t i = 0; i < rows.size (); ++i)
            if (rows[i].kind == Row::Kind::resource && rows[i].block == selectedBlock && rows[i].resource == selectedResource)
                list.selectRow (static_cast<int> (i), false, true);
        rebuilding = false;
        list.repaint ();
        repaint ();
    }
    if (!selectionFound && selectedBlock >= 0)
    {
        // the resource went away (a reconnect, a new list): nothing is selected now
        selectedBlock = -1;
        selectedResource.clear ();
    }
    if (newDetail != detail)
        showDetail (newDetail);
}

void PropertiesView::showDetail (const Detail& newDetail)
{
    const bool textChanged = newDetail.text != detail.text;
    detail                 = newDetail;
    capabilitiesLabel.setText (detail.capabilities, juce::dontSendNotification);
    summaryLabel.setText (detail.summary, juce::dontSendNotification);
    if (textChanged)
    {
        viewer.setText (detail.text, false);
        viewer.moveCaretToTop (false);
    }
}

void PropertiesView::paintListBoxItem (int rowIndex, juce::Graphics& g, int width, int height, bool)
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr || rowIndex < 0 || rowIndex >= static_cast<int> (rows.size ()))
        return;
    const auto& palette = laf->getPalette ();
    const auto& row     = rows[static_cast<size_t> (rowIndex)];

    switch (row.kind)
    {
        case Row::Kind::block:
        {
            g.setFont (laf->getLabelFont ().boldened ());
            g.setColour (palette.defaultText.get ());
            const int titleWidth = juce::jmin (width - kMargin, juce::GlyphArrangement::getStringWidthInt (laf->getLabelFont ().boldened (), row.text) + 12);
            g.drawText (row.text, kMargin, 0, titleWidth, height, juce::Justification::centredLeft, true);
            if (row.status.isNotEmpty ())
            {
                g.setFont (laf->getValueFont ());
                g.setColour (row.warn ? palette.midi1Value.get () : palette.secondaryText.get ());
                g.drawText (row.status, kMargin + titleWidth, 0, width - titleWidth - 2 * kMargin, height,
                            juce::Justification::centredLeft, true);
            }
            break;
        }
        case Row::Kind::note:
            g.setFont (laf->getValueFont ());
            g.setColour (row.warn ? palette.midi1Value.get () : palette.secondaryText.get ());
            g.drawText (row.text, 2 * kMargin, 0, width - 3 * kMargin, height, juce::Justification::centredLeft, true);
            break;
        case Row::Kind::resource:
        {
            const bool selected = row.block == selectedBlock && row.resource == selectedResource;
            if (selected)
            {
                g.setColour (juce::Colour (palette.highlightedFill.get ()).withAlpha (0.35f));
                g.fillRect (0, 0, width, height);
            }
            g.setFont (laf->getValueFont ());
            g.setColour (palette.defaultText.get ());
            const int nameWidth = row.status.isEmpty () ? width - 3 * kMargin
                                                        : juce::jmin (width - 3 * kMargin,
                                                                      juce::GlyphArrangement::getStringWidthInt (laf->getValueFont (), row.text) + 8);
            g.drawText (row.text, 2 * kMargin, 0, nameWidth, height, juce::Justification::centredLeft, true);
            if (row.status.isNotEmpty ())
            {
                g.setColour (row.warn ? palette.midi1Value.get () : palette.secondaryText.get ());
                g.drawText (row.status, 2 * kMargin + nameWidth, 0, width - nameWidth - 3 * kMargin, height,
                            juce::Justification::centredLeft, true);
            }
            break;
        }
    }
}

void PropertiesView::selectedRowsChanged (int lastRowSelected)
{
    if (rebuilding || lastRowSelected < 0 || lastRowSelected >= static_cast<int> (rows.size ()))
        return;
    const auto& row = rows[static_cast<size_t> (lastRowSelected)];
    // titles and notes are not things to select; the selection stays where it was
    if (row.kind != Row::Kind::resource || (row.block == selectedBlock && row.resource == selectedResource))
        return;
    selectedBlock    = row.block;
    selectedResource = row.resource;
    list.repaint ();
    update (lastInfo);
}
