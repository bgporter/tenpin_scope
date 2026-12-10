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

int lastRowShown (const std::vector<int>& positions, int contentHeight, int top, int bottom)
{
    if (positions.empty ())
        return -1;
    // the row at the bottom edge, then up from it until a row starts above the view
    const auto after = std::upper_bound (positions.begin (), positions.end (), bottom - 1);
    const int edge   = std::max (0, static_cast<int> (std::distance (positions.begin (), after)) - 1);
    for (int row = edge; row >= 0 && positions[static_cast<size_t> (row)] >= top; --row)
    {
        const auto next = static_cast<size_t> (row) + 1;
        const int end   = next < positions.size () ? positions[next] : contentHeight;
        if (end <= bottom)
            return row;
    }
    return edge;
}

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
    lastAppendMs = juce::Time::getMillisecondCounter ();
    // first: whether the list follows these rows depends on where the selection is. A selection on the last row
    // moves on with the newest only while the list follows; scrolled away, it stays on its record.
    const auto wasSelected = selectedRow.record ();
    if (followHeld || (viewport != nullptr && showsLastRow (viewport->getViewArea ())))
        selectedRow.rowsAppended (firstRow);
    for (auto row = firstRow; row < firstRow + count; ++row)
        addRow (static_cast<int> (row));
    // drawn and told to assistive technology; the screen reader's focus is left where it is, or it would read
    // every new row as it streams in
    if (selectedRow.record () != wasSelected)
        selectionChanged (false);
    structureChangedSoon ();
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

void EventListView::clear ()
{
    TRACE_ ("EventListView::clear");
    while (!visibleEventViews.empty ())
    {
        returnToPool (std::move (visibleEventViews.front ()));
        visibleEventViews.pop_front ();
    }
    visibleEventRange = juce::Range<int> ();
    eventPositions.clear ();
    setSize (getWidth (), 0);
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
    if (!row || *row >= eventPositions.size ())
        return;
    const auto next   = *row + 1;
    const int bottom  = next < eventPositions.size () ? eventPositions[next] : getHeight ();
    // the viewport keeps the position within the list
    viewport->setViewPosition (0, juce::jmax (0, bottom - viewport->getMaximumVisibleHeight ()));
    visibleAreaChanged (viewport->getViewArea ());
}

void EventListView::updateDetailHighlights ()
{
    // each view knows its own record: the visible range can run ahead of the views while rows are added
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

int EventListView::measureRow (int row, int width, const RowMeasure& measure, const rowLayout::Columns& columns)
{
    return measure.height (renderRow (row), width, columns);
}

void EventListView::addRow (int index)
{

    // we always need to know where this new view should be positioned, and we
    // always need to grow the component to hold it, whether we are about to actually
    // display it or not.
    // When we add a new event, it always begins at the current height
    // of this view.

    const auto row           = renderRow (index);
    const auto eventPosition = getHeight ();
    const auto eventHeight   = rowMeasure ().height (row, getWidth (), rowLayout::Columns::from (runtimeContext));
    eventPositions.push_back (eventPosition);

    // Always grow the content to include this event, even if we won't display it.
    setSize (getWidth (), eventPosition + eventHeight);


    // Decide whether the viewport was following the bottom before this event.
    // "At bottom" means the previous last event was visible; we check against
    // its top pixel rather than the exact content-bottom to avoid a permanent
    // failure from a small rounding/scrollbar discrepancy (observed ~8 px
    // in practice).
    const auto viewportHeight = viewport->getMaximumVisibleHeight ();
    const auto viewPosY       = viewport->getViewPositionY ();
    const bool wasAtBottom    = followHeld || (viewportHeight == 0) || (index == 0)
                             || (viewPosY + viewportHeight > eventPositions[index - 1]);

    // A selected row other than the last holds the list where it is, as if the user had scrolled up, until the
    // selection goes or reaches the last row. A new row inside the visible area still gets its view.
    if (wasAtBottom && !selectedRow.letsListFollow ())
    {
        followHeld  = true;
        visibleArea = {};
        visibleAreaChanged (viewport->getViewArea ());
        return;
    }
    followHeld = false;

    // New event is below the visible area: no EventView. visibleAreaChanged will build one when the user
    // scrolls there.
    if (!wasAtBottom)
        return;

    // We are following the bottom: display the new event, scroll to it, then
    // immediately trim any views that have scrolled off the top.  We call
    // visibleAreaChanged directly here rather than waiting for the async
    // scrollBarMoved notification -- without this, many events accumulate in
    // the deque between message-loop cycles before a single batch trim fires.
    // After a hold the rows before this one may have no views: visibleAreaChanged builds them, in order.
    if (visibleEventRange.isEmpty () || visibleEventRange.getEnd () == index)
        displayEvent (createEventView (index, row, getWidth ()), index, InsertionPoint::bottom);
    scrollToBottom ();
    visibleAreaChanged (viewport->getViewArea ());
}

void EventListView::displayEvent (std::unique_ptr<EventView> eventView, int index, InsertionPoint insertionPoint)
{
    if (eventView == nullptr)
    {
        ERROR_ ("EventListView::displayEvent: eventView is nullptr");
        return;
    }
    if (index < 0 || index >= static_cast<int> (eventPositions.size ()))
    {
        ERROR_ ("EventListView::displayEvent: index is out of bounds");
        return;
    }
    eventView->setTopLeftPosition (0, eventPositions[index]);
    addAndMakeVisible (eventView.get ());

    switch (insertionPoint)
    {
        case InsertionPoint::top:
            visibleEventViews.push_front (std::move (eventView));
            visibleEventRange.setStart (visibleEventRange.isEmpty () ? index
                                                                     : std::min (visibleEventRange.getStart (), index));
            break;
        case InsertionPoint::bottom:
            visibleEventViews.push_back (std::move (eventView));
            if (visibleEventRange.isEmpty ())
                visibleEventRange.setStart (index);
            visibleEventRange.setEnd (index + 1);
            break;
    }
}

void EventListView::returnToPool (std::unique_ptr<EventView> eventView)
{
    if (auto* handler = eventView->getAccessibilityHandler ())
        handler->giveAwayFocus ();
    removeChildComponent (eventView.get ());
    eventViewPool.returnEventView (std::move (eventView));
}

void EventListView::hideEvent (InsertionPoint insertionPoint)
{
    switch (insertionPoint)
    {
        case InsertionPoint::top:
        {
            returnToPool (std::move (visibleEventViews.front ()));
            visibleEventViews.pop_front ();
            visibleEventRange.setStart (visibleEventRange.getStart () + 1);
            break;
        }
        case InsertionPoint::bottom:
        {
            returnToPool (std::move (visibleEventViews.back ()));
            visibleEventViews.pop_back ();
            visibleEventRange.setEnd (visibleEventRange.getEnd () - 1);
            break;
        }
    }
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
    const bool following    = showsLastRow (viewport->getViewArea ());
    const bool widthChanges = listWidth != getWidth ();
    viewport->setBounds (viewportBounds);
    widthChanged (listWidth);
    // a shorter viewport would otherwise leave the last row below it
    if (following && widthChanges)
        scrollToBottom ();
    visibleAreaChanged (viewport->getViewArea ());
}

bool EventListView::showsLastRow (const juce::Rectangle<int>& area) const
{
    return !area.isEmpty () && !eventPositions.empty () && area.getBottom () > eventPositions.back ();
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
    const auto area = viewport->getViewArea ();
    const int row   = lastRowShown (eventPositions, getHeight (), area.getY (), area.getBottom ());
    if (row >= 0)
        select (sequenceOf (row));
}

SelectedRow::OnScreen EventListView::rowsOnScreen () const
{
    if (viewport == nullptr || eventPositions.empty ())
        return {};
    const auto area = viewport->getViewArea ();
    const int last  = lastRowShown (eventPositions, getHeight (), area.getY (), area.getBottom ());
    // the row at the top edge, or the one after it if it starts above the view
    int first = findEventAtYPosition (area.getY ());
    if (eventPositions[static_cast<size_t> (first)] < area.getY () && first < last)
        ++first;
    return { first, last };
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
    const auto first = visibleEventRange.getStart ();
    if (row < first || row - first >= static_cast<int> (visibleEventViews.size ()))
        return nullptr;
    return visibleEventViews[static_cast<size_t> (row - first)].get ();
}

int EventListView::rowOfView (const juce::Component& view) const
{
    for (size_t i = 0; i < visibleEventViews.size (); ++i)
        if (visibleEventViews[i].get () == &view)
            return visibleEventRange.getStart () + static_cast<int> (i);
    return -1;
}

void EventListView::showRow (int row)
{
    if (viewport == nullptr || row < 0 || row >= static_cast<int> (eventPositions.size ()))
        return;
    const auto next   = static_cast<size_t> (row) + 1;
    const int top     = eventPositions[static_cast<size_t> (row)];
    const int bottom  = next < eventPositions.size () ? eventPositions[next] : getHeight ();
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
    const bool following = viewport != nullptr && showsLastRow (viewport->getViewArea ());

    renderSettings = RenderSettings::from (persistentContext);

    isRecalculating = true;
    int newHeight { 0 };
    clear ();
    setSize (newWidth, 0);

    const auto measure = rowMeasure ();
    const auto columns = rowLayout::Columns::from (runtimeContext);
    for (int i = 0; i < numRows (); ++i)
    {
        eventPositions.push_back (newHeight);
        newHeight += measureRow (i, newWidth, measure, columns);
    }

    // Keep isRecalculating = true through setSize so the scrollBarMoved notification
    // that fires when content grows back from 0 doesn't trigger visibleAreaChanged
    // prematurely at the wrong (top) position.
    visibleArea = {};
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
    const int first = visibleEventRange.getStart ();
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

    if (visibleArea == newVisibleArea)
        return;

    visibleArea = newVisibleArea;

    DBG ("visibleAreaChanged: " << newVisibleArea.toString ());

    int firstVisible    = findEventAtYPosition (newVisibleArea.getY ());
    const auto newStart = std::max (firstVisible - 2, 0);
    int lastVisible     = findEventAtYPosition (newVisibleArea.getBottom ());
    // Only rows already added have a position: while rowsAppended adds a batch one row at a time, numRows ()
    // already counts the rest of the batch, and each of those rows is displayed by its own addRow.
    const auto newEnd   = std::min (lastVisible + 2, static_cast<int> (eventPositions.size ()));

    DBG ("firstVisible: " << newStart << " lastVisible: " << newEnd);
    juce::Range<int> newVisibleRange (newStart, newEnd);
    if (newVisibleRange == visibleEventRange)
        return;

    const auto currentStart = visibleEventRange.getStart ();
    const auto currentEnd   = visibleEventRange.getEnd ();

    // case 1: there's no overlap between the new visible range and the current visible range
    if (!newVisibleRange.intersects (visibleEventRange))
    {
        DBG ("***************** NO OVERLAP *****************");
        // clear all visible event views
        while (!visibleEventViews.empty ())
            hideEvent (InsertionPoint::bottom);
        // ensure clean state -- hideEvent decrements the range end but may leave
        // a non-empty start behind (e.g. [5,5)), reset to truly empty so that
        // the first displayEvent call below correctly reinitialises it.
        visibleEventRange = {};
        // add the new visible event views
        for (auto i { newStart }; i < newEnd; ++i)
        {
            auto eventView { createEventView (i, getWidth ()) };
            if (eventView == nullptr)
                continue;
            displayEvent (std::move (eventView), i, InsertionPoint::bottom);
        }
    }
    else
    {
        // case 2: changes at the beginning of the current visible range
        if (newStart > currentStart)
        {
            DBG ("*****DELETE EVENTS " << currentStart << ".." << newStart << " ABOVE THE CURRENT VISIBLE RANGE*****");
            const auto toRemove = std::min (newStart - currentStart, static_cast<int> (visibleEventViews.size ()));
            for (auto i = 0; i < toRemove; ++i)
                hideEvent (InsertionPoint::top);
        }
        else if (newStart < currentStart)
        {
            DBG ("*****ADD EVENTS " << newStart << ".." << currentStart << " ABOVE THE CURRENT VISIBLE RANGE*****");
            // add events above the current visible range (reverse order so front = newStart)
            for (auto i = currentStart - 1; i >= newStart; --i)
            {
                if (auto eventView { createEventView (i, getWidth ()) })
                    displayEvent (std::move (eventView), i, InsertionPoint::top);
            }
        }
        // case 3: changes at the end of the current visible range
        if (newEnd < currentEnd)
        {
            DBG ("*****DELETE EVENTS " << newEnd << ".." << currentEnd << " BELOW THE CURRENT VISIBLE RANGE*****");
            const auto toRemove = std::min (currentEnd - newEnd, static_cast<int> (visibleEventViews.size ()));
            for (auto i = 0; i < toRemove; ++i)
                hideEvent (InsertionPoint::bottom);
        }
        else if (newEnd > currentEnd)
        {
            DBG ("*****ADD EVENTS " << currentEnd << ".." << newEnd << " BELOW THE CURRENT VISIBLE RANGE*****");
            // add 1..n events below the current visible range
            for (auto i { currentEnd }; i < newEnd; ++i)
            {
                if (auto eventView { createEventView (i, getWidth ()) })
                    displayEvent (std::move (eventView), i, InsertionPoint::bottom);
            }
        }
    }
    structureChangedSoon ();
    // visibleEventRange is maintained incrementally by displayEvent/hideEvent;
    // do NOT override it here with newVisibleRange, which could claim a range
    // larger than what was actually populated (e.g. if any createEventView calls
    // returned nullptr, the deque would be shorter than the range implies).
}

int EventListView::findEventAtYPosition (int yPos) const
{
    if (eventPositions.empty ())
        return 0;

    // eventPositions[i] is the top-y of event i, in ascending order.
    // Find the last event whose top is <= yPos (i.e. the event that owns yPos).
    auto it = std::upper_bound (eventPositions.begin (), eventPositions.end (), yPos);
    if (it == eventPositions.begin ())
        return 0;
    return static_cast<int> (std::distance (eventPositions.begin (), std::prev (it)));
}

#include "test/test_EventListView.inl"
