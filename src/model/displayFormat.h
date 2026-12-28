// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include <optional>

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

/// The most records the live capture keeps before it drops the oldest (see "Event limit" in GLOSSARY.md).
enum class EventLimit
{
    TenThousand = 1,
    FiftyThousand,
    HundredThousand,
    FiveHundredThousand,
    Million,
    Unlimited
};

/// How many records that is; nothing for no limit.
inline std::optional<size_t> maxRecords (EventLimit limit)
{
    switch (limit)
    {
        case EventLimit::TenThousand: return 10'000;
        case EventLimit::FiftyThousand: return 50'000;
        case EventLimit::HundredThousand: return 100'000;
        case EventLimit::FiveHundredThousand: return 500'000;
        case EventLimit::Million: return 1'000'000;
        case EventLimit::Unlimited: return std::nullopt;
    }
    // a prefs file edited by hand can hold anything
    return 10'000;
}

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

inline juce::String getEventLimitName (EventLimit limit)
{
    const auto most = maxRecords (limit);
    return most ? juce::String (*most) : juce::String ("Unlimited");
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

template <> struct VariantConverter<EventLimit>
{
    static EventLimit fromVar (const var& v)
    {
        const juce::String name = v.toString ();
        for (auto limit : { EventLimit::FiftyThousand, EventLimit::HundredThousand, EventLimit::FiveHundredThousand,
                            EventLimit::Million, EventLimit::Unlimited })
            if (name == getEventLimitName (limit))
                return limit;
        return EventLimit::TenThousand;
    }
    static var toVar (const EventLimit& limit) { return var (getEventLimitName (limit)); }
};
} // namespace juce
