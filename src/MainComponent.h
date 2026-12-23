// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

// CMake builds don't use an AppConfig.h, so it's safe to include juce module headers
// directly. If you need to remain compatible with Projucer-generated builds, and
// have called `juce_generate_juce_header(<thisTarget>)` in your CMakeLists.txt,
// you could `#include <JuceHeader.h>` here instead, to make all your module headers visible.
#include <juce_gui_extra/juce_gui_extra.h>

#include "controller/captureGuard.h"
#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"
#include "view/accessibleItem.h"
#include "view/captureDialogs.h"
#include "view/dataView.h"
#include "view/dataViewHeader.h"
#include "view/detailPanel.h"
#include "view/focusRing.h"
#include "view/condenseAllButton.h"
#include "view/deviceView.h"
#include "view/eventListSettingsView.h"
#include "view/headerView.h"
#include "view/panelDivider.h"
#include "view/resizeHandle.h"
#include "view/rowLayout.h"

//==============================================================================
/*
    This component lives inside our window, and this is where you should put all
    your controls and content.
*/
class MainComponent final : public juce::Component
{
public:
    //==============================================================================
    MainComponent (AppContext& theAppContext);

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized () override;
    /// The parts of the window the area shortcuts move the keyboard focus to.
    enum class Area
    {
        sidebar,
        eventList,
        detailPanel,
    };
    /// What the shortcut for \c area gives the focus to: the first endpoint (the toolbar's first control when
    /// there are none), the event list, the detail panel's first control. None for a hidden detail panel.
    juce::Component* focusTarget (Area area);
    /// Moves the keyboard focus to \c area, and shows the focus outline there; false when it has no target.
    bool focusArea (Area area);

    /// Describes the commands that do what the toolbar's buttons do; leaves \c result alone for any other.
    void getCommandInfo (juce::CommandID commandID, juce::ApplicationCommandInfo& result);
    /// Runs one of those commands; false for any other. \c fromButton is a click on its toolbar button, which
    /// leaves the keyboard focus where it is.
    bool perform (juce::CommandID commandID, bool fromButton = false);
    /// Binds the toolbar's buttons to their commands, once those are registered and have a target.
    void bindCommands () { headerView.bindCommands (); }
    /// Where the keyboard focus is, and how a command moves it; tests stand in for both.
    struct KeyboardFocus
    {
        std::function<juce::Component*()> get { [] { return juce::Component::getCurrentlyFocusedComponent (); } };
        std::function<void (juce::Component&)> give { [] (juce::Component& c) { c.grabKeyboardFocus (); } };
    };
    KeyboardFocus keyboardFocus;

    /// Calls \c proceed when the app may quit, which may first ask about an unsaved capture.
    void requestQuit (std::function<void ()> proceed) { captureGuard.quit (std::move (proceed)); }
    /// Called with a saved capture to show in place of the current one, and the name of its file.
    std::function<void (const scope::SavedCapture&, const juce::String&)> onOpenCapture;
    /// Called to go back from a saved capture to live.
    std::function<void ()> onCloseSavedCapture;

    /// Called when the capture gains unsaved packets, or has none any more.
    std::function<void (bool)> onUnsavedChanged;

    /// Called when a command's ticked state may have changed, however it changed.
    std::function<void ()> onCommandStatusChanged;

    /// Escape closes the settings panel.
    bool keyPressed (const juce::KeyPress& key) override;
    /// Only holds the areas: a screen reader finds them, each named, directly in the window.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

private:
    //==============================================================================
    void commandStatusChanged ();
    /// Opens or closes the settings panel for its command, moving the focus into it and back out.
    void toggleSettingsByCommand ();
    /// Whether the focus can go back to \c component: it is still in the window, and shown.
    bool canReturnFocusTo (juce::Component* component) const;
    /// What had the focus when a command last opened the settings panel.
    juce::Component::SafePointer<juce::Component> focusBeforeSettings;
    /// The width of the area right of the sidebar, which holds the event list.
    int listAreaWidth ();
    /// The column widths the event list draws.
    rowLayout::Columns drawnColumns ();
    /// Saves the drawn widths as a column drag starts; returns the widest the dragged column may become.
    int startColumnDrag (int rowLayout::Columns::* column);
    /// Shows or hides the detail panel and its divider as the saved setting says.
    void updateDetailPanelVisibility ();
    /// The tallest the detail panel may be dragged: the event list keeps some room.
    int maxDetailPanelHeight () const;

    AppContext appContext;
    PersistentContext persistentContext;
    RuntimeContext runtimeContext;
    friz::Animator animator;
    CaptureDialogs captureDialogs;
    CaptureGuard captureGuard;
    HeaderView headerView;
    DataViewHeader dataViewHeader;
    DataView dataView;
    DeviceView deviceView;
    /// At the end of the "Endpoints" header, an area of its own so that Tab reaches it ahead of the cards.
    CondenseAllButton condenseAllButton;
    DetailPanel detailPanel;
    EventListSettingsView settingsView;
    EventListSettingsViewport settingsViewport;
    ResizeHandle sidebarResizer;
    ResizeHandle col1Resizer;
    ResizeHandle col2Resizer;
    ResizeHandle col3Resizer;
    PanelDivider panelDivider;
    /// Made last, so it is drawn over everything else.
    std::unique_ptr<FocusRing> focusRing;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
