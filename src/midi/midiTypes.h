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

/**
 * @brief A class that represents a MIDI nibble, clamped to the range 0-15.
 */
class MidiNibble
{
public:
    static const inline int maxValue = 15; // 0x0F
    MidiNibble (int theValue)
    {
        jassert (theValue >= 0 && theValue <= maxValue);
        value = std::clamp (theValue, 0, maxValue);
    }

    int get () const { return value; }
    operator int () const { return get (); }

private:
    int value;
};

/**
 * @brief A template class for values in the range 1-16.
 */
template <typename Tag> class MidiRange1To16
{
public:
    static const inline int minValue = 1;  // 0x01
    static const inline int maxValue = 16; // 0x10
    MidiRange1To16 (int theValue)
    {
        jassert (theValue >= minValue && theValue <= maxValue);
        value = std::clamp (theValue, minValue, maxValue);
    }

    int get () const { return value; }
    operator int () const { return get (); }

private:
    int value;
};

/**
 * @brief A class that represents a MIDI group (1-16).
 */
using MidiGroup = MidiRange1To16<struct GroupTag>;

/**
 * @brief A class that represents a MIDI channel (1-16).
 */
using MidiChannel = MidiRange1To16<struct ChannelTag>;

namespace midi_literals
{
inline MidiGroup operator""_gr (unsigned long long val)
{
    return MidiGroup (static_cast<int> (val));
}

inline MidiChannel operator""_ch (unsigned long long val)
{
    return MidiChannel (static_cast<int> (val));
}
} // namespace midi_literals

/**
 * @brief A class that represents a MIDI (7-bit) data byte, clamped to the range 0-127.
 */
class MidiByte
{
public:
    static const inline int maxValue = 127; // 0x7F
    MidiByte (int theValue)
    {
        jassert (theValue >= 0 && theValue <= maxValue);
        value = std::clamp (theValue, 0, maxValue);
    }
    int get () const { return value; }
    operator int () const { return get (); }

private:
    int value;
};

/**
 * @brief A class that represents a MIDI (14-bit) data word, clamped to the range 0-16383.
 */
class MidiWord
{
public:
    static const inline int maxValue = 16383; // 0x3FFF
    MidiWord (int theValue)
    {
        jassert (theValue >= 0 && theValue <= maxValue);
        value = std::clamp (theValue, 0, maxValue);
    }

    MidiWord (MidiByte lsb, MidiByte msb) { value = (msb.get () << 7) | lsb.get (); }
    int get () const { return value; }
    operator int () const { return get (); }

    int getLsb () const { return value & 0x7F; }
    int getMsb () const { return (value >> 7) & 0x7F; }

private:
    int value;
};

/**
 * @brief A class that represents a MIDI (28-bit) data quad, clamped to the range 0-268435455.
 */
class MidiLong
{
public:
    static const inline int maxValue = 268435455; // 0x0FFFFFFF
    MidiLong (int theValue)
    {
        jassert (theValue >= 0 && theValue <= maxValue);
        value = std::clamp (theValue, 0, maxValue);
    }

    MidiLong (MidiByte lsb, MidiByte byte2, MidiByte byte3, MidiByte msb)
    {
        value = (msb.get () << 21) | (byte3.get () << 14) | (byte2.get () << 7) | lsb.get ();
    }

    int get () const { return value; }
    operator int () const { return get (); }

    int getLsb () const { return value & 0x7F; }
    int getByte2 () const { return (value >> 7) & 0x7F; }
    int getByte3 () const { return (value >> 14) & 0x7F; }
    int getMsb () const { return (value >> 21) & 0x7F; }

private:
    int value;
};

namespace juce
{
template <> struct VariantConverter<MidiLong>
{
    static MidiLong fromVar (const juce::var& v) { return MidiLong { static_cast<int> (v) }; }
    static juce::var toVar  (MidiLong val)        { return juce::var { val.get () }; }
};
} // namespace juce

/**
 * @brief Two 7-bit bytes representing a 14-bit value stored LSB first.
 * Tag-typed so distinct uses (DeviceFamily, DeviceFamilyModel) are not interchangeable.
 */
template <typename Tag>
struct MidiBytePair
{
    MidiByte lsb;
    MidiByte msb;
    int get () const { return (msb.get () << 7) | lsb.get (); }
};

using DeviceFamily      = MidiBytePair<struct DeviceFamilyTag>;
using DeviceFamilyModel = MidiBytePair<struct DeviceFamilyModelTag>;

/**
 * @brief Three 7-bit bytes for a MIDI SysEx manufacturer ID.
 */
struct ManufacturerId
{
    MidiByte byte0;
    MidiByte byte1;
    MidiByte byte2;
};

class MidiUnipolarFloat
{
public:
    MidiUnipolarFloat (float theValue)
    {
        jassert (theValue >= 0.0f && theValue <= 1.0f);
        value = std::clamp (theValue, 0.0f, 1.0f);
    }
    float get () const { return value; }
    operator float () const { return get (); }

    uint16_t toUint16 () const { return static_cast<uint16_t> (0.5f + value * 65535.0f); }
    uint32_t toUint32 () const { return static_cast<uint32_t> (0.5 + static_cast<double> (value) * 4294967295.0); }

    static float fromUint16 (uint16_t theValue) { return static_cast<float> (theValue) / 65535.0f; }
    static float fromUint32 (uint32_t theValue)
    {
        return static_cast<float> (static_cast<double> (theValue) / 4294967295.0);
    }

private:
    float value;
};

class MidiBipolarFloat
{
public:
    MidiBipolarFloat (float theValue)
    {
        jassert (theValue >= -1.0f && theValue <= 1.0f);
        value = std::clamp (theValue, -1.0f, 1.0f);
    }
    float get () const { return value; }
    operator float () const { return get (); }

    int32_t toInt32 () const
    {
        if (value >= 0.0f)
            return static_cast<int32_t> (static_cast<double> (value) * 2147483647.0 + 0.5);
        return static_cast<int32_t> (static_cast<double> (value) * 2147483648.0 - 0.5);
    }

    static float fromInt32 (int32_t theValue)
    {
        if (theValue >= 0)
            return static_cast<float> (static_cast<double> (theValue) / 2147483647.0);
        return static_cast<float> (static_cast<double> (theValue) / 2147483648.0);
    }

private:
    float value;
};

/// A MIDI 1.0 value of \c bits bits in the 32 of MIDI 2.0: the min-center-max scaling of M2-115.
inline uint32_t scaleUp (uint32_t value, int bits)
{
    const int shift       = 32 - bits;
    uint32_t scaled       = value << shift;
    const uint32_t center = 1u << (bits - 1);
    if (value <= center)
        return scaled;
    const int repeatBits = bits - 1;
    uint32_t repeat      = value & ((1u << repeatBits) - 1u);
    repeat               = shift > repeatBits ? repeat << (shift - repeatBits) : repeat >> (repeatBits - shift);
    for (; repeat != 0; repeat >>= repeatBits)
        scaled |= repeat;
    return scaled;
}
