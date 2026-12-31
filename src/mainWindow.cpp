// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "mainWindow.h"
#include "MainComponent.h"
#include "model/commands.h"
#include "model/detailChoice.h"
#include "model/persistentContext.h"
#include "utility/systemContrast.h"
#include "view/aboutDialog.h"
#include "view/lookAndFeel.h"
#include "view/zoomHost.h"
#include "model/zoom.h"
#include <juce_core/juce_core.h>

namespace
{
enum class MenuIndex
{
    file = 0,
    edit,
    capture,
    view,
    options,
    help
};

} // namespace

MainWindow::MainWindow (juce::String name, AppContext& theAppContext)
: DocumentWindow (name, juce::Colours::grey, juce::DocumentWindow::allButtons)
, appContext (theAppContext)
, title (name)
, runtimeContext { appContext }
{
    setUsingNativeTitleBar (true);
    auto content  = std::make_unique<MainComponent> (appContext);
    mainComponent = content.get ();
    setContentOwned (new ZoomHost (appContext, std::move (content), kMinWidth), true);

#if JUCE_IOS || JUCE_ANDROID
    setFullScreen (true);
#else
    setResizable (true, true);
    // only the width is limited
    setResizeLimits (kMinWidth, 1, std::numeric_limits<int>::max (), std::numeric_limits<int>::max ());
    centreWithSize (getWidth (), getHeight ());
#endif

    setVisible (true);

    setApplicationCommandManagerToWatch (cmdManager);
    cmdManager->registerAllCommandsForTarget (this);
    // the menu's ticks follow changes made without a command, such as a click on a toolbar button
    mainComponent->onCommandStatusChanged = [this] { cmdManager->commandStatusChanged (); };

    mainComponent->onUnsavedChanged = [this] (bool isUnsaved)
    {
        unsaved = isUnsaved;
        updateTitle ();
    };
    runtimeContext.midiProperties.savedCapture.onPropertyChange ([this] (const juce::Identifier&) { updateTitle (); });
    mainComponent->onOpenCapture = [this] (const scope::SavedCapture& saved, const juce::String& fileName)
    {
        if (onOpenCapture)
            onOpenCapture (saved, fileName);
    };
    mainComponent->onCloseSavedCapture = [this]
    {
        if (onCloseSavedCapture)
            onCloseSavedCapture ();
    };

    juce::KeyPressMappingSet* mappings { cmdManager->getKeyMappings () };
    mappings->resetToDefaultMappings ();
    // TODO: reload user mappings.

    // the window is every command's target wherever the focus is, even while the app is in the background: a
    // toolbar button is disabled while its command has none
    cmdManager->setFirstCommandTarget (this);
    mainComponent->bindCommands ();

#if JUCE_MAC
    // About is in the application menu on macOS, and in Help elsewhere
    juce::PopupMenu applicationMenu;
    applicationMenu.addCommandItem (cmdManager, AppCommands::showAbout);
    setMacMainMenu (this, &applicationMenu);
#else
    setMenuBar (this);
#endif
}

MainWindow::~MainWindow ()
{
    mainComponent->onCommandStatusChanged = nullptr;
    mainComponent->onUnsavedChanged       = nullptr;
    cmdManager->setFirstCommandTarget (nullptr);
#if JUCE_MAC
    setMacMainMenu (nullptr);
#else
    setMenuBar (nullptr);
#endif
}

void MainWindow::updateTitle ()
{
    const auto saved = runtimeContext.midiProperties.savedCapture.get ();
    const auto note  = saved.isNotEmpty () ? saved : juce::String (unsaved ? "Unsaved" : "");
    setName (note.isEmpty () ? title : title + juce::String::fromUTF8 (" \xe2\x80\x94 ") + note);
    // the dot in the close button on macOS
    if (auto* peer = getPeer ())
        peer->setDocumentEditedStatus (unsaved);
}

void MainWindow::closeButtonPressed ()
{
    // This is called when the user tries to close this window. Here, we'll just
    // ask the app to quit when this happens, but you can change this to do
    // whatever you need.
    auto* app = juce::JUCEApplication::getInstance ();
    if (app != nullptr)
        app->systemRequestedQuit ();
}

void MainWindow::requestQuit (std::function<void ()> proceed)
{
    mainComponent->requestQuit (std::move (proceed));
}

void MainWindow::moved ()
{
    PersistentContext pc { appContext };
    pc.windowState = getWindowStateAsString ();
    DocumentWindow::moved ();
}

void MainWindow::resized ()
{
    PersistentContext pc { appContext };
    pc.windowState = getWindowStateAsString ();
    DocumentWindow::resized ();
}
juce::StringArray MainWindow::getMenuBarNames ()
{
    return StringArray { TRANS ("File"), TRANS ("Edit"), TRANS ("Capture"), TRANS ("View"), TRANS ("Options"), TRANS ("Help") };
}
juce::PopupMenu MainWindow::getMenuForIndex (int topLevelMenuIndex, const juce::String& /*menuName*/)
{
    PopupMenu menu;

    switch (static_cast<MenuIndex> (topLevelMenuIndex))
    {
        case MenuIndex::file:
            createFileMenu (menu);
            break;
        case MenuIndex::edit:
            createEditMenu (menu);
            break;
        case MenuIndex::capture:
            createCaptureMenu (menu);
            break;
        case MenuIndex::view:
            createViewMenu (menu);
            break;
        case MenuIndex::options:
            createOptionsMenu (menu);
            break;
        case MenuIndex::help:
            createHelpMenu (menu);
            break;
    }
    return menu;
}
void MainWindow::menuItemSelected (int menuItemID, int topLevelMenuIndex)
{
    // TODO: recent file menu support
    juce::ignoreUnused (menuItemID);
    juce::ignoreUnused (topLevelMenuIndex);
}

juce::TextEditor* MainWindow::focusedEditorSelection ()
{
    auto* editor = dynamic_cast<juce::TextEditor*> (juce::Component::getCurrentlyFocusedComponent ());
    return editor != nullptr && !editor->getHighlightedRegion ().isEmpty () ? editor : nullptr;
}

ApplicationCommandTarget* MainWindow::getNextCommandTarget ()
{
    return findFirstTargetParentComponent ();
}

void MainWindow::getAllCommands (juce::Array<juce::CommandID>& commands)
{
    commands.addArray (
        { AppCommands::zoomIn, AppCommands::zoomOut, AppCommands::actualSize, AppCommands::incTextHeight,
          AppCommands::decTextHeight, AppCommands::toggleDetailPanel, AppCommands::copy, AppCommands::focusSidebar,
          AppCommands::focusEventList, AppCommands::focusDetailPanel, AppCommands::pauseRecording,
          AppCommands::clearCapture, AppCommands::filterAndDisplay, AppCommands::saveCapture,
          AppCommands::openCapture, AppCommands::closeSavedCapture, AppCommands::showAbout,
          AppCommands::showNotices });
}

void MainWindow::getCommandInfo (juce::CommandID commandID, juce::ApplicationCommandInfo& result)
{
    PersistentContext pc { appContext };
    const float textHeight = pc.eventViewContext.textHeight.get ();
    const int zoomPercent  = zoom::nearestStep (pc.zoomPercent.get ());
    // Text size keeps the zoom keys with Option (Alt) added; the plain ones belong to zoom.
    constexpr auto textSizeModifiers = juce::ModifierKeys::commandModifier | juce::ModifierKeys::altModifier;

    switch (commandID)
    {
        case AppCommands::zoomIn:
            result.setInfo ("Zoom In", "Draw the whole window larger", "View", 0);
            result.setActive (zoomPercent < zoom::steps.back ());
            result.addDefaultKeypress ('=', juce::ModifierKeys::commandModifier);
            break;
        case AppCommands::zoomOut:
            result.setInfo ("Zoom Out", "Draw the whole window smaller", "View", 0);
            result.setActive (zoomPercent > zoom::actualSize);
            result.addDefaultKeypress ('-', juce::ModifierKeys::commandModifier);
            break;
        case AppCommands::actualSize:
            result.setInfo ("Actual Size", "Draw the whole window at 100 %", "View", 0);
            result.setActive (zoomPercent != zoom::actualSize);
            result.addDefaultKeypress ('0', juce::ModifierKeys::commandModifier);
            break;
        case AppCommands::incTextHeight:
            result.setInfo ("Larger Text", "Increase text size", "View", 0);
            result.setActive (textHeight < 24.f);
            result.addDefaultKeypress ('=', textSizeModifiers);
            break;
        case AppCommands::decTextHeight:
            result.setInfo ("Smaller Text", "Decrease text size", "View", 0);
            result.setActive (textHeight > 8.f);
            result.addDefaultKeypress ('-', textSizeModifiers);
            break;
        case AppCommands::toggleDetailPanel:
            result.setInfo ("Detail Panel", "Show or hide the detail panel", "View", 0);
            result.setTicked (pc.detailPanelVisible.get ());
            result.addDefaultKeypress ('i', juce::ModifierKeys::commandModifier);
            break;
        case AppCommands::focusSidebar:
            result.setInfo ("Go to Endpoints", "Move the keyboard focus to the sidebar", "View", 0);
            result.addDefaultKeypress ('1', juce::ModifierKeys::commandModifier);
            break;
        case AppCommands::focusEventList:
            result.setInfo ("Go to Event List", "Move the keyboard focus to the event list", "View", 0);
            result.addDefaultKeypress ('2', juce::ModifierKeys::commandModifier);
            break;
        case AppCommands::focusDetailPanel:
            result.setInfo ("Go to Detail Panel", "Move the keyboard focus to the detail panel", "View", 0);
            result.setActive (pc.detailPanelVisible.get ());
            result.addDefaultKeypress ('3', juce::ModifierKeys::commandModifier);
            break;
        case AppCommands::copy:
            result.setInfo ("Copy", "Copy the selected text", "Edit", 0);
            result.setActive (focusedEditorSelection () != nullptr);
            result.addDefaultKeypress ('c', juce::ModifierKeys::commandModifier);
            break;
        case AppCommands::showAbout:
            result.setInfo ("About " + title, "Show the version and copyright", "Help", 0);
            break;
        case AppCommands::showNotices:
            result.setInfo ("Third-Party Notices", "Open the licences of the software, fonts and icons the app includes",
                            "Help", 0);
            break;
        default:
            mainComponent->getCommandInfo (commandID, result);
            break;
    }
}

bool MainWindow::perform (const juce::ApplicationCommandTarget::InvocationInfo& info)
{
    PersistentContext pc { appContext };
    const float current = pc.eventViewContext.textHeight.get ();

    switch (info.commandID)
    {
        case AppCommands::zoomIn:
            pc.zoomPercent = zoom::zoomedIn (zoom::nearestStep (pc.zoomPercent.get ()));
            return true;
        case AppCommands::zoomOut:
            pc.zoomPercent = zoom::zoomedOut (zoom::nearestStep (pc.zoomPercent.get ()));
            return true;
        case AppCommands::actualSize:
            pc.zoomPercent = zoom::actualSize;
            return true;
        case AppCommands::incTextHeight:
            pc.eventViewContext.textHeight = current + 1.f;
            return true;
        case AppCommands::decTextHeight:
            pc.eventViewContext.textHeight = current - 1.f;
            return true;
        case AppCommands::toggleDetailPanel:
            DetailChoice { appContext }.toggleVisible ();
            return true;
        case AppCommands::focusSidebar:
            return mainComponent->focusArea (MainComponent::Area::sidebar);
        case AppCommands::focusEventList:
            return mainComponent->focusArea (MainComponent::Area::eventList);
        case AppCommands::focusDetailPanel:
            return mainComponent->focusArea (MainComponent::Area::detailPanel);
        case AppCommands::copy:
            if (auto* editor = focusedEditorSelection ())
                editor->copyToClipboard ();
            return true;
        case AppCommands::showAbout:
            aboutDialog::show (*this);
            return true;
        case AppCommands::showNotices:
            aboutDialog::openNotices ();
            return true;
        default:
            return mainComponent->perform (info.commandID,
                                           info.invocationMethod == InvocationInfo::fromButton);
    }
}

void MainWindow::createFileMenu (juce::PopupMenu& menu)
{
    menu.addCommandItem (cmdManager, AppCommands::openCapture);
    menu.addCommandItem (cmdManager, AppCommands::closeSavedCapture);
    menu.addSeparator ();
    menu.addCommandItem (cmdManager, AppCommands::saveCapture);
}

void MainWindow::createEditMenu (juce::PopupMenu& menu)
{
    menu.addCommandItem (cmdManager, AppCommands::copy);
}

void MainWindow::createCaptureMenu (juce::PopupMenu& menu)
{
    menu.addCommandItem (cmdManager, AppCommands::pauseRecording);
    menu.addCommandItem (cmdManager, AppCommands::clearCapture);
}

void MainWindow::createViewMenu (juce::PopupMenu& menu)
{
    menu.addCommandItem (cmdManager, AppCommands::zoomIn);
    menu.addCommandItem (cmdManager, AppCommands::zoomOut);
    menu.addCommandItem (cmdManager, AppCommands::actualSize);
    menu.addSeparator ();
    menu.addCommandItem (cmdManager, AppCommands::incTextHeight);
    menu.addCommandItem (cmdManager, AppCommands::decTextHeight);
    menu.addSeparator ();
    menu.addCommandItem (cmdManager, AppCommands::toggleDetailPanel);
    menu.addCommandItem (cmdManager, AppCommands::filterAndDisplay);
    menu.addSeparator ();
    menu.addCommandItem (cmdManager, AppCommands::focusSidebar);
    menu.addCommandItem (cmdManager, AppCommands::focusEventList);
    menu.addCommandItem (cmdManager, AppCommands::focusDetailPanel);

    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    menu.addSeparator ();
    menu.addSubMenu (TRANS ("Palette"), createPaletteMenu (*laf));
    menu.addSubMenu (TRANS ("Appearance"), createAppearanceMenu (*laf));
}

juce::PopupMenu MainWindow::createPaletteMenu (_10PinLookAndFeel& laf)
{
    // built each time the View menu opens, so a palette file added since shows
    juce::PopupMenu menu;
    const auto& shown = laf.getShownPaletteName ();
    const auto addPalette = [&] (const juce::String& name)
    {
        // the palette shown in place of the chosen one says why
        const bool overriding = name == shown && laf.isContrastOverridden ();
        const auto text       = overriding ? name + " (" + systemContrast::settingName () + ")" : name;
        menu.addItem (text, true, name == shown, [&laf, name] { laf.choosePalette (name); });
    };

    for (const auto* builtIn : PaletteSpec::builtIns ())
        addPalette (builtIn->name);
    menu.addSeparator ();
    for (const auto& entry : laf.getPaletteLibrary ().scan ())
        addPalette (entry.name);
    menu.addSeparator ();
    menu.addItem (TRANS ("Show Palettes Folder"), [&laf] { laf.getPaletteLibrary ().revealFolder (); });
    menu.addItem (TRANS ("Save Default Palette as File"),
                  [&laf]
                  {
                      const auto& library = laf.getPaletteLibrary ();
                      if (const auto saved = library.saveDefaultCopy (); saved.failed ())
                      {
                          WARN_ ("Couldn't save the Default palette: " + saved.getErrorMessage ());
                          juce::NativeMessageBox::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon,
                                                                  TRANS ("Save Default Palette as File"),
                                                                  saved.getErrorMessage ());
                          return;
                      }
                      library.revealDefaultCopy ();
                  });
    return menu;
}

juce::PopupMenu MainWindow::createAppearanceMenu (_10PinLookAndFeel& laf)
{
    juce::PopupMenu menu;
    for (auto appearance : { Appearance::matchSystem, Appearance::light, Appearance::dark })
        menu.addItem (getAppearanceName (appearance), true, laf.getAppearance () == appearance,
                      [&laf, appearance] { laf.chooseAppearance (appearance); });
    return menu;
}

void MainWindow::createOptionsMenu (juce::PopupMenu& menu)
{
    // not a copy of the context: on macOS a menu's old items can outlive the app's shutdown, and would keep every tree
    const juce::Component::SafePointer<MainWindow> safe { this };
    const bool asking = PersistentContext { appContext }.askToSaveOnQuit.get ();
    menu.addItem (TRANS ("Ask to Save When Quitting"), true, asking,
                  [safe, asking]
                  {
                      if (safe != nullptr)
                          PersistentContext { safe->appContext }.askToSaveOnQuit = !asking;
                  });
    const bool askingOnClear = PersistentContext { appContext }.askToSaveOnClear.get ();
    menu.addItem (TRANS ("Ask to Save When Clearing"), true, askingOnClear,
                  [safe, askingOnClear]
                  {
                      if (safe != nullptr)
                          PersistentContext { safe->appContext }.askToSaveOnClear = !askingOnClear;
                  });
}

void MainWindow::createHelpMenu (PopupMenu& menu)
{
    menu.addCommandItem (cmdManager, AppCommands::showNotices);
#if !JUCE_MAC
    menu.addSeparator ();
    menu.addCommandItem (cmdManager, AppCommands::showAbout);
#endif
}
