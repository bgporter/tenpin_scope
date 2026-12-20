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

#include "recordRenderer.h"

#include "eventListViewCiHandler.h"
#include "eventListViewHandler.h"
#include "eventListViewMsgHandler.h"
#include "midi/capture/capture.h"
#include "midi/check/ciCheck.h"
#include "midi/check/packetCheck.h"
#include "midi/check/sequenceCheck.h"
#include "midi/ci/peDisplay.h"
#include "midi/handler/dispatcher.h"
#include "midi/message/messageName.h"
#include "midi/ump/packetName.h"
#include "model/persistentContext.h"

RenderSettings RenderSettings::from (const PersistentContext& pc)
{
    const auto& evc = pc.eventViewContext;
    RenderSettings s;
    s.format.value        = evc.valueFormatType.get ();
    s.format.data         = evc.dataFormat.get ();
    s.format.precision    = evc.precision.get ();
    s.format.octave       = evc.octaveType.get ();
    s.format.maxDataBytes = evc.maxDataBytes.get ();
    s.umpShowParsedData   = evc.umpShowParsedData.get ();
    s.umpShowRawData      = evc.umpShowRawData.get ();
    s.showProfileInterpretation = evc.showProfileInterpretation.get ();
    s.checkSpecProblems         = evc.checkSpecProblems.get ();
    return s;
}

std::vector<Field> Row::fields () const
{
    std::vector<Field> out;
    for (const auto& line : lines)
        out.insert (out.end (), line.begin (), line.end ());
    return out;
}

juce::StringArray Row::valuesOf (const juce::String& label) const
{
    juce::StringArray out;
    for (const auto& line : lines)
        for (const auto& field : line)
            if (field.label == label)
                out.add (field.value);
    return out;
}

juce::String Row::text (const juce::String& label) const
{
    for (const auto& line : lines)
    {
        for (auto it = line.begin (); it != line.end (); ++it)
        {
            if (it->label != label)
                continue;
            juce::StringArray parts { it->value };
            for (auto next = it + 1; next != line.end () && next->label.isEmpty (); ++next)
                parts.add (next->value);
            return parts.joinIntoString (" ");
        }
    }
    return {};
}

juce::String spokenText (const Row& row)
{
    juce::StringArray parts;
    const auto add = [&parts] (const juce::String& text)
    {
        if (text.isNotEmpty ())
            parts.add (text);
    };

    add (row.time);
    // the arrow is the record's direction (see fmt::endpoint)
    add (row.endpoint.replace (juce::String::fromUTF8 ("\u2190 "), "from ")
             .replace (juce::String::fromUTF8 ("\u2192 "), "to "));
    add (row.name);
    for (const auto& line : row.lines)
    {
        juce::String field;
        for (const auto& [label, value, inColumns, problem, badBits, column, incomplete] : line)
        {
            // a run of binary digits says nothing useful aloud: the problem is said in words, the packet in hex
            if (badBits)
                continue;
            // an unlabelled field after another is the rest of a value split so that it can wrap; one in
            // parentheses, such as "(incomplete)", is a note of its own
            if (label.isEmpty () && field.isNotEmpty () && !value.startsWithChar ('('))
            {
                field << " " << value;
                continue;
            }
            add (field);
            field = label.isEmpty () ? value : label + " " + value;
        }
        add (field.trim ());
    }
    return parts.joinIntoString (", ");
}

juce::String cutNote (const juce::String& shown, const juce::String& whole)
{
    return juce::String::fromUTF8 ("\u2026 (showing the first ") + shown + " of " + whole + ")";
}

void RowBuilder::addWords (const juce::String& label, const juce::String& value)
{
    if (full ())
    {
        addValue (label, value);
        return;
    }

    auto words      = value;
    juce::String tail;
    if (const auto paren = value.indexOf ("("); paren >= 0)
    {
        words = value.substring (0, paren).trimEnd ();
        tail  = value.substring (paren);
    }

    juce::StringArray pieces;
    pieces.addTokens (words, " ", "");
    pieces.removeEmptyStrings ();
    if (tail.isNotEmpty ())
        pieces.add (tail);
    if (pieces.isEmpty ())
        pieces.add ({});

    addPieces (label, pieces);
}

void RowBuilder::addPieces (const juce::String& label, const juce::StringArray& pieces)
{
    if (full ())
    {
        addValue (label, pieces.joinIntoString (" "));
        return;
    }

    for (int i = 0; i < pieces.size (); ++i)
        row.lines.back ().push_back ({ i == 0 ? label : juce::String (), pieces[i] });
}

namespace
{
/// Data is laid out in columns of this many bytes, side by side.
constexpr int bytesPerColumn = 16;
/// The spaces between two columns of data.
constexpr int columnGap = 3;

/// How many characters a byte takes in its column: a decimal one is padded to the widest.
int charsPerByte (DataFormat format)
{
    return format == DataFormat::Decimal ? 3 : 2;
}

/// The bytes of \c list in lines of at most \c width characters: as many whole 16-byte columns as fit, or as many
/// whole bytes when not even one column does (never fewer than one).
juce::StringArray dataLines (const juce::String& list, DataFormat format, int width)
{
    const int byteChars   = charsPerByte (format);
    const int columnChars = bytesPerColumn * (byteChars + 1) - 1;
    const int columns     = (width + columnGap) / (columnChars + columnGap);
    const int perLine     = columns > 0 ? columns * bytesPerColumn : std::max (1, (width + 1) / (byteChars + 1));

    juce::StringArray bytes;
    bytes.addTokens (list, " ", "");
    bytes.removeEmptyStrings ();

    juce::StringArray out;
    juce::String line;
    for (int i = 0; i < bytes.size (); ++i)
    {
        const int at = i % perLine;
        if (at > 0)
            line << (at % bytesPerColumn == 0 ? juce::String::repeatedString (" ", columnGap) : juce::String (" "));
        line << bytes[i].paddedLeft (' ', byteChars);
        if (at == perLine - 1 || i == bytes.size () - 1)
        {
            out.add (line);
            line.clear ();
        }
    }
    return out;
}
} // namespace

void RowBuilder::addData (const juce::String& label, std::span<const uint8_t> bytes, const fmt::Settings& settings,
                          Wrap wrap)
{
    if (full ())
    {
        // as many whole bytes as fit in the longest value written in full
        size_t shown = 0;
        size_t chars = 0;
        for (; shown < bytes.size (); ++shown)
        {
            const auto b     = bytes[shown];
            const auto width = (settings.data == DataFormat::Decimal ? (b >= 100 ? 3u : b >= 10 ? 2u : 1u) : 2u)
                               + (shown > 0 ? 1u : 0u);
            if (chars + width > scope::kPeViewMaxChars)
                break;
            chars += width;
        }
        auto all         = settings;
        all.maxDataBytes = static_cast<int> (shown);
        addCutValue (label, fmt::data (bytes.first (shown), all),
                     shown < bytes.size () ? cutNote (juce::String (static_cast<juce::int64> (shown)) + " bytes",
                                                      juce::String (static_cast<juce::int64> (bytes.size ())) + " bytes")
                                           : juce::String ());
        row.lines.back ().back ().inColumns = true;
        return;
    }
    if (bytes.size () > static_cast<size_t> (std::max (0, settings.maxDataBytes)))
        markExpandable ();
    if (wrap == Wrap::columns && !bytes.empty ())
    {
        const auto shown = std::min (bytes.size (), static_cast<size_t> (std::max (0, settings.maxDataBytes)));
        auto name        = label;
        const auto add   = [this, &name] (const juce::String& value)
        {
            addValue (name, value);
            row.lines.back ().back ().column = true;
            name.clear ();
        };
        // at the width of one column, each line of the detail panel's layout is a column
        const int oneColumn = bytesPerColumn * (charsPerByte (settings.data) + 1) - 1;
        for (const auto& column : dataLines (fmt::data (bytes.first (shown), settings), settings.data, oneColumn))
            add (column);
        if (bytes.size () > shown)
            add (fmt::bytesLeftOut (bytes.size () - shown));
        return;
    }
    const auto text = fmt::data (bytes, settings);
    if (wrap == Wrap::words)
        addWords (label, text);
    else
        addValue (label, text);
}

void RowBuilder::addValue (const juce::String& label, const juce::String& value)
{
    // An empty label and value is the old line-break marker: keep honouring it.
    if (label.isEmpty () && value.isEmpty ())
        addLine ();
    else if (full () && static_cast<size_t> (value.length ()) > scope::kPeViewMaxChars)
        addCutValue (label, value.substring (0, static_cast<int> (scope::kPeViewMaxChars)),
                     cutNote (juce::String (static_cast<juce::int64> (scope::kPeViewMaxChars)) + " characters",
                              juce::String (value.length ()) + " characters"));
    else
        row.lines.back ().push_back ({ label, value });
}

void RowBuilder::addCutValue (const juce::String& label, const juce::String& value, const juce::String& note)
{
    row.lines.back ().push_back ({ label, note.isEmpty () ? value : value + "\n" + note });
}

bool Row::hasSpecProblem () const
{
    return std::ranges::any_of (lines, [] (const auto& line) { return std::ranges::any_of (line, &Field::problem); });
}

void RowBuilder::addProblem (const juce::String& what)
{
    const auto before = row.lines.back ().size ();
    addWords ("spec problem", what);
    for (auto i = before; i < row.lines.back ().size (); ++i)
        row.lines.back ()[i].problem = true;
    // only the record written in full says which rule is broken
    markExpandable ();
}

void RowBuilder::addIncompleteNote (const juce::String& detail)
{
    if (hasData ())
        addLine ();
    Field note { {}, detail.isEmpty () ? juce::String ("(incomplete)") : "(incomplete) " + detail };
    note.incomplete = true;
    row.lines.back ().push_back (std::move (note));
}

void RowBuilder::addBits (const juce::String& label, uint32_t value, int count, uint32_t badBits)
{
    jassert (count > 0 && count <= 32);
    juce::String bits;
    juce::String carets;
    uint32_t marked = 0;
    for (int bit = count - 1; bit >= 0; --bit)
    {
        const bool bad = ((badBits >> bit) & 1u) != 0;
        bits << (((value >> bit) & 1u) != 0 ? "1" : "0");
        carets << (bad ? "^" : " ");
        if (bad)
            marked |= 1u << bit;
        if (bit > 0 && bit % 4 == 0)
        {
            bits << " ";
            carets << " ";
        }
    }
    if (full () && marked != 0)
        bits << "\n" << carets.trimEnd ();
    // an unlabelled field continues the one before it: a space, or the gap between them is narrower than between two
    // groups of four
    if (label.isEmpty ())
        bits = " " + bits;

    Field field { label, bits };
    field.badBits = marked;
    row.lines.back ().push_back (std::move (field));
}

void addUmpSpecProblems (RowBuilder& row, const scope::Packet& packet, const RenderSettings& settings)
{
    if (!settings.checkSpecProblems || packet.direction != scope::Direction::rx)
        return;
    const auto problems = scope::umpSpecProblems (packet);
    if (problems.empty ())
        return;

    scope::Packet::Words bad {};
    for (const auto& problem : problems)
    {
        for (size_t i = 0; i < bad.size (); ++i)
            bad[i] |= problem.bits[i];
        juce::String what { problem.what };
        if (row.full ())
            what << juce::String::fromUTF8 (" (M2-104 \u00a7") << problem.section << ")";
        if (row.hasData ())
            row.addLine ();
        row.addProblem (what);
    }

    const int words = packet.size ();
    for (int i = 0; i < words; ++i)
    {
        const auto label = words == 1 ? juce::String ("bits") : "bits " + juce::String (i + 1);
        const auto value = packet.word (i);
        const auto mask  = bad[static_cast<size_t> (i)];
        row.addLine ();
        if (row.full ())
        {
            row.addBits (label, value, 32, mask);
        }
        else
        {
            // two halves, so that a narrow list can wrap between them
            row.addBits (label, value >> 16, 16, mask >> 16);
            row.addBits ({}, value & 0xFFFF, 16, mask & 0xFFFF);
        }
    }
}

juce::String rawWords (const scope::Packet& packet)
{
    uint32_t words[4] {};
    const int count = std::clamp (packet.size (), 0, 4);
    for (int i = 0; i < count; ++i)
        words[i] = packet.word (i);
    return fmt::words ({ words, static_cast<size_t> (count) });
}

RowStyle rowStyleFor (const scope::Packet& packet)
{
    switch (packet.messageType ())
    {
        case MessageTypes::utility: return RowStyle::utility;
        case MessageTypes::systemCommon: return RowStyle::systemCommon;
        case MessageTypes::midi1ChannelVoice: return RowStyle::midi1;
        case MessageTypes::sysex7: return RowStyle::sysex7;
        case MessageTypes::midi2ChannelVoice: return RowStyle::midi2;
        case MessageTypes::sysex8: return RowStyle::sysex8;
        case MessageTypes::flexData: return RowStyle::flexData;
        case MessageTypes::stream: return RowStyle::stream;
        default: return RowStyle::undefined;
    }
}

RowStyle rowStyleFor (const scope::Message& message)
{
    switch (message.type)
    {
        case scope::MessageType::sysex7: return RowStyle::sysex7;
        case scope::MessageType::sysex8:
        case scope::MessageType::mixedDataSet: return RowStyle::sysex8;
        case scope::MessageType::flexDataText: return RowStyle::flexData;
        case scope::MessageType::streamText: return RowStyle::stream;
        case scope::MessageType::ci: return RowStyle::midiCi;
        case scope::MessageType::propertyExchange: return RowStyle::propertyExchange;
    }
    return RowStyle::undefined;
}

RecordRenderer::RecordRenderer (const scope::Capture& theCapture)
: capture { theCapture }
, dispatcher { std::make_unique<scope::Dispatcher> (std::make_unique<EventListViewHandler> (theCapture),
                                                   std::make_unique<EventListViewMsgHandler> (theCapture),
                                                   std::make_unique<EventListViewCiHandler> (theCapture)) }
{
}

RecordRenderer::~RecordRenderer () = default;

namespace
{
/// The spec problems of a record that are not about one of its packet's bits, one a line: those found by looking
/// beyond it, and a message's own. Only while the check is on, and only for what a device sent. Written in full, each
/// cites its section.
void addRecordSpecProblems (RowBuilder& row, const scope::CaptureLog& log, uint64_t sequence,
                            const RenderSettings& settings)
{
    if (!settings.checkSpecProblems)
        return;
    scope::SpecProblems problems;
    if (log.kind (sequence) == scope::RecordKind::message)
    {
        const auto message = log.message (sequence);
        if (message.direction == scope::Direction::rx)
        {
            problems = scope::ciSpecProblems (message);
            const auto assembled = scope::assembledSpecProblems (message);
            problems.insert (problems.end (), assembled.begin (), assembled.end ());
        }
    }
    const auto kept = log.specProblems (sequence);
    problems.insert (problems.end (), kept.begin (), kept.end ());
    for (const auto& problem : problems)
    {
        if (row.hasData ())
            row.addLine ();
        row.addProblem (row.full () ? problem.cited () : problem.what);
    }
}
} // namespace

namespace
{
/// True if a row above the incomplete message at \c sequence has a later time than it does. An incomplete message
/// is only recorded once something shows it will not finish, with the time of its last packet, and several may be
/// recorded together, so this looks back over them to the first record that is not one.
bool listedAfterNewer (const scope::CaptureLog& log, uint64_t sequence)
{
    const auto time = log.message (sequence).timestamp;
    for (auto above = sequence; above > log.firstSequence ();)
    {
        --above;
        const bool isMessage = log.kind (above) == scope::RecordKind::message;
        const auto aboveTime = isMessage ? log.message (above).timestamp : log.packet (above).timestamp;
        if (aboveTime > time)
            return true;
        if (!(isMessage && log.message (above).incomplete))
            break;
    }
    return false;
}
} // namespace

Row RecordRenderer::render (uint64_t sequence, const RenderSettings& settings) const
{
    Row row;
    RowBuilder builder { row, settings.full };
    Target target { builder, settings };

    if (dispatcher->dispatch (capture.log, sequence, &target) != Handler::Result::ok)
        row = fallback (sequence, settings);
    // whatever its type, after its fields
    if (capture.log.kind (sequence) == scope::RecordKind::message && capture.log.message (sequence).incomplete)
    {
        juce::String detail;
        if (listedAfterNewer (capture.log, sequence))
            detail = settings.full ? "never finished; its time is that of its last packet, so it is listed after newer rows"
                                   : "listed after newer rows";
        builder.addIncompleteNote (detail);
    }
    addRecordSpecProblems (builder, capture.log, sequence, settings);
    return row;
}

namespace
{
/// A label as it is written before its value.
juce::String labelText (const juce::String& label)
{
    // a numbered entry's label ("1.") reads as its own separator
    return label.isEmpty () || label.endsWith (".") ? label : label + ":";
}

/// A spec problem's bits, and the carets under them, as two lines of 16 bits each with its own carets, so that text
/// too wide for its space isn't wrapped in one line and not the other.
juce::StringArray halvedBits (const juce::StringArray& lines)
{
    constexpr int halfChars = 19; // four groups of four, and the spaces between them

    juce::StringArray out;
    for (const int start : { 0, halfChars + 1 })
    {
        out.add (lines[0].substring (start, start + halfChars));
        const auto carets = lines[1].substring (start, start + halfChars).trimEnd ();
        if (carets.isNotEmpty ())
            out.add (carets);
    }
    return out;
}

/// A Row written in full as text, \c width characters wide: a heading, then one field per line, the values lined up
/// one character past the widest label.
juce::String textOf (const Row& row, DataFormat format, int width)
{
    const auto fields = row.fields ();
    int column        = 0;
    for (const auto& field : fields)
        if (field.label.isNotEmpty ())
            column = std::max (column, labelText (field.label).length () + 1);

    juce::StringArray out;
    out.add (juce::StringArray { row.time, row.endpoint, row.name }.joinIntoString ("  ").trim ());
    for (const auto& field : fields)
    {
        const auto value = field.value.trimEnd ();
        if (field.label.isEmpty () && value.isEmpty ())
            continue;
        auto lines = juce::StringArray::fromLines (value);
        if (lines.isEmpty ())
            lines.add ({});
        auto lead  = labelText (field.label).paddedRight (' ', column);
        int indent = column;
        // nothing fits beside the label: the value goes under it, from the left edge
        const auto under = [&]
        {
            if (field.label.isNotEmpty ())
                out.add (labelText (field.label));
            indent = 0;
            lead   = {};
        };
        if (field.badBits.has_value () && column + lines[0].length () > width)
        {
            lines = halvedBits (lines);
            if (column + lines[0].length () > width)
                under ();
        }
        else if (field.inColumns && value.isNotEmpty ())
        {
            // not one byte fits beside the label
            if (width - column < charsPerByte (format))
                under ();
            const auto bytes = dataLines (lines[0], format, width - indent);
            lines.remove (0);
            for (int i = bytes.size (); --i >= 0;)
                lines.insert (0, bytes[i]);
        }
        for (const auto& line : lines)
        {
            out.add ((lead + line).trimEnd ());
            lead = juce::String::repeatedString (" ", indent);
        }
    }
    return out.joinIntoString ("\n");
}
} // namespace

juce::String RecordRenderer::fullText (uint64_t sequence, const RenderSettings& settings, int width) const
{
    auto inFull = settings;
    inFull.full = true;
    return textOf (render (sequence, inFull), inFull.format.data, width);
}

Row RecordRenderer::fallback (uint64_t sequence, const RenderSettings& settings) const
{
    Row row;
    RowBuilder builder { row, settings.full };
    builder.markFallback ();

    if (capture.log.kind (sequence) == scope::RecordKind::packet)
    {
        const auto packet = capture.log.packet (sequence);
        builder.setStyle (rowStyleFor (packet), false);
        builder.setTime (fmt::time (packet.timestamp));
        builder.setEndpoint (fmt::endpoint (capture, packet));
        builder.setEvent (scope::packetName (packet));

        builder.addValue ("ump", rawWords (packet));
        addUmpSpecProblems (builder, packet, settings);
        return row;
    }

    const auto message = capture.log.message (sequence);
    builder.setStyle (rowStyleFor (message), true);
    builder.setTime (fmt::time (message.timestamp));
    builder.setEndpoint (fmt::endpoint (capture, message));
    builder.setEvent (scope::messageName (message));
    builder.addData ("data", message.payload, settings.format);
    return row;
}

#if RUN_UNIT_TESTS
#include "test/test_RecordRenderer.inl"
#endif
