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
#include "model/endpointPairing.h"

DevicePanel::DevicePanel (AppContext& theAppContext)
: appContext { theAppContext }
, runtimeContext { appContext }
, persistentContext { appContext }
, closeButton { appContext }
{
    addAndMakeVisible (closeButton);
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);
    addChildComponent (statusLabel);

    // The tabs are in the order of devicePanelTab's values; a tab joins this row when it is built.
    juce::TextButton* const tabs[] { &endpointTab, &profilesTab, &propertiesTab };
    for (size_t i = 0; i < std::size (tabs); ++i)
    {
        auto* tab = tabs[i];
        tab->setClickingTogglesState (true);
        tab->setRadioGroupId (1);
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
        if (auto* who = asker ())
            ++who->refreshDeviceInfo;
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

void DevicePanel::resized ()
{
    auto bounds = getLocalBounds ();
    auto header = bounds.removeFromTop (kHeaderHeight).reduced (6, 2);
    closeButton.setBounds (header.removeFromRight (PanelCloseButton::kSize).withSizeKeepingCentre (
        PanelCloseButton::kSize, PanelCloseButton::kSize));
    header.removeFromRight (6);
    refreshButton.setBounds (header.removeFromRight (80));
    header.removeFromRight (6);
    propertiesTab.setBounds (header.removeFromRight (90));
    header.removeFromRight (2);
    profilesTab.setBounds (header.removeFromRight (90));
    header.removeFromRight (2);
    endpointTab.setBounds (header.removeFromRight (90));
    header.removeFromRight (6);
    titleLabel.setBounds (header);

    if (statusLabel.isVisible ())
        statusLabel.setBounds (bounds.removeFromTop (EndpointInfoView::kRowHeight + 4).reduced (6, 0));
    viewport.setBounds (bounds);
    propertiesView.setBounds (bounds);
    layoutBody ();
}

void DevicePanel::layoutBody ()
{
    const int width = viewport.getMaximumVisibleWidth ();
    infoView.layoutForWidth (width);
    profilesView.layoutForWidth (width);
}

void DevicePanel::showTab ()
{
    const int tab = persistentContext.devicePanelTab.get ();
    endpointTab.setToggleState (tab != 1 && tab != 2, juce::dontSendNotification);
    profilesTab.setToggleState (tab == 1, juce::dontSendNotification);
    propertiesTab.setToggleState (tab == 2, juce::dontSendNotification);
    propertiesView.setVisible (tab == 2);
    viewport.setVisible (tab != 2);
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
    inputHalf.reset ();
    outputHalf.reset ();
    kind = Kind::none;

    std::vector<endpointPairing::Summary> summaries;
    std::vector<MidiEndpointProperties> all;
    for (const auto& tree : runtimeContext.midiProperties.endpoints)
    {
        MidiEndpointProperties props { tree };
        const auto id = props.endpointId.get ();
        summaries.push_back ({ props.endpointIndex.get (), props.name.get (),
                               id.get (juce::ump::IOKind::src).isNotEmpty (),
                               id.get (juce::ump::IOKind::dst).isNotEmpty () });
        all.push_back (props);
        if (props.endpointIndex.get () == index)
            selected.emplace (props);
    }
    if (!selected)
        return;

    const auto pairing = endpointPairing::pair (summaries, index);
    switch (pairing.kind)
    {
        case endpointPairing::Result::Kind::single: kind = Kind::ump; break;
        case endpointPairing::Result::Kind::ambiguous: kind = Kind::midi1Ambiguous; break;
        case endpointPairing::Result::Kind::paired:
        {
            kind = Kind::midi1Paired;
            for (const auto& props : all)
            {
                if (props.endpointIndex.get () != index && props.endpointIndex.get () != pairing.partner)
                    continue;
                if (props.endpointId.get ().get (juce::ump::IOKind::src).isNotEmpty ())
                    inputHalf.emplace (props);
                else
                    outputHalf.emplace (props);
            }
            // a pair needs both halves
            if (!inputHalf || !outputHalf)
                kind = Kind::midi1Ambiguous;
            break;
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

    switch (kind)
    {
        case Kind::none:
            status = "Select an endpoint in the sidebar to see what it reports about itself.";
            break;
        case Kind::ump:
            title = selected->name.get ();
            info.emplace (selected->deviceInfo);
            status = deviceInfoText::statusText (info->status ());
            break;
        case Kind::midi1Paired:
            title = selected->name.get () + " (MIDI 1.0)";
            info.emplace (inputHalf->deviceInfo);
            status = midi1Status (*info);
            break;
        case Kind::midi1Ambiguous:
            title  = selected->name.get () + " (MIDI 1.0)";
            status = "MIDI 1.0 devices have no UMP endpoint discovery, so there is no endpoint info to show. Several "
                     "MIDI 1.0 endpoints are named \"" + selected->name.get ()
                     + "\", so this one's other half cannot be told apart from theirs, and MIDI-CI is not tried.";
            break;
    }

    // from here on, a change to what is shown (or to the pause flag that decides what can be asked) rebuilds
    infoWatcher.watch (info ? juce::ValueTree { *info } : juce::ValueTree {});
    if (auto* who = asker ())
        who->pause.onPropertyChange ([this] (const juce::Identifier&) { triggerAsyncUpdate (); });

    // nothing can be asked while recording is paused, since the replies would be dropped
    if (info && info->status () == DeviceInfo::Status::notQueried && asker () != nullptr
        && (runtimeContext.midiProperties.pause.get () || asker ()->pause.get ()))
        status = "Recording is paused, so the device can't be asked yet.";

    if (titleLabel.getText () != title)
        titleLabel.setText (title, juce::dontSendNotification);
    const bool showStatus = status.isNotEmpty ();
    if (statusLabel.getText () != status || statusLabel.isVisible () != showStatus)
    {
        statusLabel.setText (status, juce::dontSendNotification);
        statusLabel.setVisible (showStatus);
        resized ();
    }
    refreshButton.setEnabled (asker () != nullptr);
    infoView.update (info, kind == Kind::ump);
    // a switch sends a message, which needs an endpoint that can send and recording not paused
    const bool canSend = asker () != nullptr && !runtimeContext.midiProperties.pause.get () && !asker ()->pause.get ();
    profilesView.update (info, canSend);
    propertiesView.update (info, canSend);
    layoutBody ();
}

MidiEndpointProperties* DevicePanel::infoHolder ()
{
    if (kind == Kind::ump)
        return &*selected;
    if (kind == Kind::midi1Paired)
        return &*inputHalf;
    return nullptr;
}

MidiEndpointProperties* DevicePanel::asker ()
{
    if (kind == Kind::ump)
        return &*selected;
    if (kind == Kind::midi1Paired)
        return &*outputHalf;
    return nullptr;
}

void DevicePanel::ensureQueried ()
{
    if (!isVisible () || infoHolder () == nullptr)
        return;
    if (infoHolder ()->deviceInfo.queried.get ())
        return;
    ++asker ()->ensureDeviceInfo;
}
