// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <algorithm>
#include <deque>
#include <functional>
#include <optional>
#include <vector>

#include "captureLog.h"

namespace scope
{

/**
 * @brief The subset of the capture log currently shown: the sequence numbers of the records the filter accepts.
 *
 * Call update () once per tick: it scans the records appended since the last update and tells listeners about the
 * new rows in a single rowsAppended () call. Rows whose records the log has dropped go first, in a single
 * rowsDropped () call. Changing the filter, or finding that the log was cleared, rebuilds the
 * rows and sends rowsReset ().
 */
class FilteredView
{
public:
    /// Decides whether the record with the given sequence number is shown.
    using Filter = std::function<bool (const CaptureLog&, uint64_t)>;

    struct Listener
    {
        virtual ~Listener ()                                        = default;
        virtual void rowsAppended (size_t firstRow, size_t count) = 0;
        /// The first \c count rows are gone, and every other row is now that many rows earlier.
        virtual void rowsDropped (size_t count) = 0;
        virtual void rowsReset ()                                   = 0;
    };

    explicit FilteredView (const CaptureLog& theLog)
    : log { theLog }
    , scannedTo { theLog.firstSequence () }
    , logFirstSeq { theLog.firstSequence () }
    {
    }

    /// Replaces the filter (an empty one accepts everything), rebuilds the rows and notifies a reset.
    void setFilter (Filter newFilter);

    /// Drops the rows of dropped records and adds rows for records appended since the last update, or rebuilds if no
    /// record it had seen is left (the log was cleared).
    void update ();

    size_t size () const { return rows.size (); }
    uint64_t sequence (size_t row) const { return rows[row]; }
    /// The row that shows the record with this sequence number, or none if the filter hides it or it is not in
    /// the log.
    std::optional<size_t> rowOf (uint64_t sequence) const
    {
        const auto it = std::lower_bound (rows.begin (), rows.end (), sequence);
        if (it == rows.end () || *it != sequence)
            return std::nullopt;
        return static_cast<size_t> (it - rows.begin ());
    }

    void addListener (Listener* l) { listeners.push_back (l); }
    void removeListener (Listener* l) { std::erase (listeners, l); }

private:
    void rebuild ();
    /// Scans the log from \c scannedTo to its end; returns how many rows were added.
    size_t scan ();

    const CaptureLog& log;
    uint64_t scannedTo;
    uint64_t logFirstSeq;
    Filter filter;
    std::deque<uint64_t> rows;
    std::vector<Listener*> listeners;
};

} // namespace scope
