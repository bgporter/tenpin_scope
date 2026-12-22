// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "logger.h"

/**
 * @file VariantConverters.h
 * @brief A place to put commonly-used variant converters to prevent
 * duplications.
 */

namespace juce
{
template <> struct VariantConverter<uint8_t>
{
    static uint8_t fromVar (const juce::var& v)
    {
        // force to int, then cast to our desired type.
        return static_cast<uint8_t> (static_cast<int> (v));
    }

    static juce::var toVar (uint8_t val) { return static_cast<int> (val); }
};

template <> struct VariantConverter<uint16_t>
{
    static uint16_t fromVar (const juce::var& v)
    {
        // force to int, then cast to our desired type.
        return static_cast<uint16_t> (static_cast<int> (v));
    }

    static juce::var toVar (uint16_t val) { return static_cast<int> (val); }
};

template <> struct VariantConverter<uint32_t>
{
    static uint32_t fromVar (const juce::var& v)
    {
        // force to int, then cast to the desired type.
        return static_cast<uint32_t> (static_cast<int> (v));
    }
    static juce::var toVar (uint32_t val) { return static_cast<int> (val); }
};

template <> struct VariantConverter<juce::MemoryBlock>
{
    static juce::MemoryBlock fromVar (const juce::var& v)
    {
        // a property that is missing, or was not stored as binary, is no data
        const auto* block = v.getBinaryData ();
        return block != nullptr ? *block : juce::MemoryBlock {};
    }

    static juce::var toVar (const juce::MemoryBlock& val) { return juce::var (val); }
};

template <> struct VariantConverter<juce::URL>
{
    static juce::URL fromVar (const juce::var& v)
    {
        // force to string, then cast to our desired type.
        return juce::URL { static_cast<juce::String> (v) };
    }

    static juce::var toVar (const juce::URL& val) { return val.toString (false); }
};

template <> struct VariantConverter<juce::File>
{
    static juce::File fromVar (const juce::var& v) { return juce::File { v.toString () }; }
    static juce::var toVar (const juce::File& f) { return f.getFullPathName (); }
};

template <> struct VariantConverter<juce::Font>
{
    static juce::Font fromVar (const juce::var& v) { return juce::Font::fromString (v.toString ()); }
    static juce::var toVar (const juce::Font& font) { return font.toString (); }
};

/**
 * @brief store a string array as a comma-separated string. In the future we
 * can/should consider rewriting this as e.g. storing an array of `var`s, each
 * of which is a string (which would simplify/generalize cases where we need to
 * store arrays of strings that themselves contain commas)
 *
 */
template <> struct VariantConverter<juce::StringArray>
{
    static juce::StringArray fromVar (const juce::var& v)
    {
        return juce::StringArray::fromTokens (static_cast<juce::String> (v), ",", "");
    }

    static juce::var toVar (const juce::StringArray& sa) { return sa.joinIntoString (","); }
};

template <> struct VariantConverter<juce::ump::EndpointId>
{
    static juce::ump::EndpointId fromVar (const juce::var& v)
    {
        const auto parts { juce::StringArray::fromTokens (v.toString (), ",", "") };
        if (parts.size () != 2)
        {
            return {};
        }
        return juce::ump::EndpointId::makeSrcDst (parts[0], parts[1]);
    }

    static juce::var toVar (juce::ump::EndpointId val)
    {
        juce::String s { val.get (juce::ump::IOKind::src) };
        s << "," << val.get (juce::ump::IOKind::dst);
        return s;
    }
};

} // namespace juce
