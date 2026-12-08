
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

#include "ciMessage.h"

namespace scope
{

/// CI Profile Inquiry (0x20): the header only.
struct CiProfileInquiry : public CiMessage
{
    using CiMessage::CiMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid)
    {
        return CiWriter { CiType::profileInquiry, format, sourceMuid, destMuid }.take ();
    }
};

/**
 * @brief CI Reply to Profile Inquiry (0x21):
 *   [13..14] number of enabled profiles (LSB first), then 5 bytes per enabled profile
 *   then     number of disabled profiles (LSB first), then 5 bytes per disabled profile
 */
struct CiProfileInquiryReply : public CiMessage
{
    using CiMessage::CiMessage;

    /// \c deviceId is the address these profiles are at: a channel, a group or the function block.
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, std::span<const ProfileId> enabled,
                                      std::span<const ProfileId> disabled, int deviceId = CiDeviceId::functionBlock)
    {
        CiWriter w { CiType::profileInquiryReply, format, sourceMuid, destMuid, deviceId };
        w.u14 (static_cast<int> (enabled.size ()));
        for (const auto& p : enabled)
            w.profile (p);
        w.u14 (static_cast<int> (disabled.size ()));
        for (const auto& p : disabled)
            w.profile (p);
        return w.take ();
    }

    int enabledCount () const { return u14 (13); }
    ProfileId enabled (int index) const { return profileAt (15 + 5 * static_cast<size_t> (index)); }
    int disabledCount () const { return u14 (disabledCountIndex ()); }
    ProfileId disabled (int index) const
    {
        return profileAt (disabledCountIndex () + 2 + 5 * static_cast<size_t> (index));
    }

private:
    size_t disabledCountIndex () const { return 15 + 5 * static_cast<size_t> (enabledCount ()); }
};

/// The profile messages that carry a Profile ID at [13..17].
struct CiProfileMessage : public CiMessage
{
    using CiMessage::CiMessage;
    ProfileId profile () const { return profileAt (13); }

protected:
    /// Channel count at [18..19] (format 2+; 0 at format 1).
    int channelCount () const { return has (20) ? u14 (18) : 0; }

    static std::vector<uint8_t> makeWithChannels (int ciType, int format, int sourceMuid, int destMuid,
                                                  const ProfileId& p, int numChannels,
                                                  int deviceId = CiDeviceId::functionBlock)
    {
        CiWriter w { ciType, format, sourceMuid, destMuid, deviceId };
        w.profile (p);
        if (format >= 2)
            w.u14 (numChannels);
        return w.take ();
    }
};

/// CI Set Profile On (0x22): [18..19] channels requested (format 2+). \c deviceId is where the profile is: a
/// channel, a group or the function block.
struct CiProfileSetOn : public CiProfileMessage
{
    using CiProfileMessage::CiProfileMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, const ProfileId& p, int numChannels,
                                      int deviceId = CiDeviceId::functionBlock)
    {
        return makeWithChannels (CiType::profileSetOn, format, sourceMuid, destMuid, p, numChannels, deviceId);
    }
    int numChannels () const { return channelCount (); }
};

/// CI Set Profile Off (0x23): [18..19] reserved (format 2+).
struct CiProfileSetOff : public CiProfileMessage
{
    using CiProfileMessage::CiProfileMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, const ProfileId& p,
                                      int deviceId = CiDeviceId::functionBlock)
    {
        return makeWithChannels (CiType::profileSetOff, format, sourceMuid, destMuid, p, 0, deviceId);
    }
};

/// CI Profile Enabled Report (0x24), to broadcast from the profile's address: [18..19] channels enabled (format 2+).
struct CiProfileEnabled : public CiProfileMessage
{
    using CiProfileMessage::CiProfileMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, const ProfileId& p, int numChannels,
                                      int deviceId = CiDeviceId::functionBlock)
    {
        return makeWithChannels (CiType::profileEnabled, format, sourceMuid, ciBroadcastMuid, p, numChannels, deviceId);
    }
    int numChannels () const { return channelCount (); }
};

/// CI Profile Disabled Report (0x25), to broadcast from the profile's address: [18..19] channels disabled (format
/// 2+).
struct CiProfileDisabled : public CiProfileMessage
{
    using CiProfileMessage::CiProfileMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, const ProfileId& p, int numChannels,
                                      int deviceId = CiDeviceId::functionBlock)
    {
        return makeWithChannels (CiType::profileDisabled, format, sourceMuid, ciBroadcastMuid, p, numChannels, deviceId);
    }
    int numChannels () const { return channelCount (); }
};

/// CI Profile Added Report (0x26), to broadcast.
struct CiProfileAdded : public CiProfileMessage
{
    using CiProfileMessage::CiProfileMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, const ProfileId& p)
    {
        return CiWriter { CiType::profileAdded, format, sourceMuid, ciBroadcastMuid }.profile (p).take ();
    }
};

/// CI Profile Removed Report (0x27), to broadcast.
struct CiProfileRemoved : public CiProfileMessage
{
    using CiProfileMessage::CiProfileMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, const ProfileId& p)
    {
        return CiWriter { CiType::profileRemoved, format, sourceMuid, ciBroadcastMuid }.profile (p).take ();
    }
};

/// CI Profile Details Inquiry (0x28): [18] inquiry target (0x00-0x3F registered, 0x40-0x7F profile specific).
struct CiProfileDetailsInquiry : public CiProfileMessage
{
    using CiProfileMessage::CiProfileMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, const ProfileId& p, int target)
    {
        return CiWriter { CiType::profileDetailsInquiry, format, sourceMuid, destMuid }.profile (p).u7 (target).take ();
    }
    int inquiryTarget () const { return u7 (18); }
    bool isRegisteredTarget () const { return inquiryTarget () <= 0x3F; }
};

/**
 * @brief CI Reply to Profile Details Inquiry (0x29), always format 2:
 *   [18]     inquiry target
 *   [19..20] target data length (LSB first)
 *   [21..]   target data
 */
struct CiProfileDetailsInquiryReply : public CiProfileDetailsInquiry
{
    using CiProfileDetailsInquiry::CiProfileDetailsInquiry;
    static std::vector<uint8_t> make (int sourceMuid, int destMuid, const ProfileId& p, int target,
                                      std::span<const uint8_t> data)
    {
        CiWriter w { CiType::profileDetailsInquiryReply, 2, sourceMuid, destMuid };
        return w.profile (p).u7 (target).u14 (static_cast<int> (data.size ())).bytes (data).take ();
    }
    std::span<const uint8_t> targetData () const
    {
        return has (21) ? bytesAt (21, static_cast<size_t> (u14 (19))) : std::span<const uint8_t> {};
    }
};

/// CI Profile Specific Data (0x2F): [18..21] data length (LSB first), [22..] data.
struct CiProfileSpecificData : public CiProfileMessage
{
    using CiProfileMessage::CiProfileMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, const ProfileId& p,
                                      std::span<const uint8_t> data)
    {
        CiWriter w { CiType::profileSpecificData, format, sourceMuid, destMuid };
        return w.profile (p).u28 (static_cast<int> (data.size ())).bytes (data).take ();
    }
    std::span<const uint8_t> profileData () const
    {
        return has (22) ? bytesAt (22, static_cast<size_t> (u28 (18))) : std::span<const uint8_t> {};
    }
};

} // namespace scope
