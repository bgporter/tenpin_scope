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

#include "recordPanel.h"

#include "devicePanel.h"
#include "lookAndFeel.h"
#include "midi/capture/capture.h"
#include "model/filterToggles.h"

namespace
{
constexpr int leftIndent = 6;
constexpr int topIndent  = 4;
/// The room juce::TextEditor keeps for the caret at the right of its text.
constexpr int caretRoom = 2;

/// True for a character that is in the text however it is laid out: spaces and line breaks come and go.
bool isNotSpace (juce::juce_wchar c)
{
    return !juce::CharacterFunctions::isWhitespace (c);
}
} // namespace

RecordPanel::RecordPanel (AppContext& theAppContext)
: appContext { theAppContext }
, runtimeContext { appContext }
, persistentContext { appContext }
, capture { appContext.capture }
, renderer { *capture }
, closeButton { appContext }
{
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);
    addAndMakeVisible (closeButton);

    viewer.setMultiLine (true, true);
    viewer.setReadOnly (true);
    viewer.setCaretVisible (false);
    viewer.setScrollbarsShown (true);
    viewer.setPopupMenuEnabled (true);
    viewer.setIndents (leftIndent, topIndent);
    viewer.setTitle ("Record detail");
    addAndMakeVisible (viewer);

    runtimeContext.detailRecord.onPropertyChange ([this] (const juce::Identifier&) { renderSoon (); });
    runtimeContext.detailShowsRecord.onPropertyChange ([this] (const juce::Identifier&) { renderSoon (); });
    // a filter setting changes which rows show, not how a record is written
    persistentContext.eventViewContext.onPropertyChange (
        [this] (const juce::Identifier& id)
        {
            if (!isFilterSetting (id))
                renderSoon ();
        });
    // the record may have left the capture log
    runtimeContext.clearEvents.onPropertyChange ([this] (const juce::Identifier&) { triggerAsyncUpdate (); });
    runtimeContext.totalRecords.onPropertyChange ([this] (const juce::Identifier&) { triggerAsyncUpdate (); });

    lookAndFeelChanged ();
}

void RecordPanel::lookAndFeelChanged ()
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const auto& palette = laf->getPalette ();
    titleLabel.setFont (laf->getLabelFont ());
    titleLabel.setColour (juce::Label::textColourId, palette.defaultText.get ());
    viewer.setColour (juce::TextEditor::backgroundColourId, palette.deepBackground.get ());
    viewer.setColour (juce::TextEditor::textColourId, palette.defaultText.get ());
    viewer.setColour (juce::TextEditor::highlightColourId, palette.highlightedFill.get ());
    viewer.setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
    viewer.setColour (juce::TextEditor::focusedOutlineColourId, juce::Colours::transparentBlack);
    // the font and text size the event list's values are drawn in; this restyles the text already there, which
    // keeps the font and colour it was written in (setText with the same text does nothing)
    holdPlace ();
    viewer.applyFontToAllText (laf->getValueFont ());
    widthMayHaveChanged ();
}

void RecordPanel::paint (juce::Graphics& g)
{
    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        const auto& palette = laf->getPalette ();
        g.fillAll (palette.surfaceMid.get ());
        g.setColour (palette.divider.get ());
        g.drawHorizontalLine (DevicePanel::kHeaderHeight - 1, 0.0f, static_cast<float> (getWidth ()));
    }
}

void RecordPanel::resized ()
{
    auto bounds = getLocalBounds ();
    auto header = bounds.removeFromTop (DevicePanel::kHeaderHeight).reduced (6, 2);
    closeButton.setBounds (header.removeFromRight (PanelCloseButton::kSize).withSizeKeepingCentre (
        PanelCloseButton::kSize, PanelCloseButton::kSize));
    header.removeFromRight (6);
    titleLabel.setBounds (header);
    if (bounds.getWidth () != viewer.getWidth ())
        holdPlace ();
    viewer.setBounds (bounds);
    widthMayHaveChanged ();
}

void RecordPanel::visibilityChanged ()
{
    if (isVisible ())
    {
        update ();
        widthMayHaveChanged (); // it may have been hidden while a new width was settling
    }
    else
    {
        cancelPendingUpdate ();
        stopTimer ();
    }
}

void RecordPanel::renderSoon ()
{
    needsRender = true;
    triggerAsyncUpdate ();
}

void RecordPanel::timerCallback ()
{
    stopTimer ();
    update ();
}

void RecordPanel::widthMayHaveChanged ()
{
    const int width = charsAcross ();
    if (width == writtenChars)
    {
        // the text stands, but the editor may have moved it while wrapping it again
        if (heldPlace)
            scrollToCharacter (*heldPlace);
        stopTimer ();
        heldPlace.reset ();
    }
    else if (writtenChars == 0)
        triggerAsyncUpdate (); // nothing has been laid out yet, so there is nothing to wait for
    else
        startTimer (rebuildDelayMs); // restarts a running timer
}

void RecordPanel::holdPlace ()
{
    if (!heldPlace && writtenChars > 0 && !gone)
        heldPlace = charactersAboveView ();
}

int RecordPanel::charsAcross () const
{
    if (viewer.getWidth () <= 0)
        return 0;
    constexpr int sample = 100;
    const float charWidth =
        juce::GlyphArrangement::getStringWidth (viewer.getFont (), juce::String::repeatedString ("0", sample)) / sample;
    const int room = viewer.getWidth () - viewer.getBorder ().getLeftAndRight () - leftIndent - caretRoom
                     - viewer.getLookAndFeel ().getDefaultScrollbarWidth ();
    // less one: when it wraps, the editor counts a line's break as a character
    return juce::jmax (1, static_cast<int> (static_cast<float> (room) / charWidth) - 1);
}

int RecordPanel::charactersAboveView () const
{
    const auto border = viewer.getBorder ();
    const auto top    = viewer.getTextIndexAt (border.getLeft () + leftIndent + 1, border.getTop () + 1);
    const auto text   = viewer.getText ();
    int count         = 0;
    auto c            = text.getCharPointer ();
    for (int i = 0; i < top && !c.isEmpty (); ++i)
        count += isNotSpace (c.getAndAdvance ()) ? 1 : 0;
    return count;
}

void RecordPanel::scrollToCharacter (int charactersAbove)
{
    // the first character after those; the editor may have wrapped its line, so it, not the line's start, is found
    const auto text = viewer.getText ();
    auto c          = text.getCharPointer ();
    int index       = 0;
    for (; !c.isEmpty (); ++index)
        if (isNotSpace (c.getAndAdvance ()) && charactersAbove-- == 0)
            break;
    for (auto* child : viewer.getChildren ())
    {
        if (auto* viewport = dynamic_cast<juce::Viewport*> (child))
        {
            // its line goes to the top; the first line's place is the very top, with the indent above it
            // asked just past the character: at the start of a wrapped line the caret belongs to the line above
            const int y = viewport->getViewPositionY () + viewer.getCaretRectangleForCharIndex (index + 1).getY ()
                          - viewer.getBorder ().getTop ();
            viewport->setViewPosition (0, y <= topIndent ? 0 : y);
        }
    }
}

void RecordPanel::update ()
{
    if (!isVisible () || !runtimeContext.detailShowsRecord.get ())
        return;

    const auto sequence = static_cast<uint64_t> (runtimeContext.detailRecord.get ());
    if (capture->log.contains (sequence))
    {
        const int width = charsAcross ();
        if (width == 0)
            return; // resized () asks again once there is a width to write for
        const bool same = sequence == shown && !gone;
        // a width that is still changing waits for the timer
        if (same && !needsRender && (width == writtenChars || isTimerRunning ()))
            return;
        const int above     = !same ? 0 : heldPlace ? *heldPlace : charactersAboveView ();
        const auto settings = RenderSettings::from (persistentContext);
        setText (renderer.render (sequence, settings).name, renderer.fullText (sequence, settings, width));
        // the editor keeps its scroll position across a new text, which may be another record's
        viewer.moveCaretToTop (false);
        scrollToCharacter (above);
        shown        = sequence;
        gone         = false;
        writtenChars = width;
        heldPlace.reset ();
    }
    else if (sequence != shown)
    {
        // never shown while it was in the log
        setText ({}, goneNote);
        shown = sequence;
        gone  = true;
    }
    else if (!gone)
    {
        // keep what it said, and say it is gone
        setText (titleLabel.getText (), viewer.getText () + "\n\n" + goneNote);
        gone = true;
    }
    needsRender = false;
}

void RecordPanel::setText (const juce::String& title, const juce::String& text)
{
    titleLabel.setText (title, juce::dontSendNotification);
    titleLabel.setAccessible (title.isNotEmpty ());
    if (viewer.getText () != text)
        viewer.setText (text, false);
}
