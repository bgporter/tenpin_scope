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

#include "devicePanel.h"

#include "deviceInfoText.h"
#include "lookAndFeel.h"

namespace
{
/// The column widths of a table kind, as saved: dragging them saves them again once the drag ends.
std::shared_ptr<ColumnSet> persistedColumns (std::vector<ColumnSet::Spec> specs, cello::Value<juce::String>& saved,
                                             cello::Value<bool>& dragging)
{
    auto set = std::make_shared<ColumnSet> (std::move (specs));
    set->restore (saved.get ());
    set->onCommit   = [&saved] (const juce::String& widths) { saved = widths; };
    set->onDragging = [&dragging] (bool isDragging) { dragging = isDragging; };
    return set;
}
} // namespace

DevicePanel::DevicePanel (AppContext& theAppContext)
: appContext { theAppContext }
, runtimeContext { appContext }
, persistentContext { appContext }
, closeButton { appContext }
, infoColumns { persistedColumns (EndpointInfoView::columnSpecs (), persistentContext.functionBlockColumns,
                                  persistentContext.dragging) }
, profileColumns { persistedColumns (ProfilesView::columnSpecs (), persistentContext.profileColumns,
                                     persistentContext.dragging) }
, infoView { infoColumns }
, profilesView { profileColumns }
{
    // a column dragged wider can make a table wider than the panel, which then scrolls
    infoView.onColumnsChanged    = [this] { layoutBody (); };
    profilesView.onColumnsChanged = [this] { layoutBody (); };
    addAndMakeVisible (closeButton);
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);
    specProblemsLabel.setJustificationType (juce::Justification::centredRight);
    specProblemsLabel.setAccessible (false);
    specProblemsLabel.setTooltip ("Ways the device's Property Exchange messages break the MIDI specs: see the Properties tab");
    addChildComponent (specProblemsLabel);
    addChildComponent (statusLabel);

    // The tabs are in the order of devicePanelTab's values; a tab joins this row when it is built.
    SegmentButton* const tabs[] { &endpointTab, &profilesTab, &propertiesTab };
    for (size_t i = 0; i < std::size (tabs); ++i)
    {
        auto* tab = tabs[i];
        tab->setClickingTogglesState (true);
        tab->setRadioGroupId (1);
        tab->setConnectedEdges ((i > 0 ? juce::Button::ConnectedOnLeft : 0)
                                | (i + 1 < std::size (tabs) ? juce::Button::ConnectedOnRight : 0));
        tab->setTitle (tab->getButtonText () + " tab");
        tab->onClick = [this, i]
        {
            persistentContext.devicePanelTab = static_cast<int> (i);
            showTab ();
        };
        addAndMakeVisible (tab);
    }

    refreshButton.setTooltip ("Ask the device about itself again");
    refreshButton.onClick = [this]
    {
        if (device && device->info)
            ++device->info->refresh;
    };
    addAndMakeVisible (refreshButton);

    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);
    // fills the space under the header by itself, so it is not viewed through the viewport
    addChildComponent (propertiesView);
    showTab ();

    runtimeContext.selectedEndpoint.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            update ();
            ensureQueried ();
        });
    // the endpoint list changing can change what the selection is paired with
    runtimeContext.midiProperties.endpoints.onChildAdded = [this] (juce::ValueTree&, int, int) { update (); };
    runtimeContext.midiProperties.endpoints.onChildRemoved = [this] (juce::ValueTree&, int, int) { update (); };
    // what can be asked depends on recording being paused
    runtimeContext.midiProperties.pause.onPropertyChange ([this] (const juce::Identifier&) { triggerAsyncUpdate (); });
    persistentContext.eventViewContext.checkSpecProblems.onPropertyChange (
        [this] (const juce::Identifier&) { triggerAsyncUpdate (); });

    lookAndFeelChanged ();
    update ();
}

void DevicePanel::lookAndFeelChanged ()
{
    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        titleLabel.setFont (laf->getLabelFont ());
        statusLabel.setFont (laf->getValueFont ());
        titleLabel.setColour (juce::Label::textColourId, laf->getPalette ().defaultText.get ());
        statusLabel.setColour (juce::Label::textColourId, laf->getPalette ().secondaryText.get ());
        specProblemsLabel.setFont (laf->getValueFont ());
        specProblemsLabel.setColour (juce::Label::textColourId, laf->getPalette ().warningText.get ());
    }
}

void DevicePanel::paint (juce::Graphics& g)
{
    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        const auto& palette = laf->getPalette ();
        g.fillAll (palette.surfaceMid.get ());
        g.setColour (palette.divider.get ());
        g.drawHorizontalLine (kHeaderHeight - 1, 0.0f, static_cast<float> (getWidth ()));
    }
}

void DevicePanel::paintOverChildren (juce::Graphics& g)
{
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    g.setColour (laf->getPalette ().divider.get ());
    // only between two tabs neither of which is filled
    const std::pair<const SegmentButton*, const SegmentButton*> joins[] { { &endpointTab, &profilesTab },
                                                                          { &profilesTab, &propertiesTab } };
    for (const auto& [left, right] : joins)
        if (!left->getToggleState () && !right->getToggleState ())
            g.fillRect (right->getX (), right->getY () + 5, 1, right->getHeight () - 10);
}

void DevicePanel::resized ()
{
    auto bounds = getLocalBounds ();
    auto header = bounds.removeFromTop (kHeaderHeight).reduced (6, 2);
    closeButton.setBounds (header.removeFromRight (PanelCloseButton::kSize));
    header.removeFromRight (2);
    refreshButton.setBounds (header.removeFromRight (PanelIconButton::kSize));
    header.removeFromRight (8);
    for (auto* tab : { &propertiesTab, &profilesTab, &endpointTab })
        tab->setBounds (header.removeFromRight (86).reduced (0, 1));
    header.removeFromRight (8);
    if (specProblemsLabel.isVisible ())
    {
        const auto font = specProblemsLabel.getFont ();
        specProblemsLabel.setBounds (header.removeFromRight (
            juce::GlyphArrangement::getStringWidthInt (font, specProblemsLabel.getText ()) + 12));
        header.removeFromRight (6);
    }
    titleLabel.setBounds (header);

    if (statusLabel.isVisible ())
        statusLabel.setBounds (bounds.removeFromTop (EndpointInfoView::kRowHeight + 4).reduced (6, 0));
    viewport.setBounds (bounds);
    propertiesView.setBounds (bounds);
    layoutBody ();
}

void DevicePanel::layoutBody ()
{
    const auto layout = [this] (int width)
    {
        infoView.layoutForWidth (width);
        profilesView.layoutForWidth (width);
    };
    const int width = viewport.getMaximumVisibleWidth ();
    layout (width);
    // the new height can bring in the vertical scrollbar, or take it away, which changes the width that can be seen
    if (viewport.getMaximumVisibleWidth () != width)
        layout (viewport.getMaximumVisibleWidth ());
}

void DevicePanel::showTab ()
{
    const int tab = persistentContext.devicePanelTab.get ();
    endpointTab.setToggleState (tab != 1 && tab != 2, juce::dontSendNotification);
    profilesTab.setToggleState (tab == 1, juce::dontSendNotification);
    propertiesTab.setToggleState (tab == 2, juce::dontSendNotification);
    propertiesView.setVisible (tab == 2);
    viewport.setVisible (tab != 2);
    // the lines between the tabs
    repaint ();
    if (tab == 1)
        viewport.setViewedComponent (&profilesView, false);
    else
        viewport.setViewedComponent (&infoView, false);
    layoutBody ();
}

void DevicePanel::visibilityChanged ()
{
    if (isVisible ())
    {
        update ();
        ensureQueried ();
    }
    else
        cancelPendingUpdate ();
}

void DevicePanel::handleAsyncUpdate ()
{
    if (isVisible ())
        update ();
}

void DevicePanel::findSelection ()
{
    const int index = runtimeContext.selectedEndpoint.get ();
    selected.reset ();
    asker.reset ();
    device.reset ();
    // a Device holds a DeviceInfo, which can be copied but not assigned. The app's own endpoint describes no device
    // (it has a panel of its own): nothing for this one to show.
    auto found = deviceFor (runtimeContext.midiProperties, index);
    if (!found || (found->kind == DeviceKind::ump && !found->info))
        return;
    device.emplace (*found);

    const auto rebuild = [this] (const juce::Identifier&) { triggerAsyncUpdate (); };
    for (const auto& tree : runtimeContext.midiProperties.endpoints)
    {
        const int at = tree.getProperty (MidiEndpointProperties::endpointIndexId, -1);
        if (at == index)
        {
            selected.emplace (tree);
            // a partner appearing or going changes which device this is
            selected->deviceKind.onPropertyChange (rebuild);
            selected->partnerEndpoint.onPropertyChange (rebuild);
        }
        if (at == device->askingEndpoint)
        {
            asker.emplace (tree);
            // whether the device can be sent to
            asker->pause.onPropertyChange (rebuild);
            asker->isOutputAlive.onPropertyChange (rebuild);
        }
    }
}

namespace
{
/// What the status line says for a MIDI 1.0 device, whose only info is what MIDI-CI Discovery finds out.
juce::String midi1Status (DeviceInfo& info)
{
    juce::String status = "MIDI 1.0 devices have no UMP endpoint discovery. Showing what MIDI-CI Discovery finds.";
    const auto blocks   = info.functionBlocks ();
    if (blocks.empty ())
        return status;
    auto block = blocks.front ();
    switch (block.ciStatus (DeviceInfo::now ()))
    {
        case CiStatus::waiting: status += " Waiting for a reply..."; break;
        case CiStatus::noReply: status += " No reply: the device may not support MIDI-CI."; break;
        case CiStatus::notSent: status += " Not sent."; break;
        case CiStatus::left: status += " The device left MIDI-CI."; break;
        default: break;
    }
    if (info.status () == DeviceInfo::Status::stale)
        status += " Out of date: the device reconnected. Press Refresh to ask again.";
    return status;
}
} // namespace

void DevicePanel::update ()
{
    findSelection ();

    juce::String title = "No endpoint selected";
    juce::String status;
    std::optional<DeviceInfo> info;

    if (!device)
        status = "Select an endpoint in the sidebar to see what it reports about itself.";
    else
    {
        title = device->title;
        if (device->info)
            info.emplace (*device->info);
        const auto name = selected ? selected->name.get () : device->title;
        switch (device->kind)
        {
            case DeviceKind::ump: status = deviceInfoText::statusText (info->status ()); break;
            case DeviceKind::midi1Paired:
                // a pair that answered Stream discovery is a UMP Endpoint listed as two halves
                status = device->isUmpEndpoint () ? deviceInfoText::statusText (info->status ()) : midi1Status (*info);
                break;
            case DeviceKind::midi1Ambiguous:
                status = "MIDI 1.0 devices have no UMP endpoint discovery, so there is no endpoint info to show. "
                         "Several MIDI 1.0 endpoints are named \"" + name
                         + "\", so this one's other half cannot be told apart from theirs, and MIDI-CI is not tried.";
                break;
            case DeviceKind::midi1Unpaired:
                status = "MIDI 1.0 devices have no UMP endpoint discovery, so there is no endpoint info to show. Only "
                         + juce::String (device->foundInput ? "the input" : "the output") + " of \"" + name
                         + "\" was found, not its " + (device->foundInput ? "output" : "input")
                         + ", so MIDI-CI is not tried.";
                break;
        }
        // a device that could be asked but can't be sent to now says why, which also explains the disabled controls
        if (device->canBeAsked () && !device->canSend ())
        {
            const auto why = sendReasonText (device->sendReason);
            status = info->status () == DeviceInfo::Status::notQueried ? why : status + "  " + why;
        }
    }

    // from here on, a change to what is shown rebuilds
    infoWatcher.watch (info ? juce::ValueTree { *info } : juce::ValueTree {});

    if (titleLabel.getText () != title)
        titleLabel.setText (title, juce::dontSendNotification);
    const bool showStatus = status.isNotEmpty ();
    if (statusLabel.getText () != status || statusLabel.isVisible () != showStatus)
    {
        statusLabel.setText (status, juce::dontSendNotification);
        statusLabel.setVisible (showStatus);
        resized ();
    }
    // the same count the Properties tab's lines add up to; a screen reader hears it with the title
    const bool check    = persistentContext.eventViewContext.checkSpecProblems.get ();
    const auto problems = deviceInfoText::specProblemCountText (check && info ? info->specProblemCount () : 0);
    titleLabel.setTitle (problems.isEmpty () ? title : title + ", " + problems);
    if (specProblemsLabel.getText () != problems || specProblemsLabel.isVisible () != problems.isNotEmpty ())
    {
        specProblemsLabel.setText (problems, juce::dontSendNotification);
        specProblemsLabel.setVisible (problems.isNotEmpty ());
        resized ();
    }
    const bool canSend = device && device->canSend ();
    refreshButton.setEnabled (canSend);
    infoView.update (info, device && device->isUmpEndpoint ());
    // a switch, a Set or a subscription sends a message
    const auto sendReason = device ? device->sendReason : SendReason::cantBeAsked;
    profilesView.update (info, sendReason);
    propertiesView.setCheckSpecProblems (check);
    propertiesView.update (info, sendReason);
    layoutBody ();
}

void DevicePanel::ensureQueried ()
{
    if (isVisible () && device && device->info)
        device->info->wanted = true;
}
