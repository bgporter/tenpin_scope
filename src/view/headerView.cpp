// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "headerView.h"

#include <limits>

#include "lookAndFeel.h"
#include "model/commands.h"
#include "model/filterToggles.h"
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
/// Space around the record count and its link, and between them.
constexpr int kStatusGap { 6 };
constexpr int kLinkGap { 12 };
/// The dot on a button's icon.
constexpr float kBadgeSize { 7.0f };
/// The buttons' labels are fitted beside counts at least this long, so that they do not move as a capture grows.
constexpr int kReservedCount { 888888 };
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
    setState (State::recording);
}

namespace
{
const char* chipText (RecordingChip::State state)
{
    switch (state)
    {
        case RecordingChip::State::paused: return "Paused";
        case RecordingChip::State::savedCapture: return "Saved capture";
        case RecordingChip::State::recording: break;
    }
    return "Recording";
}
} // namespace

void RecordingChip::setState (State newState)
{
    state = newState;
    setText (chipText (state), juce::dontSendNotification);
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
    const auto widthOf = [font = chipFont ()] (State shown)
    { return juce::GlyphArrangement::getStringWidth (font, chipText (shown)); };
    const auto width = state == State::savedCapture ? widthOf (state)
                                                    : juce::jmax (widthOf (State::recording), widthOf (State::paused));
    return getBorderSize ().getLeftAndRight () + juce::roundToInt (std::ceil (width)) + 2;
}

void RecordingChip::lookAndFeelChanged ()
{
    const auto& palette = _10PinLookAndFeel::paletteFor (*this);
    const bool paused   = state == State::paused;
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

    // a shape each, as well as a colour: an outlined pill with a dot, or with a page, or a filled one with two bars
    if (state == State::paused)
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
        g.setColour (juce::Colour (palette.defaultText.get ()).withAlpha (0.35f));
        g.drawRoundedRectangle (bounds, corner, 1.0f);
        if (state == State::savedCapture)
        {
            g.setColour (palette.defaultText.get ());
            g.drawRect (dot.withSizeKeepingCentre (kChipDot - 1.0f, kChipDot + 1.0f), 1.0f);
        }
        else
        {
            g.setColour (palette.recordingDot.get ());
            g.fillEllipse (dot);
        }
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

void HeaderButton::setDotted (bool shouldBeDotted)
{
    dotted = shouldBeDotted;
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
    if (dotted)
    {
        const auto& palette = _10PinLookAndFeel::paletteFor (*this);
        const auto dot      = juce::Rectangle<float> (kBadgeSize, kBadgeSize)
                             .withCentre (iconArea.toFloat ().getTopRight ().translated (-2.0f, 3.0f));
        // ringed in the window's colour, so it stands clear of the icon's lines
        g.setColour (palette.windowBackground.get ());
        g.fillEllipse (dot.expanded (1.0f));
        g.setColour (palette.linkText.get ());
        g.fillEllipse (dot);
    }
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

    closeButton.setTitle ("Close the saved capture");
    addChildComponent (closeButton);

    clearButton.setTitle ("Clear the capture");
    addAndMakeVisible (clearButton);

    saveButton.setTitle ("Save the capture");
    addAndMakeVisible (saveButton);

    pauseButton.setToggleable (true);
    pauseButton.setTitle ("Pause recording");
    addAndMakeVisible (pauseButton);
    runtimeContext.midiProperties.pause.onPropertyChange ([this] (const juce::Identifier&) { followPause (); });
    runtimeContext.midiProperties.savedCapture.onPropertyChange ([this] (const juce::Identifier&) { followPause (); });

    detailButton.setToggleable (true);
    detailButton.setTitle ("Detail panel");
    addAndMakeVisible (detailButton);
    persistentContext.detailPanelVisible.onPropertyChange ([this] (const juce::Identifier&)
                                                           { followDetailPanel (); });

    addAndMakeVisible (recordingChip);

    recordStatusLabel.setJustificationType (juce::Justification::centredLeft);
    recordStatusLabel.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (recordStatusLabel);

    clearFiltersLink.setButtonText ("Clear filters");
    clearFiltersLink.setTitle ("Clear filters");
    clearFiltersLink.setTooltip ("Turn every filter back on, and unmute every endpoint");
    clearFiltersLink.onClick = [this]
    {
        showEverything (persistentContext.eventViewContext);
        runtimeContext.showAllEndpoints = runtimeContext.showAllEndpoints.get () + 1;
    };
    addChildComponent (clearFiltersLink);

    const auto onCountChange = [this] (const juce::Identifier&) { followCounts (); };
    runtimeContext.shownRecords.onPropertyChange (onCountChange);
    runtimeContext.totalRecords.onPropertyChange (onCountChange);
    runtimeContext.recordsDropped.onPropertyChange ([this] (const juce::Identifier&) { resized (); });
    runtimeContext.filterNarrowed.onPropertyChange ([this] (const juce::Identifier&) { followFilter (); });
    lookAndFeelChanged ();
    followPause ();
    followFilter ();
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
    closeButton.setIcon (headerIcon (ImageData::close_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
                                     ImageData::close_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize, iconColor));
    clearButton.setIcon (headerIcon (ImageData::delete_sweep_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
                                     ImageData::delete_sweep_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize,
                                     iconColor));
    saveButton.setIcon (headerIcon (ImageData::save_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
                                    ImageData::save_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize, iconColor));
    applyPauseIcon ();
    followDetailPanel ();

    recordStatusLabel.setColour (juce::Label::textColourId, iconColor);
    clearFiltersLink.setColour (juce::HyperlinkButton::textColourId,
                                _10PinLookAndFeel::paletteFor (*this).linkText.get ());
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
    const bool viewing = runtimeContext.midiProperties.isViewing ();
    recordingChip.setState (viewing  ? RecordingChip::State::savedCapture
                            : paused ? RecordingChip::State::paused
                                     : RecordingChip::State::recording);
    // it would hand the focus to Pause, where a second press would lose traffic
    if (!viewing && closeButton.hasKeyboardFocus (true))
        filterButton.grabKeyboardFocus ();
    closeButton.setVisible (viewing);
    // the chip and the button beside it change what there is room for
    resized ();
    repaint ();
}

void HeaderView::bindCommands ()
{
    const auto bind = [this] (juce::Button& button, juce::CommandID id)
    {
        button.setCommandToTrigger (&cmdManager.get (), id, true);
    };
    bind (closeButton, AppCommands::closeSavedCapture);
    bind (clearButton, AppCommands::clearCapture);
    bind (saveButton, AppCommands::saveCapture);
    bind (pauseButton, AppCommands::pauseRecording);
    bind (detailButton, AppCommands::toggleDetailPanel);
    bind (filterButton, AppCommands::filterAndDisplay);
}

void HeaderView::closeSavedCapture ()
{
    if (onClose)
        onClose ();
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

void HeaderView::followDetailPanel ()
{
    const bool shown = persistentContext.detailPanelVisible.get ();
    detailButton.setToggleState (shown, juce::dontSendNotification);
    detailButton.setIcon (
        shown ? headerIcon (ImageData::dock_to_bottom_24dp_F3F3F3_FILL1_wght400_GRAD0_opsz24_svg,
                            ImageData::dock_to_bottom_24dp_F3F3F3_FILL1_wght400_GRAD0_opsz24_svgSize, iconColor)
              : headerIcon (ImageData::dock_to_bottom_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
                            ImageData::dock_to_bottom_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize, iconColor));
}

void HeaderView::followFilter ()
{
    const bool narrowed = runtimeContext.filterNarrowed.get ();
    filterButton.setDotted (narrowed);
    // the dot, for a screen reader
    filterButton.setDescription (narrowed ? "A filter is on" : "");
    // a focused link would hand the focus to the first button, Pause, where a second press would lose traffic
    if (!narrowed && clearFiltersLink.hasKeyboardFocus (true))
        filterButton.grabKeyboardFocus ();
    clearFiltersLink.setVisible (narrowed);
    resized ();
}

juce::String HeaderView::recordStatus (bool brief) const
{
    return recordStatus (runtimeContext.shownRecords.get (), runtimeContext.totalRecords.get (), brief);
}

juce::String HeaderView::recordStatus (int shown, int total, bool brief) const
{
    const auto grouped = [] (int number)
    {
        auto digits = juce::String (number);
        for (int at = digits.length () - 3; at > 0; at -= 3)
            digits = digits.substring (0, at) + "," + digits.substring (at);
        return digits;
    };
    const auto noun = juce::String (total == 1 ? " record" : " records");
    const auto last = juce::String (runtimeContext.recordsDropped.get () ? "last " : "");
    if (!runtimeContext.filterNarrowed.get ())
        return last + grouped (total) + noun;
    if (brief)
        return grouped (shown) + " of " + grouped (total);
    return "showing " + grouped (shown) + " of " + last + grouped (total) + noun;
}

int HeaderView::linkWidth ()
{
    const auto font = getLookAndFeel ().getLabelFont (recordStatusLabel);
    return juce::roundToInt (
               std::ceil (juce::GlyphArrangement::getStringWidth (font, clearFiltersLink.getButtonText ())))
           + 2;
}

int HeaderView::statusWidth (const juce::String& text)
{
    const auto font  = getLookAndFeel ().getLabelFont (recordStatusLabel);
    const auto width = [&font] (const juce::String& text)
    {
        return juce::roundToInt (std::ceil (juce::GlyphArrangement::getStringWidth (font, text)));
    };
    int needed = recordStatusLabel.getBorderSize ().getLeftAndRight () + width (text) + 2;
    if (runtimeContext.filterNarrowed.get ())
        needed += kLinkGap + linkWidth ();
    return needed;
}

std::pair<int, int> HeaderView::reservedCounts () const
{
    // by the number of digits, so that only a digit more or less lays the buttons out again
    const auto reservedFor = [] (int count)
    {
        // ten 8s don't fit in an int
        if (count > 999999999)
            return std::numeric_limits<int>::max ();
        int reserved = kReservedCount;
        for (int most = 999999; count > most; most = most * 10 + 9)
            reserved = reserved * 10 + 8;
        return reserved;
    };
    return { reservedFor (runtimeContext.shownRecords.get ()), reservedFor (runtimeContext.totalRecords.get ()) };
}

void HeaderView::followCounts ()
{
    // the counts change on every tick that records something, and fitting the buttons measures all of their labels
    if (reservedCounts () == laidOutCounts)
        layoutStatus ();
    else
        resized ();
}

void HeaderView::layoutStatus ()
{
    const int left   = statusSpace.getStart ();
    const int space  = statusSpace.getLength ();
    const bool brief = statusWidth (recordStatus (false)) > space;
    const int wanted = juce::jmin (statusWidth (recordStatus (brief)), space);
    auto area        = juce::Rectangle<int> (left + (space - wanted) / 2, 0, wanted, getHeight () - kPausedEdge);

    recordStatusLabel.setText (recordStatus (brief), juce::dontSendNotification);
    if (clearFiltersLink.isVisible ())
    {
        const auto font = getLookAndFeel ().getLabelFont (recordStatusLabel);
        clearFiltersLink.setFont (font.withStyle (juce::Font::underlined), false);
        const int linkW = linkWidth ();
        clearFiltersLink.setBounds (area.removeFromRight (linkW).withSizeKeepingCentre (linkW, HeaderButton::kSize));
        area.removeFromRight (kLinkGap);
    }
    recordStatusLabel.setBounds (area);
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

    g.setColour (palette.divider.get ());
    g.drawHorizontalLine (getHeight () - 1, 0.0f, static_cast<float> (getWidth ()));

    // paused traffic is lost, so the whole header's edge says so too; the line under it sets the amber off on a
    // light window
    if (runtimeContext.midiProperties.pause.get ())
    {
        g.setColour (palette.pausedBackground.get ());
        g.fillRect (0, getHeight () - 1 - kPausedEdge, getWidth (), kPausedEdge);
    }
}

void HeaderView::resized ()
{
    // centred above the paused edge, so that the edge does not crowd the controls
    const int contentH = getHeight () - kPausedEdge;
    const int yOffset  = (contentH - HeaderButton::kSize) / 2;
    const int chipW    = recordingChip.idealWidth ();

    std::vector<HeaderButton*> buttons { &pauseButton, &clearButton, &saveButton, &detailButton, &filterButton };
    if (closeButton.isVisible ())
        buttons.insert (buttons.begin (), &closeButton);
    const int numButtons = static_cast<int> (buttons.size ());
    laidOutCounts       = reservedCounts ();
    const auto reserved = recordStatus (laidOutCounts.first, laidOutCounts.second, false);
    // which buttons still have their labels, from all of them to none: the filter's goes first, then save's and
    // detail's, then the capture buttons'
    const int labelledCounts[] { numButtons, numButtons - 1, numButtons - 3, 0 };
    for (const int labelled : labelledCounts)
    {
        for (int i = 0; i < numButtons; ++i)
            buttons[static_cast<size_t> (i)]->setLabelShown (i < labelled);

        bool fits = false;
        fittedLabelHeight (labelFont.getHeight (),
                           [this, &buttons, numButtons, &reserved, chipW, &fits] (float height)
                           {
                               // the chip and the buttons, each with a gap before it, and the end's
                               int needed = (numButtons + 2) * kButtonGap + chipW + 2 * kStatusGap
                                            + statusWidth (reserved);
                               for (auto* button : buttons)
                               {
                                   button->setLabelFont (labelFont.withHeight (height));
                                   needed += button->idealWidth ();
                               }
                               return fits = needed <= getWidth ();
                           });
        if (fits)
            break;
    }

    recordingChip.setBounds (kButtonGap, (contentH - kChipHeight) / 2, chipW, kChipHeight);
    int left = recordingChip.getRight () + kButtonGap;
    for (auto* button : { &closeButton, &pauseButton, &clearButton })
    {
        if (!button->isVisible ())
            continue;
        button->setBounds (left, yOffset, button->idealWidth (), HeaderButton::kSize);
        left = button->getRight () + kButtonGap;
    }
    int right = getWidth () - kButtonGap;
    for (auto* button : { &filterButton, &detailButton, &saveButton })
    {
        button->setBounds (right - button->idealWidth (), yOffset, button->idealWidth (), HeaderButton::kSize);
        right = button->getX () - kButtonGap;
    }
    const int statusLeft = left - kButtonGap + kStatusGap;
    statusSpace = { statusLeft, juce::jmax (statusLeft, right + kButtonGap - kStatusGap) };
    layoutStatus ();
}

#if RUN_UNIT_TESTS
#include "test/test_HeaderView.inl"
#endif
