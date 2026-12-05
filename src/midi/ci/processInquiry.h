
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

/// Process Inquiry Supported Features bitmap (Reply to Process Inquiry Capabilities).
namespace CiPiFeature
{
constexpr int messageReport = 0x01;
constexpr int definedBits   = 0x01;
} // namespace CiPiFeature

/// Bitmap of System Messages in a MIDI Message Report inquiry or reply.
namespace CiPiSystem
{
constexpr int mtcQuarterFrame = 0x01;
constexpr int songPosition    = 0x02;
constexpr int songSelect      = 0x04;
constexpr int definedBits     = 0x07;
} // namespace CiPiSystem

/// Bitmap of Channel Controller Messages in a MIDI Message Report inquiry or reply.
namespace CiPiChannel
{
constexpr int pitchBend            = 0x01;
constexpr int controlChange        = 0x02;
constexpr int registeredController = 0x04; // RPN
constexpr int assignableController = 0x08; // NRPN
constexpr int programChange        = 0x10;
constexpr int channelPressure      = 0x20;
constexpr int definedBits          = 0x3F;
} // namespace CiPiChannel

/// Bitmap of Note Data Messages in a MIDI Message Report inquiry or reply.
namespace CiPiNote
{
constexpr int notes                       = 0x01;
constexpr int polyPressure                = 0x02;
constexpr int perNotePitchBend            = 0x04;
constexpr int registeredPerNoteController = 0x08;
constexpr int assignablePerNoteController = 0x10;
constexpr int definedBits                 = 0x1F;
} // namespace CiPiNote

/// Message Data Control values in an Inquiry: MIDI Message Report.
namespace CiPiDataControl
{
constexpr int none       = 0x00; // send the reply and end only
constexpr int nonDefault = 0x01; // only non-default values and active notes
constexpr int full       = 0x7F;
} // namespace CiPiDataControl

/// The bitmaps shared by the MIDI Message Report inquiry and reply.
struct CiPiMessageBitmaps
{
    int system { 0 };
    int systemReserved { 0 }; // reserved for other system messages; 0x00 on the wire
    int channel { 0 };
    int note { 0 };

    bool operator== (const CiPiMessageBitmaps&) const = default;
};

/// CI Inquiry: Process Inquiry Capabilities (0x40): the header only. Always addressed to the function block.
struct CiPiCapabilitiesInquiry : public CiMessage
{
    using CiMessage::CiMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid)
    {
        return CiWriter { CiType::piCapabilitiesInquiry, format, sourceMuid, destMuid }.take ();
    }
};

/// CI Reply to Process Inquiry Capabilities (0x41): [13] supported features bitmap (see CiPiFeature).
struct CiPiCapabilitiesReply : public CiMessage
{
    using CiMessage::CiMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int features)
    {
        return CiWriter { CiType::piCapabilitiesReply, format, sourceMuid, destMuid }.u7 (features).take ();
    }
    int features () const { return u7 (13); }
};

/**
 * @brief The fields shared by the MIDI Message Report inquiry (0x42) and reply (0x43), which differ only in
 * where the bitmaps start: the inquiry has a Message Data Control byte at [13] first.
 *   [n]   system messages bitmap
 *   [n+1] reserved for other system messages (0x00)
 *   [n+2] channel controller messages bitmap
 *   [n+3] note data messages bitmap
 */
template <size_t BitmapOffset> struct CiPiMessageReport : public CiMessage
{
    using CiMessage::CiMessage;

    CiPiMessageBitmaps bitmaps () const
    {
        return { u7 (BitmapOffset), u7 (BitmapOffset + 1), u7 (BitmapOffset + 2), u7 (BitmapOffset + 3) };
    }

protected:
    static CiWriter& writeBitmaps (CiWriter& w, const CiPiMessageBitmaps& b)
    {
        return w.u7 (b.system).u7 (b.systemReserved).u7 (b.channel).u7 (b.note);
    }
};

/**
 * @brief CI Inquiry: MIDI Message Report (0x42):
 *   [13]     message data control (see CiPiDataControl)
 *   [14..17] the bitmaps (see CiPiMessageReport)
 * The device ID may be a channel, the group or the function block.
 */
struct CiPiMessageReportInquiry : public CiPiMessageReport<14>
{
    using CiPiMessageReport::CiPiMessageReport;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int deviceId, int dataControl,
                                      const CiPiMessageBitmaps& bitmaps)
    {
        CiWriter w { CiType::piMessageReportInquiry, format, sourceMuid, destMuid, deviceId };
        w.u7 (dataControl);
        return writeBitmaps (w, bitmaps).take ();
    }
    int dataControl () const { return u7 (13); }
};

/**
 * @brief CI Reply to MIDI Message Report (0x43), the spec's "(Begin)" message: [13..16] the bitmaps (see
 * CiPiMessageReport), holding the subset of the requested messages the responder will report.
 */
struct CiPiMessageReportReply : public CiPiMessageReport<13>
{
    using CiPiMessageReport::CiPiMessageReport;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int deviceId,
                                      const CiPiMessageBitmaps& bitmaps)
    {
        CiWriter w { CiType::piMessageReportReply, format, sourceMuid, destMuid, deviceId };
        return writeBitmaps (w, bitmaps).take ();
    }
};

/// CI End of MIDI Message Report (0x44): the header only.
struct CiPiMessageReportEnd : public CiMessage
{
    using CiMessage::CiMessage;
    static std::vector<uint8_t> make (int format, int sourceMuid, int destMuid, int deviceId)
    {
        return CiWriter { CiType::piMessageReportEnd, format, sourceMuid, destMuid, deviceId }.take ();
    }
};

} // namespace scope
