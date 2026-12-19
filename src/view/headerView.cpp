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
/// A header button's icon, the space inside its ends, and between the icon and the label.
constexpr int kIconSize { 18 };
constexpr int kButtonPadding { 3 };
constexpr int kIconGap { 2 };
/// The width and height the SVGs in assets/images are drawn on.
constexpr float kIconGrid { 24.0f };
/// Space between buttons, and at the header's ends.
constexpr int kButtonGap { 4 };
/// Space around the filter status, between the chip and the filter button.
constexpr int kStatusGap { 6 };
/// Header labels follow the text size up to the largest that suits the header's height. Above the default size they
/// stop growing where they would no longer fit, and never give way to icons for that.
constexpr float kMaxLabelHeight { 16.0f };
constexpr float kDefaultLabelHeight { 14.0f };
constexpr float kLabelHeightStep { 0.5f };

/// The tallest label height, from `preferred` down to the default size, at which `fits` holds; if none does, the
/// least of them. `fits` is left having last been asked about the height returned.
float fittedLabelHeight (float preferred, const std::function<bool (float)>& fits)
{
    const float least = juce::jmin (preferred, kDefaultLabelHeight);
    auto height       = preferred;
    while (!fits (height) && height > least)
        height = juce::jmax (least, height - kLabelHeightStep);
    return height;
}

std::unique_ptr<juce::Drawable> headerIcon (const void* data, int dataSize, juce::Colour colour)
{
    auto icon = juce::Drawable::createFromImageData (data, static_cast<size_t> (dataSize));
    // the fill baked into all the SVGs in assets/images
    icon->replaceColour (juce::Colour (0xFFF3F3F3), colour);
    return icon;
}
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

HeaderButton::HeaderButton (const juce::String& label, const juce::String& alternate)
: juce::Button { {} }
, mainLabel { label }
, alternateLabel { alternate }
{
    setButtonText (mainLabel);
}

void HeaderButton::setIcon (std::unique_ptr<juce::Drawable> newIcon)
{
    icon = std::move (newIcon);
    repaint ();
}

void HeaderButton::setLabelFont (const juce::Font& font)
{
    labelFont = font;
    repaint ();
}

void HeaderButton::setLabelShown (bool shouldBeShown)
{
    labelShown = shouldBeShown;
    repaint ();
}

int HeaderButton::labelledWidth () const
{
    const auto width = juce::jmax (juce::GlyphArrangement::getStringWidth (labelFont, mainLabel),
                                   juce::GlyphArrangement::getStringWidth (labelFont, alternateLabel));
    return 2 * kButtonPadding + kIconSize + kIconGap + juce::roundToInt (std::ceil (width));
}

void HeaderButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const auto text = juce::Colour (_10PinLookAndFeel::paletteFor (*this).defaultText.get ());
    // a toggled button stays filled: the filter's while the panel is open, the pause button's while paused
    const bool filled = down || getToggleState ();
    if (filled || highlighted)
    {
        g.setColour (text.withAlpha (filled ? 0.2f : 0.1f));
        g.fillRoundedRectangle (getLocalBounds ().toFloat (), 4.0f);
    }

    const float opacity = isEnabled () ? 1.0f : 0.4f;
    const int width     = labelShown ? getWidth () - 2 * kButtonPadding : kIconSize;
    auto content        = getLocalBounds ().withSizeKeepingCentre (width, kIconSize);
    const auto iconArea = content.removeFromLeft (kIconSize);
    // on the icons' shared grid, not fitted to each one's outline, which would draw them at different sizes
    if (icon != nullptr)
        icon->draw (g, opacity,
                    juce::RectanglePlacement (juce::RectanglePlacement::centred)
                        .getTransformToFit ({ 0.0f, 0.0f, kIconGrid, kIconGrid }, iconArea.toFloat ()));
    if (labelShown)
    {
        content.removeFromLeft (kIconGap);
        g.setColour (text.withMultipliedAlpha (opacity));
        g.setFont (labelFont);
        // up a pixel, as the chip's word is
        g.drawText (getButtonText (), content.expanded (0, 2).translated (0, -1), juce::Justification::centredLeft,
                    false);
    }
}

juce::String HeaderButton::getTooltip ()
{
    // JUCE writes the generated tooltip's shortcuts in words
    auto tip = juce::Button::getTooltip ();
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

    // a button's title says what it does, to a screen reader and also while it shows only its icon
    filterButton.setToggleable (true);
    filterButton.setTitle ("Filter & Display");
    addAndMakeVisible (filterButton);

    clearButton.setTitle ("Clear the capture");
    addAndMakeVisible (clearButton);

    saveButton.setTitle ("Save the capture");
    addAndMakeVisible (saveButton);

    pauseButton.setToggleable (true);
    pauseButton.setTitle ("Pause recording");
    addAndMakeVisible (pauseButton);
    runtimeContext.midiProperties.pause.onPropertyChange ([this] (const juce::Identifier&) { followPause (); });

    addAndMakeVisible (recordingChip);

    filterStatusLabel.setJustificationType (juce::Justification::centredRight);
    addChildComponent (filterStatusLabel);

    auto onFilterStatusChange = [this] (const juce::Identifier&) { layoutFilterSide (); };
    runtimeContext.filterNarrowed.onPropertyChange (onFilterStatusChange);
    runtimeContext.shownRecords.onPropertyChange (onFilterStatusChange);
    runtimeContext.totalRecords.onPropertyChange (onFilterStatusChange);
    lookAndFeelChanged ();
    followPause ();
}

void HeaderView::lookAndFeelChanged ()
{
    iconColor = _10PinLookAndFeel::paletteFor (*this).defaultText.get ();
    auto* lookAndFeel = dynamic_cast<_10PinLookAndFeel*> (&getLookAndFeel ());
    const auto font   = lookAndFeel != nullptr ? lookAndFeel->getLabelFont ()
                                               : juce::Font (juce::FontOptions (kDefaultLabelHeight));
    labelFont = font.withHeight (juce::jmin (font.getHeight (), kMaxLabelHeight));

    filterButton.setIcon (headerIcon (ImageData::filter_list_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
                                      ImageData::filter_list_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize,
                                      iconColor));
    clearButton.setIcon (headerIcon (ImageData::delete_sweep_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
                                     ImageData::delete_sweep_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize,
                                     iconColor));
    saveButton.setIcon (headerIcon (ImageData::save_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
                                    ImageData::save_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize, iconColor));
    applyPauseIcon ();

    filterStatusLabel.setColour (juce::Label::textColourId, iconColor);
    // the chip's and the buttons' widths follow the text size
    resized ();
}

void HeaderView::applyPauseIcon ()
{
    const bool paused = runtimeContext.midiProperties.pause.get ();
    pauseButton.setIcon (
        paused ? headerIcon (ImageData::play_arrow_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
                             ImageData::play_arrow_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize, iconColor)
               : headerIcon (ImageData::pause_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
                             ImageData::pause_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize, iconColor));
}

void HeaderView::followPause ()
{
    const bool paused = runtimeContext.midiProperties.pause.get ();
    pauseButton.setToggleState (paused, juce::dontSendNotification);
    pauseButton.setButtonText (paused ? "Resume" : "Pause");
    applyPauseIcon ();
    recordingChip.setPaused (paused);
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

void HeaderView::layoutFilterSide ()
{
    const bool narrowed = runtimeContext.filterNarrowed.get ();
    const auto counts   = juce::String (runtimeContext.shownRecords.get ()) + " of "
                        + juce::String (runtimeContext.totalRecords.get ());
    const auto full = "showing " + counts + " records";
    const auto font = getLookAndFeel ().getLabelFont (filterStatusLabel);
    const auto widthFor = [this, &font] (const juce::String& text)
    {
        return filterStatusLabel.getBorderSize ().getLeftAndRight ()
               + juce::roundToInt (std::ceil (juce::GlyphArrangement::getStringWidth (font, text)));
    };

    // the furthest left the labelled filter button can start: past the chip, and the counts if they show
    const int leftEnd = recordingChip.getRight () + kStatusGap + (narrowed ? widthFor (counts) + kStatusGap : 0);
    bool fits = false;
    // no larger than the capture buttons' labels
    fittedLabelHeight (captureLabelHeight,
                       [this, leftEnd, &fits] (float height)
                       {
                           filterButton.setLabelFont (labelFont.withHeight (height));
                           return fits = getWidth () - kButtonGap - filterButton.labelledWidth () >= leftEnd;
                       });
    filterButton.setLabelShown (fits);
    const int filterW = filterButton.idealWidth ();
    filterButton.setBounds (getWidth () - filterW - kButtonGap, clearButton.getY (), filterW, HeaderButton::kSize);

    constexpr int labelW = 220;
    const int labelRight = filterButton.getX () - kStatusGap;
    const int labelX     = juce::jmax (labelRight - labelW, recordingChip.getRight () + kStatusGap);
    filterStatusLabel.setBounds (labelX, 0, juce::jmax (0, labelRight - labelX), getHeight ());
    if (narrowed)
        // in a narrow window, the counts alone rather than a cut-off sentence
        filterStatusLabel.setText (widthFor (full) <= filterStatusLabel.getWidth () ? full : counts,
                                   juce::dontSendNotification);
    filterStatusLabel.setVisible (narrowed);
    // the highlight behind the filter button follows it
    repaint ();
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
    // centred above the paused edge, so that the edge does not crowd the controls
    const int contentH = getHeight () - kPausedEdge;
    const int yOffset  = (contentH - HeaderButton::kSize) / 2;
    const int sidebarW = runtimeContext.sidebarWidth.get ();

    // the capture buttons lie across the sidebar, with a gap at each end and between them, and are labelled together
    // or not at all
    bool fits = false;
    captureLabelHeight
        = fittedLabelHeight (labelFont.getHeight (),
                             [this, sidebarW, &fits] (float height)
                             {
                                 int needed = 4 * kButtonGap;
                                 for (auto* button : { &clearButton, &saveButton, &pauseButton })
                                 {
                                     button->setLabelFont (labelFont.withHeight (height));
                                     needed += button->labelledWidth ();
                                 }
                                 return fits = needed <= sidebarW;
                             });
    // icons alone leave the filter button free to take the preferred size
    if (!fits)
        captureLabelHeight = labelFont.getHeight ();
    for (auto* button : { &clearButton, &saveButton, &pauseButton })
        button->setLabelShown (fits);

    clearButton.setBounds (kButtonGap, yOffset, clearButton.idealWidth (), HeaderButton::kSize);
    saveButton.setBounds (clearButton.getRight () + kButtonGap, yOffset, saveButton.idealWidth (),
                          HeaderButton::kSize);
    pauseButton.setBounds (sidebarW - pauseButton.idealWidth () - kButtonGap, yOffset, pauseButton.idealWidth (),
                           HeaderButton::kSize);
    // just past the sidebar's edge and its resize handle, beside the pause button
    recordingChip.setBounds (sidebarW + 8, (contentH - kChipHeight) / 2, recordingChip.idealWidth (),
                             kChipHeight);
    // the filter status gives way to the chip in a narrow window
    layoutFilterSide ();
}

#if RUN_UNIT_TESTS
#include "test/test_HeaderView.inl"
#endif
