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

#include <cello/cello.h>

#include "appEndpointState.h"
#include "midiProperties.h"

class RuntimeContext : public cello::Object
{
public:
    static const inline juce::Identifier type { "RuntimeContext" };

    /**
     * @brief Construct a new RuntimeContext object
     *
     * @param parentOrSelf If the type of the object we're passed matches our type,
     * we'll wrap that directly; otherwise we will look for (or create) a defaulted
     * instance of our type as a child of the passed object.
     */
    RuntimeContext (const cello::Object& parentOrSelf)
    : cello::Object { type.toString (), parentOrSelf }
    {
        // properties in the runtime context are not undoable.
        setUndoManager (nullptr);
        // mirror the same constraints as PersistentContext so drag values stay valid
        sidebarWidth.onSet = [] (int v) { return std::clamp (v, 150, 400); };
        col1Width.onSet    = [] (int v) { return std::clamp (v, 20, 200); };
        col2Width.onSet    = [] (int v) { return std::clamp (v, 20, 200); };
        col3Width.onSet = [] (int v) { return std::clamp (v, 20, 400); };
        detailPanelHeight.onSet = [] (int v) { return std::clamp (v, 60, 2000); };
    }

    /// a 'temp' var where we can store the *last* sidebar width value during dragging.
    MAKE_VALUE_MEMBER (int, sidebarWidth, 200);
    /// @brief Cached event list column widths for use during drag operations.
    MAKE_VALUE_MEMBER (int, col1Width, 90);
    MAKE_VALUE_MEMBER (int, col2Width, 140);
    MAKE_VALUE_MEMBER (int, col3Width, 160);
    /// The Source column's width while the capture has one endpoint, when it shows only the arrow; 0 otherwise.
    /// Not a saved width: col2Width keeps that. EventListView sets it.
    MAKE_VALUE_MEMBER (int, sourceArrowWidth, 0);
    /// The endpoint index of the endpoint selected in the sidebar, or -1 for none.
    MAKE_VALUE_MEMBER (int, selectedEndpoint, -1);
    /// The detail panel's height while it is being dragged; saved to the PersistentContext when the drag ends.
    MAKE_VALUE_MEMBER (int, detailPanelHeight, 220);
    /// True when the detail panel shows a record (detailRecord); false when it shows the selected endpoint's device.
    MAKE_VALUE_MEMBER (bool, detailShowsRecord, false);
    /// The sequence number of the record the detail panel shows, or last showed; 0 for none.
    MAKE_VALUE_MEMBER (juce::int64, detailRecord, 0);
    // used to control the slide in/out of the settings window.
    MAKE_VALUE_MEMBER (float, settingsPos, 0.f);
    // monotonic counter; increment to trigger a clear of all endpoint event lists.
    MAKE_VALUE_MEMBER (int, clearEvents, 0);
    // monotonic counter; increment to show every hidden endpoint again (MidiController does).
    MAKE_VALUE_MEMBER (int, showAllEndpoints, 0);
    /// True while any filter hides something (a type, direction, group or channel off, or an endpoint hidden).
    MAKE_VALUE_MEMBER (bool, filterNarrowed, false);
    /// Records in the filtered view and in the capture log, updated once per tick.
    MAKE_VALUE_MEMBER (int, shownRecords, 0);
    MAKE_VALUE_MEMBER (int, totalRecords, 0);

    MidiProperties midiProperties { *this };
    /// The app's own endpoint as it stands this run.
    AppEndpointState appEndpoint { *this };
};
