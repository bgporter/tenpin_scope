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

#include <JuceHeader.h>

#include "eventView.h"
#include "recordRenderer.h"
#include "rowLayout.h"
#include "selectedRow.h"
#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

/**
 * @brief The last row wholly inside the visible span from \c top to \c bottom of a list whose rows start at
 * \c positions and whose last row ends at \c contentHeight. If no row is wholly inside (one is taller than the
 * view), the row at the bottom edge; -1 when there are no rows.
 */
int lastRowShown (const std::vector<int>& positions, int contentHeight, int top, int bottom);

class EventListView : public juce::Component,
                      private scope::FilteredView::Listener,
                      private juce::AsyncUpdater,
                      private juce::Timer
{
public:
    EventListView (AppContext& theAppContext);
    ~EventListView () override;

    void paint (juce::Graphics& g) override;

    /// How long the width must stay the same before the rows are measured again.
    static constexpr int rebuildDelayMs { 100 };

    /**
     * @brief Removes all EventViews from the list/display, returning them to the pool
     * and clears the event positions.
     *
     */
    void clear ();

    /**
     * @brief Called when viewport scrolls to update visible views.
     * We need to:
     * - map from the visible area to the event indices
     * - remove any views that are no longer needed
     * - create any views that are needed, and add them to the visible event views
     * - position the views
     */
    void visibleAreaChanged (const juce::Rectangle<int>& newVisibleArea);

    /**
     * @brief Called when the width of the list changes. Resizes the visible views at once, and rebuilds the
     * positions of all rows after the width has stopped changing for rebuildDelayMs (at once for the first
     * width; while a resize handle is dragged, when the drag ends). Until then the positions are those of the
     * old width.
     */
    void widthChanged (int newWidth);

    /**
     * @brief Resizes the viewport that owns the list, and the list to the new width (see widthChanged). A list
     * that was showing its last row before the resize stays at the bottom when the width changes.
     */
    void resizeViewport (juce::Rectangle<int> viewportBounds, int listWidth);

    /**
     * @brief Force a full rebuild at the current width: re-reads the display settings, re-measures every row's
     * height from its Row, and builds EventViews for the visible rows only.
     */
    void forceRebuild ();

    /**
     * @brief Reflow only the currently-visible EventViews. Called during column
     * drag for a fast O(visible) preview. eventPositions is not updated; the
     * full forceRebuild() corrects everything on mouseUp.
     */
    void refreshVisibleViews ();

    /**
     * @brief The handler that makes \c listComponent, the EventListViewport showing this list, a list to assistive
     * technology: one row for each row of the filtered view, of which only those with an EventView (the rows on
     * screen) have a handler. See EventView::createAccessibilityHandler ().
     *
     * The viewport is the list, not this component: this one is as tall as every row together, and a screen reader
     * won't go into an element that reaches so far off the screen.
     */
    std::unique_ptr<juce::AccessibilityHandler> createListAccessibilityHandler (juce::Component& listComponent);

    /**
     * @brief Acts on a key pressed while the list has the keyboard focus: the arrow, page, Home and End keys move
     * the selected row, Enter or Space shows its record in the detail panel (or hides it, if it is there), and Esc
     * leaves no row selected.
     *
     * @return false for a key it does nothing with.
     */
    bool handleKey (const juce::KeyPress& key);

    /// Passed over by assistive technology: its rows belong to the viewport's list.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EventListView)

    int findEventAtYPosition (int yPos) const;
    void createViewsInRange (const juce::Range<int>& range);

    /**
     * @brief Called when the parent hierarchy changes, so we can find the
     * viewport that owns us.
     */
    void parentHierarchyChanged () override
    {
        if (viewport == nullptr)
            viewport = findParentComponentOfClass<juce::Viewport> ();
    }

    /// A row keeps the colours it was shown in, so a new palette or appearance shows the rows on screen again.
    void lookAndFeelChanged () override { restyleVisibleViews (); }

    /**
     * @brief Show each row on screen again, in place, in the current colours. Colours don't change a row's height,
     * so no row is measured: this costs the rows on screen, where forceRebuild () costs every row captured.
     */
    void restyleVisibleViews ();

    /**
     * @brief Determine if the new event should be displayed.
     */
    void rowsAppended (size_t firstRow, size_t count) override;
    void rowsReset () override;

    /// Rebuilds once for any number of display changes in one message loop pass (a drag end sends two).
    void rebuildSoon () { triggerAsyncUpdate (); }
    void handleAsyncUpdate () override { forceRebuild (); }
    void timerCallback () override { forceRebuild (); }

    /// Does this area reach past the top of the last row? If so, the list stays at the bottom.
    bool showsLastRow (const juce::Rectangle<int>& area) const;
    /// The selected row stopped the list following new rows; it follows them again once the selection lets it (see
    /// SelectedRow::letsListFollow ()).
    bool followHeld { false };

    /**
     * @brief Makes the row showing this record the selected row (see GLOSSARY.md), brought into view unless
     * \c reveal is false. A screen reader enters the list at the selected row.
     */
    void select (uint64_t sequence, bool reveal = true);
    /// Shows a change of the selected row: draws it, tells assistive technology, and if \c reveal brings it into view.
    void selectionChanged (bool reveal = true);
    /// Scrolls the least that brings the selected row into view, if there is one.
    void showSelectedRow ();
    /// Gives the selected row the screen reader's focus, so a screen reader reads the row the selection moved to.
    void focusSelectedRow ();
    /// Selects the row showing this record and gives it the screen reader's focus, or leaves no row selected if it is
    /// the selected row.
    void toggleSelection (uint64_t sequence);
    /// With no row selected, selects the last row wholly in view: where a screen reader arriving at the list starts.
    void selectForScreenReader ();
    /// The rows wholly in view, for the keys that move the selection.
    SelectedRow::OnScreen rowsOnScreen () const;

    /// Selects the row a click lands on; a click on a row's icon only does what the icon does.
    struct RowClicks : public juce::MouseListener
    {
        explicit RowClicks (EventListView& theList)
        : list { theList }
        {
        }
        void mouseDown (const juce::MouseEvent& e) override;
        EventListView& list;
    };
    RowClicks rowClicks { *this };

    /// The EventView showing a row of the filtered view, or nullptr if that row has none (it isn't on screen).
    EventView* viewForRow (int row) const;
    /// The row of the filtered view an EventView of this list shows, or -1 if it isn't one of the views on screen.
    int rowOfView (const juce::Component& view) const;
    /// Scrolls the least that brings the whole of a row into view (its top, if it is taller than the view).
    void showRow (int row);
    /// Tells assistive technology the rows have changed, once for any number of changes in one message loop pass.
    void structureChangedSoon ();
    /// A structureChanged notification is waiting to be sent.
    bool structureChangePending { false };
    void scrollToBottom ();

    /// Measures rows in the current fonts.
    RowMeasure rowMeasure ();
    /// The Row for a row of the filtered view, in the current display settings.
    Row renderRow (int row);
    /// The height of one row at this width, without building an EventView.
    int measureRow (int row, int width, const RowMeasure& measure, const rowLayout::Columns& columns);
    void addRow (int row);
    int numRows () const { return static_cast<int> (capture->view.size ()); }
    enum class InsertionPoint
    {
        top,
        bottom
    };

    void displayEvent (std::unique_ptr<EventView> eventView, int index, InsertionPoint insertionPoint);
    /// Takes an EventView off the list and back to the pool. A screen reader on it loses its place first: a view
    /// taken off the list has no handler, and the pool gives it another record.
    void returnToPool (std::unique_ptr<EventView> eventView);
    void hideEvent (InsertionPoint insertionPoint);

    std::unique_ptr<EventView> createEventView (int row, int width);
    /// An EventView showing \c rendered, the Row for row \c row; an expandable one's icon asks for its record.
    std::unique_ptr<EventView> createEventView (int row, const Row& rendered, int width);
    /// The sequence number of a row of the filtered view.
    uint64_t sequenceOf (int row) const { return capture->view.sequence (static_cast<size_t> (row)); }
    /// Highlights the icon of the visible row whose record is in the detail panel, and no other.
    void updateDetailHighlights ();
    /// Once the panel has taken its room, scrolls the record in the detail panel to the bottom of the list, just
    /// above the panel. Not while records are streaming in, when the list would scroll away from it again.
    void revealDetailRecordSoon ();
    void revealDetailRecord ();

    /// How long after the last record arrived the list counts as streaming.
    static constexpr juce::uint32 streamingMs { 1000 };
    /// When the last rows were appended, by juce::Time::getMillisecondCounter (); 0 for never.
    juce::uint32 lastAppendMs { 0 };
    class EventViewPool
    {
    public:
        EventViewPool (AppContext& theAppContext)
        : appContext (theAppContext)
        {
        }
        ~EventViewPool () = default;

        std::unique_ptr<EventView> getEventView ()
        {
            if (pool.empty ())
            {
                DBG ("EventViewPool: allocating (pool empty)");
                return std::make_unique<EventView> (appContext);
            }
            DBG ("EventViewPool: reusing from pool (size=" << pool.size () << ")");
            auto eventView = std::move (pool.top ());
            pool.pop ();
            return eventView;
        }

        void returnEventView (std::unique_ptr<EventView> view)
        {
            view->reset ();
            DBG ("EventViewPool: returning to pool (size now=" << (pool.size () + 1) << ")");
            pool.push (std::move (view));
        }

    private:
        std::stack<std::unique_ptr<EventView>> pool;
        AppContext appContext;
    };

    AppContext appContext;
    RuntimeContext runtimeContext;
    PersistentContext persistentContext;
    std::shared_ptr<scope::Capture> capture;
    /// The selected row, if there is one.
    SelectedRow selectedRow { capture->view, capture->log };

    juce::Viewport* viewport { nullptr };
    RecordRenderer renderer;
    /// Display settings used for every row; taken again on each full rebuild.
    RenderSettings renderSettings;
    EventViewPool eventViewPool;
    std::deque<std::unique_ptr<EventView>> visibleEventViews;
    juce::Range<int> visibleEventRange;
    juce::Rectangle<int> visibleArea;

    // upper-left y-position metadata (persistent for ALL events),
    // recalculated as needed.
    std::vector<int> eventPositions;

    // Guard against visibleAreaChanged firing mid-rebuild in widthChanged
    bool isRecalculating { false };
};

/**
 * @brief The viewport that shows an EventListView. To assistive technology it is the list of rows, as a
 * juce::ListBox is: see EventListView::createListAccessibilityHandler ().
 */
class EventListViewport : public juce::Viewport
{
public:
    /// \c theList need not be constructed yet; it is first used once the viewport is on screen.
    explicit EventListViewport (EventListView& theList)
    : list { theList }
    {
        // a screen reader finds the rows as this viewport's children
        setFocusContainerType (FocusContainerType::focusContainer);
        // the list takes the keys, as a juce::ListBox does; a click on a row gives it the keyboard focus
        setWantsKeyboardFocus (true);
    }

    bool keyPressed (const juce::KeyPress& key) override
    {
        return list.handleKey (key) || juce::Viewport::keyPressed (key);
    }

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return list.createListAccessibilityHandler (*this);
    }

private:
    EventListView& list;
};
