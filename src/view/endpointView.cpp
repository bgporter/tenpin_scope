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

#include "endpointView.h"
#include "lookAndFeel.h"
#include "model/detailChoice.h"
#include "rowLayout.h"
#include <ImageData.h>
#include <numeric>

EndpointView::EndpointView (AppContext& theAppContext, juce::ValueTree tree)
: appContext { theAppContext }
, runtimeContext { appContext }
, persistentContext { appContext }
, endpointProperties { tree }
{
    jassert (endpointProperties.wasWrapped ());
    // a Tab stop of its own, ahead of its buttons: Space or Return selects it
    setWantsKeyboardFocus (true);
    noteAliveSides ();

    nameLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    rxTitleLabel.setJustificationType (juce::Justification::centredLeft);
    rxValueLabel.setJustificationType (juce::Justification::centredLeft);
    txTitleLabel.setJustificationType (juce::Justification::centredLeft);
    txValueLabel.setJustificationType (juce::Justification::centredLeft);
    lookAndFeelChanged ();

    addAndMakeVisible (nameLabel);
    addAndMakeVisible (statusLabel);
    addAndMakeVisible (rxTitleLabel);
    addAndMakeVisible (rxValueLabel);
    addAndMakeVisible (txTitleLabel);
    addAndMakeVisible (txValueLabel);

    // clicks on the labels select the endpoint, like clicks on the rest of the row; a screen reader has what they
    // say from the endpoint itself
    for (auto* label : { &nameLabel, &statusLabel, &rxTitleLabel, &rxValueLabel, &txTitleLabel, &txValueLabel })
    {
        label->setInterceptsMouseClicks (false, false);
        label->setAccessible (false);
    }
    runtimeContext.selectedEndpoint.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            updateInfoButton ();
            repaint ();
        });
    persistentContext.detailPanelVisible.onPropertyChange ([this] (const juce::Identifier&) { updateInfoButton (); });
    runtimeContext.detailShowsRecord.onPropertyChange ([this] (const juce::Identifier&) { updateInfoButton (); });

    rxTitleLabel.setText ("Rx:", juce::dontSendNotification);
    txTitleLabel.setText ("Tx:", juce::dontSendNotification);

    nameLabel.setText (endpointProperties.name.get (), juce::dontSendNotification);
    endpointProperties.name.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            nameLabel.setText (endpointProperties.name.get (), juce::dontSendNotification);
            updateButtonTitles ();
            repaint ();
        });

    auto updateRx = [this] ()
    { rxValueLabel.setText (juce::String (endpointProperties.rxCount.get ()), juce::dontSendNotification); };

    auto updateTx = [this] ()
    { txValueLabel.setText (juce::String (endpointProperties.txCount.get ()), juce::dontSendNotification); };

    // execute the callbacks to set the initial values.
    updateRx ();
    updateTx ();

    endpointProperties.rxCount.onPropertyChange ([updateRx] (const juce::Identifier&) { updateRx (); });
    endpointProperties.txCount.onPropertyChange ([updateTx] (const juce::Identifier&) { updateTx (); });
    endpointProperties.isInputAlive.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            noteAliveSides ();
            updateColors ();
            updateStatus ();
        });
    endpointProperties.isOutputAlive.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            noteAliveSides ();
            updateColors ();
            updateStatus ();
        });
    updateStatus ();

    if (endpointProperties.isSynthetic.get ())
    {
        playButton.onClick = [this] { endpointProperties.playRequested = true; };
        addAndMakeVisible (playButton);
    }
    if (endpointProperties.isRestartable.get ())
    {
        restartButton.onClick = [this] { endpointProperties.restartRequested = true; };
        addAndMakeVisible (restartButton);
    }

    pauseButton.setClickingTogglesState (true);
    pauseButton.setButtonText ("pause");
    pauseButton.onClick = [this] ()
    {
        endpointProperties.pause = pauseButton.getToggleState ();
        applyPauseButtonImage ();
        updateColors ();
    };
    addAndMakeVisible (pauseButton);

    hideButton.setClickingTogglesState (true);
    hideButton.setButtonText ("hide");
    hideButton.setToggleState (endpointProperties.hide.get (), juce::dontSendNotification);
    hideButton.onClick = [this] ()
    {
        if (juce::ModifierKeys::currentModifiers.isShiftDown ())
        {
            // a solo hides the others and shows this one: the click's own toggle is not a change of this eye by hand
            hideButton.setToggleState (endpointProperties.hide.get (), juce::dontSendNotification);
            endpointProperties.soloRequested = true;
            return;
        }
        endpointProperties.hide = hideButton.getToggleState ();
    };
    endpointProperties.solo.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            updateButtonTitles ();
            repaint ();
        });
    endpointProperties.hide.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            hideButton.setToggleState (endpointProperties.hide.get (), juce::dontSendNotification);
            applyHideButtonImage ();
            updateColors ();
        });
    addAndMakeVisible (hideButton);

    infoButton.setButtonText ("info");
    infoButton.setTooltip ("Show what this endpoint reports about itself");
    // on while the detail panel shows this endpoint, so a screen reader says so as well as the pad behind it
    infoButton.setToggleable (true);
    infoButton.onClick = [this] ()
    {
        // asked before selecting: selecting this endpoint would make a panel showing another device seem to show it
        DetailChoice choice { appContext };
        const bool wasShowing = choice.showsDevice (endpointProperties.endpointIndex.get ());
        choice.toggleDevice (endpointProperties.endpointIndex.get ());
        if (!wasShowing)
            select ();
    };
    addAndMakeVisible (infoButton);
    updateButtonTitles ();

    updateColors ();

    auto updatePauseEnabled = [this] ()
    {
        pauseButton.setEnabled (!runtimeContext.midiProperties.pause.get ());
    };
    updatePauseEnabled ();

    runtimeContext.midiProperties.pause.onPropertyChange (
        [updatePauseEnabled, this] (const juce::Identifier&)
        {
            updatePauseEnabled ();
            updateColors ();
        });
}

void EndpointView::lookAndFeelChanged ()
{
    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        nameLabel.setFont (laf->getLabelFont ());
        rxTitleLabel.setFont (laf->getLabelFont ());
        txTitleLabel.setFont (laf->getLabelFont ());
        rxValueLabel.setFont (laf->getValueFont ());
        txValueLabel.setFont (laf->getValueFont ());
        statusLabel.setFont (laf->getLabelFont ());
    }
    // the colours and the icons drawn in them come from the palette
    updateColors ();
}

void EndpointView::updateColors ()
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;

    const auto& pal = laf->getPalette ();

    // the direction and a disconnected row's fade are second cues: the status line says both in words
    const auto now = status ();
    juce::Colour bg, data;
    switch (now.direction)
    {
        case EndpointDirection::receiveAndSend:
            bg   = pal.endpointBidirBackground.get ();
            data = pal.endpointBidirData.get ();
            break;
        case EndpointDirection::receiveOnly:
            bg   = pal.endpointRxBackground.get ();
            data = pal.endpointRxData.get ();
            break;
        case EndpointDirection::sendOnly:
            bg   = pal.endpointTxBackground.get ();
            data = pal.endpointTxData.get ();
            break;
        case EndpointDirection::unknown:
            bg   = pal.surfaceHigh.get ();
            data = pal.defaultText.get ();
            break;
    }

    if (now.disconnected)
    {
        bg   = bg.withAlpha (disconnectedBackgroundAlpha);
        data = data.withAlpha (disconnectedTextAlpha);
    }

    bgColor    = bg;
    dataColour = data;
    nameLabel.setColour (juce::Label::textColourId, data);
    rxTitleLabel.setColour (juce::Label::textColourId, data);
    rxValueLabel.setColour (juce::Label::textColourId, data);
    txTitleLabel.setColour (juce::Label::textColourId, data);
    txValueLabel.setColour (juce::Label::textColourId, data);
    statusLabel.setColour (juce::Label::textColourId, data);

    const auto svgFillColor = juce::Colour (0xFFF3F3F3);
    pauseImg = renderSvgWithColor (
        ImageData::pause_circle_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
        ImageData::pause_circle_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize,
        svgFillColor, data, 24);
    playImg = renderSvgWithColor (
        ImageData::play_circle_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
        ImageData::play_circle_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize,
        svgFillColor, data, 24);
    applyPauseButtonImage ();

    shownImg = renderSvgWithColor (
        ImageData::visibility_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
        ImageData::visibility_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize,
        svgFillColor, data, 24);
    hiddenImg = renderSvgWithColor (
        ImageData::visibility_off_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
        ImageData::visibility_off_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize,
        svgFillColor, data, 24);
    applyHideButtonImage ();

    infoImg = renderSvgWithColor (
        ImageData::info_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
        ImageData::info_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize,
        svgFillColor, data, 24);
    updateInfoButton ();

    const bool paused = runtimeContext.midiProperties.pause.get () || endpointProperties.pause.get ();
    setAlpha (paused || endpointProperties.hide.get () ? 0.5f : 1.0f);

    repaint ();
}

void EndpointView::applyPauseButtonImage ()
{
    const auto& img = pauseButton.getToggleState () ? playImg : pauseImg;
    pauseButton.setImages (
        false, true, true,
        img, 0.7f, juce::Colours::transparentBlack,
        img, 1.0f, juce::Colours::transparentBlack,
        img, 1.0f, juce::Colours::transparentBlack);
}

void EndpointView::applyHideButtonImage ()
{
    const auto& img = hideButton.getToggleState () ? hiddenImg : shownImg;
    hideButton.setImages (
        false, true, true,
        img, 0.7f, juce::Colours::transparentBlack,
        img, 1.0f, juce::Colours::transparentBlack,
        img, 1.0f, juce::Colours::transparentBlack);
}

void EndpointView::updateInfoButton ()
{
    const bool showing = DetailChoice { appContext }.showsDevice (endpointProperties.endpointIndex.get ());
    infoButton.setImages (
        false, true, true,
        infoImg, showing ? 1.0f : 0.7f, juce::Colours::transparentBlack,
        infoImg, 1.0f, juce::Colours::transparentBlack,
        infoImg, 1.0f, juce::Colours::transparentBlack);
    infoButton.setToggleState (showing, juce::dontSendNotification);
    if (showing != infoShowing)
    {
        infoShowing = showing;
        repaint ();
    }
}

bool EndpointView::isUnpublished () const
{
    return endpointProperties.isAppEndpoint.get () && !endpointProperties.isAlive.get ();
}

void EndpointView::noteAliveSides ()
{
    seenRx |= endpointProperties.isInputAlive.get ();
    seenTx |= endpointProperties.isOutputAlive.get ();
}

EndpointStatus EndpointView::status () const
{
    EndpointStatus now;
    const bool receiveAlive = endpointProperties.isInputAlive.get ();
    const bool sendAlive    = endpointProperties.isOutputAlive.get ();
    now.direction           = effectiveDirection (receiveAlive, sendAlive, seenRx, seenTx);
    now.disconnected = !endpointProperties.isAlive.get ();
    now.published    = !isUnpublished ();
    now.received     = endpointProperties.rxCount.get ();
    now.sent         = endpointProperties.txCount.get ();
    return now;
}

void EndpointView::updateStatus ()
{
    const auto now = status ();
    statusLabel.setText (endpointStatusText (now), juce::dontSendNotification);
    // the half that doesn't apply is left empty, so Rx and Tx line up from row to row
    const bool showRx = now.published && showsReceived (now.direction);
    const bool showTx = now.published && showsSent (now.direction);
    rxTitleLabel.setVisible (showRx);
    rxValueLabel.setVisible (showRx);
    txTitleLabel.setVisible (showTx);
    txValueLabel.setVisible (showTx);
}

void EndpointView::select ()
{
    runtimeContext.selectedEndpoint = endpointProperties.endpointIndex.get ();
    persistentContext.selectedEndpointId = endpointProperties.endpointIdString.get ();
}

bool EndpointView::isSelected () const
{
    return runtimeContext.selectedEndpoint.get () == endpointProperties.endpointIndex.get ();
}

void EndpointView::updateButtonTitles ()
{
    // the buttons are icons (or a letter): their titles say what they do, and for which endpoint
    const auto name = endpointProperties.name.get ();
    pauseButton.setTitle ("Pause " + name);
    // the eye says what a shift-click on it does, since the keyboard and a screen reader have no other way to know
    if (endpointProperties.solo.get ())
    {
        hideButton.setTitle (name + " is soloed in the event list. Click to end the solo");
        hideButton.setTooltip ("Soloed: every other endpoint is hidden in the event list. Click any eye to end the solo.");
    }
    else
    {
        hideButton.setTitle ("Hide " + name + " in the event list");
        hideButton.setTooltip ("Show or hide this endpoint's records in the event list. They are still recorded. "
                               "Shift-click to show only this endpoint.");
    }
    infoButton.setTitle ("Show " + name + " in the detail panel");
    playButton.setTitle ("Play test script");
    restartButton.setTitle ("Restart " + name);
}

void EndpointView::mouseDown (const juce::MouseEvent&)
{
    select ();
}

bool EndpointView::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
    {
        select ();
        return true;
    }
    return false;
}

std::unique_ptr<juce::AccessibilityHandler> EndpointView::createAccessibilityHandler ()
{
    class Handler final : public juce::AccessibilityHandler
    {
    public:
        Handler (EndpointView& theView, juce::AccessibilityActions actions)
        : juce::AccessibilityHandler (theView, juce::AccessibilityRole::listItem, std::move (actions))
        , view { theView }
        {
        }

        juce::String getTitle () const override { return view.endpointProperties.name.get (); }

        juce::String getDescription () const override { return endpointDescription (view.status ()); }

        juce::AccessibleState getCurrentState () const override
        {
            auto state = juce::AccessibilityHandler::getCurrentState ().withSelectable ();
            return view.isSelected () ? state.withSelected () : state;
        }

    private:
        EndpointView& view;
    };

    // a screen reader selects a row by its toggle, or presses it: either selects it, as a click does
    auto selectIt = [this] { select (); };
    return std::make_unique<Handler> (*this, juce::AccessibilityActions ()
                                                 .addAction (juce::AccessibilityActionType::press, selectIt)
                                                 .addAction (juce::AccessibilityActionType::toggle, selectIt));
}

void EndpointView::paint (juce::Graphics& g)
{
    g.fillAll (bgColor);

    // lit while the panel is showing this endpoint: a pad of the endpoint's own colour behind the info button, which
    // shows on a pale background as well as a dark one
    if (infoShowing && infoButton.isVisible ())
    {
        g.setColour (dataColour.withAlpha (0.25f));
        g.fillRoundedRectangle (infoButton.getBounds ().toFloat ().expanded (2.0f), 4.0f);
    }

    // lit while this endpoint is soloed, as the info button is lit
    if (endpointProperties.solo.get () && hideButton.isVisible ())
    {
        g.setColour (dataColour.withAlpha (0.25f));
        g.fillRoundedRectangle (hideButton.getBounds ().toFloat ().expanded (2.0f), 4.0f);
    }

    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        if (isSelected ())
        {
            g.setColour (laf->getPalette ().highlightedFill.get ());
            g.fillRect (getLocalBounds ().removeFromLeft (4));
        }
        g.setColour (laf->getPalette ().divider.get ());
    }
    const auto bounds = getLocalBounds ();
    const auto y      = static_cast<float> (bounds.getBottom ()) - 1.0f;
    g.drawLine (0.0f, y, static_cast<float> (bounds.getWidth ()), y, 2.0f);
}

namespace
{
/// Room above and below a button, together, in the row's first line.
constexpr int buttonMargin = 4;
/// The first line is never less than this, so its buttons stay big enough to hit at the smaller text sizes.
constexpr int minFirstLineHeight = 21;
/// A line of text is this many times as tall as its text: the lines of one row sit close together.
constexpr float lineSpacing = 1.15f;
} // namespace

int EndpointView::Lines::total () const
{
    return 2 * padding + std::accumulate (heights.begin (), heights.end (), 0);
}

EndpointView::Lines EndpointView::lines () const
{
    // the fonts of the current text size, from the look-and-feel: a list measures its rows before their labels hear
    // that the text size changed
    const auto* laf       = _10PinLookAndFeel::getFrom (*this);
    const auto labelFont  = laf != nullptr ? laf->getLabelFont () : nameLabel.getFont ();
    const auto valueFont  = laf != nullptr ? laf->getValueFont () : rxValueLabel.getFont ();
    const float labelText = labelFont.getHeight ();
    const float valueText = valueFont.getHeight ();
    // never less than a label needs to draw its text unclipped: the text, and the label's border above and below
    const int border    = nameLabel.getBorderSize ().getTopAndBottom ();
    const auto textLine = [border] (float textHeight)
    {
        return std::max (static_cast<int> (std::ceil (textHeight * lineSpacing)),
                         static_cast<int> (std::ceil (textHeight)) + border);
    };
    return { rowLayout::padding (labelText),
             {
                 // the name, with the buttons beside it
                 std::max (textLine (labelText), minFirstLineHeight),
                 // the status line, in the label font: quieter than the values
                 textLine (labelText),
                 // the counts (none on the app's own row while it is not published)
                 textLine (std::max (labelText, valueText)),
             } };
}

int EndpointView::getIdealHeight () const
{
    return lines ().total ();
}

void EndpointView::resized ()
{
    const auto spacing = lines ();
    auto bounds        = getLocalBounds ().reduced (0, spacing.padding);
    auto topRow        = bounds.removeFromTop (spacing.heights[0]);

    const int buttonSize = topRow.getHeight () - buttonMargin;
    const int slotW      = buttonSize + 6;

    if (endpointProperties.isSynthetic.get ())
    {
        auto slot = topRow.removeFromRight (slotW);
        playButton.setBounds (slot.withSizeKeepingCentre (buttonSize, buttonSize));
    }
    if (endpointProperties.isRestartable.get ())
    {
        auto slot = topRow.removeFromRight (slotW);
        restartButton.setBounds (slot.withSizeKeepingCentre (buttonSize, buttonSize));
    }
    {
        auto slot = topRow.removeFromRight (slotW);
        pauseButton.setBounds (slot.withSizeKeepingCentre (buttonSize, buttonSize));
    }
    {
        auto slot = topRow.removeFromRight (slotW);
        infoButton.setBounds (slot.withSizeKeepingCentre (buttonSize, buttonSize));
    }
    {
        auto slot = topRow.removeFromRight (slotW);
        hideButton.setBounds (slot.withSizeKeepingCentre (buttonSize, buttonSize));
    }
    nameLabel.setBounds (topRow);

    statusLabel.setBounds (bounds.removeFromTop (spacing.heights[1]));

    auto bottomRow    = bounds.removeFromTop (spacing.heights[2]);
    const auto width  = bottomRow.getWidth ();
    const auto labelW = width / 4;

    rxTitleLabel.setBounds (bottomRow.removeFromLeft (labelW));
    rxValueLabel.setBounds (bottomRow.removeFromLeft (labelW));
    txTitleLabel.setBounds (bottomRow.removeFromLeft (labelW));
    txValueLabel.setBounds (bottomRow.removeFromLeft (labelW));
}

#if RUN_UNIT_TESTS
#include "test/test_EndpointView.inl"
#endif
