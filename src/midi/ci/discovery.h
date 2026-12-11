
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

/// Manufacturer, device family, model and software revision as carried by Discovery messages.
struct CiDeviceIdentity
{
    std::array<uint8_t, 3> manufacturer {};
    int family { 0 };
    int model { 0 };
    std::array<uint8_t, 4> revision {};
};

/**
 * @brief CI Discovery Inquiry (0x70), sent to the broadcast MUID.
 *
 *   [13..15] manufacturer sysex ID
 *   [16..17] device family (LSB first)
 *   [18..19] device family model number (LSB first)
 *   [20..23] software revision level
 *   [24]     CI categories supported (CiCategory bits)
 *   [25..28] maximum sysex message size (LSB first)
 *   [29]     initiator output path ID (format 2+)
 */
struct CiDiscoveryInquiry : public CiMessage
{
    using CiMessage::CiMessage;

    static std::vector<uint8_t> make (int format, int sourceMuid, const CiDeviceIdentity& identity, int ciCategories,
                                      int maxSysexSize, int outputPathId = 0)
    {
        auto w = writeCommon (CiType::discoveryInquiry, format, sourceMuid, ciBroadcastMuid, identity, ciCategories,
                              maxSysexSize);
        if (format >= 2)
            w.u7 (outputPathId);
        return w.take ();
    }

    CiDeviceIdentity identity () const
    {
        CiDeviceIdentity id;
        for (size_t i = 0; i < id.manufacturer.size (); ++i)
            id.manufacturer[i] = static_cast<uint8_t> (u7 (13 + i));
        id.family = u14 (16);
        id.model  = u14 (18);
        for (size_t i = 0; i < id.revision.size (); ++i)
            id.revision[i] = static_cast<uint8_t> (u7 (20 + i));
        return id;
    }
    int ciCategories () const { return u7 (24); }
    int maxSysexSize () const { return has (29) ? u28 (25) : 0; }
    bool hasOutputPathId () const { return has (30); }
    int outputPathId () const { return u7 (29); }

    /// Bytes past the fields this format defines.
    std::span<const uint8_t> extraData () const { return bytesAt (hasOutputPathId () ? 30 : 29, payload.size ()); }

protected:
    static CiWriter writeCommon (int ciType, int format, int sourceMuid, int destMuid, const CiDeviceIdentity& identity,
                                 int ciCategories, int maxSysexSize)
    {
        CiWriter w { ciType, format, sourceMuid, destMuid };
        for (auto b : identity.manufacturer)
            w.u7 (b);
        w.u14 (identity.family).u14 (identity.model);
        for (auto b : identity.revision)
            w.u7 (b);
        w.u7 (ciCategories).u28 (maxSysexSize);
        return w;
    }
};

/**
 * @brief CI Discovery Reply (0x71): the inquiry's fields, plus at format 2+
 *   [29] initiator output path ID
 *   [30] function block
 */
struct CiDiscoveryReply : public CiDiscoveryInquiry
{
    using CiDiscoveryInquiry::CiDiscoveryInquiry;

    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, const CiDeviceIdentity& identity,
                                      int ciCategories, int maxSysexSize, int outputPathId = 0, int functionBlock = 0)
    {
        auto w = writeCommon (CiType::discoveryReply, format, sourceMuid, destMuid, identity, ciCategories, maxSysexSize);
        if (format >= 2)
            w.u7 (outputPathId).u7 (functionBlock);
        return w.take ();
    }

    bool hasFunctionBlock () const { return has (31); }
    int functionBlock () const { return u7 (30); }

    std::span<const uint8_t> extraData () const
    {
        return hasFunctionBlock () ? bytesAt (31, payload.size ()) : CiDiscoveryInquiry::extraData ();
    }
};

/// The MUIDs from here up are reserved (0x0FFFFF00 to 0x0FFFFFFF, which includes the broadcast MUID).
constexpr int kFirstReservedMuid { 0x0FFFFF00 };

/// A MUID picked at random, as a device picks its own: never the broadcast MUID or a reserved one.
int randomMuid ();

} // namespace scope
