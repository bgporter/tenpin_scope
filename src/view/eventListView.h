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
#include "model/appContext.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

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
