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
            updateState ();
        });
    endpointProperties.isOutputAlive.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            noteAliveSides ();
            updateState ();
        });

#if JUCE_DEBUG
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
#endif

    muteButton.setToggleable (true);
    muteButton.onClick = [this] { endpointProperties.mute = !endpointProperties.mute.get (); };
    addAndMakeVisible (muteButton);

    soloButton.setToggleable (true);
    soloButton.onClick = [this]
    {
        if (juce::ModifierKeys::currentModifiers.isShiftDown ())
            endpointProperties.soloOnlyRequested = true;
        else
            endpointProperties.soloRequested = true;
    };
    addAndMakeVisible (soloButton);

    pauseButton.setToggleable (true);
    pauseButton.onClick = [this] { endpointProperties.pause = !endpointProperties.pause.get (); };
    addAndMakeVisible (pauseButton);

    infoButton.setTooltip ("Show what this endpoint reports about itself");
    // on while the detail panel shows this endpoint, so a screen reader says so as well as its fill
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

    condenseButton.onClick = [this]
    {
        // the chevron goes away with the full card: the card keeps the focus it had
        const bool hadFocus = condenseButton.hasKeyboardFocus (false);
        endpointProperties.condensed = true;
        if (hadFocus)
            grabKeyboardFocus ();
    };
    condenseButton.setOutlined (false);
    addChildComponent (condenseButton);

    muteMark.setComponentID ("muteMark");
    soloMark.setComponentID ("soloMark");
    pauseMark.setComponentID ("pauseMark");
    for (auto* mark : { &muteMark, &soloMark, &pauseMark })
    {
        // drawn as the buttons are, but a click on one is a click on the card, and a screen reader has the card's
        // description
        mark->setInterceptsMouseClicks (false, false);
        mark->setWantsKeyboardFocus (false);
        mark->setAccessible (false);
        mark->setToggleable (true);
        mark->setToggleState (true, juce::dontSendNotification);
        addChildComponent (mark);
    }

    endpointProperties.condensed.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            updateState ();
            resized ();
            if (onCondensedChange)
                onCondensedChange ();
        });

    auto changed = [this] (const juce::Identifier&) { updateState (); };
    endpointProperties.mute.onPropertyChange (changed);
    endpointProperties.solo.onPropertyChange (changed);
    endpointProperties.mutedBySolo.onPropertyChange (changed);
    endpointProperties.pause.onPropertyChange (changed);
    endpointProperties.deviceKind.onPropertyChange (changed);
    runtimeContext.midiProperties.pause.onPropertyChange (changed);

    updateState ();
    updateInfoButton ();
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

void EndpointView::updateState ()
{
    const bool allPaused = runtimeContext.midiProperties.pause.get ();
    muteButton.setToggleState (endpointProperties.mute.get (), juce::dontSendNotification);
    muteButton.setEngaged (endpointProperties.isMutedOnlyBySolo ());
    soloButton.setToggleState (endpointProperties.solo.get (), juce::dontSendNotification);
    pauseButton.setToggleState (allPaused || endpointProperties.pause.get (), juce::dontSendNotification);
    pauseButton.setEngaged (allPaused);
    pauseButton.setEnabled (!allPaused);
    muteMark.setEngaged (endpointProperties.isMutedOnlyBySolo ());
    pauseMark.setEngaged (allPaused);
    updateVisibility ();
    updateButtonTitles ();
    updateStatus ();
    updateColors ();
}

void EndpointView::updateColors ()
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;

    const auto& pal = laf->getPalette ();

    // the protocol, a mute and a disconnected row's fade are second cues: the status line says each in words
    const auto now = status ();
    juce::Colour bg, data;
    if (now.direction == EndpointDirection::unknown)
    {
        bg   = pal.surfaceHigh.get ();
        data = pal.defaultText.get ();
    }
    else if (now.midi1)
    {
        bg   = pal.endpointMidi1Background.get ();
        data = pal.endpointMidi1Data.get ();
    }
    else
    {
        bg   = pal.endpointMidi2Background.get ();
        data = pal.endpointMidi2Data.get ();
    }

    // a muted card goes neutral and its text dims, keeping the protocol's hue; a disconnected row is left as it is,
    // its fade leaving no room to dim further and stay readable
    const bool dimmed = endpointProperties.isMuted () && !now.disconnected;
    if (dimmed)
        bg = pal.surfaceHigh.get ();
    const juce::Colour window = pal.windowBackground.get ();
    auto face                 = window.overlaidWith (bg);
    if (now.disconnected)
    {
        face = disconnected (bg, window);
        bg   = bg.withAlpha (disconnectedBackgroundAlpha);
        data = disconnectedText (data, face);
    }
    const auto text = dimmed ? mutedText (data, face) : data;

    bgColor = bg;
    for (auto* label : { &nameLabel, &rxTitleLabel, &rxValueLabel, &txTitleLabel, &txValueLabel, &statusLabel })
        label->setColour (juce::Label::textColourId, text);

    for (auto* button : { &muteButton, &soloButton, &pauseButton, &infoButton, &condenseButton,
                          &muteMark, &soloMark, &pauseMark })
        button->setColours (data, face);
#if JUCE_DEBUG
    for (auto* button : { &playButton, &restartButton })
        button->setColours (data, face);
#endif

    const auto icons = [&] (EndpointButton& button, const char* svg, int size, float height = 0.75f)
    {
        const auto svgFillColor = juce::Colour (0xFFF3F3F3);
        button.setIcons (renderSvgWithColor (svg, static_cast<size_t> (size), svgFillColor, data, 48),
                         renderSvgWithColor (svg, static_cast<size_t> (size), svgFillColor, face, 48), height);
    };
    icons (pauseButton, ImageData::pause_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
           ImageData::pause_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize, 0.55f);
    icons (pauseMark, ImageData::pause_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
           ImageData::pause_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize, 0.55f);
    icons (condenseButton, ImageData::expand_less_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
           ImageData::expand_less_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize, 0.7f);
    icons (infoButton, ImageData::info_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
           ImageData::info_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize);
#if JUCE_DEBUG
    icons (playButton, ImageData::play_arrow_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svg,
           ImageData::play_arrow_24dp_F3F3F3_FILL0_wght300_GRAD0_opsz24_svgSize);
    icons (restartButton, ImageData::refresh_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
           ImageData::refresh_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize);
#endif

    repaint ();
}

void EndpointView::updateInfoButton ()
{
    infoButton.setToggleState (DetailChoice { appContext }.showsDevice (endpointProperties.endpointIndex.get ()),
                               juce::dontSendNotification);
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
    now.midi1        = endpointProperties.isMidi1 ();
    now.muted        = endpointProperties.mute.get ();
    now.mutedBySolo  = endpointProperties.mutedBySolo.get ();
    now.paused       = runtimeContext.midiProperties.pause.get () || endpointProperties.pause.get ();
    return now;
}

void EndpointView::updateStatus ()
{
    const auto now = status ();
    statusLabel.setText (endpointStatusText (now), juce::dontSendNotification);
    // the half that doesn't apply is left empty, so Rx and Tx line up from row to row
    const bool full   = !endpointProperties.condensed.get ();
    const bool showRx = full && now.published && showsReceived (now.direction);
    const bool showTx = full && now.published && showsSent (now.direction);
    rxTitleLabel.setVisible (showRx);
    rxValueLabel.setVisible (showRx);
    txTitleLabel.setVisible (showTx);
    txValueLabel.setVisible (showTx);
}

void EndpointView::updateVisibility ()
{
    const bool condensed = endpointProperties.condensed.get ();
    for (auto* part : std::initializer_list<juce::Component*> { &statusLabel, &muteButton, &soloButton, &pauseButton,
                                                               &infoButton, &condenseButton })
        part->setVisible (!condensed);
#if JUCE_DEBUG
    playButton.setVisible (!condensed && endpointProperties.isSynthetic.get ());
    restartButton.setVisible (!condensed && endpointProperties.isRestartable.get ());
#endif

    muteMark.setVisible (condensed && (endpointProperties.mute.get () || endpointProperties.mutedBySolo.get ()));
    soloMark.setVisible (condensed && endpointProperties.solo.get ());
    pauseMark.setVisible (condensed
                          && (runtimeContext.midiProperties.pause.get () || endpointProperties.pause.get ()));
    // cut off rather than squeezed, so that the tooltip's "cut off" is what shows
    nameLabel.setMinimumHorizontalScale (condensed ? 1.0f : 0.0f);
    // the name's room depends on which marks show
    if (condensed)
        resized ();
}

void EndpointView::activate ()
{
    // selected first, so that the list keeps it in view as it grows
    select ();
    endpointProperties.condensed = false;
}

juce::String EndpointView::getTooltip ()
{
    if (!endpointProperties.condensed.get ())
        return {};
    const auto name = nameLabel.getText ();
    const auto room = nameLabel.getBorderSize ().subtractedFrom (nameLabel.getLocalBounds ()).getWidth ();
    return juce::GlyphArrangement::getStringWidthInt (nameLabel.getFont (), name) > room ? name : juce::String ();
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
    // the buttons are letters and icons: their titles say what they do, and for which endpoint
    const auto name = endpointProperties.name.get ();
    muteButton.setTitle ("Mute " + name + " in the event list"
                         + (endpointProperties.isMutedOnlyBySolo () ? ". Muted by solo" : ""));
    muteButton.setTooltip ("Mute: leave this endpoint's records out of the event list. They are still recorded.");
    condenseButton.setTitle ("Condense " + name);
    condenseButton.setTooltip ("Condense this card to one line");
    soloButton.setTitle ("Solo " + name + " in the event list");
    // says what a shift-click does, since the keyboard and a screen reader have no other way to know
    soloButton.setTooltip ("Solo: show only soloed endpoints. Shift-click to solo only this one.");
    pauseButton.setTitle ("Pause " + name);
    pauseButton.setTooltip ("Pause: stop recording this endpoint");
    infoButton.setTitle ("Show " + name + " in the detail panel");
#if JUCE_DEBUG
    playButton.setTitle ("Play test script");
    restartButton.setTitle ("Restart " + name);
    restartButton.setTooltip ("Restart: a new MUID, starting values, no subscriptions");
#endif
}

void EndpointView::mouseDown (const juce::MouseEvent&)
{
    activate ();
}

bool EndpointView::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::spaceKey || key == juce::KeyPress::returnKey)
    {
        activate ();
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
            if (view.endpointProperties.condensed.get ())
                state = state.withExpandable ().withCollapsed ();
            return view.isSelected () ? state.withSelected () : state;
        }

    private:
        EndpointView& view;
    };

    // a screen reader selects a row by its toggle, or presses it: either does what a click does
    auto selectIt = [this] { activate (); };
    return std::make_unique<Handler> (*this, juce::AccessibilityActions ()
                                                 .addAction (juce::AccessibilityActionType::press, selectIt)
                                                 .addAction (juce::AccessibilityActionType::toggle, selectIt));
}

void EndpointView::paint (juce::Graphics& g)
{
    g.fillAll (bgColor);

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
/// The buttons are never smaller than this.
constexpr int minButtonSize = 20;
/// Between two buttons, and above their row.
constexpr int buttonGap = 4;
/// From the row's sides to its button row, clear of the selection bar.
constexpr int buttonInset = 6;
/// A condensed card's marks are never smaller than this.
constexpr int minMarkSize = 16;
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
    if (endpointProperties.condensed.get ())
        // the name and the marks
        return { rowLayout::padding (labelText), { std::max (minMarkSize, textLine (labelText)) } };
    return { rowLayout::padding (labelText),
             {
                 // the name, and the chevron
                 std::max (minButtonSize, textLine (labelText)),
                 // the status line, in the label font: quieter than the values
                 textLine (labelText),
                 // the counts (none on the app's own row while it is not published)
                 textLine (std::max (labelText, valueText)),
                 // the buttons, growing with the text, and the space above them
                 buttonGap + std::max (minButtonSize, textLine (labelText)),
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

    auto nameRow = bounds.removeFromTop (spacing.heights[0]);
    if (endpointProperties.condensed.get ())
    {
        nameRow.removeFromRight (buttonInset);
        for (auto* mark : { &pauseMark, &soloMark, &muteMark })
            if (mark->isVisible ())
            {
                mark->setBounds (nameRow.removeFromRight (nameRow.getHeight ()));
                nameRow.removeFromRight (buttonGap);
            }
        nameLabel.setBounds (nameRow);
        return;
    }
    condenseButton.setBounds (nameRow.withTrimmedRight (buttonInset)
                                  .removeFromRight (minButtonSize)
                                  .withSizeKeepingCentre (minButtonSize, minButtonSize));
    nameLabel.setBounds (nameRow.withTrimmedRight (buttonInset + minButtonSize));
    statusLabel.setBounds (bounds.removeFromTop (spacing.heights[1]));

    auto countsRow    = bounds.removeFromTop (spacing.heights[2]);
    const auto labelW = countsRow.getWidth () / 4;
    rxTitleLabel.setBounds (countsRow.removeFromLeft (labelW));
    rxValueLabel.setBounds (countsRow.removeFromLeft (labelW));
    txTitleLabel.setBounds (countsRow.removeFromLeft (labelW));
    txValueLabel.setBounds (countsRow.removeFromLeft (labelW));

    auto buttons = bounds.removeFromTop (spacing.heights[3]).withTrimmedTop (buttonGap).reduced (buttonInset, 0);
    // a narrow sidebar makes them narrower before it lets them overlap, though never under the minimum
    int count = 4;
#if JUCE_DEBUG
    count += (endpointProperties.isSynthetic.get () ? 1 : 0) + (endpointProperties.isRestartable.get () ? 1 : 0);
#endif
    const int width = juce::jlimit (minButtonSize, std::max (minButtonSize, buttons.getHeight ()),
                                    (buttons.getWidth () - (count - 1) * buttonGap) / count);
    const auto place = [&] (juce::Component& button, bool fromLeft)
    {
        button.setBounds (fromLeft ? buttons.removeFromLeft (width) : buttons.removeFromRight (width));
        fromLeft ? buttons.removeFromLeft (buttonGap) : buttons.removeFromRight (buttonGap);
    };
    place (muteButton, true);
    place (soloButton, true);
    place (pauseButton, true);
    place (infoButton, false);
#if JUCE_DEBUG
    if (endpointProperties.isSynthetic.get ())
        place (playButton, false);
    if (endpointProperties.isRestartable.get ())
        place (restartButton, false);
#endif
}

#if RUN_UNIT_TESTS
#include "test/test_EndpointView.inl"
#endif
