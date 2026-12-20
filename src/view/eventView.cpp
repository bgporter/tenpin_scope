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

#include <map>

#include <ImageData.h>
#include "model/persistentContext.h"
#include "model/runtimeContext.h"
#include "lookAndFeel.h"
#include "labeledText.h"
#include "recordRenderer.h"
#include "rowLayout.h"

namespace
{
/// The dock_to_bottom icon, outlined or filled, in this colour; drawn once per colour and kept.
juce::Image dockIcon (bool filled, juce::Colour colour)
{
    static std::map<std::pair<bool, juce::uint32>, juce::Image> cache;
    auto& image = cache[{ filled, colour.getARGB () }];
    if (image.isNull ())
    {
        // drawn at twice the largest size it is shown, so it stays sharp on a high-density display
        constexpr int size = 48;
        image = filled ? renderSvgWithColor (ImageData::dock_to_bottom_24dp_F3F3F3_FILL1_wght400_GRAD0_opsz24_svg,
                                             ImageData::dock_to_bottom_24dp_F3F3F3_FILL1_wght400_GRAD0_opsz24_svgSize,
                                             juce::Colour (0xFFF3F3F3), colour, size)
                       : renderSvgWithColor (ImageData::dock_to_bottom_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
                                             ImageData::dock_to_bottom_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize,
                                             juce::Colour (0xFFF3F3F3), colour, size);
    }
    return image;
}
} // namespace

EventView::EventView (AppContext& theAppContext)
: appContext { theAppContext }
{
    expandButton.setTooltip ("Show this record in full in the detail panel");
    // the row is one stop for a screen reader; Enter or Space on the selected row does what this icon does
    expandButton.setAccessible (false);
    // a click on a row gives the list the keyboard focus: Enter there is for the selected row, not this icon
    expandButton.setWantsKeyboardFocus (false);
    expandButton.onClick = [this]
    {
        if (onExpand)
            onExpand ();
    };
    addChildComponent (expandButton);
}

std::unique_ptr<juce::AccessibilityHandler> EventView::createAccessibilityHandler ()
{
    /// A row of the list: the nearest ancestor that is a table to assistive technology (the EventListViewport).
    class Cell final : public juce::AccessibilityCellInterface
    {
    public:
        explicit Cell (EventView& theView)
        : view { theView }
        {
        }

        int getDisclosureLevel () const override { return 0; }

        const juce::AccessibilityHandler* getTableHandler () const override
        {
            for (auto* parent = view.getParentComponent (); parent != nullptr; parent = parent->getParentComponent ())
                if (auto* handler = parent->getAccessibilityHandler ())
                    if (handler->getTableInterface () != nullptr)
                        return handler;
            return nullptr;
        }

    private:
        EventView& view;
    };

    // moving onto a row (VO-arrow) selects it and scrolls the whole of it into view, as juce::ListBox's rows do
    auto onFocus = [this]
    {
        if (onScreenReaderSelect)
            onScreenReaderSelect ();
        if (auto* handler = getAccessibilityHandler ())
            if (auto* cell = handler->getCellInterface ())
                if (auto* table = cell->getTableHandler ())
                    if (auto* tableInterface = table->getTableInterface ())
                        tableInterface->showCell (*handler);
    };
    // a screen reader moving the table's selection turns the old row off and the new one on, each by its toggle
    auto onToggle = [this]
    {
        if (onScreenReaderToggle)
            onScreenReaderToggle ();
    };

    /// A row stays in the list when it is just out of view, as juce::ListBox's rows do, so that a screen reader
    /// can move onto it and so bring it into view. A screen reader enters the list at its selected row.
    class RowHandler final : public juce::AccessibilityHandler
    {
    public:
        RowHandler (EventView& theView, juce::AccessibilityActions actions, Interfaces interfaces)
        : juce::AccessibilityHandler (theView, juce::AccessibilityRole::listItem, std::move (actions),
                                      std::move (interfaces))
        , view { theView }
        {
        }

        juce::AccessibleState getCurrentState () const override
        {
            auto state = juce::AccessibilityHandler::getCurrentState ().withAccessibleOffscreen ().withSelectable ();
            return view.selected ? state.withSelected () : state;
        }

    private:
        EventView& view;
    };

    return std::make_unique<RowHandler> (
        *this,
        juce::AccessibilityActions ()
            .addAction (juce::AccessibilityActionType::focus, std::move (onFocus))
            .addAction (juce::AccessibilityActionType::toggle, std::move (onToggle)),
        juce::AccessibilityHandler::Interfaces { std::make_unique<Cell> (*this) });
}

void EventView::parentHierarchyChanged ()
{
    // a view off the list has no handler; one on it has a title only while it shows a record
    if (getParentComponent () != nullptr && getTitle ().isNotEmpty ())
        if (auto* handler = getAccessibilityHandler ())
            handler->notifyAccessibilityEvent (juce::AccessibilityEvent::titleChanged);
}

void EventView::setSelected (bool shouldBeSelected)
{
    if (shouldBeSelected == selected)
        return;
    selected = shouldBeSelected;
    repaint ();
}

void EventView::setDetailShown (bool shown)
{
    if (shown == detailShown)
        return;
    detailShown = shown;
    updateIcon ();
}

void EventView::updateIcon ()
{
    if (!expandable)
        return;
    const auto image = dockIcon (detailShown, labelColour);
    expandButton.setImages (false, true, true,
                            image, detailShown ? 1.0f : 0.7f, juce::Colours::transparentBlack,
                            image, 1.0f, juce::Colours::transparentBlack,
                            image, 1.0f, juce::Colours::transparentBlack);
}

int EventView::iconReserve () const
{
    return expandable && timeValue ? rowLayout::iconReserve (timeValue->getHeight ()) : 0;
}

void EventView::paint (juce::Graphics& g)
{
    const auto& palette = _10PinLookAndFeel::paletteFor (*this);
    const auto background = bgColor.isTransparent () ? palette.deepBackground.get () : bgColor;
    g.fillAll (selected ? selectedRow (background, palette.highlightedFill.get ()) : background);

    RuntimeContext rc { appContext };
    const float h       = static_cast<float> (getHeight ());
    const auto columns  = rowLayout::Columns::from (rc).fitted (getWidth ());

    if (specProblem && timeValue)
    {
        // a warning triangle under the time, on the line the problem's words take: its shape says what its colour does
        const float textH = timeValue->getHeight ();
        const float top   = rowLayout::lineHeight (textH) + rowLayout::padding (textH);
        const auto area   = juce::Rectangle<float> (rowLayout::dividerWidth, top, textH, textH);
        juce::Path mark;
        mark.addTriangle (area.getCentreX (), area.getY (), area.getRight (), area.getBottom (), area.getX (),
                          area.getBottom ());
        // the exclamation mark, cut out of it
        mark.setUsingNonZeroWinding (false);
        const float stem = textH / 8.0f;
        mark.addRectangle (area.getCentreX () - stem / 2.0f, area.getY () + textH * 0.36f, stem, textH * 0.34f);
        mark.addRectangle (area.getCentreX () - stem / 2.0f, area.getY () + textH * 0.78f, stem, stem);
        g.setColour (palette.warningText.get ());
        g.fillPath (mark);
    }

    // column divider lines
    g.setColour (palette.divider.get ());
    g.drawVerticalLine (columns.timeDividerX (), 0.0f, h);
    g.drawVerticalLine (columns.endpointDividerX (), 0.0f, h);
    g.drawVerticalLine (columns.eventDividerX (), 0.0f, h);

    // bottom border between events
    g.setColour (palette.divider.get ());
    g.drawHorizontalLine (getHeight () - 1, 0.0f, static_cast<float> (getWidth ()));
}

void EventView::resized ()
{
    if (!timeValue)
        return;

    RuntimeContext rc { appContext };
    const auto columns   = rowLayout::Columns::from (rc).fitted (getWidth ());
    const int valuesX    = columns.valuesOriginX ();
    const float naturalH = timeValue->getHeight ();
    const int padding    = rowLayout::padding (naturalH);
    const int contentH   = static_cast<int> (std::ceil (naturalH));
    const int lineH      = rowLayout::lineHeight (naturalH);

    timeValue->setBounds (rowLayout::dividerWidth, padding, columns.time - rowLayout::dividerWidth, contentH);

    if (endpointValue)
        endpointValue->setBounds (columns.endpointX (), padding, columns.endpoint, contentH);

    if (eventValue)
        eventValue->setBounds (columns.eventX (), padding, columns.event, contentH);

    const auto widths     = valueWidths ();
    const auto placements = rowLayout::place (widths, getWidth (), columns, padding, iconReserve (), spacing);
    for (size_t i = 0; i < dataValues.size (); ++i)
        if (widths[i])
            dataValues[i]->setBounds (valuesX + placements[i].x, placements[i].line * lineH + padding, *widths[i],
                                      contentH);

    if (expandable)
    {
        const int size = rowLayout::iconSize (naturalH);
        expandButton.setBounds (getWidth () - padding - size, padding, size, size);
    }
}

std::vector<rowLayout::ValueWidth> EventView::valueWidths () const
{
    std::vector<rowLayout::ValueWidth> widths;
    widths.reserve (dataValues.size ());
    for (const auto& value : dataValues)
        widths.push_back (rowLayout::widthOrBreak (static_cast<int> (value->getWidth ())));
    return widths;
}

void EventView::reset ()
{
    setTitle ({});
    timeValue.reset ();
    endpointValue.reset ();
    eventValue.reset ();
    dataValues.clear ();
    spacing.clear ();
    onExpand    = nullptr;
    onScreenReaderSelect = nullptr;
    onScreenReaderToggle = nullptr;
    record.reset ();
    selected    = false;
    specProblem = false;
    sequence    = 0;
    expandable  = false;
    detailShown = false;
    expandButton.setVisible (false);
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
std::pair<juce::Colour, juce::Colour> coloursFor (RowStyle style, const Palette& pal)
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
    const auto& pal = _10PinLookAndFeel::paletteFor (*this);
    const auto [label, value] = coloursFor (row.style, pal);
    juce::Colour background   = pal.deepBackground.get ();
    if (row.message)
        background = raised (background);
    setColors (background, label, value, pal.divider.get ());

    setTime (row.time);
    // collapsed, Source shows only the arrow that row.endpoint starts with; the screen reader still hears the name
    RuntimeContext runtimeContext { appContext };
    const bool collapsed = rowLayout::Columns::from (runtimeContext).sourceCollapsed;
    setEndpoint (collapsed ? row.endpoint.substring (0, 1) : row.endpoint);
    if (row.name.isNotEmpty ())
        setEvent (row.name);

    for (size_t i = 0; i < row.lines.size (); ++i)
    {
        if (i > 0)
            addLine ();
        for (const auto& field : row.lines[i])
            addField (field, pal);
    }

    const auto& lnf = dynamic_cast<const _10PinLookAndFeel&> (getLookAndFeel ());
    spacing         = rowLayout::spacingFor (row, lnf.getLabelFont (), lnf.getValueFont ());

    setTitle (spokenText (row));
    specProblem = row.hasSpecProblem ();

    expandable = row.expandable;
    if (expandable)
    {
        updateIcon ();
        expandButton.setVisible (true);
        expandButton.toFront (false);
    }
}

void EventView::setTime (const juce::String& value)
{
    if (timeValue)
        removeChildComponent (timeValue.get ());
    timeValue = std::make_unique<LabeledValue> (appContext, "", labelColour, value, valueColour);
    addUnspokenValue (*timeValue);
}

void EventView::setEndpoint (const juce::String& value)
{
    if (endpointValue)
        removeChildComponent (endpointValue.get ());
    endpointValue = std::make_unique<LabeledValue> (appContext, value, labelColour, "", valueColour);
    addUnspokenValue (*endpointValue);
}

void EventView::setEvent (const juce::String& value)
{
    if (eventValue)
        removeChildComponent (eventValue.get ());
    eventValue = std::make_unique<LabeledValue> (appContext, value, labelColour, "", valueColour);
    addUnspokenValue (*eventValue);
}

void EventView::addValue (const juce::String& label, const juce::String& value)
{
    addValue (std::make_unique<LabeledValue> (appContext, label, labelColour, value, valueColour));
}

void EventView::addValue (std::unique_ptr<LabeledValue> value)
{
    addUnspokenValue (*value);
    dataValues.push_back (std::move (value));
}

void EventView::addField (const Field& field, const Palette& palette)
{
    if (field.badBits)
    {
        // in defaultText, not the row's value colour, so the underlined bits stand out from the good ones on every kind
        const auto& lnf = dynamic_cast<_10PinLookAndFeel&> (getLookAndFeel ());
        addValue (std::make_unique<LabeledValue> (valueText::bitsText (
            field.label, labelColour, field.value, *field.badBits, palette.defaultText.get (),
            palette.warningText.get (), lnf.getLabelFont (), lnf.getValueFont ())));
    }
    else if (field.incomplete)
    {
        const auto error = palette.errorText.get ();
        addValue (std::make_unique<LabeledValue> (appContext, field.label, error, field.value, error));
    }
    else if (field.problem)
    {
        const auto warning = palette.warningText.get ();
        const auto label = palette.warningLabel.get ();
        addValue (std::make_unique<LabeledValue> (appContext, field.label, label, field.value, warning));
    }
    else
    {
        addValue (field.label, field.value);
    }
}

void EventView::addUnspokenValue (LabeledValue& value)
{
    value.setAccessible (false);
    addAndMakeVisible (value);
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
    const int lines = rowLayout::lineCount (valueWidths (), width, rowLayout::Columns::from (rc),
                                            rowLayout::padding (timeValue->getHeight ()), iconReserve (), spacing);
    return juce::jmax (lines, specProblem ? rowLayout::problemRowLines : 1) * lineH;
}
