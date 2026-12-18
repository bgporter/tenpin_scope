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

#include "packetCheck.h"

#include <initializer_list>

#include "midi/ump/sysex8.h"
#include "midi/umpConstants.h"

namespace scope
{
namespace
{
/// Every bit of a word.
constexpr uint32_t all = 0xFFFFFFFFu;

// Reserved means kept for MMA/AMEI to define later (M2-104 2.1.3), so a number a profile spec has since defined
// counts as defined, whether or not that profile is enabled.

/// M2-104 Appendix A, plus playing position (M2-123, 12) and the piano's key, hammer and damper positions (M2-126,
/// 13 to 15).
bool isDefinedPerNoteController (int number)
{
    return (number >= 1 && number <= 3) || number == 7 || number == 8 || number == 10 ||
           (number >= 11 && number <= 15) || (number >= 70 && number <= 79) || (number >= 91 && number <= 95);
}

/// M2-104 Table 8 (0 to 3), M2-126 key velocity (4) and M2-123 articulations (0x10 to 0x1F, less 0x18 and 0x19).
bool isDefinedAttributeType (int type)
{
    return type <= 0x04 || (type >= 0x10 && type <= 0x17) || (type >= 0x1A && type <= 0x1F);
}

/// M2-104 Table 16, plus the piano description (M2-126, bank 1 status 0x0D).
bool isDefinedTextStatus (int bank, int status)
{
    return status <= (bank == static_cast<int> (FlexDataStatusBank::metadataText) ? 0x0D : 0x04);
}

/// Mark these bits of byte \c at (0 to 15) of a packet.
void markByte (Packet::Words& mask, int at, uint32_t bits = 0xFFu)
{
    mask[static_cast<size_t> (at / 4)] |= bits << (24 - 8 * (at % 4));
}

/// Collects the problems of one packet.
class Check
{
public:
    explicit Check (const Packet& thePacket)
    : packet { thePacket }
    {
    }

    /// The bits of \c mask that are set in the packet are a problem.
    void mustBeZero (const Packet::Words& mask, const char* what, const char* section)
    {
        Packet::Words set {};
        for (int i = 0; i < 4; ++i)
            set[static_cast<size_t> (i)] = packet.word (i) & mask[static_cast<size_t> (i)];
        add (set, what, section);
    }

    /// The same, for bits of the first word.
    void mustBeZero (uint32_t mask, const char* what, const char* section)
    {
        mustBeZero (Packet::Words { mask, 0, 0, 0 }, what, section);
    }

    /// A field holds a value it may not: all of \c field is the problem, its zeros too.
    void badValue (uint32_t field, const char* what, const char* section, int word = 0)
    {
        Packet::Words bits {};
        bits[static_cast<size_t> (word)] = field;
        add (bits, what, section);
    }

    void utility ();
    void systemCommon ();
    void midi1 ();
    void sysex7 ();
    void midi2 ();
    void data128 ();
    void flexData ();
    void stream ();

    std::vector<UmpSpecProblem> found;

private:
    void add (const Packet::Words& bits, const char* what, const char* section)
    {
        if (bits != Packet::Words {})
            found.push_back ({ bits, what, section });
    }

    void sysex8 ();
    void setupAndPerformance (int status);
    /// The chord fields of one word that hold reserved values, reported once per kind.
    void chord ();
    /// The text bytes of a Stream or Flex Data packet, from byte \c first to the packet's end. A zero byte ends the
    /// text, so one belongs only in its last packet, with nothing but zeros after it.
    /// @param zerosAllowed true where a packet that isn't the last may hold them
    void text (int first, bool isLast, bool zerosAllowed, const char* section);

    const Packet& packet;
};

void Check::utility ()
{
    namespace Utility = UmpValues::Utility;

    // utility messages have no group
    mustBeZero (0x0F000000u, "reserved bits set", "7.2");

    const auto word = packet.word (0);
    switch (static_cast<int> ((word >> 20) & 0x0F))
    {
        case Utility::noop:
            mustBeZero (0x000FFFFFu, "bits set in a NOOP", "7.2.1");
            break;
        case Utility::jrClock:
            mustBeZero (0x000F0000u, "reserved bits set", "7.2.2.1");
            break;
        case Utility::jrTimestamp:
            mustBeZero (0x000F0000u, "reserved bits set", "7.2.2.2");
            break;
        case Utility::deltaClockstampTPQ:
            mustBeZero (0x000F0000u, "reserved bits set", "7.2.3.1");
            if ((word & 0xFFFF) == 0)
                badValue (0x0000FFFFu, "0 ticks per quarter note is reserved", "7.2.3.1");
            break;
        case Utility::deltaClockstampSinceLastEvent:
            break;
        default:
            badValue (0x00F00000u, "reserved status", "7.2");
            break;
    }
}

void Check::systemCommon ()
{
    namespace System = UmpValues::SystemCommon;

    constexpr uint32_t data1High = 0x00008000u;
    constexpr uint32_t data2High = 0x00000080u;
    constexpr uint32_t data2     = 0x000000FFu;
    constexpr uint32_t bothData  = 0x0000FFFFu;

    switch (static_cast<int> ((packet.word (0) >> 16) & 0xFF))
    {
        case System::midiTimeCode:
        case System::songSelect:
            mustBeZero (data1High, "data byte above 127", "7.6");
            mustBeZero (data2, "reserved bits set", "7.6");
            break;
        case System::songPositionPointer:
            mustBeZero (data1High | data2High, "data byte above 127", "7.6");
            break;
        case System::tuneRequest:
        case System::timingClock:
        case System::start:
        case System::continue_:
        case System::stop:
        case System::activeSensing:
        case System::systemReset:
            mustBeZero (bothData, "reserved bits set", "7.6");
            break;
        default:
            badValue (0x00FF0000u, "reserved status", "7.6");
            break;
    }
}

void Check::midi1 ()
{
    namespace Voice = UmpValues::ChannelVoice;

    constexpr uint32_t data1High = 0x00008000u;
    constexpr uint32_t data2High = 0x00000080u;
    constexpr uint32_t data2     = 0x000000FFu;
    constexpr auto above127      = "data byte above 127";

    const auto twoDataBytes = [this] (const char* section) { mustBeZero (data1High | data2High, above127, section); };
    const auto oneDataByte  = [this] (const char* section)
    {
        mustBeZero (data1High, above127, section);
        mustBeZero (data2, "reserved bits set", section);
    };

    switch (static_cast<int> ((packet.word (0) >> 20) & 0x0F))
    {
        case Voice::noteOff:
            twoDataBytes ("7.3.1");
            break;
        case Voice::noteOn:
            twoDataBytes ("7.3.2");
            break;
        case Voice::polyPressure:
            twoDataBytes ("7.3.3");
            break;
        case Voice::controlChange:
            twoDataBytes ("7.3.4");
            break;
        case Voice::programChange:
            oneDataByte ("7.3.5");
            break;
        case Voice::channelPressure:
            oneDataByte ("7.3.6");
            break;
        case Voice::pitchBend:
            twoDataBytes ("7.3.7");
            break;
        default:
            badValue (0x00F00000u, "reserved status", "7.3");
            break;
    }
}

void Check::sysex7 ()
{
    constexpr int firstByte = 2;
    constexpr int maxBytes  = 6;

    const auto word = packet.word (0);
    if (((word >> 20) & 0x0F) > static_cast<uint32_t> (SysexStatus::end))
        badValue (0x00F00000u, "reserved status", "7.7");

    auto count = static_cast<int> ((word >> 16) & 0x0F);
    if (count > maxBytes)
    {
        badValue (0x000F0000u, "more than 6 bytes", "7.7");
        count = maxBytes;
    }

    Packet::Words highBits {};
    Packet::Words unused {};
    for (int i = 0; i < maxBytes; ++i)
        if (i < count)
            markByte (highBits, firstByte + i, 0x80u);
        else
            markByte (unused, firstByte + i);
    mustBeZero (highBits, "data byte above 127", "7.7");
    mustBeZero (unused, "unused bits set", "7.7");
}

void Check::midi2 ()
{
    namespace Voice = UmpValues::ChannelVoice;

    constexpr uint32_t high1     = 0x00008000u; // the reserved bit above a note number, bank or index
    constexpr uint32_t high2     = 0x00000080u; // and above the index that follows a bank
    constexpr uint32_t byte2     = 0x000000FFu;
    constexpr uint32_t bothBytes = 0x0000FFFFu;
    constexpr auto reserved      = "reserved bits set";

    const auto word = packet.word (0);

    const auto note = [&] (const char* section)
    {
        mustBeZero (high1, reserved, section);
        const auto type = static_cast<int> (word & byte2);
        if (!isDefinedAttributeType (type))
            badValue (byte2, "reserved attribute type", "7.4.14");
        else if (type == 0)
            mustBeZero ({ 0, 0x0000FFFFu, 0, 0 }, "attribute bits set without an attribute type", "7.4.14");
    };

    switch (static_cast<int> ((word >> 20) & 0x0F))
    {
        case Voice::registeredPerNoteController:
            mustBeZero (high1, reserved, "7.4.4");
            if (!isDefinedPerNoteController (static_cast<int> (word & byte2)))
                badValue (byte2, "reserved controller number", "7.4.4");
            break;
        case Voice::assignablePerNoteController:
            mustBeZero (high1, reserved, "7.4.4");
            break;
        case Voice::registeredController:
        case Voice::assignableController:
            mustBeZero (high1 | high2, reserved, "7.4.7");
            break;
        case Voice::relativeRegisteredController:
        case Voice::relativeAssignableController:
            mustBeZero (high1 | high2, reserved, "7.4.8");
            break;
        case Voice::perNotePitchBend:
            mustBeZero (high1 | byte2, reserved, "7.4.12");
            break;
        case Voice::noteOff:
            note ("7.4.1");
            break;
        case Voice::noteOn:
            note ("7.4.2");
            break;
        case Voice::polyPressure:
            mustBeZero (high1 | byte2, reserved, "7.4.3");
            break;
        case Voice::controlChange:
            mustBeZero (high1 | byte2, reserved, "7.4.6");
            break;
        case Voice::programChange:
        {
            // bits 7 to 1 are option flags M2-104 doesn't define; bit 0 says the bank is valid
            mustBeZero (Packet::Words { 0x0000FFFEu, 0x80FF8080u, 0, 0 }, reserved, "7.4.9");
            if ((word & 1) == 0)
                mustBeZero ({ 0, 0x00007F7Fu, 0, 0 }, "bank bits set without the bank valid flag", "7.4.9");
            break;
        }
        case Voice::channelPressure:
            mustBeZero (bothBytes, reserved, "7.4.10");
            break;
        case Voice::pitchBend:
            mustBeZero (bothBytes, reserved, "7.4.11");
            break;
        case Voice::perNoteManagement:
            mustBeZero (Packet::Words { high1 | 0x000000FCu, all, 0, 0 }, reserved, "7.4.5");
            break;
        default:
            badValue (0x00F00000u, "reserved status", "7.4");
            break;
    }
}

void Check::sysex8 ()
{
    constexpr int streamId = 2; // the byte the count starts at
    constexpr int maxBytes = 14;
    constexpr int abort    = 0x0F;

    const auto word   = packet.word (0);
    const bool isEnd  = ((word >> 20) & 0x0F) == static_cast<uint32_t> (SysexStatus::end);
    const auto count  = static_cast<int> ((word >> 16) & 0x0F);
    const bool aborts = isEnd && count == abort;

    if (!aborts && (count == 0 || count > maxBytes))
    {
        badValue (0x000F0000u, "byte count is not 1 to 14", "7.8");
        return;
    }

    Packet::Words unused {};
    for (int i = streamId + (aborts ? 1 : count); i < 16; ++i)
        markByte (unused, i);
    if (aborts)
        mustBeZero (unused, "bits set in an aborted message", "7.8.1");
    else
        mustBeZero (unused, "unused bits set", "7.8");
}

void Check::data128 ()
{
    const auto status = static_cast<int> ((packet.word (0) >> 20) & 0x0F);
    if (status <= static_cast<int> (SysexStatus::end))
    {
        sysex8 ();
    }
    else if (status == static_cast<int> (SysexStatus::mdsHeader))
    {
        // a 16-bit ID is 0x0001 to 0x007F for a one byte ID, or has its top bit set and bit 7 clear for a three byte
        // one
        const auto id        = packet.word (2) >> 16;
        const bool oneByte   = id != 0 && (id & 0xFF80) == 0;
        const bool threeByte = (id & 0x8080) == 0x8000;
        if (!oneByte && !threeByte)
            badValue (0xFFFF0000u, "not a manufacturer ID", "7.10", 2);

        const MixedDataSetHeader header { packet };
        // the valid byte count takes in the Header itself
        if (header.numValidBytes () < mixedDataSetPacketBytes)
            badValue (0x0000FFFFu, "valid byte count is less than the Header's 16", "7.9");
        if (header.numChunks () != 0 && header.chunkNumber () > header.numChunks ())
            badValue (0x0000FFFFu, "chunk number is past the number of chunks", "7.9", 1);
    }
    else if (status != static_cast<int> (SysexStatus::mdsPayload))
    {
        badValue (0x00F00000u, "reserved status", "7.8");
    }
}

void Check::text (int first, bool isLast, bool zerosAllowed, const char* section)
{
    Packet::Words early {};
    Packet::Words after {};
    bool ended = false;
    for (int i = first; i < 16; ++i)
    {
        const bool zero = packet.byte (i) == 0;
        if (isLast)
        {
            if (ended)
                markByte (after, i);
            ended = ended || zero;
        }
        else if (zero && !zerosAllowed)
        {
            markByte (early, i);
        }
    }
    add (early, "zero byte before the last packet", section);
    mustBeZero (after, "bits set after the end of the text", section);
}

void Check::chord ()
{
    const auto nibble = [this] (int word, int shift) { return (packet.word (word) >> shift) & 0x0F; };

    Packet::Words sharps {};
    Packet::Words notes {};
    Packet::Words types {};
    Packet::Words alterations {};
    const auto mark = [] (Packet::Words& mask, int word, uint32_t bits) { mask[static_cast<size_t> (word)] |= bits; };

    // word 1 names the chord, word 3 its bass, where -8 means the bass is the chord's tonic
    for (const int word : { 1, 3 })
    {
        const auto accidental = nibble (word, 28);
        const bool defined    = accidental <= 2 || accidental >= 0xE || (word == 3 && accidental == 0x8);
        if (!defined)
            mark (sharps, word, 0xF0000000u);
        if (nibble (word, 24) > static_cast<uint32_t> (TonicNote::g))
            mark (notes, word, 0x0F000000u);
        if (((packet.word (word) >> 16) & 0xFF) > static_cast<uint32_t> (ChordType::sevenSuspended4th))
            mark (types, word, 0x00FF0000u);
    }

    constexpr auto lastAlteration = static_cast<uint32_t> (AlterationType::lower);
    for (const auto& [word, shift] : std::initializer_list<std::pair<int, int>> {
             { 1, 12 },
             { 1,  4 },
             { 2, 28 },
             { 2, 20 },
             { 3, 12 },
             { 3,  4 }
    })
        if (nibble (word, shift) > lastAlteration)
            mark (alterations, word, 0x0Fu << shift);

    add (sharps, "reserved sharps/flats value", "7.5.8");
    add (notes, "reserved note", "7.5.8");
    add (types, "reserved chord type", "7.5.8");
    add (alterations, "reserved alteration type", "7.5.8");
    mustBeZero ({ 0, 0, 0x0000FFFFu, 0 }, "reserved bits set", "7.5.8");
}

void Check::setupAndPerformance (int status)
{
    using Status = SetupAndPerformanceStatus;

    constexpr uint32_t form    = 0x00C00000u;
    constexpr uint32_t address = 0x00300000u;
    constexpr auto reserved    = "reserved bits set";

    const auto word         = packet.word (0);
    const auto completeOnly = [&] (const char* section)
    {
        if ((word & form) != 0)
            badValue (form, "format must be 0", section);
    };
    // these three are for a whole group
    const auto groupOnly = [&] (const char* section)
    {
        completeOnly (section);
        if (((word & address) >> 20) != static_cast<uint32_t> (FlexDataAddress::group))
            badValue (address, "address must be the group", section);
    };

    switch (static_cast<Status> (status))
    {
        case Status::setTempo:
            groupOnly ("7.5.3");
            mustBeZero ({ 0, 0, all, all }, reserved, "7.5.3");
            break;
        case Status::setTimeSignature:
            groupOnly ("7.5.4");
            mustBeZero ({ 0, 0x000000FFu, all, all }, reserved, "7.5.4");
            break;
        case Status::setMetronome:
            groupOnly ("7.5.5");
            mustBeZero ({ 0, 0, 0x0000FFFFu, all }, reserved, "7.5.5");
            break;
        case Status::setKeySignature:
            completeOnly ("7.5.7");
            if (((packet.word (1) >> 24) & 0x0F) > static_cast<uint32_t> (TonicNote::g))
                badValue (0x0F000000u, "reserved note", "7.5.7", 1);
            mustBeZero ({ 0, 0x00FFFFFFu, all, all }, reserved, "7.5.7");
            break;
        case Status::setChord:
            completeOnly ("7.5.8");
            chord ();
            break;
        default:
            badValue (0x000000FFu, "reserved status", "7.5");
            break;
    }
}

void Check::flexData ()
{
    constexpr uint32_t channel = 0x000F0000u;

    const auto word    = packet.word (0);
    const auto form    = static_cast<FlexDataFormat> ((word >> 22) & 0x03);
    const auto address = static_cast<int> ((word >> 20) & 0x03);
    const auto bank    = static_cast<int> ((word >> 8) & 0xFF);
    const auto status  = static_cast<int> (word & 0xFF);

    if (address > static_cast<int> (FlexDataAddress::group))
        badValue (0x00300000u, "reserved address", "7.5.1");
    if (address != static_cast<int> (FlexDataAddress::channel))
        mustBeZero (channel, "channel bits set on a message not sent to a channel", "7.5.1");

    if (bank > static_cast<int> (FlexDataStatusBank::performanceText))
    {
        badValue (0x0000FF00u, "reserved status bank", "7.5.1");
    }
    else if (bank == static_cast<int> (FlexDataStatusBank::setupAndPerformance))
    {
        setupAndPerformance (status);
    }
    else if (!isDefinedTextStatus (bank, status))
    {
        badValue (0x000000FFu, "reserved status", "7.5");
    }
    else
    {
        // M2-104 7.5.9 keeps zero bytes out of a continue packet; 7.5.10 and 7.5.12 give them a meaning there for
        // lyrics and ruby, so those are left unchecked
        const bool lyricOrRuby = bank == static_cast<int> (FlexDataStatusBank::performanceText) &&
                                 (status == static_cast<int> (PerformanceTextStatus::lyrics) ||
                                  status == static_cast<int> (PerformanceTextStatus::ruby));
        const bool isLast = form == FlexDataFormat::complete || form == FlexDataFormat::end;
        text (4, isLast, lyricOrRuby && form == FlexDataFormat::continue_, "7.5.9");
    }
}

void Check::stream ()
{
    namespace Status = StreamStatus;

    constexpr uint32_t formBits = 0x0C000000u;
    constexpr auto reserved     = "reserved bits set";

    const auto word   = packet.word (0);
    const auto form   = static_cast<StreamFormat> ((word >> 26) & 0x03);
    const auto status = static_cast<int> ((word >> 16) & 0x03FF);
    const bool isLast = form == StreamFormat::complete || form == StreamFormat::end;

    const auto completeOnly = [&] (const char* section)
    {
        if (form != StreamFormat::complete)
            badValue (formBits, "format must be 0", section);
    };
    // everything after the first word, and these bits of it, is reserved
    const auto onlyFirstWord = [&] (uint32_t firstWord, const char* section)
    { mustBeZero (Packet::Words { firstWord, all, all, all }, reserved, section); };

    switch (status)
    {
        case Status::endpointDiscovery:
            completeOnly ("7.1.1");
            mustBeZero ({ 0, 0xFFFFFFE0u, all, all }, reserved, "7.1.1");
            break;
        case Status::endpointInfoNotification:
            completeOnly ("7.1.2");
            if (((packet.word (1) >> 24) & 0x7F) > 32)
                badValue (0x7F000000u, "more than 32 function blocks", "7.1.2", 1);
            mustBeZero ({ 0, 0x00FFFCFCu, all, all }, reserved, "7.1.2");
            break;
        case Status::deviceIdentityNotification:
            completeOnly ("7.1.3");
            mustBeZero ({ 0x0000FFFFu, 0xFF808080u, 0x80808080u, 0x80808080u }, reserved, "7.1.3");
            break;
        case Status::endpointNameNotification:
            text (2, isLast, false, "7.1.4");
            break;
        case Status::productInstanceId:
        {
            text (2, isLast, false, "7.1.5");
            Packet::Words bad {};
            for (int i = 2; i < 16; ++i)
            {
                const auto c = packet.byte (i);
                if (c == 0 && isLast)
                    break;
                if (c != 0 && (c < 32 || c > 126))
                    markByte (bad, i);
            }
            add (bad, "byte outside ASCII 32 to 126", "7.1.5");
            break;
        }
        case Status::streamConfigRequest:
        case Status::streamConfigNotification:
        {
            const auto section  = status == Status::streamConfigRequest ? "7.1.6.2" : "7.1.6.3";
            const auto protocol = (word >> 8) & 0xFF;
            completeOnly (section);
            if (protocol != 1 && protocol != 2)
                badValue (0x0000FF00u, "reserved protocol", section);
            onlyFirstWord (0x000000FCu, section);
            break;
        }
        case Status::functionBlockDiscovery:
            completeOnly ("7.1.7");
            onlyFirstWord (0x000000FCu, "7.1.7");
            break;
        case Status::functionBlockInfoNotification:
        {
            constexpr auto section = "7.1.8";
            const auto number      = (word >> 8) & 0x7F;
            const auto uiHint      = (word >> 4) & 0x03;
            const auto midi1       = (word >> 2) & 0x03;
            const auto direction   = word & 0x03;
            const auto firstGroup  = packet.word (1) >> 24;
            const auto groups      = (packet.word (1) >> 16) & 0xFF;

            completeOnly (section);
            if (number > 31)
                badValue (0x00007F00u, "function block above 31", section);
            if (direction == 0)
                badValue (0x00000003u, "reserved direction", section);
            if (midi1 == 3)
                badValue (0x0000000Cu, "reserved MIDI 1.0 value", section);
            if (direction == 2 && uiHint == 1)
                badValue (0x00000030u, "receiver hint on an output-only block", section);
            if (firstGroup > 15)
                badValue (0xFF000000u, "first group above 15", section, 1);
            if (groups < 1 || groups > 16)
                badValue (0x00FF0000u, "number of groups is not 1 to 16", section, 1);
            else if ((midi1 == 1 || midi1 == 2) && groups != 1)
                badValue (0x00FF0000u, "a MIDI 1.0 block spans one group", section, 1);
            mustBeZero ({ 0x000000C0u, 0, all, all }, reserved, section);
            break;
        }
        case Status::functionBlockNameNotification:
            if (((word >> 8) & 0xFF) > 31)
                badValue (0x0000FF00u, "function block above 31", "7.1.9");
            text (3, isLast, false, "7.1.9");
            break;
        case Status::startOfClip:
            completeOnly ("7.1.10");
            onlyFirstWord (0x0000FFFFu, "7.1.10");
            break;
        case Status::endOfClip:
            completeOnly ("7.1.11");
            onlyFirstWord (0x0000FFFFu, "7.1.11");
            break;
        default:
            badValue (0x03FF0000u, "reserved status", "7.1");
            break;
    }
}
} // namespace

std::vector<UmpSpecProblem> umpSpecProblems (const Packet& packet)
{
    Check check { packet };
    switch (packet.messageType ())
    {
        case MessageTypes::utility:
            check.utility ();
            break;
        case MessageTypes::systemCommon:
            check.systemCommon ();
            break;
        case MessageTypes::midi1ChannelVoice:
            check.midi1 ();
            break;
        case MessageTypes::sysex7:
            check.sysex7 ();
            break;
        case MessageTypes::midi2ChannelVoice:
            check.midi2 ();
            break;
        case MessageTypes::sysex8:
            check.data128 ();
            break;
        case MessageTypes::flexData:
            check.flexData ();
            break;
        case MessageTypes::stream:
            check.stream ();
            break;
        default:
            check.badValue (0xF0000000u, "reserved message type", "2.1.4");
            break;
    }
    return std::move (check.found);
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_PacketCheck.inl"
#endif
