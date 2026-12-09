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

#include <cstdint>

#include "appContext.h"
#include "persistentContext.h"
#include "runtimeContext.h"

/**
 * @brief What the detail panel shows (a device, or one record in full) and whether it is showing.
 *
 * Whatever was asked for last is shown, and asking for what is already showing hides the panel. The menu's
 * Detail Panel item shows or hides it with what it last showed; until it has shown a record, that is the device
 * selected in the sidebar.
 */
class DetailChoice
{
public:
    explicit DetailChoice (AppContext& appContext);

    /// True while the panel is showing (whatever it shows).
    bool visible () const;
    /// True while the panel is showing the record with this sequence number.
    bool showsRecord (uint64_t sequence) const;
    /// True while the panel is showing the device of the endpoint with this index.
    bool showsDevice (int endpointIndex) const;

    /// An expandable row's button: shows its record, or hides the panel if it is showing it already.
    void toggleRecord (uint64_t sequence);
    /// An endpoint's info button: selects the endpoint and shows its device, or hides the panel if it is showing
    /// it already.
    void toggleDevice (int endpointIndex);
    /// The menu's Detail Panel item: shows or hides the panel, with what it last showed.
    void toggleVisible ();
    /// The panel's close button: hides it. Shown again, it shows what it showed.
    void hide ();

private:
    RuntimeContext runtimeContext;
    PersistentContext persistentContext;
};
