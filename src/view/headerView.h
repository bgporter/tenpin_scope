// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

/**
 * @brief Says whether traffic is being recorded: a green dot and "Recording", or a filled amber "Paused" pill, which
 * follow the global pause only (an endpoint paused by itself does not change it); or "Saved capture", with a page.
 */
class RecordingChip : public juce::Label
{
public:
    RecordingChip ();

    enum class State
    {
        recording,
        paused,
        savedCapture
    };
    void setState (State newState);
    /// The width that fits "Recording" and "Paused" in the current font, so the chip does not change size between
    /// them; or "Saved capture" while it says that.
    int idealWidth ();

    void paint (juce::Graphics& g) override;
    void lookAndFeelChanged () override;

private:
    /// The look and feel's label font, no taller than the chip.
    juce::Font chipFont ();

    State state { State::recording };
};

/**
 * @brief A header button: an icon with its label beside it, or the icon alone where there is no room. Its tooltip
 * writes its shortcut as the menus do: with the key symbols on macOS.
 */
class HeaderButton : public juce::Button
{
public:
    /**
     * @param label what is written beside the icon
     * @param alternate another label the button can take, whose width it also keeps, so that it does not change size
     */
    explicit HeaderButton (const juce::String& label, const juce::String& alternate = {});

    /// Drawn in the colour it already has.
    void setIcon (std::unique_ptr<juce::Drawable> newIcon);
#if RUN_UNIT_TESTS
    const juce::Drawable* getIcon () const { return icon.get (); }
#endif
    void setLabelFont (const juce::Font& font);
    void setLabelShown (bool shouldBeShown);
    /// A dot on the icon's corner, for something in force that the button leads to.
    void setDotted (bool shouldBeDotted);
#if RUN_UNIT_TESTS
    bool isDotted () const { return dotted; }
    bool isLabelShown () const { return labelShown; }
#endif
    /// The width that fits the icon and either label.
    int labelledWidth () const;
    /// The width the button wants as it is shown now.
    int idealWidth () const { return labelShown ? labelledWidth () : kSize; }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;
    juce::String getTooltip () override;

    /// The button's height, and its width without a label.
    static constexpr int kSize { 24 };

private:
    juce::SharedResourcePointer<juce::ApplicationCommandManager> cmdManager;
    const juce::String mainLabel;
    const juce::String alternateLabel;
    std::unique_ptr<juce::Drawable> icon;
    juce::Font labelFont { juce::FontOptions {} };
    bool labelShown { true };
    bool dotted { false };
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
     * whose target calls one of the five below (the detail panel's command is the window's own). Call once the
     * commands are registered and have a target: a button whose command has none is disabled.
     */
    void bindCommands ();

    /// Asked for by the button beside the chip, which is there while a saved capture is viewed: what closes it.
    std::function<void ()> onClose;

    /// What five of the buttons do, for their commands.
    void closeSavedCapture ();
    void saveCapture ();
    void togglePause ();
    void clearCapture ();
    void toggleSettings ();

    void dismissSettings ();
    /// Whether the settings panel is open, or opening.
    bool settingsOpen () const { return settingsShown; }
    /// The button that opens the settings panel.
    juce::Component& settingsButton () { return filterButton; }

    void paint (juce::Graphics& g) override;
    void resized () override;
    /// Draws the icons and the record count in the palette's text colour, and the link in its link colour.
    void lookAndFeelChanged () override;

    static constexpr int kHeight { 32 };

private:
    /// Words the record count: "N records", or "showing N of M records" while a filter is narrowing the list, and
    /// the counts alone where `brief`.
    juce::String recordStatus (bool brief) const;
    /// The same words for these counts.
    juce::String recordStatus (int shown, int total, bool brief) const;
    /// The width this text, and the link while it shows, want between the two groups of buttons.
    int statusWidth (const juce::String& text);
    int linkWidth ();
    /// Places the count and the link, centred between the two groups of buttons.
    void layoutStatus ();
    /// Shows the counts as they now are, laying the buttons out again only if they need more or less room for them.
    void followCounts ();
    /// The counts the buttons leave room for: these, or longer ones once a capture has them.
    std::pair<int, int> reservedCounts () const;
    /// Shows the detail button and its icon as the detail panel is.
    void followDetailPanel ();
    /// Shows the link and the filter button's dot as the filter is, and lays out again.
    void followFilter ();
    /// Shows the pause icon, or the play icon while paused.
    void applyPauseIcon ();
    /// Shows the buttons and the chip as the global pause is, or a saved capture being viewed, whatever changed it.
    void followPause ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeaderView)
    AppContext appContext;
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    /// Held here so that it outlives the buttons bound to it.
    juce::SharedResourcePointer<juce::ApplicationCommandManager> cmdManager;
    /// Not the filter button's toggle state, which a screen reader's toggle flips before the command arrives.
    bool settingsShown { false };
    HeaderButton closeButton { "Close" };
    HeaderButton clearButton { "Clear" };
    HeaderButton saveButton { "Save" };
    HeaderButton pauseButton { "Pause", "Resume" };
    HeaderButton detailButton { "Detail" };
    HeaderButton filterButton { "Filter & Display" };
    RecordingChip recordingChip;
    juce::Label recordStatusLabel;
    /// Where the count and the link go, between the two groups of buttons as last laid out.
    juce::Range<int> statusSpace;
    /// The counts the buttons were last laid out for.
    std::pair<int, int> laidOutCounts;
    juce::HyperlinkButton clearFiltersLink;
    /// The buttons' label font at its preferred size, which layout may bring down to fit.
    juce::Font labelFont { juce::FontOptions {} };
    /// The palette's text colour, which the icons are drawn in.
    juce::Colour iconColor;
};
