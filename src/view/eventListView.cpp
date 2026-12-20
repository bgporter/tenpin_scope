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

#include "eventListView.h"

#include <algorithm>

#include "eventListViewCiHandler.h"
#include "lookAndFeel.h"
#include "model/detailChoice.h"
#include "model/filterToggles.h"
#include "utility/logger.h"

EventListView::EventListView (AppContext& theAppContext)
: appContext { theAppContext }
, runtimeContext { appContext }
, persistentContext { appContext }
, capture { appContext.capture }
, renderer { *capture }
, renderSettings { RenderSettings::from (persistentContext) }
, eventViewPool { appContext }
{
    capture->view.addListener (this);
    addMouseListener (&rowClicks, true);

    // Seed runtime context with persisted values so initial layout is correct.
    runtimeContext.col1Width = persistentContext.eventViewContext.col1Width.get ();
    runtimeContext.col2Width = persistentContext.eventViewContext.col2Width.get ();
    runtimeContext.col3Width = persistentContext.eventViewContext.col3Width.get ();

    runtimeContext.col1Width.onPropertyChange ([this] (const juce::Identifier&) { refreshVisibleViews (); });
    runtimeContext.col2Width.onPropertyChange ([this] (const juce::Identifier&) { refreshVisibleViews (); });
    runtimeContext.col3Width.onPropertyChange ([this] (const juce::Identifier&) { refreshVisibleViews (); });

    // counts every record, so it also tells of those the filtered view leaves out
    runtimeContext.totalRecords.onPropertyChange ([this] (const juce::Identifier&) { fitSourceColumn (); });

    persistentContext.dragging.onPropertyChange (
        [this] (const juce::Identifier&)
        {
            if (persistentContext.dragging.get ())
                stopTimer (); // the end of the drag rebuilds
            else
                rebuildSoon ();
        });

    // the detail panel showing or hiding a record lights or dims that row's icon
    // and brings that row into view
    const auto detailChanged = [this] (const juce::Identifier&)
    {
        updateDetailHighlights ();
        revealDetailRecordSoon ();
    };
    runtimeContext.detailRecord.onPropertyChange (detailChanged);
    runtimeContext.detailShowsRecord.onPropertyChange (detailChanged);
    persistentContext.detailPanelVisible.onPropertyChange (detailChanged);

    // A filter setting re-applies the filter (MidiController::refilter), which resets the filtered view and
    // rebuilds this list through rowsReset (). Any other event view setting only changes how rows look, except the
    // traffic summary, which is the announcer's.
    persistentContext.eventViewContext.onPropertyChange (
        [this] (const juce::Identifier& id)
        {
            if (!isFilterSetting (id) && id != EventViewContext::announceTrafficId)
                rebuildSoon ();
        });
}

EventListView::~EventListView ()
{
    stopTimer ();
    cancelPendingUpdate ();
    removeMouseListener (&rowClicks);
    capture->view.removeListener (this);
}

void EventListView::rowsAppended (size_t firstRow, size_t count)
{
    lastAppendMs     = juce::Time::getMillisecondCounter ();
    const int first  = static_cast<int> (firstRow);
    const auto added = rows.rowsAppended (first, measureRows (first, first + static_cast<int> (count)), viewArea ());
    setSize (getWidth (), rows.contentHeight ());
    if (added.scrollToBottom)
        scrollToBottom ();
    // at once, not when the scroll bar's move comes round: a stream of rows would otherwise pile up views
    visibleAreaChanged (viewArea ());
    // drawn and told to assistive technology; the screen reader's focus is left where it is, or it would read
    // every new row as it streams in
    if (added.selectionMoved)
        selectionChanged (false);
    structureChangedSoon ();
    fitSourceColumn ();
}

void EventListView::fitSourceColumn ()
{
    // a second endpoint's first record widens Source, which changes the rows' heights
    if (sourceArrowWidth () != runtimeContext.sourceArrowWidth.get ())
        forceRebuild ();
}

int EventListView::sourceArrowWidth () const
{
    if (capture->log.soleEndpoint () < 0)
        return 0;
    const auto& lnf = dynamic_cast<const _10PinLookAndFeel&> (juce::LookAndFeel::getDefaultLookAndFeel ());
    return rowLayout::arrowColumnWidth (lnf.getLabelFont ());
}

void EventListView::rowsReset ()
{
    // a filter that hides the selected record moves the selection on; a cleared capture leaves none
    const auto wasSelected = selectedRow.record ();
    selectedRow.rowsReset ();
    forceRebuild ();
    if (selectedRow.record () != wasSelected)
        selectionChanged ();
    else
        showSelectedRow ();
}

std::unique_ptr<EventView> EventListView::createEventView (int row, int width)
{
    return createEventView (row, renderRow (row), width);
}

std::unique_ptr<EventView> EventListView::createEventView (int row, const Row& rendered, int width)
{
    auto eventView { eventViewPool.getEventView () };
    eventView->show (rendered);
    const auto record = sequenceOf (row);
    eventView->record = record;
    eventView->setSelected (selectedRow.record () == record);
    eventView->onScreenReaderSelect = [this, record] { select (record); };
    eventView->onScreenReaderToggle = [this, record] { toggleSelection (record); };
    if (rendered.expandable)
    {
        const auto sequence = sequenceOf (row);
        eventView->sequence = sequence;
        eventView->onExpand = [this, sequence] { DetailChoice { appContext }.toggleRecord (sequence); };
        eventView->setDetailShown (DetailChoice { appContext }.showsRecord (sequence));
    }
    eventView->sizeToWidth (width);
    return eventView;
}

void EventListView::revealDetailRecordSoon ()
{
    // after MainComponent has made room for the panel, whichever order the listeners run in
    juce::MessageManager::callAsync (
        [safe = juce::Component::SafePointer<EventListView> (this)]
        {
            if (safe != nullptr)
                safe->revealDetailRecord ();
        });
}

void EventListView::revealDetailRecord ()
{
    if (viewport == nullptr || !runtimeContext.detailShowsRecord.get ())
        return;
    const auto sequence = static_cast<uint64_t> (runtimeContext.detailRecord.get ());
    if (!DetailChoice { appContext }.showsRecord (sequence))
        return;
    if (lastAppendMs != 0 && juce::Time::getMillisecondCounter () - lastAppendMs < streamingMs)
        return;

    const auto row = capture->view.rowOf (sequence);
    if (!row || static_cast<int> (*row) >= rows.size ())
        return;
    // the viewport keeps the position within the list
    viewport->setViewPosition (
        0, juce::jmax (0, rows.bottom (static_cast<int> (*row)) - viewport->getMaximumVisibleHeight ()));
    visibleAreaChanged (viewport->getViewArea ());
}

void EventListView::updateDetailHighlights ()
{
    // each view knows its own record
    const DetailChoice choice { appContext };
    for (auto& eventView : visibleEventViews)
        if (eventView->sequence != 0)
            eventView->setDetailShown (choice.showsRecord (eventView->sequence));
}

RowMeasure EventListView::rowMeasure ()
{
    // the fonts an EventView's values take: theirs come from the default look and feel
    const auto& lnf = dynamic_cast<const _10PinLookAndFeel&> (juce::LookAndFeel::getDefaultLookAndFeel ());
    return { lnf.getLabelFont (), lnf.getValueFont () };
}

Row EventListView::renderRow (int row)
{
    return renderer.render (sequenceOf (row), renderSettings);
}

std::vector<int> EventListView::measureRows (int first, int end)
{
    const auto measure = rowMeasure ();
    const auto columns = rowLayout::Columns::from (runtimeContext);
    std::vector<int> heights;
    heights.reserve (static_cast<size_t> (std::max (0, end - first)));
    for (int row = first; row < end; ++row)
        heights.push_back (measure.height (renderRow (row), getWidth (), columns));
    return heights;
}

bool EventListView::applyPlan (const EventListRows::Plan& plan)
{
    for (int i = 0; i < plan.dropTop && !visibleEventViews.empty (); ++i)
        dropTopView ();
    for (int i = 0; i < plan.dropBottom && !visibleEventViews.empty (); ++i)
        dropBottomView ();

    const auto place = [this] (int row)
    {
        auto view = createEventView (row, getWidth ());
        if (view != nullptr)
        {
            view->setTopLeftPosition (0, rows.top (row));
            addAndMakeVisible (view.get ());
        }
        return view;
    };
    for (int row = plan.addTop.getEnd () - 1; row >= plan.addTop.getStart (); --row)
    {
        auto view = place (row);
        if (view == nullptr)
            break;
        visibleEventViews.push_front (std::move (view));
        firstViewRow = row;
    }
    for (int row = plan.addBottom.getStart (); row < plan.addBottom.getEnd (); ++row)
    {
        auto view = place (row);
        if (view == nullptr)
            break;
        if (visibleEventViews.empty ())
            firstViewRow = row;
        visibleEventViews.push_back (std::move (view));
    }
    return !plan.isEmpty ();
}

void EventListView::dropTopView ()
{
    returnToPool (std::move (visibleEventViews.front ()));
    visibleEventViews.pop_front ();
    ++firstViewRow;
}

void EventListView::dropBottomView ()
{
    returnToPool (std::move (visibleEventViews.back ()));
    visibleEventViews.pop_back ();
}

void EventListView::returnToPool (std::unique_ptr<EventView> eventView)
{
    if (auto* handler = eventView->getAccessibilityHandler ())
        handler->giveAwayFocus ();
    removeChildComponent (eventView.get ());
    eventViewPool.returnEventView (std::move (eventView));
}

void EventListView::widthChanged (int newWidth)
{
    if (newWidth == getWidth ())
        return;
    DBG ("EventListView::widthChanged: " << newWidth);
    const bool firstWidth = getWidth () == 0;
    setSize (newWidth, getHeight ()); // update width so forceRebuild() sees the new value
    if (firstWidth)
    {
        forceRebuild ();
        return;
    }

    for (auto& eventView : visibleEventViews)
        eventView->sizeToWidth (newWidth);

    if (!persistentContext.dragging.get ())
        startTimer (rebuildDelayMs); // restarts a running timer
}

void EventListView::resizeViewport (juce::Rectangle<int> viewportBounds, int listWidth)
{
    if (viewport == nullptr)
        return;

    // ask before resizing: the viewport reports its new area while it is being resized
    const bool following = rows.isFollowing ();
    viewport->setBounds (viewportBounds);
    widthChanged (listWidth);
    // a shorter viewport would otherwise leave the last row below it, whether or not the width changed too
    if (following)
        scrollToBottom ();
    visibleAreaChanged (viewport->getViewArea ());
}

void EventListView::select (uint64_t sequence, bool reveal)
{
    if (selectedRow.record () != sequence)
    {
        selectedRow.select (sequence);
        selectionChanged (reveal);
    }
    // however a row is selected again, it comes into view
    else if (reveal)
        showSelectedRow ();
}

void EventListView::selectionChanged (bool reveal)
{
    // first, so that the screen reader, told of the new selection, finds the row where it now is
    if (reveal)
        showSelectedRow ();
    for (auto& eventView : visibleEventViews)
        eventView->setSelected (eventView->record == selectedRow.record ());
    if (auto* list = viewport != nullptr ? viewport->getAccessibilityHandler () : nullptr)
        list->notifyAccessibilityEvent (juce::AccessibilityEvent::rowSelectionChanged);
}

void EventListView::showSelectedRow ()
{
    if (const auto row = selectedRow.row ())
        showRow (static_cast<int> (*row));
}

void EventListView::focusSelectedRow ()
{
    // VoiceOver moves through a table by its selection, not its focus: focusing the row moves the screen reader
    // there when the keyboard moved the selection
    if (const auto row = selectedRow.row ())
        if (auto* view = viewForRow (static_cast<int> (*row)))
            if (auto* handler = view->getAccessibilityHandler ())
                handler->grabFocus ();
}

void EventListView::toggleSelection (uint64_t sequence)
{
    if (selectedRow.record () != sequence)
    {
        select (sequence);
        focusSelectedRow ();
        return;
    }
    selectedRow.clear ();
    selectionChanged ();
}

void EventListView::selectForScreenReader ()
{
    if (viewport == nullptr)
        return;
    if (const auto row = selectedRow.row (); row && viewForRow (static_cast<int> (*row)))
        return;
    const int row = rows.lastRowShown (viewArea ());
    if (row >= 0)
        select (sequenceOf (row));
}

SelectedRow::OnScreen EventListView::rowsOnScreen () const
{
    return viewport != nullptr ? rows.rowsShown (viewArea ()) : SelectedRow::OnScreen {};
}

bool EventListView::handleKey (const juce::KeyPress& key)
{
    if (key.getModifiers ().isAnyModifierKeyDown ())
        return false;

    if (key == juce::KeyPress::escapeKey)
    {
        if (!selectedRow.record ())
            return false;
        selectedRow.clear ();
        selectionChanged ();
        return true;
    }

    if (key == juce::KeyPress::returnKey || key == juce::KeyPress::spaceKey)
    {
        if (const auto record = selectedRow.record ())
        {
            DetailChoice { appContext }.toggleRecord (*record);
            return true;
        }
        return false;
    }

    using Key = SelectedRow::Key;
    std::optional<Key> move;
    const auto code = key.getKeyCode ();
    if (code == juce::KeyPress::upKey)
        move = Key::up;
    else if (code == juce::KeyPress::downKey)
        move = Key::down;
    else if (code == juce::KeyPress::pageUpKey)
        move = Key::pageUp;
    else if (code == juce::KeyPress::pageDownKey)
        move = Key::pageDown;
    else if (code == juce::KeyPress::homeKey)
        move = Key::home;
    else if (code == juce::KeyPress::endKey)
        move = Key::end;
    if (!move)
        return false;

    if (selectedRow.move (*move, rowsOnScreen ()))
    {
        selectionChanged ();
        focusSelectedRow ();
    }
    else
        showSelectedRow ();
    return true;
}

void EventListView::RowClicks::mouseDown (const juce::MouseEvent& e)
{
    // the row is the click's component, or the ancestor of it that is a child of the list
    for (auto* c = e.eventComponent; c != nullptr && c != &list; c = c->getParentComponent ())
    {
        if (dynamic_cast<juce::Button*> (c) != nullptr)
            return;
        if (c->getParentComponent () == &list)
        {
            // a click selects a row where it is: the list scrolls no differently for it
            if (const int row = list.rowOfView (*c); row >= 0)
                list.select (list.sequenceOf (row), false);
            // a click anywhere on the list gives it the keyboard, whatever in the row would otherwise take it
            if (list.viewport != nullptr)
                list.viewport->grabKeyboardFocus ();
            return;
        }
    }
}

EventView* EventListView::viewForRow (int row) const
{
    if (!viewedRows ().contains (row))
        return nullptr;
    return visibleEventViews[static_cast<size_t> (row - firstViewRow)].get ();
}

int EventListView::rowOfView (const juce::Component& view) const
{
    for (size_t i = 0; i < visibleEventViews.size (); ++i)
        if (visibleEventViews[i].get () == &view)
            return firstViewRow + static_cast<int> (i);
    return -1;
}

void EventListView::showRow (int row)
{
    if (viewport == nullptr || row < 0 || row >= rows.size ())
        return;
    const int top     = rows.top (row);
    const int bottom  = rows.bottom (row);
    const int viewTop = viewport->getViewPositionY ();
    const int height  = viewport->getMaximumVisibleHeight ();
    if (top < viewTop || bottom - top > height)
        viewport->setViewPosition (0, top);
    else if (bottom > viewTop + height)
        viewport->setViewPosition (0, bottom - height);
    else
        return;
    visibleAreaChanged (viewport->getViewArea ());
    // at once, not soon: the screen reader is about to draw its outline round the row that moved
    if (auto* list = viewport->getAccessibilityHandler ())
        list->notifyAccessibilityEvent (juce::AccessibilityEvent::structureChanged);
}

void EventListView::structureChangedSoon ()
{
    if (structureChangePending)
        return;
    structureChangePending = true;
    juce::MessageManager::callAsync (
        [safe = juce::Component::SafePointer<EventListView> (this)]
        {
            if (safe == nullptr)
                return;
            safe->structureChangePending = false;
            if (auto* handler = safe->viewport != nullptr ? safe->viewport->getAccessibilityHandler () : nullptr)
                handler->notifyAccessibilityEvent (juce::AccessibilityEvent::structureChanged);
        });
}

std::unique_ptr<juce::AccessibilityHandler> EventListView::createListAccessibilityHandler (juce::Component& listComponent)
{
    class Table final : public juce::AccessibilityTableInterface
    {
    public:
        explicit Table (EventListView& theList)
        : list { theList }
        {
        }

        int getNumRows () const override { return list.numRows (); }
        int getNumColumns () const override { return 1; }
        const juce::AccessibilityHandler* getHeaderHandler () const override { return nullptr; }
        const juce::AccessibilityHandler* getCellHandler (int, int) const override { return nullptr; }

        const juce::AccessibilityHandler* getRowHandler (int row) const override
        {
            auto* view = list.viewForRow (row);
            return view != nullptr ? view->getAccessibilityHandler () : nullptr;
        }

        juce::Optional<Span> getRowSpan (const juce::AccessibilityHandler& handler) const override
        {
            const auto row = list.rowOfView (handler.getComponent ());
            return row != -1 ? juce::makeOptional (Span { row, 1 }) : juce::nullopt;
        }

        juce::Optional<Span> getColumnSpan (const juce::AccessibilityHandler&) const override { return Span { 0, 1 }; }

        void showCell (const juce::AccessibilityHandler& handler) const override
        {
            if (const auto row = getRowSpan (handler))
                list.showRow (row->begin);
        }

    private:
        EventListView& list;
    };

    // a screen reader goes into the list at its selected row: one arriving at the list with none on screen selects
    // one there, or it would try the first row, which is off screen when the list is scrolled and has no handler
    return std::make_unique<juce::AccessibilityHandler> (
        listComponent, juce::AccessibilityRole::list,
        juce::AccessibilityActions ().addAction (juce::AccessibilityActionType::focus,
                                                 [this] { selectForScreenReader (); }),
        juce::AccessibilityHandler::Interfaces { std::make_unique<Table> (*this) });
}

void EventListView::scrollToBottom ()
{
    if (viewport != nullptr)
        viewport->setViewPosition (0, getHeight ()); // the viewport limits this to its last position
}

void EventListView::forceRebuild ()
{
    const int newWidth = getWidth ();
    DBG ("EventListView::forceRebuild at width: " << newWidth);
    // this rebuild does the work of any that is waiting
    stopTimer ();
    cancelPendingUpdate ();

    // Save scroll position before clear(): setting content height to 0 forces the
    // viewport back to the top, losing where the user was.
    const int savedViewY = (viewport != nullptr) ? viewport->getViewPositionY () : 0;
    const int oldHeight  = getHeight ();
    const bool following = rows.isFollowing ();

    renderSettings = RenderSettings::from (persistentContext);
    runtimeContext.sourceArrowWidth = sourceArrowWidth ();

    isRecalculating = true;
    while (!visibleEventViews.empty ())
        dropBottomView ();
    setSize (newWidth, 0);
    rows.rebuild (measureRows (0, numRows ()));
    const int newHeight = rows.contentHeight ();

    // Keep isRecalculating = true through setSize so the scrollBarMoved notification
    // that fires when content grows back from 0 doesn't trigger visibleAreaChanged
    // prematurely at the wrong (top) position.
    setSize (newWidth, newHeight);
    isRecalculating = false;

    if (viewport != nullptr)
    {
        // A list showing the last row stays at the bottom. Otherwise restore the proportional scroll
        // position: event heights may differ after a settings change (e.g. number format) or a new
        // width, so map proportionally rather than using the raw pixel offset.
        if (following)
            scrollToBottom ();
        else if (oldHeight > 0 && newHeight > 0)
            viewport->setViewPosition (0, juce::roundToInt ((double) savedViewY / oldHeight * newHeight));

        // Unconditionally populate the visible views for whatever position we're at now.
        // setViewPosition may or may not fire scrollBarMoved depending on whether the
        // position actually changed; this call guarantees the deque is filled.
        visibleAreaChanged (viewport->getViewArea ());
    }
    structureChangedSoon ();
}

void EventListView::restyleVisibleViews ()
{
    const int first = firstViewRow;
    if (visibleEventViews.empty () || first + static_cast<int> (visibleEventViews.size ()) > numRows ())
    {
        // nothing on screen, or rows that are no longer there: the rebuild sorts it out
        if (!visibleEventViews.empty ())
            rebuildSoon ();
        return;
    }

    for (size_t i = 0; i < visibleEventViews.size (); ++i)
    {
        auto& eventView       = visibleEventViews[i];
        const auto position   = eventView->getPosition ();
        returnToPool (std::move (eventView));
        eventView = createEventView (first + static_cast<int> (i), getWidth ());
        eventView->setTopLeftPosition (position);
        addAndMakeVisible (eventView.get ());
    }
}

void EventListView::refreshVisibleViews ()
{
    for (auto& eventView : visibleEventViews)
        eventView->refreshLayout ();
}


void EventListView::paint (juce::Graphics& g)
{
    const auto& palette = _10PinLookAndFeel::paletteFor (*this);
    g.fillAll (palette.deepBackground.get ());

    auto bounds = getLocalBounds ();
    g.setColour (palette.divider.get ());
    g.drawHorizontalLine (bounds.getBottom () - 1, bounds.getX (), bounds.getRight ());
}

void EventListView::visibleAreaChanged (const juce::Rectangle<int>& newVisibleArea)
{
    if (isRecalculating)
        return;
    rows.visibleAreaChanged (newVisibleArea);
    if (applyPlan (rows.plan (viewedRows (), newVisibleArea)))
        structureChangedSoon ();
}

#if RUN_UNIT_TESTS
#include "test/test_EventListView.inl"
#endif
