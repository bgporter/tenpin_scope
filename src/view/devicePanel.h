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

#include <optional>

#include <JuceHeader.h>

#include "columnSet.h"
#include "endpointInfoView.h"
#include "panelCloseButton.h"
#include "profilesView.h"
#include "propertiesView.h"
#include "segmentButton.h"
#include "model/appContext.h"
#include "model/device.h"
#include "model/midiEndpointProperties.h"
#include "model/persistentContext.h"
#include "model/treeChangeWatcher.h"
#include "model/runtimeContext.h"

/**
 * @brief The detail panel showing a device: what is known about the endpoint selected in the sidebar.
 *
 * It shows the device the selected endpoint means (see deviceFor), reads only its DeviceInfo, and rebuilds when that
 * changes (there is no timer). It asks for the device's info through the DeviceInfo, never through an endpoint: it
 * wants it while the panel is showing, and asks again when Refresh is pressed. The device's CiConversation asks again
 * by itself after a reconnect or an unpause.
 */
class DevicePanel : public juce::Component,
                    private juce::AsyncUpdater
{
public:
    explicit DevicePanel (AppContext& theAppContext);

    void paint (juce::Graphics& g) override;
    /// The lines between the tabs.
    void paintOverChildren (juce::Graphics& g) override;
    void resized () override;
    void visibilityChanged () override;
    void lookAndFeelChanged () override;
    /// A screen reader finds what is in it directly in the DetailPanel, which names the area.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

    static constexpr int kHeaderHeight { 28 };

private:
    /// Runs once after a burst of changes to the DeviceInfo shown (or to a pause flag) has finished.
    void handleAsyncUpdate () override;
    /// Finds the device the selected endpoint means, and listens for what changes it or whether it can be sent to.
    void findSelection ();
    /// Refreshes everything shown from the selected endpoint.
    void update ();
    /// Wants the device's info, if the panel is showing.
    void ensureQueried ();
    void layoutBody ();
    /// Shows the tab the saved setting says.
    void showTab ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DevicePanel)
    AppContext appContext;
    RuntimeContext runtimeContext;
    PersistentContext persistentContext;
    /// The selected endpoint's properties, whose pairing decides the device, and the device it means; none for none.
    std::optional<MidiEndpointProperties> selected;
    std::optional<Device> device;
    /// The endpoint that asks the device: its pause and output decide whether the device can be sent to.
    std::optional<MidiEndpointProperties> asker;
    /// The device's title. A screen reader hears its component title, which adds the spec problem count to it.
    struct TitleLabel : public juce::Label
    {
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
        {
            return std::make_unique<juce::AccessibilityHandler> (*this, juce::AccessibilityRole::staticText);
        }
    };
    TitleLabel titleLabel;
    juce::Label statusLabel;
    /// How many spec problems the Properties tab shows for the device ("3 spec problems"), in warningText; hidden
    /// when there are none. A screen reader hears it as part of the title, not on its own.
    juce::Label specProblemsLabel;
    SegmentButton endpointTab { "Endpoint" };
    SegmentButton profilesTab { "Profiles" };
    SegmentButton propertiesTab { "Properties" };
    PanelIconButton refreshButton { "Refresh", ImageData::refresh_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
                                    ImageData::refresh_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize };
    PanelCloseButton closeButton;
    /// The widths of the columns of the tables of the Endpoint and Profiles tabs, kept in the saved settings.
    std::shared_ptr<ColumnSet> infoColumns;
    std::shared_ptr<ColumnSet> profileColumns;
    EndpointInfoView infoView;
    ProfilesView profilesView;
    PropertiesView propertiesView;
    PassThrough<juce::Viewport> viewport;
    /// Hears every change to the DeviceInfo being shown, and has the panel rebuild once after the burst.
    TreeChangeWatcher infoWatcher { [this] { triggerAsyncUpdate (); } };
};
