// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include "midi/capture/savedCapture.h"
#include "model/appContext.h"
#include "model/runtimeContext.h"

class MainComponent;
class _10PinLookAndFeel;

//==============================================================================
/*
    This class implements the desktop window that contains an instance of
    our MainComponent class.
*/
class MainWindow final : public juce::DocumentWindow,
                         public juce::ApplicationCommandTarget,
                         public juce::MenuBarModel
{
public:
    explicit MainWindow (juce::String name, AppContext& theAppContext);
    ~MainWindow () override;

    void closeButtonPressed () override;

    /// Calls \c proceed when the app may quit, which may first ask about an unsaved capture.
    void requestQuit (std::function<void ()> proceed);

    /// What shows a saved capture in place of the current one, given the name of its file, and what goes back to live.
    std::function<void (const scope::SavedCapture&, const juce::String&)> onOpenCapture;
    std::function<void ()> onCloseSavedCapture;

    static constexpr int kMinWidth { 600 };

    /**
     * @name MenuBarModel overrides.
     */
    ///@{
    juce::StringArray getMenuBarNames () override;
    juce::PopupMenu getMenuForIndex (int topLevelMenuIndex, const juce::String& menuName) override;
    void menuItemSelected (int menuItemID, int topLevelMenuIndex) override;
    ///@}

    /**
     * @name ApplicationCommandTarget overrides.
     */
    ///@{
    ApplicationCommandTarget* getNextCommandTarget () override;
    void getAllCommands (Array<CommandID>& commands) override;
    void getCommandInfo (CommandID commandID, ApplicationCommandInfo& result) override;
    bool perform (const InvocationInfo& info) override;
    ///@}

    /* Note: Be careful if you override any DocumentWindow methods - the base
       class uses a lot of them, so by overriding you might break its functionality.
       It's best to do all your work in your content component instead, but if
       you really have to override any DocumentWindow methods, make sure your
       subclass also calls the superclass's method.
    */
    void moved () override;

    void resized () override;

private:
    /// The text editor with the keyboard focus, if it has text selected; what Edit > Copy copies from.
    static juce::TextEditor* focusedEditorSelection ();
    void createFileMenu (PopupMenu& menu);
    void createEditMenu (PopupMenu& menu);
    void createCaptureMenu (PopupMenu& menu);
    void createViewMenu (PopupMenu& menu);
    /// View > Palette: the palettes there are, and the palettes folder.
    juce::PopupMenu createPaletteMenu (_10PinLookAndFeel& laf);
    /// View > Appearance: Match System, Light, Dark.
    juce::PopupMenu createAppearanceMenu (_10PinLookAndFeel& laf);
    void createOptionsMenu (PopupMenu& menu);
    void createHelpMenu (PopupMenu& menu);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainWindow)
    AppContext appContext;
    /// Shows the app's name, with the saved capture being viewed or the mark of an unsaved one.
    void updateTitle ();
    /// The app's name.
    const juce::String title;
    /// Hears a saved capture opened and closed.
    RuntimeContext runtimeContext;
    bool unsaved { false };
    /// The window's content, which the area shortcuts move the focus in; owned through the ZoomHost.
    MainComponent* mainComponent { nullptr };
    juce::SharedResourcePointer<juce::ApplicationCommandManager> cmdManager;
};
