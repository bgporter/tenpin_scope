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

#include "endpointStatus.h"
#include "model/appContext.h"
#include "model/midiEndpointProperties.h"
#include "model/persistentContext.h"

class EndpointView : public juce::Component
{
public:
    EndpointView (AppContext& theAppContext, juce::ValueTree tree);
    void paint (juce::Graphics& g) override;
    void resized () override;
    void lookAndFeelChanged () override;
    /// Clicking an endpoint selects it; the detail panel shows the selected endpoint's device.
    void mouseDown (const juce::MouseEvent& e) override;
    /// Space or Return selects it, as a click does.
    bool keyPressed (const juce::KeyPress& key) override;
    /// A screen reader finds the endpoint as a selectable item named for it, with its counts as its description;
    /// pressing it selects it, as a click does.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override;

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
    void updateColors ();
    void applyPauseButtonImage ();
    void applyHideButtonImage ();
    /// Lights the info button while the device panel is showing this endpoint.
    void updateInfoButton ();
    /// Makes this the selected endpoint.
    void select ();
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
    /// The status line: the direction and whether it is disconnected, or that the app's own row is not published.
    juce::Label statusLabel;
    juce::TextButton  playButton { ">" };
    /// Switches the Synthetic Device off and on.
    juce::TextButton  restartButton { "R", "Restart: a new MUID, starting values, no subscriptions" };
    juce::ImageButton pauseButton;
    juce::Image pauseImg;
    juce::Image playImg;
    /// Shows or hides this endpoint's records in the event list; they are recorded either way.
    juce::ImageButton hideButton;
    juce::Image shownImg;
    juce::Image hiddenImg;
    /// Selects this endpoint and shows the device panel, or hides the panel if it is already showing this endpoint.
    juce::ImageButton infoButton;
    juce::Image infoImg;
    juce::Colour bgColor;
    /// The colour the endpoint's name and icons are drawn in; the info button is lit with it.
    juce::Colour dataColour;
    /// The detail panel is showing this endpoint: the info button is lit.
    bool infoShowing { false };
    /// The endpoint has been alive to receive from, or to send to: the sides a disconnected row's direction comes
    /// from.
    bool seenRx { false };
    bool seenTx { false };
};
