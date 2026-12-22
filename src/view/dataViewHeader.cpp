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

#include "dataViewHeader.h"
#include "rowLayout.h"

#include "lookAndFeel.h"

DataViewHeader::DataViewHeader (AppContext& context)
: appContext { context }
, persistentContext { appContext }
, runtimeContext { appContext }
{
    for (auto* label : { &endpointsLabel, &timeLabel, &endpointLabel, &eventLabel, &dataLabel })
    {
        label->setJustificationType (juce::Justification::centredLeft);
        addAndMakeVisible (label);
    }
    endpointsLabel.setText ("Endpoints", juce::dontSendNotification);
    timeLabel.setText ("Time (s)", juce::dontSendNotification);
    timeLabel.setTooltip ("Time since capture began, as seconds.milliseconds; "
                          "m:ss.mmm from a minute, h:mm:ss.mmm from an hour");
    endpointLabel.setText ("Source", juce::dontSendNotification);
    endpointLabel.setTooltip (
        juce::String::fromUTF8 ("The endpoint a record was received from (\u2190) or sent to (\u2192)"));
    eventLabel.setText ("Event", juce::dontSendNotification);
    dataLabel.setText ("Data", juce::dontSendNotification);

    // Seed runtime context with persisted values so initial layout is correct.
    runtimeContext.col1Width = persistentContext.eventViewContext.col1Width.get ();
    runtimeContext.col2Width = persistentContext.eventViewContext.col2Width.get ();
    runtimeContext.col3Width = persistentContext.eventViewContext.col3Width.get ();

    runtimeContext.col1Width.onPropertyChange ([this] (const juce::Identifier&) { resized (); });
    runtimeContext.col2Width.onPropertyChange ([this] (const juce::Identifier&) { resized (); });
    runtimeContext.col3Width.onPropertyChange ([this] (const juce::Identifier&) { resized (); });
    runtimeContext.sidebarWidth.onPropertyChange ([this] (const juce::Identifier&) { resized (); });
}

void DataViewHeader::paint (juce::Graphics& g)
{
    const auto& palette = _10PinLookAndFeel::paletteFor (*this);
    g.fillAll (palette.windowBackground.get ());

    g.setColour (palette.defaultText.get ());
    g.drawHorizontalLine (getHeight () - 1, 0.0f, static_cast<float> (getWidth ()));
}

void DataViewHeader::resized ()
{
    const int xBase    = runtimeContext.sidebarWidth;
    const auto columns = rowLayout::Columns::drawn (runtimeContext, getWidth () - xBase, getLookAndFeel ());
    // the labels sit half a divider left of the rows' columns, centred on the resize handles
    const int origin  = xBase - rowLayout::dividerWidth / 2;
    const int valuesX = origin + columns.valuesOriginX ();

    endpointsLabel.setBounds (0, 0, xBase, getHeight ());
    timeLabel.setBounds (xBase, 0, origin + columns.timeDividerX () - xBase, getHeight ());
    endpointLabel.setBounds (origin + columns.endpointX (), 0, columns.endpoint, getHeight ());
    eventLabel.setBounds (origin + columns.eventX (), 0, columns.event, getHeight ());
    dataLabel.setBounds (valuesX, 0, getWidth () - valuesX, getHeight ());
}
