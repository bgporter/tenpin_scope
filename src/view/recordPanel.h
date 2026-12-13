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

#include "panelCloseButton.h"
#include "recordRenderer.h"
#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

/**
 * @brief The detail panel showing one record in full: its name in the header, then the record written out by
 * RecordRenderer::fullText () in a read-only text editor whose text can be selected and copied.
 *
 * The text is laid out for the number of characters that fit across the panel. It is rebuilt when a display setting
 * changes, and when that number does, once it has stopped changing for rebuildDelayMs; a rebuild of the same record
 * stays scrolled to about the same place. Once the record has left the capture log (Clear, or a capacity limit), the
 * panel keeps the text it has and says the record is gone.
 */
class RecordPanel : public juce::Component,
                    private juce::AsyncUpdater,
                    private juce::Timer
{
public:
    explicit RecordPanel (AppContext& theAppContext);

    void paint (juce::Graphics& g) override;
    void resized () override;
    void visibilityChanged () override;
    void lookAndFeelChanged () override;
    /// A screen reader finds what is in it directly in the DetailPanel, which names the area.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

    /// How long the width must stay the same before the text is laid out for it.
    static constexpr int rebuildDelayMs { 100 };

    /// The line added to the text of a record no longer in the capture log.
    static inline const juce::String goneNote { "This record is no longer in the capture." };

private:
    void handleAsyncUpdate () override { update (); }
    void timerCallback () override;
    /// Asks for the text to be written again (a new record, or a display setting changed).
    void renderSoon ();
    /// Shows the chosen record's text, written again if asked for, or says it has left the capture log.
    void update ();
    /// Has the text laid out again, once the width settles, if a different number of characters now fits.
    void widthMayHaveChanged ();
    /// Notes where the viewer is scrolled to, before something that has the editor wrap its text differently.
    void holdPlace ();
    /// How many characters of the value font fit across the viewer; 0 before it has a width.
    int charsAcross () const;
    /// How many characters other than spaces and line breaks come before the line at the top of the viewer.
    int charactersAboveView () const;
    /// Scrolls the viewer so that the line holding what follows that many such characters is at its top.
    void scrollToCharacter (int charactersAbove);
    void setText (const juce::String& title, const juce::String& text);

    AppContext appContext;
    RuntimeContext runtimeContext;
    PersistentContext persistentContext;
    std::shared_ptr<scope::Capture> capture;
    RecordRenderer renderer;
    juce::Label titleLabel;
    PanelCloseButton closeButton;
    juce::TextEditor viewer;
    /// The record whose text the viewer has; 0 for none.
    uint64_t shown { 0 };
    /// True once that record has left the capture log.
    bool gone { false };
    /// True when the text must be written again.
    bool needsRender { true };
    /// How many characters across the viewer's text was laid out for; 0 for none.
    int writtenChars { 0 };
    /// The place to scroll back to, as charactersAboveView () had it before a change of width or font.
    std::optional<int> heldPlace;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RecordPanel)
};
