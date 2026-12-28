// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
    // monotonic counter; increment to unmute every endpoint (EndpointMutes does).
    MAKE_VALUE_MEMBER (int, showAllEndpoints, 0);
    /// True while any filter hides something (a type, direction, group or channel off, or an endpoint muted).
    MAKE_VALUE_MEMBER (bool, filterNarrowed, false);
    /// Records in the filtered view and in the capture log, updated once per tick.
    MAKE_VALUE_MEMBER (int, shownRecords, 0);
    MAKE_VALUE_MEMBER (int, totalRecords, 0);
    /// The capture log's end sequence number, updated once per tick: changes with every new record, even while the
    /// event limit keeps totalRecords the same.
    MAKE_VALUE_MEMBER (juce::int64, recordsEnd, 0);
    /// True once the event limit has dropped records from the current capture.
    MAKE_VALUE_MEMBER (bool, recordsDropped, false);

    MidiProperties midiProperties { *this };
    /// The app's own endpoint as it stands this run.
    AppEndpointState appEndpoint { *this };
};
