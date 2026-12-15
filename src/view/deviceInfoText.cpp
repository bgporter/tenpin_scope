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

#include "midi/profile/profileRegistry.h"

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
        case CiStatus::notSent: muid = "Not sent"; break;
        case CiStatus::left: muid = "Left MIDI-CI"; break;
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
    return { "Profile ID", "Name", "Target", "State" };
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
    // a profile the app does not know shows its ID alone
    const auto name = scope::ProfileRegistry::standard ().label (profile.id ());
    return { requestStatus::profileIdText (profile.id ()), juce::String::fromUTF8 (name.c_str ()),
             profileTargetText (profile), profile.enabled.get () ? "Enabled" : "Disabled" };
}

juce::String profileSwitchLabel (ProfileInfo& profile, double now)
{
    switch (profile.switchStatus (now))
    {
        case SwitchStatus::pending: return "Sending...";
        case SwitchStatus::waiting: return "Waiting...";
        case SwitchStatus::noReply:
        case SwitchStatus::notSent:
        case SwitchStatus::rejected: return "Retry";
        case SwitchStatus::idle: break;
    }
    return profile.enabled.get () ? "Turn off" : "Turn on";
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
        case FeatureStatus::discoveryNotSent: return "MIDI-CI Discovery not sent";
        case FeatureStatus::discoveryLeft: return "The device left MIDI-CI";
        case FeatureStatus::notSupported: return notSupported;
        case FeatureStatus::notAsked: return "Not asked yet";
        case FeatureStatus::waiting: return "Waiting for a reply...";
        case FeatureStatus::noReply: return "No reply";
        case FeatureStatus::notSent: return "Not sent";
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

juce::String specProblemCountText (int count)
{
    if (count <= 0)
        return {};
    return juce::String (count) + (count == 1 ? " spec problem" : " spec problems");
}

StatusLevel featureStatusLevel (FeatureStatus status)
{
    switch (status)
    {
        case FeatureStatus::noReply:
        case FeatureStatus::discoveryNoReply:
        case FeatureStatus::notSent:
        case FeatureStatus::discoveryNotSent:
        case FeatureStatus::discoveryLeft: return StatusLevel::warning;
        case FeatureStatus::noCi:
        case FeatureStatus::discoveryWaiting:
        case FeatureStatus::notSupported:
        case FeatureStatus::notAsked:
        case FeatureStatus::waiting:
        case FeatureStatus::data: break;
    }
    return StatusLevel::none;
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
    if (resource.isSettable ())
        parts.add (resource.canSetPartial () ? "Set: partial" : "Set: full");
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

juce::String editUnavailableText (ResourceInfo& resource)
{
    if (!resource.isSettable ())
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
    if (!resource.canSetPartial ())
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
