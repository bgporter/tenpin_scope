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

#pragma once

#include <JuceHeader.h>

#include "endpointButton.h"
#include "endpointStatus.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/persistentContext.h"

/**
 * @brief One endpoint's card in the sidebar: full size, with its status, counts and buttons, or condensed to one line
 * holding its name and marks for whichever of M, S and pause are on, as its condensed value says.
 */
class EndpointView : public juce::Component,
                     public juce::TooltipClient
{
public:
    EndpointView (AppContext& theAppContext, juce::ValueTree tree);
    void paint (juce::Graphics& g) override;
    void resized () override;
    void lookAndFeelChanged () override;
    /// Clicking an endpoint selects it; the detail panel shows the selected endpoint's device. A condensed card is
    /// expanded too.
    void mouseDown (const juce::MouseEvent& e) override;
    /// Space or Return does what a click does.
    bool keyPressed (const juce::KeyPress& key) override;
    /// A screen reader finds the endpoint as a selectable item named for it, with its counts as its description;
    /// pressing it selects it, as a click does.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override;
    /// A condensed card's name, if it is cut off.
    juce::String getTooltip () override;

    /// Called once the card has been condensed or expanded, and so needs another height.
    std::function<void ()> onCondensedChange;

    /// The height this row needs to show all its lines, in the current text size, without clipping any of them.
    int getIdealHeight () const;

    /// The index of the endpoint this row shows, as the runtime context's selectedEndpoint names it.
    int endpointIndex () const { return endpointProperties.endpointIndex.get (); }

private:
    /// How the row's lines are spaced in the current text size: the one list of its lines, which resized () places
    /// and getIdealHeight () adds up.
    struct Lines
    {
        /// Space above the first line and below the last.
        int padding;
        /// Each line's height, top to bottom.
        std::vector<int> heights;
        int total () const;
    };
    Lines lines () const;
    /// Brings the buttons, status line and colours up to date with the endpoint.
    void updateState ();
    void updateColors ();
    /// Fills the info button while the detail panel is showing this endpoint.
    void updateInfoButton ();
    /// Makes this the selected endpoint.
    void select ();
    /// What a click on the card does: selects it, and expands it if it is condensed.
    void activate ();
    /// Shows what a card of this size has: a condensed one its marks, a full one its status, counts and buttons.
    void updateVisibility ();
    bool isSelected () const;
    /// Names the buttons for this endpoint.
    void updateButtonTitles ();
    /// Remembers which sides have been alive, so a disconnected row keeps its last direction.
    void noteAliveSides ();
    /// What the row says in words: its direction, whether it is disconnected or unpublished, its counts.
    EndpointStatus status () const;
    /// The status line, and only the counts that apply; the app's own row shows "Not published" and no counts
    /// while it isn't.
    void updateStatus ();
    bool isUnpublished () const;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EndpointView)
    AppContext appContext;
    RuntimeContext runtimeContext;
    PersistentContext persistentContext;
    MidiEndpointProperties endpointProperties;
    juce::Label nameLabel;
    juce::Label rxTitleLabel;
    juce::Label rxValueLabel;
    juce::Label txTitleLabel;
    juce::Label txValueLabel;
    /// The status line: the protocol, then the direction or state, or that the app's own row is not published.
    juce::Label statusLabel;
#if JUCE_DEBUG
    /// Plays the synthetic endpoint's script.
    EndpointButton playButton;
    /// Switches the Synthetic Device off and on.
    EndpointButton restartButton;
#endif
    /// Leaves this endpoint's records out of the event list; they are recorded either way.
    EndpointButton muteButton { "M" };
    EndpointButton soloButton { "S" };
    EndpointButton pauseButton;
    /// Selects this endpoint and shows the device panel, or hides the panel if it is already showing this endpoint.
    EndpointButton infoButton;
    /// The chevron on a full card's name line.
    EndpointButton condenseButton;
    /// What a condensed card shows of M, S and pause: indicators only, neither clickable nor focusable.
    EndpointButton muteMark { "M" };
    EndpointButton soloMark { "S" };
    EndpointButton pauseMark;
    juce::Colour bgColor;
    /// The endpoint has been alive to receive from, or to send to: the sides a disconnected row's direction comes
    /// from.
    bool seenRx { false };
    bool seenTx { false };
};
