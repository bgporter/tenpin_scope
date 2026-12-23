// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "filteredView.h"
#include "ingest.h"

namespace scope
{

/**
 * @brief Everything recorded since the last clear, and what records it: the capture log, the ingest that writes
 * to it, and the filtered view the event list shows.
 *
 * Endpoints register here to get the index their records carry, so a record's endpoint name can be looked up
 * rather than stored with it.
 */
struct Capture
{
    /// \c registry says which profiles are known and how they interpret.
    explicit Capture (const ProfileRegistry& registry = ProfileRegistry::standard ())
    : ingest { log, registry }
    {
    }

    CaptureLog log;
    Ingest ingest;
    FilteredView view { log };

    /// Returns the endpoint index for records from this endpoint.
    int addEndpoint (std::string name)
    {
        endpointNames.push_back (std::move (name));
        return static_cast<int> (endpointNames.size ()) - 1;
    }
    void setEndpointName (int index, std::string name)
    {
        if (index >= 0 && index < static_cast<int> (endpointNames.size ()))
            endpointNames[static_cast<size_t> (index)] = std::move (name);
    }
    /// Has these names, by endpoint index, in place of those it had, which it returns.
    std::vector<std::string> replaceEndpointNames (std::vector<std::string> names)
    {
        return std::exchange (endpointNames, std::move (names));
    }
    std::string_view endpointName (int index) const
    {
        if (index >= 0 && index < static_cast<int> (endpointNames.size ()))
            return endpointNames[static_cast<size_t> (index)];
        return {};
    }

private:
    std::vector<std::string> endpointNames;
};

} // namespace scope
