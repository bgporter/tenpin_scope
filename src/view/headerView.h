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

#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

/**
 * @brief Says whether traffic is being recorded: a green dot and "Recording", or a filled amber "Paused" pill. It
 * follows the global pause only; an endpoint paused by itself does not change it.
 */
class RecordingChip : public juce::Label
{
public:
    RecordingChip ();

    void setPaused (bool shouldBePaused);
    /// The width that fits either word in the current font, so the chip does not change size.
    int idealWidth ();

    void paint (juce::Graphics& g) override;
    void lookAndFeelChanged () override;

private:
    /// The look and feel's label font, no taller than the chip.
    juce::Font chipFont ();

    bool paused { false };
};

/// A header button, whose tooltip writes its shortcut as the menus do: with the key symbols on macOS.
class HeaderButton : public juce::ImageButton
{
public:
    juce::String getTooltip () override;

private:
    juce::SharedResourcePointer<juce::ApplicationCommandManager> cmdManager;
};

class HeaderView : public juce::Component
{
public:
    HeaderView (AppContext& context);

    std::function<void (bool)> onSettingsToggled;

    /// Asked for by the save button: what saves the capture.
    std::function<void ()> onSave;
    /// Asked for by the clear button: what clears the capture.
    std::function<void ()> onClear;

    /**
     * Binds each button to its command, which also gives it its tooltip. A click then only invokes the command,
     * whose target calls one of the four below. Call once the commands are registered and have a target: a button
     * whose command has none is disabled.
     */
    void bindCommands ();

    /// What the four buttons do, for their commands.
    void saveCapture ();
    void togglePause ();
    void clearCapture ();
    void toggleSettings ();

    void dismissSettings ();
    /// Whether the settings panel is open, or opening.
    bool settingsOpen () const { return settingsShown; }
    /// The button that opens the settings panel.
    juce::Component& settingsButton () { return filterButton; }
    void sidebarWidthChanged ();

    void paint (juce::Graphics& g) override;
    void resized () override;
    /// Draws the icons and the status text in the palette's text colour.
    void lookAndFeelChanged () override;

    static constexpr int kHeight { 32 };

private:
    /// Shows the record count while a filter is narrowing the view, and hides it otherwise.
    void updateFilterStatus ();
    /// Shows the pause icon, or the play icon while paused.
    void applyPauseButtonImage ();
    /// Shows the button and the chip as the global pause is, whatever changed it.
    void followPause ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeaderView)
    AppContext appContext;
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    /// Held here so that it outlives the buttons bound to it.
    juce::SharedResourcePointer<juce::ApplicationCommandManager> cmdManager;
    /// Not the filter button's toggle state, which a screen reader's toggle flips before the command arrives.
    bool settingsShown { false };
    HeaderButton clearButton;
    HeaderButton saveButton;
    HeaderButton pauseButton;
    HeaderButton filterButton;
    RecordingChip recordingChip;
    /// "showing N of M records" while any filter is narrowing the view.
    juce::Label filterStatusLabel;
    /// The palette's text colour, which the icons are drawn in.
    juce::Colour iconColor;
    juce::Image pauseImg;
    juce::Image playImg;
};
