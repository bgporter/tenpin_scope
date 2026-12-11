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

#include <vector>

#include <JuceHeader.h>

#include "model/deviceInfo.h"
#include "model/requestStatus.h"
#include "model/statusLevel.h"

/// How a DeviceInfo reads in the Endpoint tab.
namespace deviceInfoText
{

struct Field
{
    juce::String label;
    juce::String value;
};

/// What stands in for a value the device has not told us.
const juce::String unknown { juce::String::fromUTF8 ("\xe2\x80\x94") };

/// The endpoint-level fields, in the order the tab lists them.
std::vector<Field> endpointFields (DeviceInfo& info);

/// What the MUID column says when a block claims MIDI-CI and nothing answered; the table colours it.
const juce::String noReply { "No reply" };

/// The function block table's column titles.
std::vector<juce::String> functionBlockColumns ();
/// One function block as a table row, one string per column. \c now decides whether a pending MIDI-CI Discovery is
/// still waiting or has gone unanswered.
std::vector<juce::String> functionBlockRow (FunctionBlockInfo& block, double now = DeviceInfo::now ());

/// A MIDI-CI message version/format as people write it: "1.1", "1.2"; "No" for none.
juce::String ciVersionText (int version);
/// What the CiCategory bits in a Discovery Reply say a block supports, as a list: "Profiles, Properties".
juce::String ciCategoriesText (int categories);
/// The MUID as seven hex digits, "0x0ABCDEF".
juce::String muidText (int muid);

/// Three manufacturer ID bytes packed first-byte-first, as "00 21 09".
juce::String manufacturerText (int packed);
/// Four software revision bytes packed first-byte-first, as "1.2.3.4".
juce::String revisionText (int packed);
/// The Profiles table's column titles.
std::vector<juce::String> profileColumns ();
/// A table row as a screen reader says it: "column: cell" for each cell, comma-separated; empty cells are left out.
juce::String spokenRow (const std::vector<juce::String>& columns, const std::vector<juce::String>& cells);
/// One profile as a table row: its ID, where it is, and whether it is on.
std::vector<juce::String> profileRow (ProfileInfo& profile);
/// What a profile's switch says: "Turn on" or "Turn off" when it can be used, what is in progress when it cannot.
juce::String profileSwitchLabel (ProfileInfo& profile, double now = DeviceInfo::now ());
/// Where a profile is: "Channel 3", "Group", "Function block"; with how many channels it is on, if it said.
juce::String profileTargetText (ProfileInfo& profile);
/// What a block's Profiles section says when there are no profiles to list; empty for \c data.
juce::String profileStatusText (FeatureStatus status);
/// What a block's Properties section says when there is no resource list to show; empty for \c data.
juce::String propertiesStatusText (FeatureStatus status);
/// What a resource that needs a resId says above its details: how many resIds it has, or that it needs one.
juce::String resIdCountText (ResourceInfo& resource);
/// A resource's ResourceList schema, pretty-printed under a "Schema:" line; empty if it has none.
juce::String resourceSchemaText (ResourceInfo& resource);
/// A warning when a block's Profiles or Properties status is that it did not answer or was not sent; none otherwise.
StatusLevel featureStatusLevel (FeatureStatus status);
/// A resource's name in the list: its name, with how many resIds it has if it needs one ("X-Program  (16)"); a
/// resId reads as itself and its link's title ("p01  Warm Pad").
juce::String resourceRowText (ResourceInfo& resource);
/// What the resource's ResourceList entry allows: Get, Set, Subscribe, resIds, pagination, flow control, its
/// media types and encodings, and whether it gave a schema or columns.
juce::String resourceCapabilitiesText (ResourceInfo& resource);
/// The line above a resource's data: its status, media type, encoding and size, and for a list read in pages how
/// much of it is read.
juce::String resourceSummaryText (ResourceInfo& resource);
/// How much of a list read in pages is read: "50 of 128 entries", or "50 read, total unknown"; empty for a resource
/// read whole.
juce::String pageCountText (ResourceInfo& resource);
/// Why a full Set cannot be sent (the list is partly read: "Read the whole list to send a full Set: 50 of 128 read");
/// empty when it can.
juce::String fullSetUnavailableText (ResourceInfo& resource);
/// Why the resource has no editor (it cannot be set, needs a resId, is not JSON, or takes only full Sets and is a
/// list partly read); empty when it can be edited.
juce::String editUnavailableText (ResourceInfo& resource);
/// A size in bytes as people write it: "312 bytes", "1.5 KB", "2.0 MB".
juce::String byteSizeText (int bytes);
/// How many spec problems there are, as a warning beside a status says it: "1 spec problem", "3 spec problems"; empty
/// for none.
juce::String specProblemCountText (int count);
/// The one-line status above the fields: empty when there is nothing to say.
juce::String statusText (DeviceInfo::Status status);

} // namespace deviceInfoText
