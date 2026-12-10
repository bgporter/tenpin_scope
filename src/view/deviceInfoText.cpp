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

#include "deviceInfoText.h"

namespace deviceInfoText
{

namespace
{
juce::String yesNo (bool b)
{
    return b ? "Yes" : "No";
}

juce::String orUnknown (const juce::String& text)
{
    return text.isEmpty () ? unknown : text;
}
} // namespace

juce::String manufacturerText (int packed)
{
    return juce::String::formatted ("%02X %02X %02X", (packed >> 16) & 0xFF, (packed >> 8) & 0xFF, packed & 0xFF);
}

juce::String revisionText (int packed)
{
    return juce::String::formatted ("%d.%d.%d.%d", (packed >> 24) & 0xFF, (packed >> 16) & 0xFF, (packed >> 8) & 0xFF,
                                    packed & 0xFF);
}

std::vector<Field> endpointFields (DeviceInfo& info)
{
    const bool hasEndpoint = info.hasEndpointInfo.get ();
    const bool hasIdentity = info.hasDeviceIdentity.get ();

    juce::String protocols = unknown;
    if (hasEndpoint)
    {
        juce::StringArray list;
        if (info.midi1Protocol.get ())
            list.add ("MIDI 1.0");
        if (info.midi2Protocol.get ())
            list.add ("MIDI 2.0");
        protocols = list.isEmpty () ? "None" : list.joinIntoString (", ");
    }

    return {
        { "Name", orUnknown (info.name.get ()) },
        { "Product instance ID", orUnknown (info.productInstanceId.get ()) },
        { "UMP version",
          hasEndpoint ? juce::String (info.umpVersionMajor.get ()) + "." + juce::String (info.umpVersionMinor.get ())
                      : unknown },
        { "Protocols", protocols },
        { "JR timestamps",
          hasEndpoint ? "Tx: " + yesNo (info.txJrTimestamp.get ()) + ", Rx: " + yesNo (info.rxJrTimestamp.get ())
                      : unknown },
        { "Function blocks",
          hasEndpoint ? juce::String (info.numFunctionBlocks.get ())
                            + (info.staticFunctionBlocks.get () ? " (static)" : " (dynamic)")
                      : unknown },
        { "Manufacturer", hasIdentity ? manufacturerText (info.manufacturerId.get ()) : unknown },
        { "Device family", hasIdentity ? "0x" + juce::String::toHexString (info.deviceFamily.get ()).toUpperCase () : unknown },
        { "Model", hasIdentity ? "0x" + juce::String::toHexString (info.modelNumber.get ()).toUpperCase () : unknown },
        { "Software revision", hasIdentity ? revisionText (info.softwareRevision.get ()) : unknown },
    };
}

juce::String ciVersionText (int version)
{
    switch (version)
    {
        case 0: return "No";
        case 1: return "1.1";
        case 2: return "1.2";
        default: return "v" + juce::String (version);
    }
}

juce::String ciCategoriesText (int categories)
{
    juce::StringArray list;
    if (categories & scope::CiCategory::protocolNegotiation)
        list.add ("Protocols");
    if (categories & scope::CiCategory::profileConfiguration)
        list.add ("Profiles");
    if (categories & scope::CiCategory::propertyExchange)
        list.add ("Properties");
    if (categories & scope::CiCategory::processInquiry)
        list.add ("Process Inquiry");
    return list.isEmpty () ? "None" : list.joinIntoString (", ");
}

juce::String muidText (int muid)
{
    return "0x" + juce::String::toHexString (muid).toUpperCase ().paddedLeft ('0', 7);
}

std::vector<juce::String> functionBlockColumns ()
{
    return { "#", "Name", "Direction", "Groups", "Active", "MIDI 1.0 port", "Sysex8 streams", "MIDI-CI", "MUID",
             "Supports" };
}

std::vector<juce::String> functionBlockRow (FunctionBlockInfo& block, double now)
{
    const auto number = juce::String (block.number.get ());
    const auto name   = orUnknown (block.name.get ());
    if (!block.hasInfo.get ())
        return { number, name, unknown, unknown, unknown, unknown, unknown, unknown, unknown, unknown };

    // MIDI-CI: what the block claims, then what Discovery found out
    const auto claimed = block.ciAssumed.get () ? juce::String ("Assumed") : ciVersionText (block.midiCiVersion.get ());
    juce::String muid  = unknown;
    juce::String supports = unknown;
    switch (block.ciStatus (now))
    {
        case CiStatus::none: break;
        case CiStatus::notAsked: muid = "Not asked"; break;
        case CiStatus::waiting: muid = "Waiting..."; break;
        case CiStatus::noReply: muid = noReply; break;
        case CiStatus::replied:
            muid     = muidText (block.ciMuid.get ());
            supports = ciCategoriesText (block.ciCategories.get ());
            break;
    }

    juce::String direction;
    switch (block.direction.get ())
    {
        case FunctionBlockInfo::directionInput: direction = "Input"; break;
        case FunctionBlockInfo::directionOutput: direction = "Output"; break;
        case FunctionBlockInfo::directionBidirectional: direction = "Bidirectional"; break;
        default: direction = "Reserved (" + juce::String (block.direction.get ()) + ")"; break;
    }

    // groups are shown 1-16, as everywhere else
    const int first = block.firstGroup.get () + 1;
    const int count = block.numGroups.get ();
    const auto groups = count <= 1 ? juce::String (first) : juce::String (first) + "-" + juce::String (first + count - 1);

    juce::String midi1;
    switch (block.midi1.get ())
    {
        case FunctionBlockInfo::midi1Unrestricted: midi1 = "Yes"; break;
        case FunctionBlockInfo::midi1Restricted: midi1 = "Yes, 31.25 kbps"; break;
        default: midi1 = "No"; break;
    }

    return { number, name, direction, groups, yesNo (block.active.get ()), midi1,
             juce::String (block.maxSysex8Streams.get ()), claimed, muid, supports };
}

juce::String profileIdText (const scope::ProfileId& id)
{
    return juce::String::formatted ("%02X %02X %02X %02X %02X", id.byte1, id.byte2, id.byte3, id.byte4, id.byte5);
}

juce::String profileTargetText (ProfileInfo& profile)
{
    const int address = profile.address.get ();
    juce::String where;
    if (address >= 0 && address <= 15)
        where = "Channel " + juce::String (address + 1);
    else if (address == ProfileInfo::addressGroup)
        where = "Group";
    else if (address == ProfileInfo::addressFunctionBlock)
        where = "Function block";
    else
        where = "Device ID 0x" + juce::String::toHexString (address).toUpperCase ();

    const int channels = profile.channels.get ();
    if (profile.enabled.get () && channels > 0)
        where += " (" + juce::String (channels) + (channels == 1 ? " channel)" : " channels)");
    return where;
}

std::vector<juce::String> profileColumns ()
{
    return { "Profile ID", "Target", "State" };
}

juce::String spokenRow (const std::vector<juce::String>& columns, const std::vector<juce::String>& cells)
{
    juce::StringArray parts;
    for (size_t i = 0; i < cells.size (); ++i)
    {
        if (cells[i].isEmpty ())
            continue;
        parts.add (i < columns.size () && columns[i].isNotEmpty () ? columns[i] + ": " + cells[i] : cells[i]);
    }
    return parts.joinIntoString (", ");
}

std::vector<juce::String> profileRow (ProfileInfo& profile)
{
    return { profileIdText (profile.id ()), profileTargetText (profile), profile.enabled.get () ? "Enabled" : "Disabled" };
}

juce::String profileSwitchLabel (ProfileInfo& profile, double now)
{
    switch (profile.switchStatus (now))
    {
        case SwitchStatus::pending: return "Sending...";
        case SwitchStatus::waiting: return "Waiting...";
        case SwitchStatus::noReply:
        case SwitchStatus::rejected: return "Retry";
        case SwitchStatus::idle: break;
    }
    return profile.enabled.get () ? "Turn off" : "Turn on";
}

juce::String profileSwitchNote (ProfileInfo& profile, double now)
{
    switch (profile.switchStatus (now))
    {
        case SwitchStatus::noReply:
            // asked for and never sent, which is not the device's doing
            if (profile.switchRequest.get () != 0)
                return "Not sent";
            return juce::String ("No reply: the device did not report it ") + (profile.switchTarget.get () ? "on" : "off");
        case SwitchStatus::rejected: return "Rejected: " + profile.switchRejection.get ();
        case SwitchStatus::pending:
        case SwitchStatus::waiting:
        case SwitchStatus::idle: break;
    }
    return {};
}

namespace
{
juce::String featureStatusText (FeatureStatus status, const juce::String& notSupported)
{
    switch (status)
    {
        case FeatureStatus::noCi: return "No MIDI-CI";
        case FeatureStatus::discoveryWaiting: return "Waiting for MIDI-CI Discovery...";
        case FeatureStatus::discoveryNoReply: return "No reply to MIDI-CI Discovery";
        case FeatureStatus::notSupported: return notSupported;
        case FeatureStatus::notAsked: return "Not asked yet";
        case FeatureStatus::waiting: return "Waiting for a reply...";
        case FeatureStatus::noReply: return "No reply";
        case FeatureStatus::data: break;
    }
    return {};
}
} // namespace

juce::String profileStatusText (FeatureStatus status)
{
    return featureStatusText (status, "Profiles not supported");
}

juce::String propertiesStatusText (FeatureStatus status)
{
    return featureStatusText (status, "Property Exchange not supported");
}

juce::String resourceStatusText (ResourceInfo& resource, double now)
{
    if (resource.needsResId ())
        return resource.resIds ().empty () ? juce::String ("Needs a resId") : juce::String ();
    const bool isResId = resource.resId.get ().isNotEmpty ();
    juce::String state;
    switch (resource.state (now))
    {
        case ResourceStatus::waiting: state = "Waiting..."; break;
        case ResourceStatus::noReply: state = "No reply"; break;
        case ResourceStatus::error: state = "Status " + juce::String (resource.status.get ()); break;
        case ResourceStatus::notAsked: state = isResId ? juce::String ("Not read yet") : juce::String (); break;
        case ResourceStatus::data:
            // what was read stays; the page after it is what is in question
            if (resource.isReadingMore ())
                state = "Reading more...";
            else if (resource.pageError.get ().isNotEmpty ())
                state = "Read more failed: " + resource.pageError.get ();
            break;
    }
    // a resId the device will likely refuse is still asked about: what it said shows beside the warning
    if (!isResId || isValidResId (resource.resId.get ()))
        return state;
    const bool asked = resource.state (now) != ResourceStatus::notAsked;
    return invalidResIdText () + (asked && state.isNotEmpty () ? "; " + state : juce::String ());
}

juce::String invalidResIdText ()
{
    return "Not a valid resId (a-z, 0-9, _)";
}

juce::String resIdCountText (ResourceInfo& resource)
{
    const auto count = static_cast<int> (resource.resIds ().size ());
    if (count == 0)
        return "Needs a resId: add one to read it";
    return juce::String (count) + (count == 1 ? " resId" : " resIds");
}

juce::String resourceSchemaText (ResourceInfo& resource)
{
    const auto schema = resource.schema.get ();
    return schema.isEmpty () ? juce::String () : "Schema:\n" + juce::JSON::toString (juce::JSON::parse (schema));
}

StatusLevel resourceStatusLevel (ResourceInfo& resource, double now)
{
    if (resource.resId.get ().isNotEmpty () && !isValidResId (resource.resId.get ()))
        return StatusLevel::error;
    const auto state = resource.state (now);
    if (state == ResourceStatus::data && resource.pageError.get ().isNotEmpty () && !resource.awaiting.get ())
        return StatusLevel::error;
    if (resource.needsResId ())
        return StatusLevel::none;
    if (state == ResourceStatus::error)
        return StatusLevel::error;
    return state == ResourceStatus::noReply ? StatusLevel::warning : StatusLevel::none;
}

StatusLevel featureStatusLevel (FeatureStatus status)
{
    return status == FeatureStatus::noReply || status == FeatureStatus::discoveryNoReply ? StatusLevel::warning
                                                                                         : StatusLevel::none;
}

namespace
{
StatusLevel switchStatusLevel (SwitchStatus status)
{
    switch (status)
    {
        case SwitchStatus::rejected: return StatusLevel::error;
        case SwitchStatus::noReply: return StatusLevel::warning;
        case SwitchStatus::pending:
        case SwitchStatus::waiting:
        case SwitchStatus::idle: break;
    }
    return StatusLevel::none;
}
} // namespace

StatusLevel profileSwitchNoteLevel (ProfileInfo& profile, double now)
{
    return switchStatusLevel (profile.switchStatus (now));
}

StatusLevel setStatusLevel (ResourceInfo& resource, double now)
{
    switch (resource.setStatus (now))
    {
        case SetStatus::rejected: return StatusLevel::error;
        case SetStatus::noReply: return StatusLevel::warning;
        case SetStatus::idle:
        case SetStatus::pending:
        case SetStatus::waiting:
        case SetStatus::ok: break;
    }
    return StatusLevel::none;
}

StatusLevel subscribeStatusLevel (ResourceInfo& resource, double now)
{
    auto sub = resource.subscription ();
    return sub ? switchStatusLevel (sub->status (now)) : StatusLevel::none;
}

juce::String resourceRowText (ResourceInfo& resource)
{
    if (resource.resId.get ().isNotEmpty ())
        return resource.resId.get () + (resource.title.get ().isEmpty () ? juce::String () : "  " + resource.title.get ());
    const auto count = resource.needsResId () ? static_cast<int> (resource.resIds ().size ()) : 0;
    return resource.resource.get () + (count == 0 ? juce::String () : "  (" + juce::String (count) + ")");
}

juce::String resourceCapabilitiesText (ResourceInfo& resource)
{
    juce::StringArray parts;
    parts.add (resource.canGet.get () ? "Get" : "No Get");
    if (resource.canSet.get () != "none")
        parts.add ("Set: " + resource.canSet.get ());
    if (resource.canSubscribe.get ())
        parts.add ("Subscribe");
    if (resource.needsResId ())
        parts.add ("Needs a resId");
    if (resource.canPaginate.get ())
        parts.add ("Paginates");
    juce::StringArray flowControl;
    if (resource.fcOnGet.get ())
        flowControl.add ("Get");
    if (resource.fcOnSet.get ())
        flowControl.add ("Set");
    if (!flowControl.isEmpty ())
        parts.add ("Flow control on " + flowControl.joinIntoString (", "));
    parts.add (resource.mediaTypes.get ().joinIntoString (", "));
    parts.add (resource.encodings.get ().joinIntoString (", "));
    if (resource.schema.get ().isNotEmpty ())
        parts.add ("Schema");
    if (resource.columns.get ().isNotEmpty ())
        parts.add ("Columns");
    parts.removeEmptyStrings ();
    return parts.joinIntoString (juce::String::fromUTF8 (" \xc2\xb7 "));
}

juce::String setStatusText (ResourceInfo& resource, double now)
{
    switch (resource.setStatus (now))
    {
        case SetStatus::idle: return {};
        case SetStatus::pending:
        case SetStatus::waiting: return "Setting...";
        case SetStatus::ok: return "Set OK";
        case SetStatus::noReply: return "Set: no reply";
        case SetStatus::rejected: return "Set failed: " + resource.setRejection.get ();
    }
    return {};
}

juce::String subscribeStatusText (ResourceInfo& resource, double now)
{
    auto sub = resource.subscription ();
    if (!sub)
        return {};
    const juce::String verb = sub->starting.get () ? "Subscribe" : "Unsubscribe";
    switch (sub->status (now))
    {
        case SwitchStatus::pending:
        case SwitchStatus::waiting: return sub->starting.get () ? "Subscribing..." : "Unsubscribing...";
        case SwitchStatus::noReply: return verb + ": no reply";
        case SwitchStatus::rejected: return verb + " failed: " + sub->rejection.get ();
        case SwitchStatus::idle: break;
    }
    if (sub->active.get ())
        return "Subscribed";
    if (sub->suspended.get ())
        return "Suspended";
    if (sub->lost.get ())
        return "Lost: device restarted";
    if (sub->endedByDevice.get ())
        return "Ended by device";
    return {};
}

juce::String editUnavailableText (ResourceInfo& resource)
{
    if (resource.canSet.get () == "none")
        return "This resource cannot be set";
    if (resource.needsResId ())
        return "Needs a resId";
    // what the data is, once it has been read; until then, what the list says it holds
    const bool read      = resource.hasReply.get () && resource.status.get () == 200 && resource.mediaType.get ().isNotEmpty ();
    const auto declared  = resource.mediaTypes.get ();
    const auto mediaType = read ? resource.mediaType.get ()
                                : (declared.isEmpty () ? juce::String ("application/json") : declared[0]);
    if (mediaType != "application/json")
        return "Only JSON can be edited (this is " + mediaType + ")";
    if (resource.canSet.get () == "full")
        return fullSetUnavailableText (resource);
    return {};
}

namespace
{
/// How many entries are read, and of how many if the device said: "50 of 128", "50".
juce::String entriesReadText (ResourceInfo& resource)
{
    const auto read = juce::String (resource.entriesRead.get ());
    return resource.totalCount.get () < 0 ? read : read + " of " + juce::String (resource.totalCount.get ());
}
} // namespace

juce::String pageCountText (ResourceInfo& resource)
{
    if (!resource.paged.get ())
        return {};
    if (resource.totalCount.get () < 0)
        return entriesReadText (resource) + " read, total unknown";
    return entriesReadText (resource) + " entries";
}

juce::String fullSetUnavailableText (ResourceInfo& resource)
{
    if (!resource.isPartlyRead ())
        return {};
    return "Read the whole list to send a full Set: " + entriesReadText (resource) + " read";
}

juce::String byteSizeText (int bytes)
{
    if (bytes < 1024)
        return juce::String (bytes) + (bytes == 1 ? " byte" : " bytes");
    if (bytes < 1024 * 1024)
        return juce::String (bytes / 1024.0, 1) + " KB";
    return juce::String (bytes / (1024.0 * 1024.0), 1) + " MB";
}

juce::String resourceSummaryText (ResourceInfo& resource)
{
    if (!resource.hasReply.get ())
        return {};
    juce::StringArray parts;
    auto status = "Status " + juce::String (resource.status.get ());
    if (resource.statusMessage.get ().isNotEmpty ())
        status += " (" + resource.statusMessage.get () + ")";
    parts.add (status);
    if (resource.status.get () == 200)
    {
        parts.add (resource.mediaType.get ());
        if (resource.encoding.get ().isNotEmpty () && resource.encoding.get () != "ASCII")
            parts.add (resource.encoding.get ());
        parts.add (byteSizeText (resource.dataSize.get ()));
        if (resource.truncated.get ())
            parts.add ("shown in part");
        if (resource.incomplete.get ())
            parts.add ("incomplete");
        if (resource.decodeError.get ().isNotEmpty ())
            parts.add (resource.decodeError.get ());
        parts.add (pageCountText (resource));
        parts.removeEmptyStrings ();
    }
    return parts.joinIntoString (juce::String::fromUTF8 (" \xc2\xb7 "));
}

juce::String statusText (DeviceInfo::Status status)
{
    switch (status)
    {
        case DeviceInfo::Status::notQueried: return "Not asked yet.";
        case DeviceInfo::Status::waiting: return "Waiting for a reply...";
        case DeviceInfo::Status::noReply:
            return "No reply. The device may not support UMP endpoint discovery, or it is not listening.";
        case DeviceInfo::Status::stale: return "Out of date: the device reconnected. Press Refresh to ask again.";
        case DeviceInfo::Status::data: break;
    }
    return {};
}

} // namespace deviceInfoText

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_DeviceInfoText.inl"
#endif
