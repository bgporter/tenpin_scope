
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

#include <string>
#include <string_view>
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
