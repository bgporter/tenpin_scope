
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

#include <algorithm>
#include <string_view>
#include <vector>

#include "midi/packet.h"
#include "midi/midiTypes.h"

namespace scope
{

/// UMP message type 0xD: flex data (tempo, time/key signature, metronome, chords, text).
struct FlexData : public Packet
{
    explicit FlexData (const Packet& p)
    : Packet (p)
    {
    }

    SCOPE_FIELD (FlexDataFormat, format, 0, 2, 22)
    SCOPE_FIELD (FlexDataAddress, address, 0, 2, 20)
    SCOPE_FIELD (int, channel, 0, 4, 16)
    SCOPE_FIELD (FlexDataStatusBank, statusBank, 0, 8, 8)
    SCOPE_FIELD (int, status, 0, 8, 0)

    int userChannel () const { return channel () + 1; }
    void userChannel (int value) { channel (value - 1); }

protected:
    template <typename StatusEnum>
    FlexData (MidiGroup theGroup, FlexDataFormat theFormat, FlexDataAddress theAddress, int theChannel,
              FlexDataStatusBank theStatusBank, StatusEnum theStatus)
    {
        messageType (MessageTypes::flexData);
        userGroup (theGroup);
        format (theFormat);
        address (theAddress);
        channel (theChannel);
        statusBank (theStatusBank);
        status (static_cast<int> (theStatus));
    }

    /// A signed 4-bit value (-8 to 7) stored in two's complement.
    static int fromSignedNibble (int raw) { return (raw >= 8) ? (raw - 16) : raw; }
};

inline uint32_t bpmToTenNs (double bpm)
{
    return static_cast<uint32_t> (6'000'000'000.0 / bpm);
}

inline double tenNsToBpm (uint32_t tenNsPerQN)
{
    return 6'000'000'000.0 / static_cast<double> (tenNsPerQN);
}

struct SetTempo : public FlexData
{
    explicit SetTempo (const Packet& p)
    : FlexData (p)
    {
    }
    SetTempo (MidiGroup theGroup, double bpm)
    : FlexData (theGroup, FlexDataFormat::complete, FlexDataAddress::group, 0,
                FlexDataStatusBank::setupAndPerformance, SetupAndPerformanceStatus::setTempo)
    {
        tenNsPerQuarterNote (bpmToTenNs (bpm));
    }

    SCOPE_FIELD (uint32_t, tenNsPerQuarterNote, 1, 32, 0)
};

struct SetTimeSignature : public FlexData
{
    explicit SetTimeSignature (const Packet& p)
    : FlexData (p)
    {
    }
    SetTimeSignature (MidiGroup theGroup, int theNumerator, int theDenominatorPower, int theNum32ndNotes)
    : FlexData (theGroup, FlexDataFormat::complete, FlexDataAddress::group, 0,
                FlexDataStatusBank::setupAndPerformance, SetupAndPerformanceStatus::setTimeSignature)
    {
        numerator (theNumerator);
        denominatorPower (theDenominatorPower);
        num32ndNotes (theNum32ndNotes);
    }

    SCOPE_FIELD (int, numerator, 1, 8, 24)
    SCOPE_FIELD (int, denominatorPower, 1, 8, 16)
    SCOPE_FIELD (int, num32ndNotes, 1, 8, 8)
};

struct SetMetronome : public FlexData
{
    explicit SetMetronome (const Packet& p)
    : FlexData (p)
    {
    }
    SetMetronome (MidiGroup theGroup, int theNumClocksPerPrimaryClick, int theBarAccentPart1, int theBarAccentPart2,
                  int theBarAccentPart3, int theNumSubdivisionClicks1, int theNumSubdivisionClicks2)
    : FlexData (theGroup, FlexDataFormat::complete, FlexDataAddress::group, 0,
                FlexDataStatusBank::setupAndPerformance, SetupAndPerformanceStatus::setMetronome)
    {
        numClocksPerPrimaryClick (theNumClocksPerPrimaryClick);
        barAccentPart1 (theBarAccentPart1);
        barAccentPart2 (theBarAccentPart2);
        barAccentPart3 (theBarAccentPart3);
        numSubdivisionClicks1 (theNumSubdivisionClicks1);
        numSubdivisionClicks2 (theNumSubdivisionClicks2);
    }

    SCOPE_FIELD (int, numClocksPerPrimaryClick, 1, 8, 24)
    SCOPE_FIELD (int, barAccentPart1, 1, 8, 16)
    SCOPE_FIELD (int, barAccentPart2, 1, 8, 8)
    SCOPE_FIELD (int, barAccentPart3, 1, 8, 0)
    SCOPE_FIELD (int, numSubdivisionClicks1, 2, 8, 24)
    SCOPE_FIELD (int, numSubdivisionClicks2, 2, 8, 16)
};

struct SetKeySignature : public FlexData
{
    explicit SetKeySignature (const Packet& p)
    : FlexData (p)
    {
    }
    SetKeySignature (MidiGroup theGroup, int theSharpsFlats, TonicNote theTonicNote)
    : FlexData (theGroup, FlexDataFormat::complete, FlexDataAddress::group, 0,
                FlexDataStatusBank::setupAndPerformance, SetupAndPerformanceStatus::setKeySignature)
    {
        sharpsFlats (theSharpsFlats);
        tonicNote (theTonicNote);
    }

    /// Number of sharps (positive) or flats (negative), -8 to 7.
    int sharpsFlats () const { return fromSignedNibble (sharpsFlatsRaw ()); }
    void sharpsFlats (int value) { sharpsFlatsRaw (value & 0xF); }

    SCOPE_FIELD (TonicNote, tonicNote, 1, 4, 24)

private:
    SCOPE_FIELD (int, sharpsFlatsRaw, 1, 4, 28)
};

struct SetChord : public FlexData
{
    explicit SetChord (const Packet& p)
    : FlexData (p)
    {
    }
    SetChord (MidiGroup theGroup, int theSharpsFlats, TonicNote theTonic, ChordType theChordType)
    : FlexData (theGroup, FlexDataFormat::complete, FlexDataAddress::group, 0,
                FlexDataStatusBank::setupAndPerformance, SetupAndPerformanceStatus::setChord)
    {
        chordSharpsFlats (theSharpsFlats);
        chordTonic (theTonic);
        chordType (theChordType);
        bassSharpsFlats (-8); // sentinel: bass note is the chord tonic
    }

    int chordSharpsFlats () const { return fromSignedNibble (chordSharpsFlatsRaw ()); }
    void chordSharpsFlats (int value) { chordSharpsFlatsRaw (value & 0xF); }

    SCOPE_FIELD (TonicNote, chordTonic, 1, 4, 24)
    SCOPE_FIELD (ChordType, chordType, 1, 8, 16)
    SCOPE_FIELD (AlterationType, alter1Type, 1, 4, 12)
    SCOPE_FIELD (int, alter1Degree, 1, 4, 8)
    SCOPE_FIELD (AlterationType, alter2Type, 1, 4, 4)
    SCOPE_FIELD (int, alter2Degree, 1, 4, 0)
    SCOPE_FIELD (AlterationType, alter3Type, 2, 4, 28)
    SCOPE_FIELD (int, alter3Degree, 2, 4, 24)
    SCOPE_FIELD (AlterationType, alter4Type, 2, 4, 20)
    SCOPE_FIELD (int, alter4Degree, 2, 4, 16)

    int bassSharpsFlats () const { return fromSignedNibble (bassSharpsFlatsRaw ()); }
    void bassSharpsFlats (int value) { bassSharpsFlatsRaw (value & 0xF); }

    SCOPE_FIELD (TonicNote, bassNote, 3, 4, 24)
    SCOPE_FIELD (ChordType, bassChordType, 3, 8, 16)
    SCOPE_FIELD (AlterationType, bassAlter1Type, 3, 4, 12)
    SCOPE_FIELD (int, bassAlter1Degree, 3, 4, 8)
    SCOPE_FIELD (AlterationType, bassAlter2Type, 3, 4, 4)
    SCOPE_FIELD (int, bassAlter2Degree, 3, 4, 0)

private:
    SCOPE_FIELD (int, chordSharpsFlatsRaw, 1, 4, 28)
    SCOPE_FIELD (int, bassSharpsFlatsRaw, 3, 4, 28)
};

/// One packet of a metadata or performance text flex data message (up to 12 UTF-8 bytes).
struct FlexDataText : public FlexData
{
    static constexpr int maxBytes = 12;

    explicit FlexDataText (const Packet& p)
    : FlexData (p)
    {
    }

    FlexDataText (MidiGroup theGroup, FlexDataFormat theFormat, FlexDataStatusBank theBank, int theStatus,
                  const uint8_t* data, int count)
    : FlexData (theGroup, theFormat, FlexDataAddress::group, 0, theBank, theStatus)
    {
        for (int i = 0; i < std::min (count, maxBytes); ++i)
            byte (4 + i, data[i]);
    }

    /// Text byte \c index (0-11); unused bytes are zero.
    uint8_t operator[] (int index) const { return byte (4 + index); }
};

/// Splits UTF-8 text into flex data text packets (Complete, or Start / Continue... / End).
inline std::vector<FlexDataText> makeFlexDataTextPackets (MidiGroup group, FlexDataStatusBank bank, int theStatus,
                                                          std::string_view utf8Text)
{
    std::vector<FlexDataText> packets;
    const auto* data = reinterpret_cast<const uint8_t*> (utf8Text.data ());
    const int total  = static_cast<int> (utf8Text.size ());
    if (total == 0)
    {
        packets.emplace_back (group, FlexDataFormat::complete, bank, theStatus, nullptr, 0);
        return packets;
    }
    const int numPackets = (total + FlexDataText::maxBytes - 1) / FlexDataText::maxBytes;
    for (int p = 0; p < numPackets; ++p)
    {
        FlexDataFormat fmt;
        if (numPackets == 1)
            fmt = FlexDataFormat::complete;
        else if (p == 0)
            fmt = FlexDataFormat::start;
        else if (p == numPackets - 1)
            fmt = FlexDataFormat::end;
        else
            fmt = FlexDataFormat::continue_;
        const int offset = p * FlexDataText::maxBytes;
        packets.emplace_back (group, fmt, bank, theStatus, data + offset, std::min (FlexDataText::maxBytes, total - offset));
    }
    return packets;
}

} // namespace scope
