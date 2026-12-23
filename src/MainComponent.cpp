// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "MainComponent.h"
#include "model/commands.h"
#include "model/persistentContext.h"

static constexpr int kSettingsAnimId { 1 };

//==============================================================================
MainComponent::MainComponent (AppContext& theAppContext)
: appContext (theAppContext)
, persistentContext { theAppContext }
, runtimeContext { theAppContext }
, captureDialogs { *this }
, captureGuard { appContext, captureDialogs.functions () }
, animator { std::make_unique<friz::DisplaySyncController> (this) }
, headerView { theAppContext }
, dataViewHeader { theAppContext }
, dataView { theAppContext }
, deviceView { theAppContext }
, condenseAllButton { theAppContext }
, detailPanel { theAppContext }
, settingsView { theAppContext }
, sidebarResizer { runtimeContext.sidebarWidth, persistentContext.sidebarWidth, persistentContext.dragging,
                   ResizeHandle::LinePosition::right }
, col1Resizer { runtimeContext.col1Width, persistentContext.eventViewContext.col1Width, persistentContext.dragging }
, col2Resizer { runtimeContext.col2Width, persistentContext.eventViewContext.col2Width, persistentContext.dragging }
, col3Resizer { runtimeContext.col3Width, persistentContext.eventViewContext.col3Width, persistentContext.dragging }
, panelDivider { runtimeContext.detailPanelHeight, persistentContext.detailPanelHeight, persistentContext.dragging }
{
    headerView.onSave  = [this] { captureGuard.save (); };
    headerView.onClear = [this] { captureGuard.clear (); };
    headerView.onClose = [this]
    {
        if (onCloseSavedCapture)
            onCloseSavedCapture ();
    };
    captureGuard.onOpen = [this] (const scope::SavedCapture& saved, const juce::String& name)
    {
        if (onOpenCapture)
            onOpenCapture (saved, name);
    };
    captureGuard.onUnsavedChanged = [this] (bool unsaved)
    {
        if (onUnsavedChanged)
            onUnsavedChanged (unsaved);
    };
    captureGuard.onSaveAvailabilityChanged = [this] { commandStatusChanged (); };
    // Seed runtime context and register listener before setSize so the first
    // resized() call uses the persisted sidebar width, not the default.
    runtimeContext.sidebarWidth = persistentContext.sidebarWidth.get ();
    runtimeContext.sidebarWidth.onPropertyChange ([this] (const juce::Identifier&) { resized (); });

    headerView.onSettingsToggled = [this] (bool show)
    {
        const float startVal = runtimeContext.settingsPos;
        const float endVal   = show ? 1.f : 0.f;

        animator.cancelAnimation (kSettingsAnimId, false);

        auto anim = friz::makeAnimation<friz::Parametric> (
            kSettingsAnimId, startVal, endVal, 250,
            friz::Parametric::CurveType::kEaseInOutCubic);

        anim->onUpdate ([this] (int, const std::array<float, 1>& vals)
        {
            runtimeContext.settingsPos = vals[0];
        });

        animator.addAnimation (std::move (anim));
        // shown from the start, so it can take the focus before it has slid into sight
        settingsViewport.setVisible (show || runtimeContext.settingsPos.get () > 0.f);
        focusBeforeSettings = nullptr;
        commandStatusChanged ();
    };
    runtimeContext.midiProperties.pause.onPropertyChange (
        [this] (const juce::Identifier&) { commandStatusChanged (); });
    runtimeContext.midiProperties.savedCapture.onPropertyChange (
        [this] (const juce::Identifier&) { commandStatusChanged (); });

    dataView.onDismissSettings = [this] () { headerView.dismissSettings (); };

    settingsViewport.setViewedComponent (&settingsView, false);
    settingsViewport.setScrollBarsShown (true, false);
    // its toggles are the Tab stops, not the viewport round them
    settingsViewport.setWantsKeyboardFocus (false);
    runtimeContext.settingsPos.onPropertyChange ([this] (const juce::Identifier&) { resized (); });

    addAndMakeVisible (headerView);
    addAndMakeVisible (dataViewHeader);
    addAndMakeVisible (deviceView);
    addAndMakeVisible (condenseAllButton);
    addAndMakeVisible (dataView);
    // Resizers added last so they sit above all content including the header row.
    sidebarResizer.setHeaderHeight (DataViewHeader::kHeaderHeight);
    col1Resizer.setHeaderHeight (DataViewHeader::kHeaderHeight);
    col2Resizer.setHeaderHeight (DataViewHeader::kHeaderHeight);
    col3Resizer.setHeaderHeight (DataViewHeader::kHeaderHeight);
    addAndMakeVisible (sidebarResizer);
    addAndMakeVisible (col1Resizer);
    addAndMakeVisible (col2Resizer);
    addAndMakeVisible (col3Resizer);
    addChildComponent (detailPanel);
    addChildComponent (panelDivider);
    addAndMakeVisible (settingsViewport);

    // Tab, and a screen reader, go through the areas in reading order: the toolbar, the settings panel it opens,
    // their header's button and the endpoints, the event list's column titles and then the list, the detail panel.
    // Tab stays in the window.
    setFocusContainerType (FocusContainerType::keyboardFocusContainer);
    int order = 0;
    for (auto* area : std::initializer_list<juce::Component*> { &headerView, &settingsViewport, &condenseAllButton,
                                                                &deviceView,
                                                                &dataViewHeader, &dataView, &detailPanel })
        area->setExplicitFocusOrder (++order);
    focusRing = std::make_unique<FocusRing> (*this);

    runtimeContext.detailPanelHeight = persistentContext.detailPanelHeight.get ();
    runtimeContext.detailPanelHeight.onPropertyChange ([this] (const juce::Identifier&) { resized (); });
    persistentContext.detailPanelVisible.onPropertyChange ([this] (const juce::Identifier&) { updateDetailPanelVisibility (); });
    panelDivider.onDragStart = [this] { return maxDetailPanelHeight (); };
    updateDetailPanelVisibility ();

    runtimeContext.col1Width.onPropertyChange ([this] (const juce::Identifier&) { resized (); });
    runtimeContext.col2Width.onPropertyChange ([this] (const juce::Identifier&) { resized (); });
    runtimeContext.col3Width.onPropertyChange ([this] (const juce::Identifier&) { resized (); });
    persistentContext.eventViewContext.textHeight.onPropertyChange (
        [this] (const juce::Identifier&) { sendLookAndFeelChange (); });
    col1Resizer.onDragStart = [this] { return startColumnDrag (&rowLayout::Columns::time); };
    col2Resizer.onDragStart = [this] { return startColumnDrag (&rowLayout::Columns::endpoint); };
    col3Resizer.onDragStart = [this] { return startColumnDrag (&rowLayout::Columns::event); };

    setSize (600, 400);
}

void MainComponent::paint (juce::Graphics&) {}

void MainComponent::getCommandInfo (juce::CommandID commandID, juce::ApplicationCommandInfo& result)
{
    constexpr auto command = juce::ModifierKeys::commandModifier;
    // there is nothing to record, clear or save in a saved capture
    const bool viewing = runtimeContext.midiProperties.isViewing ();
    switch (commandID)
    {
        case AppCommands::saveCapture:
            result.setInfo ("Save Capture...", "Save the capture", "File", 0);
            result.addDefaultKeypress ('s', command);
            result.setActive (captureGuard.hasSomethingToSave ());
            break;
        case AppCommands::openCapture:
            result.setInfo ("Open Capture...", "Open a saved capture", "File", 0);
            result.addDefaultKeypress ('o', command);
            break;
        case AppCommands::closeSavedCapture:
            result.setInfo ("Close Saved Capture", "Close the saved capture and go back to recording", "File", 0);
            result.setActive (viewing);
            break;
        case AppCommands::pauseRecording:
            // the description is the pause button's tooltip, so it says what a click would do
            result.setInfo ("Pause Recording",
                            runtimeContext.midiProperties.pause.get () ? "Resume recording" : "Pause recording",
                            "Capture", 0);
            result.setTicked (runtimeContext.midiProperties.pause.get ());
            result.addDefaultKeypress ('p', command);
            result.setActive (!viewing);
            break;
        case AppCommands::clearCapture:
            result.setInfo ("Clear Capture", "Clear the capture", "Capture", 0);
            result.addDefaultKeypress ('k', command);
            result.setActive (!viewing);
            break;
        case AppCommands::filterAndDisplay:
            result.setInfo ("Filter & Display", "Display and filter settings", "View", 0);
            result.setTicked (headerView.settingsOpen ());
            result.addDefaultKeypress ('f', command | juce::ModifierKeys::shiftModifier);
            break;
        default:
            break;
    }
}

bool MainComponent::perform (juce::CommandID commandID, bool fromButton)
{
    switch (commandID)
    {
        case AppCommands::saveCapture: headerView.saveCapture (); return true;
        case AppCommands::openCapture: captureGuard.open (); return true;
        case AppCommands::closeSavedCapture: headerView.closeSavedCapture (); return true;
        case AppCommands::pauseRecording: headerView.togglePause (); return true;
        case AppCommands::clearCapture: headerView.clearCapture (); return true;
        case AppCommands::filterAndDisplay:
            if (fromButton)
                headerView.toggleSettings ();
            else
                toggleSettingsByCommand ();
            return true;
        default: return false;
    }
}

void MainComponent::toggleSettingsByCommand ()
{
    auto* focused        = keyboardFocus.get ();
    const bool wasInside = focused != nullptr && settingsViewport.isParentOf (focused);
    // closing forgets it, so take it first
    juce::Component::SafePointer<juce::Component> before { focusBeforeSettings };

    headerView.toggleSettings ();

    if (headerView.settingsOpen ())
    {
        focusBeforeSettings = focused;
        if (auto* first = juce::KeyboardFocusTraverser ().getDefaultComponent (&settingsView))
        {
            focusRing->useKeyboard ();
            keyboardFocus.give (*first);
        }
    }
    else if (wasInside)
    {
        focusRing->useKeyboard ();
        keyboardFocus.give (canReturnFocusTo (before) ? *before : headerView.settingsButton ());
    }
}

bool MainComponent::canReturnFocusTo (juce::Component* component) const
{
    if (component == nullptr || !isParentOf (component) || !component->isEnabled ())
        return false;
    for (auto* c = component; c != this; c = c->getParentComponent ())
        if (!c->isVisible ())
            return false;
    return true;
}

void MainComponent::commandStatusChanged ()
{
    if (onCommandStatusChanged)
        onCommandStatusChanged ();
}

juce::Component* MainComponent::focusTarget (Area area)
{
    juce::KeyboardFocusTraverser traverser;
    switch (area)
    {
        case Area::sidebar:
            if (auto* first = traverser.getDefaultComponent (&deviceView))
                return first;
            return traverser.getDefaultComponent (&headerView);
        case Area::eventList: return traverser.getDefaultComponent (&dataView);
        case Area::detailPanel:
            return detailPanel.isVisible () ? traverser.getDefaultComponent (&detailPanel) : nullptr;
    }
    return nullptr;
}

bool MainComponent::focusArea (Area area)
{
    auto* target = focusTarget (area);
    if (target == nullptr)
        return false;
    focusRing->useKeyboard ();
    target->grabKeyboardFocus ();
    return true;
}

bool MainComponent::keyPressed (const juce::KeyPress& key)
{
    // reached when nothing focused uses Escape itself (the event list does while a row is selected)
    if (key == juce::KeyPress::escapeKey && headerView.settingsOpen ())
    {
        const bool focusInSettings = settingsViewport.hasKeyboardFocus (true);
        headerView.dismissSettings ();
        if (focusInSettings)
            headerView.settingsButton ().grabKeyboardFocus ();
        return true;
    }
    return false;
}

void MainComponent::updateDetailPanelVisibility ()
{
    const bool show = persistentContext.detailPanelVisible.get ();
    detailPanel.setVisible (show);
    panelDivider.setVisible (show);
    resized ();
}

int MainComponent::maxDetailPanelHeight () const
{
    // leave the event list its header's worth of room, at least
    constexpr int minEventListHeight = 80;
    const int available = getHeight () - HeaderView::kHeight - DataViewHeader::kHeaderHeight - PanelDivider::kThickness;
    return juce::jmax (60, available - minEventListHeight);
}

int MainComponent::listAreaWidth ()
{
    return getWidth () - runtimeContext.sidebarWidth;
}

rowLayout::Columns MainComponent::drawnColumns ()
{
    return rowLayout::Columns::drawn (runtimeContext, listAreaWidth (), getLookAndFeel ());
}

int MainComponent::startColumnDrag (int rowLayout::Columns::* column)
{
    const auto drawn = drawnColumns ();
    auto& saved      = persistentContext.eventViewContext;

    runtimeContext.col1Width = drawn.time;
    saved.col1Width          = drawn.time;
    runtimeContext.col2Width = drawn.endpoint;
    saved.col2Width          = drawn.endpoint;
    runtimeContext.col3Width = drawn.event;
    saved.col3Width          = drawn.event;

    return drawn.*column + drawn.dragSlack (rowLayout::listWidth (listAreaWidth (), getLookAndFeel ()));
}

void MainComponent::resized ()
{
    auto bounds = getLocalBounds ();
    headerView.setBounds (bounds.removeFromTop (HeaderView::kHeight));
    dataViewHeader.setBounds (bounds.removeFromTop (DataViewHeader::kHeaderHeight));
    deviceView.setBounds (bounds.removeFromLeft (runtimeContext.sidebarWidth));
    // at the right of the header above the sidebar, clear of the sidebar's resizer
    condenseAllButton.setBounds (juce::Rectangle<int> (0, dataViewHeader.getY (),
                                                       runtimeContext.sidebarWidth - rowLayout::dividerWidth,
                                                       dataViewHeader.getHeight ())
                                     .removeFromRight (PanelIconButton::kSize)
                                     .withSizeKeepingCentre (PanelIconButton::kSize, PanelIconButton::kSize));
    if (detailPanel.isVisible ())
    {
        const int panelHeight = juce::jlimit (60, maxDetailPanelHeight (), runtimeContext.detailPanelHeight.get ());
        detailPanel.setBounds (bounds.removeFromBottom (panelHeight));
        panelDivider.setBounds (bounds.removeFromBottom (PanelDivider::kThickness));
    }
    dataView.setBounds (bounds);

    // Position resizers spanning from the top of the DataViewHeader to the
    // bottom of the window, centred on each column boundary.
    constexpr int dividerW = rowLayout::dividerWidth;
    const int sidebarW     = runtimeContext.sidebarWidth;
    const auto columns     = drawnColumns ();
    const int handleY      = HeaderView::kHeight;
    // the column resizers only cross the event list; the sidebar's goes to the bottom of the window
    const int handleH      = getHeight () - handleY;
    const int columnHandleH = dataView.getBottom () - handleY;
    sidebarResizer.setBounds (sidebarW - dividerW, handleY, dividerW, handleH);

    // Settings panel: centered over the DataView area, slides in from above.
    const float settingsPos  = runtimeContext.settingsPos;
    const int dataViewY      = HeaderView::kHeight + DataViewHeader::kHeaderHeight;
    const int dataViewW      = getWidth () - sidebarW;
    const int dataViewH      = getHeight () - dataViewY;
    settingsView.setAvailableWidth (dataViewW); // picks one or two columns and sizes the panel
    const int settingsH      = juce::jmin (settingsView.getHeight (), dataViewH);
    const int settingsW      = settingsViewport.widthFor (settingsView, settingsH);
    const int settingsX      = sidebarW + (dataViewW - settingsW) / 2;
    const int settingsY      = juce::roundToInt (settingsPos * (float) (settingsH + dataViewY)) - settingsH;
    settingsViewport.setBounds (settingsX, settingsY, settingsW, settingsH);
    // a closed panel is out of sight above the list; Tab and a screen reader pass it by
    settingsViewport.setVisible (settingsPos > 0.f || headerView.settingsOpen ());
    const int handleOrigin = sidebarW - dividerW / 2;
    col1Resizer.setBounds (handleOrigin + columns.timeDividerX (), handleY, dividerW, columnHandleH);
    col2Resizer.setBounds (handleOrigin + columns.endpointDividerX (), handleY, dividerW, columnHandleH);
    col3Resizer.setBounds (handleOrigin + columns.eventDividerX (), handleY, dividerW, columnHandleH);
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "view/endpointView.h"
#include "view/lookAndFeel.h"
#include "test/test_MainComponent.inl"
#endif
