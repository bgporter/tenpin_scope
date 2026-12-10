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
    viewer.setIndents (6, 4);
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
    viewer.applyFontToAllText (laf->getValueFont ());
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
    viewer.setBounds (bounds);
}

void RecordPanel::visibilityChanged ()
{
    if (isVisible ())
        update ();
    else
        cancelPendingUpdate ();
}

void RecordPanel::renderSoon ()
{
    needsRender = true;
    triggerAsyncUpdate ();
}

void RecordPanel::update ()
{
    if (!isVisible () || !runtimeContext.detailShowsRecord.get ())
        return;

    const auto sequence = static_cast<uint64_t> (runtimeContext.detailRecord.get ());
    if (capture->log.contains (sequence))
    {
        if (sequence == shown && !needsRender)
            return;
        const auto settings = RenderSettings::from (persistentContext);
        setText (renderer.render (sequence, settings).name, renderer.fullText (sequence, settings));
        shown = sequence;
        gone  = false;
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
