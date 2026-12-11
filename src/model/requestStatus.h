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

#include "deviceInfo.h"
#include "statusLevel.h"

/**
 * @brief How each request to a device reads as a status line, in words and level. The detail panel's tabs and the
 * screen reader's announcements (DeviceInfo::statuses) both use these, so they say the same thing.
 */
namespace requestStatus
{

/// What the list says beside a resource that has no data to show: "Waiting...", "No reply", "Not sent", "Status
/// 404", "Needs a resId" (one that needs a resId and has none); for a resId, also "Not read yet" or that it is not a
/// valid resId. A list read in pages says "Reading more..." while a later page is on its way, and why one failed.
/// Empty when it has data or (an ordinary resource) has not been asked for. A warning for no reply or not sent; an
/// error for an error status, a later page that failed or an invalid resId.
StatusLine readLine (ResourceInfo& resource, double now);
/// Where the resource's last Set stands: "Setting...", "Set OK", "Set: no reply" or "Set: not sent" (a warning),
/// "Set failed: <why>" (an error); empty when nothing has been asked.
StatusLine setLine (ResourceInfo& resource, double now);
/// Where the resource's subscription stands: "Subscribing...", "Subscribed", "Unsubscribing...", "Ended by device",
/// "Suspended" (while recording is paused), "Lost: device restarted", "Subscribe: no reply" or "Subscribe: not sent"
/// (a warning), "Subscribe failed: <why>" (an error), and the same for unsubscribing; empty when it never had one.
StatusLine subscribeLine (ResourceInfo& resource, double now);
/// The note beside a profile's switch: why the last request did not take ("Rejected: <why>", an error; "No reply..."
/// or "Not sent", a warning), or empty.
StatusLine profileSwitchLine (ProfileInfo& profile, double now);

/// A profile ID as ten hex digits in pairs, "7E 00 01 02 03".
juce::String profileIdText (const scope::ProfileId& id);
/// The warning for a resId PE does not allow (outside a-z, 0-9 and _).
juce::String invalidResIdText ();

} // namespace requestStatus
