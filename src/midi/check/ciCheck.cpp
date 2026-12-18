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

#include "ciCheck.h"

#include "midi/ci/ciMessage.h"
#include "midi/ci/discovery.h"
#include "midi/ci/management.h"
#include "midi/ci/processInquiry.h"

namespace scope
{
namespace
{
/// The bits of the version byte kept for a major revision.
constexpr int reservedVersionBits = 0x70;
/// The bits of Capability Inquiry Category Supported that stand for no category.
constexpr int reservedCategoryBits = 0x61;

constexpr bool isReservedDeviceId (int id)
{
    return id > 0x0F && id < CiDeviceId::group;
}

/// Appendix E's reserved values of sub-ID 2.
constexpr bool isReservedType (int type)
{
    return type <= 0x0F || (type >= 0x16 && type <= 0x1F) || (type >= 0x2A && type <= 0x2E) || type == 0x32
           || type == 0x33 || (type >= 0x3A && type <= 0x3E) || (type >= 0x46 && type <= 0x6F)
           || (type >= 0x74 && type <= 0x7C);
}

constexpr bool isReservedMuid (int muid)
{
    return muid >= kFirstReservedMuid && muid < ciBroadcastMuid;
}

/// The section of a message that shall go to the Broadcast MUID, or nullptr for one that need not.
constexpr const char* broadcastSection (int type)
{
    switch (type)
    {
        case CiType::discoveryInquiry: return "5.5";
        case CiType::invalidateMuid: return "5.9";
        case CiType::profileAdded: return "7.4";
        case CiType::profileRemoved: return "7.5";
        case CiType::profileEnabled: return "7.10";
        case CiType::profileDisabled: return "7.11";
        default: return nullptr;
    }
}

/// One field after the header: what a message display calls it, and how many bytes it takes.
struct FieldSize
{
    const char* name;
    size_t size;
};

/// Judges one MIDI-CI message, its header and then its fields in wire order.
class CiChecker : private CiMessage
{
public:
    explicit CiChecker (const Message& message)
    : CiMessage { message }
    {
    }

    SpecProblems run ()
    {
        const int version = messageFormat ();
        // such a version may be laid out differently
        if ((version & reservedVersionBits) != 0)
        {
            add ("reserved bits set in MIDI-CI version", "5.2.1");
            return problems;
        }
        if (version == 0)
            add ("MIDI-CI version 0 is not allowed", "5.4");
        known = version <= ciMessageFormatLatest;

        if (known && isReservedDeviceId (deviceId ()))
            add ("reserved device ID", "5.2.1");
        checkMuids ();
        if (known && isReservedType (ciType ()))
            add ("reserved message type", "Appendix E");
        else
            checkFields ();
        return problems;
    }

private:
    void add (const juce::String& what, const char* section, const char* document = "M2-101")
    {
        problems.push_back ({ what, section, document });
    }

    void checkMuids ()
    {
        if (known && isReservedMuid (sourceMuid ()))
            add ("reserved source MUID", "3.3");
        if (sourceMuid () == ciBroadcastMuid)
            add ("source MUID is the broadcast MUID", "3.3.3");
        if (known && isReservedMuid (destMuid ()))
            add ("reserved destination MUID", "3.3");
        if (const char* section = broadcastSection (ciType ()))
        {
            if (!isBroadcast ())
                add ("destination MUID is not the broadcast MUID", section);
        }
        // Profile Specific Data may be broadcast if its profile allows
        else if (isBroadcast () && ciType () != CiType::profileSpecificData)
            add ("destination MUID is the broadcast MUID", "3.3.3");
    }

    /// The message is right when each of these follows the header and nothing follows the last. Names the first that
    /// is not all there.
    void checkLength (const std::vector<FieldSize>& fields, const char* section)
    {
        size_t end       = ciHeaderSize;
        const char* last = "header";
        for (const auto& field : fields)
        {
            const size_t start = end;
            end += field.size;
            if (payload.size () < end)
                return add (juce::String (field.name) + (payload.size () > start ? " is cut short" : " is missing"),
                            section);
            last = field.name;
        }
        if (known && payload.size () > end)
        {
            const auto extra = static_cast<int> (payload.size () - end);
            add (juce::String (extra) + (extra == 1 ? " extra byte" : " extra bytes") + " after the " + last, section);
        }
    }

    void checkFunctionBlockAddress (const char* section)
    {
        if (deviceId () != CiDeviceId::functionBlock && !isReservedDeviceId (deviceId ()))
            add ("device ID is not 0x7F", section);
    }

    void checkFields ()
    {
        const bool isV2 = messageFormat () >= 2;
        switch (ciType ())
        {
            case CiType::discoveryInquiry: return checkDiscovery (false);
            case CiType::discoveryReply: return checkDiscovery (true);

            case CiType::endpointInquiry:
                checkFunctionBlockAddress ("5.7");
                checkEndpointStatus ();
                return checkLength ({ { "status", 1 } }, "5.7");

            case CiType::endpointReply: return checkEndpointReply ();

            case CiType::invalidateMuid:
                checkFunctionBlockAddress ("5.9");
                if (known && has (17) && isReservedMuid (u28 (13)))
                    add ("reserved target MUID", "3.3");
                return checkLength ({ { "target MUID", 4 } }, "5.9");

            case CiType::ack: return checkAck ();
            case CiType::nak: return checkNak ();

            case CiType::profileInquiry: return checkLength ({}, "7.2");
            case CiType::profileInquiryReply:
            {
                // the two counts say how long it is
                const size_t enabled  = 5 * static_cast<size_t> (u14 (13));
                const size_t disabled = 5 * static_cast<size_t> (u14 (15 + enabled));
                return checkLength ({ { "enabled count", 2 },
                                      { "enabled profile list", enabled },
                                      { "disabled count", 2 },
                                      { "disabled profile list", disabled } },
                                    "7.3");
            }
            case CiType::profileSetOn: return checkChannelCount ("7.8");
            case CiType::profileSetOff:
                if (messageFormat () == 2 && has (20) && u14 (18) != 0)
                    add ("reserved bits set after the profile ID", "7.9");
                return checkProfileAndTwoBytes ("reserved field", "7.9");
            case CiType::profileEnabled: return checkChannelCount ("7.10");
            case CiType::profileDisabled: return checkChannelCount ("7.11");
            case CiType::profileAdded: return checkLength ({ { "profile ID", 5 } }, "7.4");
            case CiType::profileRemoved: return checkLength ({ { "profile ID", 5 } }, "7.5");
            case CiType::profileDetailsInquiry:
                checkInquiryTarget ();
                return checkLength ({ { "profile ID", 5 }, { "inquiry target", 1 } }, "7.6");
            case CiType::profileDetailsInquiryReply:
            {
                checkInquiryTarget ();
                const auto length = static_cast<size_t> (u14 (19));
                if (known && has (21) && u7 (18) == 0 && length != 4)
                    add ("channel count data is not 4 bytes", "2.5.1", "M2-102");
                return checkLength (
                    { { "profile ID", 5 }, { "inquiry target", 1 }, { "data length", 2 }, { "data", length } }, "7.7");
            }
            case CiType::profileSpecificData:
                return checkLength (
                    { { "profile ID", 5 }, { "data length", 4 }, { "data", static_cast<size_t> (u28 (18)) } }, "7.12");

            case CiType::peCapabilitiesInquiry: return checkPeCapabilities ("8.5");
            case CiType::peCapabilitiesReply: return checkPeCapabilities ("8.6");
            case CiType::peGetPropertyDataInquiry: return checkPeData ("8.7", true);
            case CiType::peGetPropertyDataReply: return checkPeData ("8.8", false);
            case CiType::peSetPropertyDataInquiry: return checkPeData ("8.9", false);
            case CiType::peSetPropertyDataReply: return checkPeData ("8.10", true);
            case CiType::peSubscriptionInquiry: return checkPeData ("8.11", false);
            case CiType::peSubscriptionReply: return checkPeData ("8.12", false);
            case CiType::peNotify: return checkPeData ("8.13", false);

            case CiType::piCapabilitiesInquiry:
                checkFunctionBlockAddress ("9.2");
                return checkLength ({}, "9.2");
            case CiType::piCapabilitiesReply:
                checkFunctionBlockAddress ("9.3");
                if (known && has (14) && (u7 (13) & ~CiPiFeature::definedBits) != 0)
                    add ("reserved bits set in features", "9.3");
                return checkLength ({ { "features", 1 } }, "9.3");
            case CiType::piMessageReportInquiry: return checkReportInquiry ();
            case CiType::piMessageReportReply:
                checkBitmaps (13, "9.6");
                return checkLength (
                    { { "system bitmap", 1 }, { "reserved system byte", 1 }, { "channel bitmap", 1 }, { "note bitmap", 1 } },
                    "9.6");
            case CiType::piMessageReportEnd: return checkLength ({}, "9.8");

            default: return; // the deprecated Protocol Negotiation
        }
    }

    /// 8.2 says 0x0F, which is taken for a mistake: 5.2.1 and every message's table give 0x7F.
    void checkPeAddress () { checkFunctionBlockAddress ("5.2.1"); }

    void checkPeCapabilities (const char* section)
    {
        checkPeAddress ();
        std::vector<FieldSize> fields { { "simultaneous requests", 1 } };
        if (messageFormat () >= 2)
            fields.insert (fields.end (), { { "PE major version", 1 }, { "PE minor version", 1 } });
        checkLength (fields, section);
    }

    /// One chunk of a Property Exchange message that carries a header and property data. \c headerOnly: of a kind
    /// that never has property data.
    void checkPeData (const char* section, bool headerOnly)
    {
        checkPeAddress ();
        const auto headerLength = static_cast<size_t> (u14 (14));
        const size_t chunks     = 16 + headerLength;
        const int total         = u14 (chunks);
        const int number        = u14 (chunks + 2);
        const auto dataLength   = static_cast<size_t> (u14 (chunks + 4));

        // a header-only message says so as a wrong chunk number
        if (!headerOnly && number >= 2 && headerLength != 0)
            add ("header data in a chunk after the first", "8.3.1");
        if (headerOnly)
        {
            // a later version may give these property data
            if (known && has (chunks + 6))
            {
                if (total != 1)
                    add ("number of chunks is not 1", "8.3.2");
                if (number != 1)
                    add ("chunk number is not 1", "8.3.2");
                if (dataLength != 0)
                    add ("property data in a message that carries none", section);
            }
        }
        // a total of 0 is one not known yet, and a chunk number of 0 ends data that may be incomplete
        else if (total != 0 && number > total)
            add ("chunk number is above the number of chunks", "8.3");
        checkLength ({ { "request ID", 1 },
                       { "header length", 2 },
                       { "header data", headerLength },
                       { "number of chunks", 2 },
                       { "chunk number", 2 },
                       { "property data length", 2 },
                       { "property data", dataLength } },
                     section);
    }

    void checkReportInquiry ()
    {
        const int control = u7 (13);
        if (known && has (14) && control > CiPiDataControl::nonDefault && control < CiPiDataControl::full)
            add ("reserved data control value", "9.5.1");
        if (has (15) && u7 (14) != 0 && deviceId () != CiDeviceId::functionBlock && !isReservedDeviceId (deviceId ()))
            add ("device ID is not 0x7F for system messages", "9.5");
        checkBitmaps (14, "9.5");
        checkLength ({ { "data control", 1 },
                       { "system bitmap", 1 },
                       { "reserved system byte", 1 },
                       { "channel bitmap", 1 },
                       { "note bitmap", 1 } },
                     "9.5");
    }

    /// The four bytes of a MIDI Message Report's bitmaps, from \c at.
    void checkBitmaps (size_t at, const char* section)
    {
        if (!known || !has (at + 4))
            return;
        if ((u7 (at) & ~CiPiSystem::definedBits) != 0)
            add ("reserved bits set in system messages", section);
        if (u7 (at + 1) != 0)
            add ("bits set in the reserved system byte", section);
        if ((u7 (at + 2) & ~CiPiChannel::definedBits) != 0)
            add ("reserved bits set in channel messages", section);
        if ((u7 (at + 3) & ~CiPiNote::definedBits) != 0)
            add ("reserved bits set in note messages", section);
    }

    /// Discovery and its reply, which adds a Function Block to the same fields.
    void checkDiscovery (bool isReply)
    {
        const char* section = isReply ? "5.6" : "5.5";
        const bool isV2     = messageFormat () >= 2;
        std::vector<FieldSize> fields { { "manufacturer ID", 3 }, { "device family", 2 }, { "device model", 2 },
                                        { "sw revision", 4 },     { "CI categories", 1 }, { "maximum size", 4 } };
        checkFunctionBlockAddress (section);
        if (known && has (25) && (u7 (24) & reservedCategoryBits) != 0)
            add ("reserved bits set in CI categories", "5.5.2");
        if (has (29) && u28 (25) < 128)
            add ("maximum size below 128", "5.5.3");
        if (isV2)
        {
            fields.push_back ({ "output path ID", 1 });
            if (isReply)
            {
                fields.push_back ({ "function block", 1 });
                if (has (31) && u7 (30) > 31 && u7 (30) != 0x7F)
                    add ("function block above 31", "5.6.2");
            }
        }
        checkLength (fields, section);
    }

    void checkEndpointStatus ()
    {
        // 0, the Product Instance ID, is the only one defined
        if (known && has (14) && u7 (13) != 0)
            add ("reserved status", "5.7.1");
    }

    void checkEndpointReply ()
    {
        checkFunctionBlockAddress ("5.8");
        checkEndpointStatus ();
        const auto length = static_cast<size_t> (u14 (14));
        if (has (16) && u7 (13) == 0)
        {
            const auto id = bytesAt (16, length);
            if (printable (id).size () != id.size ())
                add ("product instance ID is not printable ASCII", "5.8.3.1");
            if (length > CiEndpointReply::maxProductInstanceIdLength)
                add ("product instance ID longer than 42 bytes", "5.8.3.1");
        }
        checkLength ({ { "status", 1 }, { "product instance ID length", 2 }, { "product instance ID", length } },
                     "5.8");
    }

    /// The reserved bytes among the five an ACK or NAK uses as its original message's category says.
    void checkDetails (const char* section)
    {
        if (!known || !has (21))
            return;
        const int category = u7 (13) >> 4;
        // Property Exchange: a stream ID, then a chunk number; Process Inquiry: nothing
        const size_t first = category == 3 ? 19 : category == 4 ? 16 : 21;
        for (size_t i = first; i < 21; ++i)
            if (u7 (i) != 0)
                return add ("reserved bits set in details", section);
    }

    void checkAckNakLength (const char* section)
    {
        checkLength ({ { "orig sub-ID", 1 },
                       { "status", 1 },
                       { "status data", 1 },
                       { "details", 5 },
                       { "message length", 2 },
                       { "message text", static_cast<size_t> (u14 (21)) } },
                     section);
    }

    void checkAck ()
    {
        if (known && has (16) && (u7 (14) == CiAckStatus::ack || u7 (14) == CiAckStatus::flowControl) && u7 (15) != 0)
            add ("bits set in unused status data", "5.10.2");
        checkDetails ("5.10.3");
        checkAckNakLength ("5.10");
    }

    void checkNak ()
    {
        // version 1 has no fields
        if (messageFormat () < 2)
            return checkLength ({}, "5.11");

        if (known && has (16))
        {
            const int status = u7 (14);
            const int data   = u7 (15);
            if (status >= 0x60)
                add ("reserved NAK status", "5.11.2");
            else if (status == CiNakStatus::responderTerminates)
            {
                // 1 is the Initiator terminating
                if (data > 1)
                    add ("reserved status data", "5.11.2");
            }
            else if (data != 0 && hasNoStatusData (status))
                add ("bits set in unused status data", "5.11.2");
        }
        checkDetails ("5.11.3");
        checkAckNakLength ("5.11");
    }

    /// True for a status Table 16 gives status data of 0.
    static bool hasNoStatusData (int status)
    {
        return status <= CiNakStatus::profileNotSupported || status == CiNakStatus::flowControlResend || status == 0x21
               || (status >= CiNakStatus::retryError && status <= CiNakStatus::timeout);
    }

    /// Set Profile On and Off and the reports: a profile ID, then from version 2 two bytes more.
    void checkProfileAndTwoBytes (const char* name, const char* section)
    {
        std::vector<FieldSize> fields { { "profile ID", 5 } };
        if (messageFormat () >= 2)
            fields.push_back ({ name, 2 });
        checkLength (fields, section);
    }

    /// Set Profile On and the Enabled and Disabled reports: a group or function block sets the number of channels.
    void checkChannelCount (const char* section)
    {
        if (messageFormat () >= 2 && has (20) && u14 (18) != 0
            && (deviceId () == CiDeviceId::group || deviceId () == CiDeviceId::functionBlock))
            add ("channel count bits set for a group or function block", section);
        checkProfileAndTwoBytes ("channel count", section);
    }

    void checkInquiryTarget ()
    {
        // of the registered targets, 0x00 to 0x3F, one is defined; 0x40 on are each profile's own
        if (known && has (19) && u7 (18) > 0 && u7 (18) <= 0x3F)
            add ("reserved inquiry target", "2.5", "M2-102");
    }

    SpecProblems problems;
    /// True for a version described here.
    bool known { true };
};
} // namespace

SpecProblems ciSpecProblems (const Message& message)
{
    if (message.type != MessageType::ci || !CiMessage::isCi (message.payload))
        return {};
    return CiChecker { message }.run ();
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_CiCheck.inl"
#endif
