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

#include <memory>

#include "row.h"

namespace scope
{
struct Capture;
class Dispatcher;
struct Message;
class Packet;
} // namespace scope

/// A packet's raw words, as a row shows them.
juce::String rawWords (const scope::Packet& packet);

/// Adds what is wrong with a received packet, then its bits with the bad ones marked, and makes the row expandable.
/// Nothing for a sent packet, a packet with no problem, or while RenderSettings::checkSpecProblems is off.
void addUmpSpecProblems (RowBuilder& row, const scope::Packet& packet, const RenderSettings& settings);

/// The style for a packet row, by message type.
RowStyle rowStyleFor (const scope::Packet& packet);
/// The style for a message row, by message type.
RowStyle rowStyleFor (const scope::Message& message);

/**
 * @brief The text a screen reader speaks for a Row: its time, endpoint (\u2190 read as "from", \u2192 as "to") and
 * name, then each field as "label value", in the order the row shows them, separated by commas. A value split into
 * words so that it can wrap is read whole.
 */
juce::String spokenText (const Row& row);

/**
 * @brief Turns a record in the capture into the Row that shows it in the event list.
 *
 * Every record renders: one that no handler recognises gets a fallback row with its generic name and raw
 * contents, so the list never hides traffic.
 */
class RecordRenderer
{
public:
    explicit RecordRenderer (const scope::Capture& theCapture);
    ~RecordRenderer ();

    /// The Row for the record at \c sequence, which must be in the capture log.
    Row render (uint64_t sequence, const RenderSettings& settings) const;

    /// The record at \c sequence, which must be in the capture log, written out in full for the detail panel,
    /// laid out for a panel \c width characters wide.
    juce::String fullText (uint64_t sequence, const RenderSettings& settings, int width) const;

    /// What the handlers write into while rendering; passed to them through the dispatcher's context pointer.
    struct Target
    {
        RowBuilder& row;
        const RenderSettings& settings;
    };

private:
    Row fallback (uint64_t sequence, const RenderSettings& settings) const;

    const scope::Capture& capture;
    std::unique_ptr<scope::Dispatcher> dispatcher;
};
