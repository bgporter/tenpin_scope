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

#include "headerView.h"

#include "lookAndFeel.h"
#include "model/commands.h"
#include <ImageData.h>

namespace
{
constexpr int kChipHeight { 20 };
constexpr int kChipDot { 8 };
/// Space inside the chip's ends, and between the dot and the word.
constexpr int kChipPadding { 8 };
constexpr int kChipGap { 6 };
/// How thick the header's amber edge is while paused.
constexpr int kPausedEdge { 2 };
} // namespace

RecordingChip::RecordingChip ()
{
    setJustificationType (juce::Justification::centredLeft);
    // the dot's room is the border, so the word is drawn after it
    setBorderSize ({ 0, kChipPadding + kChipDot + kChipGap, 0, kChipPadding });
    setMinimumHorizontalScale (1.0f);
    setInterceptsMouseClicks (false, false);
    setPaused (false);
}

void RecordingChip::setPaused (bool shouldBePaused)
{
    paused = shouldBePaused;
    setText (paused ? "Paused" : "Recording", juce::dontSendNotification);
    lookAndFeelChanged ();
}

juce::Font RecordingChip::chipFont ()
{
    auto* lookAndFeel = dynamic_cast<_10PinLookAndFeel*> (&getLookAndFeel ());
    const auto font   = lookAndFeel != nullptr ? lookAndFeel->getLabelFont () : getFont ();
    return font.withHeight (juce::jmin (font.getHeight (), static_cast<float> (kChipHeight - 4)));
}

int RecordingChip::idealWidth ()
{
    const auto font  = chipFont ();
    const auto width = juce::jmax (juce::GlyphArrangement::getStringWidth (font, "Recording"),
                                   juce::GlyphArrangement::getStringWidth (font, "Paused"));
    return getBorderSize ().getLeftAndRight () + juce::roundToInt (std::ceil (width)) + 2;
}

void RecordingChip::lookAndFeelChanged ()
{
    const auto& palette = _10PinLookAndFeel::paletteFor (*this);
    setFont (chipFont ());
    setColour (juce::Label::textColourId, paused ? palette.pausedText.get () : palette.defaultText.get ());
    setColour (juce::Label::backgroundColourId,
               paused ? palette.pausedBackground.get () : juce::Colours::transparentBlack);
    repaint ();
}

void RecordingChip::paint (juce::Graphics& g)
{
    const auto& palette = _10PinLookAndFeel::paletteFor (*this);
    const auto bounds   = getLocalBounds ().toFloat ().reduced (0.5f);
    const auto corner   = bounds.getHeight () / 2.0f;
    auto dot            = juce::Rectangle<float> (static_cast<float> (kChipPadding), 0.0f, kChipDot, kChipDot)
                   .withCentre ({ kChipPadding + kChipDot / 2.0f, bounds.getCentreY () });

    // a shape each, as well as a colour: an outlined pill with a dot, or a filled one with two bars
    if (paused)
    {
        g.setColour (findColour (juce::Label::backgroundColourId));
        g.fillRoundedRectangle (bounds, corner);
        g.setColour (findColour (juce::Label::textColourId));
        g.fillRect (dot.removeFromLeft (3.0f));
        dot.removeFromLeft (2.0f);
        g.fillRect (dot);
    }
    else
    {
        // not divider: Default's dark set draws that in the window's own colour
        g.setColour (juce::Colour (palette.defaultText.get ()).withAlpha (0.35f));
        g.drawRoundedRectangle (bounds, corner, 1.0f);
        g.setColour (palette.recordingDot.get ());
        g.fillEllipse (dot);
    }

    g.setColour (findColour (juce::Label::textColourId));
    g.setFont (getFont ());
    // up a pixel: centred by the font's height, the word looks low beside the dot
    g.drawText (getText (), getBorderSize ().subtractedFrom (getLocalBounds ()).translated (0, -1),
                getJustificationType (), false);
}


juce::String HeaderButton::getTooltip ()
{
    // JUCE writes the generated tooltip's shortcuts in words
    auto tip = juce::ImageButton::getTooltip ();
    for (const auto& key : cmdManager->getKeyMappings ()->getKeyPressesAssignedToCommand (getCommandID ()))
        tip = tip.replace (key.getTextDescription (), key.getTextDescriptionWithIcons ());
    return tip;
}

HeaderView::HeaderView (AppContext& context)
: appContext { context }
, persistentContext { appContext }
, runtimeContext { appContext }
{
    setTitle ("Toolbar");

    // the buttons are icons: their titles say what they do
    filterButton.setToggleable (true);
    filterButton.setButtonText ("filter");
    filterButton.setTitle ("Display and filter settings");
    addAndMakeVisible (filterButton);

    clearButton.setButtonText ("clear");
    clearButton.setTitle ("Clear the capture");
    addAndMakeVisible (clearButton);

    saveButton.setButtonText ("save");
    saveButton.setTitle ("Save the capture");
    addAndMakeVisible (saveButton);

    pauseButton.setToggleable (true);
    pauseButton.setButtonText ("pause");
    pauseButton.setTitle ("Pause recording");
    addAndMakeVisible (pauseButton);
    runtimeContext.midiProperties.pause.onPropertyChange ([this] (const juce::Identifier&) { followPause (); });

    addAndMakeVisible (recordingChip);

    filterStatusLabel.setJustificationType (juce::Justification::centredRight);
    addChildComponent (filterStatusLabel);

    auto onFilterStatusChange = [this] (const juce::Identifier&) { updateFilterStatus (); };
    runtimeContext.filterNarrowed.onPropertyChange (onFilterStatusChange);
    runtimeContext.shownRecords.onPropertyChange (onFilterStatusChange);
    runtimeContext.totalRecords.onPropertyChange (onFilterStatusChange);
    updateFilterStatus ();
    lookAndFeelChanged ();
    followPause ();
}

void HeaderView::lookAndFeelChanged ()
{
    iconColor = _10PinLookAndFeel::paletteFor (*this).defaultText.get ();
    // 0xF3F3F3 is the fill color baked into all SVGs in assets/images
    const auto svgFillColor = juce::Colour (0xFFF3F3F3);

    const auto iconImage = renderSvgWithColor (
        ImageData::filter_list_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
        ImageData::filter_list_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize,
        svgFillColor, iconColor, kHeight);
    filterButton.setImages (
        false, true, true,
        iconImage, 0.7f, juce::Colours::transparentBlack,
        iconImage, 1.0f, juce::Colours::transparentBlack,
        iconImage, 1.0f, iconColor.withAlpha (0.2f));

    const auto clearIconImage = renderSvgWithColor (
        ImageData::delete_sweep_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
        ImageData::delete_sweep_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize,
        svgFillColor, iconColor, kHeight);
    clearButton.setImages (
        false, true, true,
        clearIconImage, 0.7f, juce::Colours::transparentBlack,
        clearIconImage, 1.0f, juce::Colours::transparentBlack,
        clearIconImage, 1.0f, iconColor.withAlpha (0.2f));

    const auto saveIconImage = renderSvgWithColor (
        ImageData::save_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
        ImageData::save_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize,
        svgFillColor, iconColor, kHeight);
    saveButton.setImages (
        false, true, true,
        saveIconImage, 0.7f, juce::Colours::transparentBlack,
        saveIconImage, 1.0f, juce::Colours::transparentBlack,
        saveIconImage, 1.0f, iconColor.withAlpha (0.2f));

    pauseImg = renderSvgWithColor (
        ImageData::pause_circle_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
        ImageData::pause_circle_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize,
        svgFillColor, iconColor, kHeight);
    playImg = renderSvgWithColor (
        ImageData::play_circle_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
        ImageData::play_circle_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize,
        svgFillColor, iconColor, kHeight);
    applyPauseButtonImage ();

    filterStatusLabel.setColour (juce::Label::textColourId, iconColor);
    // the chip's width follows the text size
    resized ();
}

void HeaderView::applyPauseButtonImage ()
{
    const auto& img = runtimeContext.midiProperties.pause.get () ? playImg : pauseImg;
    pauseButton.setImages (
        false, true, true,
        img, 0.7f, juce::Colours::transparentBlack,
        img, 1.0f, juce::Colours::transparentBlack,
        img, 1.0f, iconColor.withAlpha (0.2f));
}

void HeaderView::followPause ()
{
    pauseButton.setToggleState (runtimeContext.midiProperties.pause.get (), juce::dontSendNotification);
    applyPauseButtonImage ();
    recordingChip.setPaused (runtimeContext.midiProperties.pause.get ());
    repaint ();
}

void HeaderView::bindCommands ()
{
    const auto bind = [this] (juce::Button& button, juce::CommandID id)
    {
        button.setCommandToTrigger (&cmdManager.get (), id, true);
    };
    bind (clearButton, AppCommands::clearCapture);
    bind (saveButton, AppCommands::saveCapture);
    bind (pauseButton, AppCommands::pauseRecording);
    bind (filterButton, AppCommands::filterAndDisplay);
}

void HeaderView::saveCapture ()
{
    if (onSave)
        onSave ();
}

void HeaderView::togglePause ()
{
    runtimeContext.midiProperties.pause = !runtimeContext.midiProperties.pause.get ();
}

void HeaderView::clearCapture ()
{
    if (onClear)
        onClear ();
}

void HeaderView::toggleSettings ()
{
    settingsShown = !settingsShown;
    filterButton.setToggleState (settingsShown, juce::dontSendNotification);
    if (onSettingsToggled)
        onSettingsToggled (settingsShown);
}

void HeaderView::updateFilterStatus ()
{
    const bool narrowed = runtimeContext.filterNarrowed.get ();
    if (narrowed)
    {
        const auto shown = runtimeContext.shownRecords.get ();
        const auto total = runtimeContext.totalRecords.get ();
        const auto counts = juce::String (shown) + " of " + juce::String (total);
        const auto full   = "showing " + counts + " records";
        // in a narrow window, the counts alone rather than a cut-off sentence
        const auto font = getLookAndFeel ().getLabelFont (filterStatusLabel);
        const bool fits = juce::GlyphArrangement::getStringWidth (font, full)
                          <= filterStatusLabel.getBorderSize ().subtractedFrom (filterStatusLabel.getLocalBounds ())
                                 .getWidth ();
        filterStatusLabel.setText (fits ? full : counts, juce::dontSendNotification);
    }
    if (filterStatusLabel.isVisible () != narrowed)
    {
        filterStatusLabel.setVisible (narrowed);
        repaint ();
    }
}

void HeaderView::dismissSettings ()
{
    if (settingsShown)
        toggleSettings ();
}

void HeaderView::paint (juce::Graphics& g)
{
    const auto& palette = _10PinLookAndFeel::paletteFor (*this);
    g.fillAll (palette.windowBackground.get ());

    // a narrowed filter is easy to forget, so its button stands out while one is active.
    if (runtimeContext.filterNarrowed.get ())
    {
        g.setColour (palette.highlightedFill.get ());
        g.fillRoundedRectangle (filterButton.getBounds ().expanded (2).toFloat (), 4.0f);
    }

    g.setColour (palette.defaultText.get ());
    g.drawHorizontalLine (getHeight () - 1, 0.0f, static_cast<float> (getWidth ()));

    // paused traffic is lost, so the whole header's edge says so too; the line under it sets the amber off on a
    // light window
    if (runtimeContext.midiProperties.pause.get ())
    {
        g.setColour (palette.pausedBackground.get ());
        g.fillRect (0, getHeight () - 1 - kPausedEdge, getWidth (), kPausedEdge);
    }
}

void HeaderView::sidebarWidthChanged ()
{
    resized ();
}

void HeaderView::resized ()
{
    const int buttonSize = kHeight - 8;
    // centred above the paused edge, so that the edge does not crowd the controls
    const int contentH = getHeight () - kPausedEdge;
    const int yOffset  = (contentH - buttonSize) / 2;
    const int sidebarW   = runtimeContext.sidebarWidth.get ();

    clearButton.setBounds  (4, yOffset, buttonSize, buttonSize);
    saveButton.setBounds (clearButton.getRight () + 4, yOffset, buttonSize, buttonSize);
    filterButton.setBounds (getWidth () - buttonSize - 4, yOffset, buttonSize, buttonSize);

    pauseButton.setBounds (sidebarW - buttonSize - 4, yOffset, buttonSize, buttonSize);
    // just past the sidebar's edge and its resize handle, beside the pause button
    recordingChip.setBounds (sidebarW + 8, (contentH - kChipHeight) / 2, recordingChip.idealWidth (),
                             kChipHeight);

    // the filter status gives way to the chip in a narrow window
    constexpr int labelW = 220;
    const int labelRight = filterButton.getX () - 6;
    const int labelX     = juce::jmax (labelRight - labelW, recordingChip.getRight () + 6);
    filterStatusLabel.setBounds (labelX, 0, juce::jmax (0, labelRight - labelX), getHeight ());
    updateFilterStatus ();
}

#if RUN_UNIT_TESTS
#include "test/test_HeaderView.inl"
#endif
