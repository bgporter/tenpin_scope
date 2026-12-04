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
 * The display settings that choose how field values are written, shared by the persisted app state (model/) and
 * the value formatting module (view/valueFormat.h). Each enum starts at 1 so it can be a combo box item ID.
 */

/**
 * Which octave number middle C (note 60) gets. Manufacturers never agreed: Yamaha calls it C3, Roland C4.
 * (A rarer third convention, C5, is not supported.)
 */
enum class OctaveType
{
    Yamaha = 1, // middle C = C3
    Roland      // middle C = C4
};

/// How a quantity (velocity, controller value, pitch bend, ...) is written.
enum class ValueFormatType
{
    Decimal = 1, // the raw value in decimal (e.g. "64")
    Hex,         // the raw value in hex (e.g. "0x40")
    Float,       // 0..1, or -1..1 for a bipolar value (e.g. "0.50"); MIN / MID / MAX at the ends and centre
    Midi,        // a (high-res) MIDI value 0..127 with fractional part if present
    Percent      // 0..100%, or -100..100% for a bipolar value (e.g. "50.00%")
};

/// How a data field (payload bytes) is written.
enum class DataFormat
{
    Hex = 1, // "F0 41 10"
    Decimal  // "240 65 16"
};

inline juce::String getOctaveTypeName (OctaveType octaveType)
{
    return octaveType == OctaveType::Roland ? "Roland" : "Yamaha";
}

inline juce::String getValueFormatTypeName (ValueFormatType formatType)
{
    switch (formatType)
    {
        case ValueFormatType::Decimal: return "Decimal";
        case ValueFormatType::Hex: return "Hex";
        case ValueFormatType::Float: return "Float";
        case ValueFormatType::Midi: return "Midi";
        case ValueFormatType::Percent: return "Percent";
    }
    return "Decimal";
}

inline juce::String getDataFormatName (DataFormat format)
{
    return format == DataFormat::Decimal ? "Decimal" : "Hex";
}

// VariantConverters so the settings can be stored in the PersistentContext, by name for a readable prefs file.
namespace juce
{
template <> struct VariantConverter<OctaveType>
{
    static OctaveType fromVar (const var& v)
    {
        if (v.toString () == getOctaveTypeName (OctaveType::Roland))
            return OctaveType::Roland;
        return OctaveType::Yamaha;
    }
    static var toVar (const OctaveType& octaveType) { return var (getOctaveTypeName (octaveType)); }
};

template <> struct VariantConverter<ValueFormatType>
{
    static ValueFormatType fromVar (const var& v)
    {
        const juce::String name = v.toString ();
        for (auto t : { ValueFormatType::Hex, ValueFormatType::Float, ValueFormatType::Midi, ValueFormatType::Percent })
            if (name == getValueFormatTypeName (t))
                return t;
        return ValueFormatType::Decimal;
    }
    static var toVar (const ValueFormatType& formatType) { return var (getValueFormatTypeName (formatType)); }
};

template <> struct VariantConverter<DataFormat>
{
    static DataFormat fromVar (const var& v)
    {
        if (v.toString () == getDataFormatName (DataFormat::Decimal))
            return DataFormat::Decimal;
        return DataFormat::Hex;
    }
    static var toVar (const DataFormat& format) { return var (getDataFormatName (format)); }
};
} // namespace juce
