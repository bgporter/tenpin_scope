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
{
    titleLabel.setJustificationType (juce::Justification::centredLeft);
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (titleLabel);
    addChildComponent (statusLabel);

    // Only the Endpoint tab exists so far; the others join this row as they are built.
    endpointTab.setClickingTogglesState (true);
    endpointTab.setRadioGroupId (1);
    endpointTab.setToggleState (true, juce::dontSendNotification);
    addAndMakeVisible (endpointTab);

    refreshButton.setTooltip ("Ask the device about itself again");
    refreshButton.onClick = [this]
    {
        if (selected && kind == Kind::ump)
            ++selected->refreshDeviceInfo;
    };
    addAndMakeVisible (refreshButton);

    viewport.setViewedComponent (&infoView, false);
    viewport.setScrollBarsShown (true, true);
    addAndMakeVisible (viewport);

    runtimeContext.selectedEndpoint.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            update ();
            ensureQueried ();
        });
    // the endpoint list changing can change what the selection is paired with
    runtimeContext.midiProperties.endpoints.onChildAdded = [this] (juce::ValueTree&, int, int) { update (); };
    runtimeContext.midiProperties.endpoints.onChildRemoved = [this] (juce::ValueTree&, int, int) { update (); };

    lookAndFeelChanged ();
    update ();
}

void DevicePanel::lookAndFeelChanged ()
{
    if (auto* laf = _10PinLookAndFeel::getFrom (*this))
    {
        titleLabel.setFont (laf->getLabelFont ().boldened ());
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
    refreshButton.setBounds (header.removeFromRight (80));
    header.removeFromRight (6);
    endpointTab.setBounds (header.removeFromRight (90));
    header.removeFromRight (6);
    titleLabel.setBounds (header);

    if (statusLabel.isVisible ())
        statusLabel.setBounds (bounds.removeFromTop (EndpointInfoView::kRowHeight + 4).reduced (6, 0));
    viewport.setBounds (bounds);
    layoutBody ();
}

void DevicePanel::layoutBody ()
{
    infoView.layoutForWidth (viewport.getMaximumVisibleWidth ());
}

void DevicePanel::visibilityChanged ()
{
    if (isVisible ())
    {
        startTimerHz (4);
        update ();
        ensureQueried ();
    }
    else
        stopTimer ();
}

void DevicePanel::timerCallback ()
{
    // the "waiting" status turns into "no reply" with time, with nothing else changing
    update ();
    // a reconnect or an unpause leaves the endpoint unasked with no event to say so
    ensureQueried (true);
}

void DevicePanel::findSelection ()
{
    const int index = runtimeContext.selectedEndpoint.get ();
    selected.reset ();
    kind = Kind::none;

    std::vector<endpointPairing::Summary> summaries;
    for (const auto& tree : runtimeContext.midiProperties.endpoints)
    {
        MidiEndpointProperties props { tree };
        const auto id = props.endpointId.get ();
        summaries.push_back ({ props.endpointIndex.get (), props.name.get (),
                               id.get (juce::ump::IOKind::src).isNotEmpty (),
                               id.get (juce::ump::IOKind::dst).isNotEmpty () });
        if (props.endpointIndex.get () == index)
            selected.emplace (props);
    }
    if (!selected)
        return;

    switch (endpointPairing::pair (summaries, index).kind)
    {
        case endpointPairing::Result::Kind::single: kind = Kind::ump; break;
        case endpointPairing::Result::Kind::paired: kind = Kind::midi1Paired; break;
        case endpointPairing::Result::Kind::ambiguous: kind = Kind::midi1Ambiguous; break;
    }
}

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
            if (info->status () == DeviceInfo::Status::notQueried
                && (runtimeContext.midiProperties.pause.get () || selected->pause.get ()))
                status = "Recording is paused, so the device can't be asked yet.";
            break;
        case Kind::midi1Paired:
        case Kind::midi1Ambiguous:
            title  = selected->name.get () + " (MIDI 1.0)";
            status = "MIDI 1.0 devices have no UMP endpoint discovery, so there is no endpoint or function block "
                     "info to show.";
            if (kind == Kind::midi1Ambiguous)
                status += " Several MIDI 1.0 endpoints are named \"" + selected->name.get ()
                          + "\", so this one's other half cannot be told apart from theirs.";
            break;
    }

    if (titleLabel.getText () != title)
        titleLabel.setText (title, juce::dontSendNotification);
    const bool showStatus = status.isNotEmpty ();
    if (statusLabel.getText () != status || statusLabel.isVisible () != showStatus)
    {
        statusLabel.setText (status, juce::dontSendNotification);
        statusLabel.setVisible (showStatus);
        resized ();
    }
    refreshButton.setEnabled (kind == Kind::ump);
    infoView.update (info);
    layoutBody ();
}

void DevicePanel::ensureQueried (bool throttled)
{
    if (!isVisible () || kind != Kind::ump || !selected)
        return;
    if (selected->deviceInfo.queried.get ())
        return;
    const auto now = DeviceInfo::now ();
    if (throttled && now - lastEnsure < 2.0)
        return;
    lastEnsure = now;
    ++selected->ensureDeviceInfo;
}
