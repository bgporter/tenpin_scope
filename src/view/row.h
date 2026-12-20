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
#include <cstdint>
#include <optional>
#include <vector>

#include "valueFormat.h"

class PersistentContext;

/**
 * @brief The display settings that change what a Row says, read once from EventViewContext so that rendering
 * never touches cello.
 */
struct RenderSettings
{
    /// How field values are written.
    fmt::Settings format;
    /// Show the decoded fields of a packet.
    bool umpShowParsedData { true };
    /// Show a packet's raw words.
    bool umpShowRawData { true };
    /// Show what an enabled profile says a channel voice record means, if one did when it arrived.
    bool showProfileInterpretation { true };
    /// Mark a received packet's spec problems, with its bits (see umpSpecProblems ()).
    bool checkSpecProblems { false };
    /// Write the record in full, for the detail panel, instead of as a row: byte lists and PE data are not cut at
    /// the row's limits (each long value stops at scope::kPeViewMaxChars, with a note), PE JSON is pretty-printed,
    /// and no value is split so that it can wrap.
    bool full { false };

    static RenderSettings from (const PersistentContext& pc);
};

/// Which palette colours a row is drawn with.
enum class RowStyle
{
    utility,
    systemCommon,
    midi1,
    midi2,
    sysex7,
    sysex8,
    flexData,
    stream,
    propertyExchange,
    midiCi,
    undefined,
};

/// One labelled value in a Row. An empty label shows the value alone.
struct Field
{
    juce::String label;
    juce::String value;
    /// Set only in a record written in full, on a Data field: \c value is its bytes one space apart, which
    /// RecordRenderer::fullText () lays out in columns, then on a line of its own any note about them.
    bool inColumns { false };
    /// True for a field that reports a spec problem, drawn in the palette's warningText.
    bool problem { false };
    /// Set on a field whose value is bits written in binary: the ones that break a rule, bit 0 the last digit. They
    /// are underlined in warningText and the rest drawn in defaultText. Not read to a screen reader.
    std::optional<uint32_t> badBits {};
    /// Set only in a row, on a Data field: \c value is one column of up to 16 bytes, as the detail panel writes it.
    /// Columns sit side by side, and one that has to wrap starts under the first one's bytes.
    bool column { false };
    /// True for the note that the record's message is incomplete, drawn in the palette's errorText.
    bool incomplete { false };

    bool operator== (const Field&) const = default;
};

/**
 * @brief What one record looks like in the event list, as text, before layout.
 */
struct Row
{
    juce::String time;
    juce::String endpoint;
    juce::String name;
    RowStyle style { RowStyle::undefined };
    /// True for a message record (drawn on a background raised from a packet's: see raised ()).
    bool message { false };
    /// True if the app has no specific display for the record, so the row shows its generic name and raw
    /// contents (for a MIDI-CI message, its address, then the rest of its payload).
    bool fallback { false };
    /// True if the row shows less than its whole record: something in it was cut short, or it holds Property
    /// Exchange JSON written on one line. Only an expandable row offers its record to the detail panel.
    bool expandable { false };
    /// The data fields, in lines. There is always at least one line; a line may be empty.
    std::vector<std::vector<Field>> lines { {} };

    /// True if the row reports a spec problem with its record.
    bool hasSpecProblem () const;
    /// All the fields of every line, in order.
    std::vector<Field> fields () const;
    /// The fields with this label, in order.
    juce::StringArray valuesOf (const juce::String& label) const;
    bool has (const juce::String& label) const { return !valuesOf (label).isEmpty (); }
    /// The first field with this label and the unlabelled fields that follow it on its line, joined by spaces:
    /// the whole of a value that was split so it can wrap.
    juce::String text (const juce::String& label) const;
};

/**
 * @brief Appends fields to a Row. Handlers use this while rendering.
 */
class RowBuilder
{
public:
    /// \c full: the record is being written in full (RenderSettings::full), not as a row.
    explicit RowBuilder (Row& theRow, bool full = false)
    : row { theRow }
    , inFull { full }
    {
    }

    /// True when the record is being written in full, so nothing is cut short (see RenderSettings::full).
    bool full () const { return inFull; }

    void setTime (const juce::String& value) { row.time = value; }
    void setEndpoint (const juce::String& value) { row.endpoint = value; }
    void setEvent (const juce::String& value) { row.name = value; }
    void setStyle (RowStyle style, bool message)
    {
        row.style   = style;
        row.message = message;
    }

    /// Appends a (label, value) field to the current line. Written in full, a value longer than
    /// scope::kPeViewMaxChars stops there, with a note.
    void addValue (const juce::String& label, const juce::String& value);
    /// Appends a value that may wrap: one field per space-separated word, the first with the label. A final
    /// parenthesised part, such as a byte list's "(+N bytes…)", stays whole. Written in full, one field.
    void addWords (const juce::String& label, const juce::String& value);
    /// Appends a value made of pieces it may wrap between, the first with the label. Written in full, one field.
    void addPieces (const juce::String& label, const juce::StringArray& pieces);
    /// Appends a value already cut to its length, then \c note on a line of its own when there is one: what
    /// addValue () does with a long value written in full.
    void addCutValue (const juce::String& label, const juce::String& value, const juce::String& note);
    /// How addData () lays out a byte list: split into words that can wrap, or as one value.
    enum class Wrap
    {
        words,
        whole,
        columns
    };

    /// Appends a byte list in the Data format, split into words as addWords () does, as one value, or as a field
    /// for each column of 16 bytes. A list
    /// cut at maxDataBytes makes the row expandable. Written in full, the list ignores maxDataBytes and stops only
    /// at scope::kPeViewMaxChars characters, with a note.
    void addData (const juce::String& label, std::span<const uint8_t> bytes, const fmt::Settings& settings,
                  Wrap wrap = Wrap::words);
    /// Appends a "spec problem" field saying what it is, which may wrap between words, and marks the row expandable.
    void addProblem (const juce::String& what);
    /// Appends the note that the message is incomplete, on a line of its own, followed by \c detail if there is any.
    void addIncompleteNote (const juce::String& detail = {});
    /// Appends the low \c count bits of \c value written in binary, in groups of four, marking \c badBits. Written
    /// in full, a ^ goes under each marked bit, on a line of its own.
    void addBits (const juce::String& label, uint32_t value, int count, uint32_t badBits);
    /// Starts a new line.
    void addLine () { row.lines.emplace_back (); }
    /// Marks the row as a fallback: the app has no specific display for this record.
    void markFallback () { row.fallback = true; }
    /// Marks the row as expandable: it shows less than its whole record.
    void markExpandable () { row.expandable = true; }

    /// True once anything (a field or a line break) has been added.
    bool hasData () const { return row.lines.size () > 1 || !row.lines.front ().empty (); }

private:
    Row& row;
    bool inFull;
};

/// The note after a value written in full that had to stop: "(showing the first <shown> of <whole>)".
juce::String cutNote (const juce::String& shown, const juce::String& whole);
