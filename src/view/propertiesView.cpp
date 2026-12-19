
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
#include <ImageData.h>

namespace
{
constexpr int kMargin { 8 };
constexpr int kSummaryHeight { 24 };
/// The height of each line of the selected resource's spec problems.
constexpr int kSpecProblemHeight { 18 };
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
    specProblemsLabel.setJustificationType (juce::Justification::topLeft);
    specProblemsLabel.setTitle ("Spec problems");
    addChildComponent (specProblemsLabel);

    viewer.setMultiLine (true, false);
    viewer.setReadOnly (true);
    viewer.setCaretVisible (false);
    viewer.setScrollbarsShown (true);
    viewer.setPopupMenuEnabled (true);
    viewer.onTextChange = [this] { command ([this] (DeviceInfo&) { tab.editText (viewer.getText ()); }); };
    viewer.setTitle ("Resource data");
    addAndMakeVisible (viewer);

    editButton.onClick   = [this]
    {
        command ([this] (DeviceInfo& info) { tab.startEdit (info, sendReason, DeviceInfo::now ()); });
        if (shown.editing)
            viewer.grabKeyboardFocus ();
    };
    revertButton.onClick = [this] { command ([this] (DeviceInfo&) { tab.revert (); }); };
    sendButton.onClick   = [this]
    { command ([this] (DeviceInfo& info) { tab.send (info, sendReason, DeviceInfo::now ()); }); };
    subscribeButton.onClick = [this]
    { command ([this] (DeviceInfo& info) { tab.toggleSubscribe (info, sendReason, DeviceInfo::now ()); }); };
    subscribeButton.setClickingTogglesState (false);
    subscribeButton.setTooltip ("Keep this resource up to date: the device sends its changes");
    readMoreButton.onClick = [this] { command ([this] (DeviceInfo& info) { tab.readMore (info, sendReason); }); };
    readMoreButton.setTooltip ("Read the next " + juce::String (kPePageSize) + " entries of the list");
    fullButton.onClick    = [this] { command ([this] (DeviceInfo& info) { tab.setPartial (info, false); }); };
    partialButton.onClick = [this] { command ([this] (DeviceInfo& info) { tab.setPartial (info, true); }); };
    for (auto* button : { &fullButton, &partialButton })
    {
        button->setClickingTogglesState (false);
        button->setRadioGroupId (1);
    }
    fullButton.setConnectedEdges (juce::Button::ConnectedOnRight);
    partialButton.setConnectedEdges (juce::Button::ConnectedOnLeft);
    encodingBox.setTooltip ("The encoding the data is sent in");
    encodingBox.setTitle ("Encoding");
    encodingBox.onChange = [this] { command ([this] (DeviceInfo&) { tab.chooseEncoding (encodingBox.getText ()); }); };
    fullButton.setTitle ("Full Set");
    partialButton.setTitle ("Partial Set");
    editStatusLabel.setJustificationType (juce::Justification::centredLeft);
    resIdEditor.setInputRestrictions (kMaxResIdLength);
    resIdEditor.setTitle ("resId to add");
    resIdEditor.setTooltip ("A resId to ask the device about: a-z, 0-9 and _, up to 36 characters");
    resIdEditor.onReturnKey  = [this] { command ([this] (DeviceInfo& info) { tab.addResId (info); }); };
    resIdEditor.onTextChange = [this] { command ([this] (DeviceInfo&) { tab.typeResId (resIdEditor.getText ()); }); };
    addButton.onClick        = [this] { command ([this] (DeviceInfo& info) { tab.addResId (info); }); };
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
    specProblemsLabel.setFont (laf->getValueFont ());
    specProblemsLabel.setColour (juce::Label::textColourId, palette.warningText.get ());
    colourEditStatus ();
    const auto svgFillColour = juce::Colour (0xFFF3F3F3);
    disclosureOpen   = renderSvgWithColor (ImageData::disclosure_open_F3F3F3_svg, ImageData::disclosure_open_F3F3F3_svgSize,
                                           svgFillColour, palette.secondaryText.get (), kDisclosureImageSize);
    disclosureClosed = renderSvgWithColor (ImageData::disclosure_closed_F3F3F3_svg,
                                           ImageData::disclosure_closed_F3F3F3_svgSize, svgFillColour,
                                           palette.secondaryText.get (), kDisclosureImageSize);
    list.repaint ();
    resIdEditor.setTextToShowWhenEmpty ("Add resId", palette.placeholderText.get ());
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
                                   palette.statusColour (shown.editStatus.level, palette.secondaryText.get ()));
    }
}

void PropertiesView::resized ()
{
    auto bounds = getLocalBounds ();
    list.setBounds (bounds.removeFromLeft (kListWidth));
    bounds.removeFromLeft (kMargin);
    capabilitiesLabel.setBounds (bounds.removeFromTop (kSummaryHeight));
    summaryLabel.setBounds (bounds.removeFromTop (kSummaryHeight));
    if (specProblemsLabel.isVisible ())
        specProblemsLabel.setBounds (bounds.removeFromTop (kSpecProblemHeight * shown.specProblems.size () + 4));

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
    if (shown.lines.empty () && shown.emptyMessage.isNotEmpty ())
    {
        g.setFont (laf->getValueFont ());
        g.setColour (palette.secondaryText.get ());
        g.drawText (shown.emptyMessage, kMargin, kMargin, getWidth () - 2 * kMargin, kRowHeight, juce::Justification::centredLeft);
    }
    g.setColour (palette.divider.get ());
    g.drawVerticalLine (kListWidth + kMargin / 2, 0.0f, static_cast<float> (getHeight ()));
}

void PropertiesView::update (std::optional<DeviceInfo> info, SendReason theSendReason)
{
    sendReason = theSendReason;
    lastInfo.reset ();
    if (info)
        lastInfo.emplace (*info);
    refresh ();
}

template <typename Command> void PropertiesView::command (Command&& run)
{
    if (!lastInfo)
        return;
    run (*lastInfo);
    refresh ();
}

void PropertiesView::refresh ()
{
    const auto now = DeviceInfo::now ();
    auto* info     = lastInfo ? &*lastInfo : nullptr;
    tab.sync (info, now);
    show (tab.snapshot (info, sendReason, now));
}

void PropertiesView::showControl (juce::Component& component, const PropertiesTab::Control& control)
{
    component.setVisible (control.visible);
    component.setEnabled (control.enabled);
    if (auto* button = dynamic_cast<juce::Button*> (&component))
    {
        button->setToggleState (control.toggled, juce::dontSendNotification);
        if (control.text.isNotEmpty ())
            button->setButtonText (control.text);
    }
}

void PropertiesView::show (const PropertiesTab::Snapshot& snapshot)
{
    const bool linesChanged = snapshot.lines != shown.lines || snapshot.emptyMessage != shown.emptyMessage;
    const bool selectionMoved = snapshot.selectedLine != shown.selectedLine;
    const bool wasEditing     = shown.editing;
    const bool textChanged    = snapshot.text != shown.text;
    const bool levelChanged   = snapshot.editStatus.level != shown.editStatus.level;
    shown                     = snapshot;

    if (linesChanged || selectionMoved)
    {
        // with no rows, the list says why
        list.setDescription (shown.emptyMessage);
        rebuilding = true;
        if (linesChanged)
            list.updateContent ();
        // the list box keeps a row number; the selection is a resource, which may be on another row now
        list.deselectAllRows ();
        if (shown.selectedLine >= 0)
            list.selectRow (shown.selectedLine, false, true);
        rebuilding = false;
        list.repaint ();
        repaint ();
    }

    capabilitiesLabel.setText (shown.capabilities, juce::dontSendNotification);
    summaryLabel.setText (shown.summary, juce::dontSendNotification);
    capabilitiesLabel.setAccessible (shown.capabilities.isNotEmpty ());
    // one problem a line, as the parser words it
    specProblemsLabel.setText (shown.specProblems.joinIntoString ("\n"), juce::dontSendNotification);
    specProblemsLabel.setVisible (!shown.specProblems.isEmpty ());
    summaryLabel.setAccessible (shown.summary.isNotEmpty ());

    // while editing, the text is the user's: it is put in only when the edit starts or the tab changes it (a switch
    // between a full and a partial Set), never while it is being typed
    if (shown.editing != wasEditing || (textChanged && viewer.getText () != shown.text))
    {
        viewer.setReadOnly (!shown.editing);
        viewer.setCaretVisible (shown.editing);
        viewer.setText (shown.text, false);
        viewer.moveCaretToTop (false);
    }

    showControl (editButton, shown.edit);
    showControl (fullButton, shown.full);
    showControl (partialButton, shown.partial);
    showControl (sendButton, shown.send);
    showControl (revertButton, shown.revert);
    showControl (subscribeButton, shown.subscribe);
    showControl (readMoreButton, shown.readMore);
    showControl (resIdEditor, shown.resIdField);
    showControl (addButton, shown.add);
    if (resIdEditor.getText () != shown.resIdField.text)
        resIdEditor.setText (shown.resIdField.text, false);

    showControl (encodingBox, shown.encoding);
    juce::StringArray offered;
    for (int i = 0; i < encodingBox.getNumItems (); ++i)
        offered.add (encodingBox.getItemText (i));
    if (offered != shown.encodings)
    {
        encodingBox.clear (juce::dontSendNotification);
        encodingBox.addItemList (shown.encodings, 1);
    }
    if (shown.encodings.contains (shown.encoding.text) && encodingBox.getText () != shown.encoding.text)
        encodingBox.setSelectedItemIndex (shown.encodings.indexOf (shown.encoding.text), juce::dontSendNotification);

    editStatusLabel.setVisible (shown.showsEditStatus);
    if (levelChanged)
        colourEditStatus ();
    editStatusLabel.setText (shown.editStatus.text, juce::dontSendNotification);
    // an empty label would be text with nothing to say to a screen reader
    editStatusLabel.setAccessible (shown.editStatus.text.isNotEmpty ());
    resized ();
}

void PropertiesView::paintListBoxItem (int rowIndex, juce::Graphics& g, int width, int height, bool)
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr || rowIndex < 0 || rowIndex >= static_cast<int> (shown.lines.size ()))
        return;
    const auto& palette = laf->getPalette ();
    const auto& line     = shown.lines[static_cast<size_t> (rowIndex)];

    switch (line.kind)
    {
        case Line::Kind::block:
        {
            g.setFont (laf->getLabelFont ());
            g.setColour (palette.defaultText.get ());
            const int titleWidth = juce::jmin (width - kMargin, juce::GlyphArrangement::getStringWidthInt (laf->getLabelFont (), line.text) + 12);
            g.drawText (line.text, kMargin, 0, titleWidth, height, juce::Justification::centredLeft, true);
            g.setFont (laf->getValueFont ());
            drawStatus (g, line, kMargin + titleWidth, width - titleWidth - 2 * kMargin, height);
            break;
        }
        case Line::Kind::note:
            g.setFont (laf->getValueFont ());
            g.setColour (palette.statusColour (line.level, palette.secondaryText.get ()));
            g.drawText (line.text, 2 * kMargin, 0, width - 3 * kMargin, height, juce::Justification::centredLeft, true);
            break;
        case Line::Kind::resource:
        {
            if (isSelected (rowIndex))
            {
                g.setColour (selectedRow (palette.surfaceMid.get (), palette.highlightedFill.get ()));
                g.fillRect (0, 0, width, height);
            }
            // names leave room for the triangle; a resId's is indented under its resource's
            const bool isResId = line.resId.isNotEmpty ();
            const int nameX    = 2 * kMargin + kDisclosureWidth + (isResId ? kResIdIndent : 0);
            if (line.expandable)
            {
                const auto box = juce::Rectangle<float> (2.0f * kMargin, 0.0f, static_cast<float> (kDisclosureWidth),
                                                         static_cast<float> (height))
                                     .withSizeKeepingCentre (kDisclosureIconSize, kDisclosureIconSize);
                g.drawImage (line.expanded ? disclosureOpen : disclosureClosed, box);
            }
            if (line.subscribed || line.suspended)
            {
                const float markX = static_cast<float> (isResId ? nameX - kMargin : kMargin);
                const juce::Rectangle<float> mark { markX - kMarkerSize / 2.0f, (static_cast<float> (height) - kMarkerSize) / 2.0f,
                                                    kMarkerSize, kMarkerSize };
                g.setColour (palette.highlightedFill.get ());
                if (line.subscribed)
                    g.fillEllipse (mark);
                else
                    g.drawEllipse (mark, 1.0f);
            }
            g.setFont (laf->getValueFont ());
            g.setColour (palette.defaultText.get ());
            const int room      = width - nameX - kMargin;
            const bool hasStatusOrWarning  = line.status.isNotEmpty () || !line.specProblems.isEmpty ();
            const int nameWidth = !hasStatusOrWarning ? room
                                           : juce::jmin (room,
                                                         juce::GlyphArrangement::getStringWidthInt (laf->getValueFont (), line.text) + 8);
            g.drawText (line.text, nameX, 0, nameWidth, height, juce::Justification::centredLeft, true);
            drawStatus (g, line, nameX + nameWidth, room - nameWidth, height, isSelected (rowIndex));
            break;
        }
    }
}

void PropertiesView::drawStatus (juce::Graphics& g, const Line& line, int x, int width, int height, bool selected)
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette = laf->getPalette ();
    const auto& font    = g.getCurrentFont ();
    // the warning goes after the status, never in its place
    if (line.status.isNotEmpty ())
    {
        const int statusWidth = juce::jmin (width, juce::GlyphArrangement::getStringWidthInt (font, line.status) + 8);
        // errorText is below 4.5:1 on the selected row's fill, so the words alone say it there
        g.setColour (selected && line.level == StatusLevel::error
                         ? juce::Colour (palette.defaultText.get ())
                         : palette.statusColour (line.level, palette.secondaryText.get ()));
        g.drawText (line.status, x, 0, statusWidth, height, juce::Justification::centredLeft, true);
        x += statusWidth;
        width -= statusWidth;
    }
    const auto warning = line.specProblemWarning ();
    if (warning.isNotEmpty () && width > 0)
    {
        g.setColour (palette.warningText.get ());
        g.drawText (warning, x, 0, width, height, juce::Justification::centredLeft, true);
    }
}

void PropertiesView::selectedRowsChanged (int lastRowSelected)
{
    if (rebuilding || lastRowSelected < 0 || lastRowSelected >= static_cast<int> (shown.lines.size ()))
        return;
    const auto line = shown.lines[static_cast<size_t> (lastRowSelected)];
    // titles and notes are not things to select; the selection stays where it was
    if (line.kind != Line::Kind::resource || isSelected (lastRowSelected))
        return;
    command ([this, line] (DeviceInfo& info) { tab.select (info, { line.block, line.resource, line.resId }); });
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
    if (rowIndex < 0 || rowIndex >= static_cast<int> (shown.lines.size ()))
        return {};
    return shown.lines[static_cast<size_t> (rowIndex)].accessibleText ();
}

void PropertiesView::returnKeyPressed (int rowIndex)
{
    toggleExpanded (rowIndex);
}

void PropertiesView::toggleExpanded (int rowIndex)
{
    if (rowIndex < 0 || rowIndex >= static_cast<int> (shown.lines.size ()))
        return;
    const auto line = shown.lines[static_cast<size_t> (rowIndex)];
    if (line.expandable)
        command ([this, line] (DeviceInfo& info) { tab.toggleExpanded (info, line.block, line.resource); });
}
