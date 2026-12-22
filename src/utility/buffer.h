// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>
#include <vector>

/**
 * @brief Append-capable byte buffer that can be stored in a juce::ValueTree
 * via juce::var. Derives from ReferenceCountedObject so that Buffer::Ptr
 * (a ReferenceCountedObjectPtr) round-trips cleanly through juce::var.
 */
class Buffer : public juce::ReferenceCountedObject
{
public:
    using Ptr = juce::ReferenceCountedObjectPtr<Buffer>;

    Buffer () = default;

    void append (uint8_t byte) { data_.push_back (byte); }

    void append (const uint8_t* data, size_t count)
    {
        data_.insert (data_.end (), data, data + count);
    }

    size_t size () const { return data_.size (); }
    bool empty () const { return data_.empty (); }

    auto begin () { return data_.begin (); }
    auto end () { return data_.end (); }
    auto cbegin () const { return data_.cbegin (); }
    auto cend () const { return data_.cend (); }

    uint8_t& operator[] (size_t index) { return data_[index]; }
    const uint8_t& operator[] (size_t index) const { return data_[index]; }

private:
    std::vector<uint8_t> data_;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Buffer)
};

namespace juce
{
template <> struct VariantConverter<Buffer::Ptr>
{
    static Buffer::Ptr fromVar (const juce::var& v)
    {
        return Buffer::Ptr (static_cast<Buffer*> (v.getObject ()));
    }

    static juce::var toVar (Buffer::Ptr ptr) { return juce::var (ptr.get ()); }
};
} // namespace juce
