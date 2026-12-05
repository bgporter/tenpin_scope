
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

#include <array>
#include <cstddef>
#include <cstdint>

#include "umpConstants.h"

namespace scope
{

/// Whether a record was received from an endpoint (RX) or sent to it (TX).
enum class Direction : uint8_t
{
    rx,
    tx
};

/**
 * @brief Capture metadata common to every packet and message: when it happened, which endpoint, which
 * direction, and its sequence number in the capture log. Defaults describe an untimed RX record that is not
 * (yet) in a log.
 */
struct RecordInfo
{
    double timestamp { 0.0 };
    int endpointIndex { -1 };
    Direction direction { Direction::rx };
    uint64_t sequence { 0 };
};

// clang-format off
/**
 * Declares a getter `name()` and a setter `name (value)` for a bit field of a packet word.
 * The setter returns nothing.
 */
#define SCOPE_FIELD(type, name, wordIndex, width, shift)                              \
    type name () const { return getField<type, wordIndex, width, shift> (); }        \
    void name (type v) { setField<wordIndex, width, shift> (static_cast<uint32_t> (v)); }
// clang-format on

/**
 * @brief One Universal MIDI Packet of one to four 32-bit words, plus its record info.
 *
 * The typed packet classes (Midi2NoteOn etc.) derive from this and only add accessors and constructors, so
 * any of them can be built from a Packet and converted back by slicing.
 */
class Packet : public RecordInfo
{
public:
    using Words = std::array<uint32_t, 4>;

    Packet () = default;
    explicit Packet (const Words& theWords)
    : words_ { theWords }
    {
    }

    /// Copies `count` words (at most 4) from `data`; any remaining words are zero.
    Packet (const uint32_t* data, size_t count)
    {
        for (size_t i = 0; i < count && i < words_.size (); ++i)
            words_[i] = data[i];
    }

    /// Number of 32-bit words in a packet of this message type, per the UMP specification.
    static constexpr int sizeForMessageType (int messageType)
    {
        constexpr int sizes[16] { 1, 1, 1, 2, 2, 4, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4 };
        return sizes[messageType & 0x0F];
    }

    int size () const { return sizeForMessageType (messageType ()); }
    const Words& words () const { return words_; }
    uint32_t word (int index) const { return words_[static_cast<size_t> (index)]; }

    SCOPE_FIELD (int, messageType, 0, 4, 28)
    SCOPE_FIELD (int, group, 0, 4, 24)

    /// Group as shown to users (1-16).
    int userGroup () const { return group () + 1; }
    void userGroup (int value) { group (value - 1); }

    /// Byte \c index (0-15) of the packet, counting from the most significant byte of word 0.
    uint8_t byte (int index) const
    {
        const auto shift = 24 - 8 * (index % 4);
        return static_cast<uint8_t> ((words_[static_cast<size_t> (index / 4)] >> shift) & 0xFF);
    }

protected:
    void byte (int index, uint8_t value)
    {
        const auto shift = 24 - 8 * (index % 4);
        auto& w          = words_[static_cast<size_t> (index / 4)];
        w                = (w & ~(0xFFu << shift)) | (static_cast<uint32_t> (value) << shift);
    }

    template <int wordIndex, int width, int shift> static constexpr uint32_t fieldMask ()
    {
        static_assert (wordIndex >= 0 && wordIndex < 4, "Word index must be between 0 and 3");
        static_assert (width > 0 && width <= 32, "Width must be between 1 and 32");
        static_assert (shift >= 0 && shift + width <= 32, "Field must fit in one word");
        return (width == 32) ? 0xFFFFFFFFu : ((1u << width) - 1u);
    }

    template <typename T, int wordIndex, int width, int shift> T getField () const
    {
        return static_cast<T> ((words_[wordIndex] >> shift) & fieldMask<wordIndex, width, shift> ());
    }

    template <int wordIndex, int width, int shift> void setField (uint32_t value)
    {
        constexpr auto mask = fieldMask<wordIndex, width, shift> ();
        words_[wordIndex]   = (words_[wordIndex] & ~(mask << shift)) | ((value & mask) << shift);
    }

    Words words_ {};
};

} // namespace scope
