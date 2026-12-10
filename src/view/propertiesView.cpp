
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
#include "midi/ci/peSet.h"
#include <ImageData.h>

namespace
{
constexpr int kMargin { 8 };
constexpr int kSummaryHeight { 24 };
constexpr int kButtonWidth { 64 };
constexpr int kSubscribeWidth { 96 };
constexpr int kReadMoreWidth { 88 };
/// The size of the dot that marks a subscribed resource in the list.
constexpr float kMarkerSize { 6.0f };
constexpr int kEncodingWidth { 130 };
constexpr int kToolbarGap { 4 };
/// The room the open/closed triangle of a resource with resIds takes, and how far its resIds are indented.
constexpr int kDisclosureWidth { 12 };
constexpr int kResIdIndent { 16 };
/// The open/closed triangle's size, and the size its image is drawn at: twice that, so it stays sharp on a
/// high-density display.
constexpr float kDisclosureIconSize { 8.0f };
constexpr int kDisclosureImageSize { 16 };
/// A click left of here is on the triangle.
constexpr int kDisclosureEnd { 2 * kMargin + kDisclosureWidth + kMargin / 2 };
constexpr int kResIdEditorWidth { 180 };
} // namespace

PropertiesView::PropertiesView ()
{
    setTitle ("Properties");
    list.setTitle ("Resources");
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
    viewer.onTextChange = [this] { updateEditControls (); };
    viewer.setTitle ("Resource data");
    addAndMakeVisible (viewer);

    editButton.onClick    = [this] { startEditing (); };
    revertButton.onClick  = [this] { stopEditing (); };
    sendButton.onClick    = [this] { send (); };
    subscribeButton.onClick = [this] { toggleSubscription (); };
    subscribeButton.setClickingTogglesState (false);
    subscribeButton.setTooltip ("Keep this resource up to date: the device sends its changes");
    readMoreButton.onClick = [this] { readMore (); };
    readMoreButton.setTooltip ("Read the next " + juce::String (kPePageSize) + " entries of the list");
    fullButton.onClick    = [this] { setPartial (false); };
    partialButton.onClick = [this] { setPartial (true); };
    for (auto* button : { &fullButton, &partialButton })
    {
        button->setClickingTogglesState (false);
        button->setRadioGroupId (1);
    }
    fullButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    partialButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    encodingBox.setTooltip ("The encoding the data is sent in");
    encodingBox.setTitle ("Encoding");
    fullButton.setTitle ("Full Set");
    partialButton.setTitle ("Partial Set");
    editStatusLabel.setJustificationType (juce::Justification::centredLeft);
    resIdEditor.setInputRestrictions (kMaxResIdLength);
    resIdEditor.setTitle ("resId to add");
    resIdEditor.setTooltip ("A resId to ask the device about: a-z, 0-9 and _, up to 36 characters");
    resIdEditor.onReturnKey = [this] { addResId (); };
    resIdEditor.onTextChange = [this] { addButton.setEnabled (resIdEditor.getText ().trim ().isNotEmpty ()); };
    addButton.onClick = [this] { addResId (); };
    addButton.setTitle ("Add resId");
    addButton.setEnabled (false);
    for (auto* c : std::initializer_list<juce::Component*> { &editButton, &fullButton, &partialButton, &encodingBox,
                                                            &sendButton, &revertButton, &subscribeButton, &readMoreButton,
                                                            &resIdEditor, &addButton, &editStatusLabel })
        addChildComponent (c);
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
    for (auto* label : { &capabilitiesLabel, &summaryLabel, &editStatusLabel })
    {
        label->setFont (laf->getValueFont ());
        label->setColour (juce::Label::textColourId, palette.secondaryText.get ());
    }
    colourEditStatus ();
    const auto svgFillColour = juce::Colour (0xFFF3F3F3);
    disclosureOpen   = renderSvgWithColor (ImageData::disclosure_open_F3F3F3_svg, ImageData::disclosure_open_F3F3F3_svgSize,
                                           svgFillColour, palette.secondaryText.get (), kDisclosureImageSize);
    disclosureClosed = renderSvgWithColor (ImageData::disclosure_closed_F3F3F3_svg,
                                           ImageData::disclosure_closed_F3F3F3_svgSize, svgFillColour,
                                           palette.secondaryText.get (), kDisclosureImageSize);
    list.repaint ();
    resIdEditor.setTextToShowWhenEmpty ("Add resId", palette.secondaryText.get ());
    // it sits on widgetBackground, as the combo boxes and buttons do, so its text is theirs
    resIdEditor.applyColourToAllText (palette.menuText.get ());
    // selected text as everywhere else: highlightedText on highlightedFill
    resIdEditor.setColour (juce::TextEditor::highlightColourId, palette.highlightedFill.get ());
    list.setColour (juce::ListBox::backgroundColourId, palette.surfaceMid.get ());
    viewer.setColour (juce::TextEditor::backgroundColourId, palette.deepBackground.get ());
    viewer.setColour (juce::TextEditor::textColourId, palette.defaultText.get ());
    viewer.setColour (juce::TextEditor::highlightColourId, palette.highlightedFill.get ());
    viewer.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    viewer.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    // restyles the text already there, which keeps the font and colour it was written in (setText with the same
    // text does nothing); an edit in progress keeps its text
    viewer.applyFontToAllText (laf->getMonospaceFont ().withHeight (13.0f));
}

void PropertiesView::colourEditStatus ()
{
    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        const auto& palette = laf->getPalette ();
        editStatusLabel.setColour (juce::Label::textColourId,
                                   palette.statusColour (editStatusLevel, palette.secondaryText.get ()));
    }
}

void PropertiesView::resized ()
{
    auto bounds = getLocalBounds ();
    list.setBounds (bounds.removeFromLeft (kListWidth));
    bounds.removeFromLeft (kMargin);
    capabilitiesLabel.setBounds (bounds.removeFromTop (kSummaryHeight));
    summaryLabel.setBounds (bounds.removeFromTop (kSummaryHeight));

    auto toolbar = bounds.removeFromTop (kSummaryHeight).reduced (0, 1);
    bounds.removeFromTop (kToolbarGap);
    const auto place = [&] (juce::Component& c, int width)
    {
        if (!c.isVisible ())
            return;
        c.setBounds (toolbar.removeFromLeft (width));
        toolbar.removeFromLeft (kToolbarGap);
    };
    place (resIdEditor, kResIdEditorWidth);
    place (addButton, kButtonWidth);
    place (editButton, kButtonWidth);
    place (subscribeButton, kSubscribeWidth);
    place (readMoreButton, kReadMoreWidth);
    if (fullButton.isVisible ())
    {
        fullButton.setBounds (toolbar.removeFromLeft (kButtonWidth));
        place (partialButton, kButtonWidth);
    }
    place (encodingBox, kEncodingWidth);
    place (sendButton, kButtonWidth);
    place (revertButton, kButtonWidth);
    editStatusLabel.setBounds (toolbar);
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

void PropertiesView::update (std::optional<DeviceInfo> info, bool theCanSend)
{
    canSend = theCanSend;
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
            title.level       = deviceInfoText::featureStatusLevel (status);
            newRows.push_back (title);

            if (status != FeatureStatus::data)
                continue;
            if (block.listError.get ().isNotEmpty () && !block.hasResourceList.get ())
            {
                newRows.push_back ({ Row::Kind::note, block.number.get (), {}, {}, "ResourceList: " + block.listError.get (), {}, StatusLevel::error });
                continue;
            }
            if (block.listedResources ().empty ())
            {
                newRows.push_back ({ Row::Kind::note, block.number.get (), {}, {}, "No resources", {}, StatusLevel::none });
                continue;
            }
            const auto addRow = [&] (ResourceInfo resource, Row row)
            {
                row.kind       = Row::Kind::resource;
                row.block      = block.number.get ();
                row.resource   = resource.resource.get ();
                row.resId      = resource.resId.get ();
                row.text       = deviceInfoText::resourceRowText (resource);
                const auto read = requestStatus::read (resource, now);
                row.status      = read.text;
                row.level       = read.level;
                row.subscribed = resource.isSubscribed ();
                if (auto sub = resource.subscription ())
                    row.suspended = sub->suspended.get ();
                newRows.push_back (row);
                if (!isSelected (row))
                    return;

                selectionFound = true;
                // a resId is read once it is selected; selecting it is what wanting it is
                if (row.resId.isNotEmpty () && !resource.wanted.get ())
                    resource.want ();
                newDetail.capabilities = deviceInfoText::resourceCapabilitiesText (resource);
                newDetail.summary      = deviceInfoText::resourceSummaryText (resource);
                newDetail.resource     = true;
                if (resource.needsResId ())
                {
                    newDetail.summary      = deviceInfoText::resIdCountText (resource);
                    newDetail.showsAddResId = true;
                    newDetail.text         = deviceInfoText::resourceSchemaText (resource);
                    return;
                }
                if (newDetail.summary.isEmpty ())
                    newDetail.summary = row.status.isEmpty () ? (resource.canGet.get () ? "Not asked for yet" : "This resource cannot be read")
                                                              : row.status;
                newDetail.text          = resource.text.get ();
                newDetail.settable      = resource.canSet.get () != "none";
                newDetail.editNote      = deviceInfoText::editUnavailableText (resource);
                const auto set          = requestStatus::set (resource, now);
                newDetail.setStatus     = set.text;
                newDetail.setLevel      = set.level;
                newDetail.setBusy       = !resource.canRequestSet (now);
                newDetail.setOk         = resource.setStatus (now) == SetStatus::ok;
                newDetail.canSetPartial = resource.canSet.get () == "partial";
                newDetail.fullSetNote   = deviceInfoText::fullSetUnavailableText (resource);
                newDetail.showsReadMore  = resource.isPartlyRead ();
                newDetail.readMoreUsable = canSend && resource.canReadMore ();
                for (const auto& name : resource.encodings.get ())
                    if (!name.equalsIgnoreCase ("ASCII") && scope::peEncodingNamed (name) != scope::PeEncoding::unknown)
                        newDetail.encodings.addIfNotAlreadyThere (name);
                auto sub                  = resource.subscription ();
                newDetail.subscribable    = resource.canSubscribe.get ();
                newDetail.subscribed      = row.subscribed;
                newDetail.suspended       = row.suspended;
                newDetail.subscribeUsable = resource.canSubscribe.get () && canSend && (!sub || sub->canRequest (now));
                const auto subscribe      = requestStatus::subscribe (resource, now);
                newDetail.subscribeStatus = subscribe.text;
                newDetail.subscribeLevel  = subscribe.level;
            };
            for (auto resource : block.listedResources ())
            {
                Row row;
                row.expandable = resource.needsResId ();
                row.expanded   = row.expandable && resource.isExpanded ();
                addRow (resource, row);
                if (row.expanded)
                    for (auto& child : resource.resIds ())
                        addRow (child, {});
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
        // with no rows, the list says why
        list.setDescription (emptyMessage);
        rebuilding   = true;
        list.updateContent ();
        // the list box keeps a row number; the selection is a resource, which may be on another row now
        list.deselectAllRows ();
        for (size_t i = 0; i < rows.size (); ++i)
            if (rows[i].kind == Row::Kind::resource && isSelected (rows[i]))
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
        selectedResId.clear ();
    }
    // the edit is of the selected resource; it ends when that goes, and when the device takes the Set
    const bool editEnds = editing
                          && (editing->block != selectedBlock || editing->resource != selectedResource
                              || editing->resId != selectedResId || (editing->sent && newDetail.setOk));
    if (editEnds)
        editing.reset ();
    if (editEnds || newDetail != detail)
        showDetail (newDetail);
    else
        updateEditControls (); // whether anything can be sent may have changed
}

void PropertiesView::showDetail (const Detail& newDetail)
{
    const bool textChanged = newDetail.text != detail.text;
    detail                 = newDetail;
    capabilitiesLabel.setText (detail.capabilities, juce::dontSendNotification);
    summaryLabel.setText (detail.summary, juce::dontSendNotification);
    capabilitiesLabel.setAccessible (detail.capabilities.isNotEmpty ());
    summaryLabel.setAccessible (detail.summary.isNotEmpty ());
    // while editing, the text is the user's: what the device says shows again when the edit ends
    const bool wasEditable = !viewer.isReadOnly ();
    if (!editing && (textChanged || wasEditable))
    {
        viewer.setReadOnly (true);
        viewer.setCaretVisible (false);
        viewer.setText (detail.text, false);
        viewer.moveCaretToTop (false);
    }
    updateEditControls ();
}

void PropertiesView::updateEditControls ()
{
    const bool isEditing = editing.has_value ();
    editButton.setVisible (detail.settable && !isEditing);
    editButton.setEnabled (detail.editNote.isEmpty () && canSend && !detail.setBusy);
    fullButton.setVisible (isEditing && detail.canSetPartial);
    partialButton.setVisible (isEditing && detail.canSetPartial);
    encodingBox.setVisible (isEditing);
    sendButton.setVisible (isEditing);
    revertButton.setVisible (isEditing);
    editStatusLabel.setVisible (detail.resource);
    subscribeButton.setVisible (detail.subscribable);
    subscribeButton.setEnabled (detail.subscribeUsable);
    subscribeButton.setButtonText (detail.suspended ? "Suspended" : detail.subscribed ? "Unsubscribe" : "Subscribe");
    subscribeButton.setToggleState (detail.subscribed || detail.suspended, juce::dontSendNotification);
    readMoreButton.setVisible (detail.showsReadMore);
    readMoreButton.setEnabled (detail.readMoreUsable);
    resIdEditor.setVisible (detail.showsAddResId);
    addButton.setVisible (detail.showsAddResId);

    juce::String status;
    auto level = StatusLevel::none;
    if (isEditing)
    {
        // a full Set of a list partly read would drop the entries not read
        if (detail.fullSetNote.isNotEmpty () && !editing->partial)
            setPartial (true);
        fullButton.setEnabled (detail.fullSetNote.isEmpty ());
        fullButton.setToggleState (!editing->partial, juce::dontSendNotification);
        partialButton.setToggleState (editing->partial, juce::dontSendNotification);
        // what is offered follows the resource; what was picked stays if it still is
        const auto picked = encodingBox.getText ();
        juce::StringArray names { "ASCII" };
        names.addArray (detail.encodings);
        juce::StringArray shown;
        for (int i = 0; i < encodingBox.getNumItems (); ++i)
            shown.add (encodingBox.getItemText (i));
        if (shown != names)
        {
            encodingBox.clear (juce::dontSendNotification);
            encodingBox.addItemList (names, 1);
            const int index = names.indexOf (picked);
            encodingBox.setSelectedItemIndex (index >= 0 ? index : 0, juce::dontSendNotification);
        }

        const auto jsonProblem = scope::jsonError (viewer.getText ());
        sendButton.setEnabled (jsonProblem.isEmpty () && canSend && !detail.setBusy);
        status = jsonProblem.isNotEmpty () ? "Not JSON: " + jsonProblem : detail.setStatus;
        if (jsonProblem.isEmpty ())
            level = detail.setLevel;
        if (detail.fullSetNote.isNotEmpty ())
            status = status.isEmpty () ? detail.fullSetNote : status + ";  " + detail.fullSetNote;
        if (!canSend)
        {
            status = "Nothing can be sent while recording is paused";
            level  = StatusLevel::none;
        }
    }
    else if (detail.showsAddResId)
    {
        const auto typed = resIdEditor.getText ().trim ();
        status = typed.isNotEmpty () && !isValidResId (typed) ? requestStatus::invalidResIdText () + ": it is added anyway"
                                                              : juce::String ();
    }
    else if (detail.settable && detail.editNote.isNotEmpty ())
        status = detail.editNote;
    else
    {
        status = detail.setStatus;
        level  = detail.setLevel;
    }
    if (detail.subscribeStatus.isNotEmpty ())
    {
        status = status.isEmpty () ? detail.subscribeStatus : status + ";  " + detail.subscribeStatus;
        level  = std::max (level, detail.subscribeLevel);
    }
    if (level != editStatusLevel)
    {
        editStatusLevel = level;
        colourEditStatus ();
    }
    editStatusLabel.setText (status, juce::dontSendNotification);
    // an empty label would be text with nothing to say to a screen reader
    editStatusLabel.setAccessible (status.isNotEmpty ());
    resized ();
}

std::optional<ResourceInfo> PropertiesView::selectedResourceInfo ()
{
    if (!lastInfo || selectedBlock < 0)
        return std::nullopt;
    auto block = lastInfo->findFunctionBlock (selectedBlock);
    return block ? block->findResource (selectedResource, selectedResId) : std::nullopt;
}

juce::String PropertiesView::editableText (ResourceInfo& resource)
{
    // the bytes as the device sent them, so sending them unchanged sends the same value back
    const auto bytes = resource.body.get ();
    return bytes.isEmpty () ? juce::String ("{}") : bytes.toString ();
}

void PropertiesView::startEditing ()
{
    auto resource = selectedResourceInfo ();
    if (!resource || detail.editNote.isNotEmpty () || !canSend)
        return;
    editing.emplace ();
    editing->block    = selectedBlock;
    editing->resource = selectedResource;
    editing->resId    = selectedResId;
    // only partial Sets while the list is partly read
    editing->partial  = detail.fullSetNote.isNotEmpty ();
    encodingBox.clear (juce::dontSendNotification);
    viewer.setReadOnly (false);
    viewer.setCaretVisible (true);
    viewer.setText (editing->partial ? juce::String ("{}") : editableText (*resource), false);
    viewer.moveCaretToTop (false);
    viewer.grabKeyboardFocus ();
    updateEditControls ();
}

void PropertiesView::stopEditing ()
{
    editing.reset ();
    showDetail (detail);
}

void PropertiesView::setPartial (bool partial)
{
    auto resource = selectedResourceInfo ();
    if (!editing || !resource || editing->partial == partial)
        return;
    editing->partial = partial;
    // a partial Set is an object of JSON Pointer to value: it starts from nothing; Full starts again from the
    // device's value, and what was typed under Partial is dropped
    viewer.setText (partial ? juce::String ("{}") : editableText (*resource), false);
    updateEditControls ();
}

void PropertiesView::send ()
{
    auto resource = selectedResourceInfo ();
    if (!editing || !resource || !canSend)
        return;
    if (resource->requestSet (viewer.getText (), editing->partial,
                              encodingBox.getText ().isEmpty () ? "ASCII" : encodingBox.getText (), DeviceInfo::now ()))
        editing->sent = true;
}

void PropertiesView::toggleSubscription ()
{
    auto resource = selectedResourceInfo ();
    if (!resource || !canSend)
        return;
    resource->requestSubscribe (!resource->isSubscribed (), DeviceInfo::now ());
}

void PropertiesView::readMore ()
{
    auto resource = selectedResourceInfo ();
    if (!resource || !canSend)
        return;
    resource->requestReadMore ();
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
            g.setFont (laf->getLabelFont ());
            g.setColour (palette.defaultText.get ());
            const int titleWidth = juce::jmin (width - kMargin, juce::GlyphArrangement::getStringWidthInt (laf->getLabelFont (), row.text) + 12);
            g.drawText (row.text, kMargin, 0, titleWidth, height, juce::Justification::centredLeft, true);
            if (row.status.isNotEmpty ())
            {
                g.setFont (laf->getValueFont ());
                g.setColour (palette.statusColour (row.level, palette.secondaryText.get ()));
                g.drawText (row.status, kMargin + titleWidth, 0, width - titleWidth - 2 * kMargin, height,
                            juce::Justification::centredLeft, true);
            }
            break;
        }
        case Row::Kind::note:
            g.setFont (laf->getValueFont ());
            g.setColour (palette.statusColour (row.level, palette.secondaryText.get ()));
            g.drawText (row.text, 2 * kMargin, 0, width - 3 * kMargin, height, juce::Justification::centredLeft, true);
            break;
        case Row::Kind::resource:
        {
            if (isSelected (row))
            {
                g.setColour (selectedRow (palette.surfaceMid.get (), palette.highlightedFill.get ()));
                g.fillRect (0, 0, width, height);
            }
            // names leave room for the triangle; a resId's is indented under its resource's
            const bool isResId = row.resId.isNotEmpty ();
            const int nameX    = 2 * kMargin + kDisclosureWidth + (isResId ? kResIdIndent : 0);
            if (row.expandable)
            {
                const auto box = juce::Rectangle<float> (2.0f * kMargin, 0.0f, static_cast<float> (kDisclosureWidth),
                                                         static_cast<float> (height))
                                     .withSizeKeepingCentre (kDisclosureIconSize, kDisclosureIconSize);
                g.drawImage (row.expanded ? disclosureOpen : disclosureClosed, box);
            }
            if (row.subscribed || row.suspended)
            {
                const float markX = static_cast<float> (isResId ? nameX - kMargin : kMargin);
                const juce::Rectangle<float> mark { markX - kMarkerSize / 2.0f, (static_cast<float> (height) - kMarkerSize) / 2.0f,
                                                    kMarkerSize, kMarkerSize };
                g.setColour (palette.highlightedFill.get ());
                if (row.subscribed)
                    g.fillEllipse (mark);
                else
                    g.drawEllipse (mark, 1.0f);
            }
            g.setFont (laf->getValueFont ());
            g.setColour (palette.defaultText.get ());
            const int room      = width - nameX - kMargin;
            const int nameWidth = row.status.isEmpty () ? room
                                                        : juce::jmin (room,
                                                                      juce::GlyphArrangement::getStringWidthInt (laf->getValueFont (), row.text) + 8);
            g.drawText (row.text, nameX, 0, nameWidth, height, juce::Justification::centredLeft, true);
            if (row.status.isNotEmpty ())
            {
                g.setColour (palette.statusColour (row.level, palette.secondaryText.get ()));
                g.drawText (row.status, nameX + nameWidth, 0, room - nameWidth, height,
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
    if (row.kind != Row::Kind::resource || isSelected (row))
        return;
    select (row.block, row.resource, row.resId);
}

void PropertiesView::select (int block, const juce::String& resource, const juce::String& resId)
{
    selectedBlock    = block;
    selectedResource = resource;
    selectedResId    = resId;
    list.repaint ();
    update (lastInfo, canSend);
}

void PropertiesView::listBoxItemClicked (int rowIndex, const juce::MouseEvent& e)
{
    // the triangle opens and closes; the rest of the row selects it
    if (e.x < kDisclosureEnd)
        toggleExpanded (rowIndex);
}

void PropertiesView::listBoxItemDoubleClicked (int rowIndex, const juce::MouseEvent& e)
{
    if (e.x >= kDisclosureEnd)
        toggleExpanded (rowIndex);
}

juce::String PropertiesView::getNameForRow (int rowIndex)
{
    if (rowIndex < 0 || rowIndex >= static_cast<int> (rows.size ()))
        return {};
    const auto& row = rows[static_cast<size_t> (rowIndex)];
    juce::StringArray parts { row.text };
    if (row.expandable)
        parts.add (row.expanded ? "open" : "closed");
    if (row.subscribed)
        parts.add ("subscribed");
    else if (row.suspended)
        parts.add ("subscription suspended");
    parts.add (row.status);
    parts.removeEmptyStrings ();
    return parts.joinIntoString (", ");
}

void PropertiesView::returnKeyPressed (int rowIndex)
{
    toggleExpanded (rowIndex);
}

void PropertiesView::toggleExpanded (int rowIndex)
{
    if (!lastInfo || rowIndex < 0 || rowIndex >= static_cast<int> (rows.size ()))
        return;
    const auto row = rows[static_cast<size_t> (rowIndex)];
    if (!row.expandable)
        return;
    auto block = lastInfo->findFunctionBlock (row.block);
    auto resource = block ? block->findResource (row.resource) : std::nullopt;
    if (!resource)
        return;
    resource->setExpanded (!row.expanded);
    // a resId that is no longer shown cannot stay selected: its resource is
    if (row.expanded && selectedBlock == row.block && selectedResource == row.resource && selectedResId.isNotEmpty ())
        select (row.block, row.resource, {});
    else
        update (lastInfo, canSend);
}

void PropertiesView::addResId ()
{
    auto resource = selectedResourceInfo ();
    const auto typed = resIdEditor.getText ().trim ();
    if (!resource || !resource->needsResId () || typed.isEmpty ())
        return;
    // one that is there already is selected
    auto child = resource->addTypedResId (typed);
    if (!child)
        return;
    resIdEditor.clear ();
    resource->setExpanded (true);
    select (selectedBlock, selectedResource, child->resId.get ());
}
