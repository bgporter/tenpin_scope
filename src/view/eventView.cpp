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

#include "eventView.h"

#include "model/persistentContext.h"
#include "model/runtimeContext.h"
#include "palette.h"
#include "rowLayout.h"

EventView::EventView (AppContext& theAppContext)
: appContext { theAppContext }
{
}

void EventView::paint (juce::Graphics& g)
{
    Palette palette { PersistentContext { appContext } };
    g.fillAll (bgColor.isTransparent () ? palette.umpBackground.get () : bgColor);

    RuntimeContext rc { appContext };
    const float h       = static_cast<float> (getHeight ());
    const auto columns  = rowLayout::Columns::from (rc);
    const int divider1X = columns.time;
    const int divider2X = divider1X + rowLayout::dividerWidth + columns.endpoint;
    const int divider3X = divider2X + rowLayout::dividerWidth + columns.event;

    // column divider lines
    g.setColour (palette.outline.get ());
    g.drawVerticalLine (divider1X, 0.0f, h);
    g.drawVerticalLine (divider2X, 0.0f, h);
    g.drawVerticalLine (divider3X, 0.0f, h);

    // bottom border between events
    g.setColour (palette.outline.get ());
    g.drawHorizontalLine (getHeight () - 1, 0.0f, static_cast<float> (getWidth ()));
}

void EventView::resized ()
{
    if (!timeValue)
        return;

    RuntimeContext rc { appContext };
    const auto columns   = rowLayout::Columns::from (rc);
    const int col2StartX = columns.time + rowLayout::dividerWidth;
    const int col3StartX = col2StartX + columns.endpoint + rowLayout::dividerWidth;
    const int valuesX    = columns.valuesOriginX ();
    const float naturalH = timeValue->getHeight ();
    const int padding    = rowLayout::padding (naturalH);
    const int contentH   = static_cast<int> (std::ceil (naturalH));
    const int lineH      = rowLayout::lineHeight (naturalH);

    timeValue->setBounds (rowLayout::dividerWidth, padding, columns.time - rowLayout::dividerWidth, contentH);

    if (endpointValue)
        endpointValue->setBounds (col2StartX, padding, columns.endpoint, contentH);

    if (eventValue)
        eventValue->setBounds (col3StartX, padding, columns.event, contentH);

    const auto widths     = valueWidths ();
    const auto placements = rowLayout::place (widths, getWidth (), columns, padding);
    for (size_t i = 0; i < dataValues.size (); ++i)
        if (widths[i] != 0)
            dataValues[i]->setBounds (valuesX + placements[i].x, placements[i].line * lineH + padding, widths[i],
                                      contentH);
}

std::vector<int> EventView::valueWidths () const
{
    std::vector<int> widths;
    widths.reserve (dataValues.size ());
    for (const auto& value : dataValues)
        widths.push_back (static_cast<int> (value->getWidth ()));
    return widths;
}

void EventView::reset ()
{
    timeValue.reset ();
    endpointValue.reset ();
    eventValue.reset ();
    dataValues.clear ();
    // Reset size to zero so that the next sizeToWidth() call always triggers
    // resized(), which positions the newly-created child components.

    // temp for debugging: set all the colors to juce::Colours::transparentWhite
    bgColor       = juce::Colours::transparentWhite;
    labelColour   = juce::Colours::transparentWhite;
    valueColour   = juce::Colours::transparentWhite;
    outlineColour = juce::Colours::transparentWhite;
    setSize (0, 0);
}

namespace
{
std::pair<juce::Colour, juce::Colour> coloursFor (RowStyle style, Palette& pal)
{
    switch (style)
    {
        case RowStyle::utility: return { pal.utilityLabel.get (), pal.utilityValue.get () };
        case RowStyle::systemCommon: return { pal.systemCommonLabel.get (), pal.systemCommonValue.get () };
        case RowStyle::midi1: return { pal.midi1Label.get (), pal.midi1Value.get () };
        case RowStyle::midi2: return { pal.midi2Label.get (), pal.midi2Value.get () };
        case RowStyle::sysex7: return { pal.sysex7Label.get (), pal.sysex7Value.get () };
        case RowStyle::sysex8: return { pal.sysex8Label.get (), pal.sysex8Value.get () };
        case RowStyle::flexData: return { pal.flexDataLabel.get (), pal.flexDataValue.get () };
        case RowStyle::stream: return { pal.streamLabel.get (), pal.streamValue.get () };
        case RowStyle::propertyExchange: return { pal.peLabel.get (), pal.peValue.get () };
        case RowStyle::midiCi: return { pal.midiCiLabel.get (), pal.midiCiValue.get () };
        case RowStyle::undefined: break;
    }
    return { pal.undefinedLabel.get (), pal.undefinedValue.get () };
}
} // namespace

void EventView::show (const Row& row)
{
    Palette pal { PersistentContext { appContext } };
    const auto [label, value] = coloursFor (row.style, pal);
    juce::Colour background   = pal.umpBackground.get ();
    if (row.message)
        background = background.brighter (0.1f);
    setColors (background, label, value, pal.outline.get ());

    setTime (row.time);
    setEndpoint (row.endpoint);
    if (row.name.isNotEmpty ())
        setEvent (row.name);

    for (size_t i = 0; i < row.lines.size (); ++i)
    {
        if (i > 0)
            addLine ();
        for (const auto& field : row.lines[i])
            addValue (field.label, field.value);
    }
}

void EventView::setTime (const juce::String& value)
{
    if (timeValue)
        removeChildComponent (timeValue.get ());
    timeValue = std::make_unique<LabeledValue> (appContext, "", labelColour, value, valueColour);
    addAndMakeVisible (*timeValue);
}

void EventView::setEndpoint (const juce::String& value)
{
    if (endpointValue)
        removeChildComponent (endpointValue.get ());
    endpointValue = std::make_unique<LabeledValue> (appContext, value, labelColour, "", valueColour);
    addAndMakeVisible (*endpointValue);
}

void EventView::setEvent (const juce::String& value)
{
    if (eventValue)
        removeChildComponent (eventValue.get ());
    eventValue = std::make_unique<LabeledValue> (appContext, value, labelColour, "", valueColour);
    addAndMakeVisible (*eventValue);
}

void EventView::addValue (const juce::String& label, const juce::String& value)
{
    auto lv = std::make_unique<LabeledValue> (appContext, label, labelColour, value, valueColour);
    addAndMakeVisible (*lv);
    dataValues.push_back (std::move (lv));
}

int EventView::getLineHeight () const
{
    return timeValue ? rowLayout::lineHeight (timeValue->getHeight ()) : 20;
}

int EventView::getContentHeight (int width) const
{
    const int lineH = getLineHeight ();
    if (!timeValue)
        return lineH;

    RuntimeContext rc { appContext };
    return rowLayout::lineCount (valueWidths (), width, rowLayout::Columns::from (rc),
                                 rowLayout::padding (timeValue->getHeight ()))
           * lineH;
}
