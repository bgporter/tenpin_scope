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

#include "view/peFields.h"

#include "midi/ci/peDisplay.h"
#include "midi/ci/peHeader.h"

namespace
{
juce::String textOf (std::span<const uint8_t> bytes)
{
    return juce::String::fromUTF8 (reinterpret_cast<const char*> (bytes.data ()), static_cast<int> (bytes.size ()));
}

/// Longest body text shown in a row; the full body is for a detail view.
constexpr int maxBodyChars = 200;

juce::String cutToLine (const juce::String& text, size_t byteCount)
{
    if (text.length () <= maxBodyChars)
        return text;
    return text.substring (0, maxBodyChars) + juce::String::fromUTF8 ("… (")
           + fmt::number (static_cast<int> (byteCount)) + " bytes)";
}

/**
 * Adds text as a run of values the row can wrap between: one value cannot wrap, so the text is broken after
 * each ", " (JSON's separator) or, failing that, every 40 characters.
 */
void addWrappable (RowBuilder& row, const juce::String& label, const juce::String& text)
{
    constexpr int maxPiece = 40;
    juce::String rest      = text;
    bool first             = true;
    while (rest.isNotEmpty ())
    {
        auto cut = rest.indexOf (", ");
        cut      = (cut < 0 || cut + 2 > maxPiece) ? std::min (maxPiece, rest.length ()) : cut + 2;
        row.addValue (first ? label : juce::String (), rest.substring (0, cut));
        rest  = rest.substring (cut);
        first = false;
    }
}

/// The CI address, then the request ID on the MUIDs' line. The caller adds the chunk info.
template <typename T> void addAddress (RowBuilder& row, const T& m)
{
    peFields::addCiAddress (row, m);
    row.addValue ("request ID", fmt::number (m.requestId ()));
}

/// What PE data shows when written in full: as scope::peDataView lays it out, with a note if it had to stop.
void addDataView (RowBuilder& row, const juce::String& label, const scope::PeDataView& view)
{
    row.addCutValue (label, view.text.trimEnd (),
                     view.truncated ? cutNote (juce::String (view.text.length ()) + " characters",
                                               juce::String (static_cast<juce::int64> (view.decodedSize)) + " bytes")
                                    : juce::String ());
}

/// One field per top-level header property, on its own line; nothing for an empty header. Written in full, the
/// header pretty-printed.
void addHeader (RowBuilder& row, std::span<const uint8_t> headerData)
{
    if (headerData.empty ())
        return;
    // the header is JSON written on one line, or something that should have been
    row.markExpandable ();
    row.addLine ();
    if (row.full ())
    {
        addDataView (row, "header", scope::peDataView ({ headerData.begin (), headerData.end () }, {}));
        return;
    }
    const auto header = juce::JSON::parse (textOf (headerData));
    if (auto* obj = header.getDynamicObject ())
    {
        for (const auto& prop : obj->getProperties ())
            row.addValue (prop.name.toString (),
                          prop.value.isString () ? prop.value.toString () : juce::JSON::toString (prop.value, true));
    }
    else
    {
        row.addValue ("header", textOf (headerData) + " (not a JSON object)");
    }
}

/// Written in full, the header's spec problems, each as the parser words it, one a line. Only the record shown in
/// full parses its header for them; an event list row is never marked.
void addSpecProblems (RowBuilder& row, const scope::PeMessage& m)
{
    if (!row.full () || m.headerData ().empty ())
        return;
    const auto problems = scope::peSpecProblems (m.ciType (), m.header ());
    if (problems.isEmpty ())
        return;
    row.addLine ();
    row.addValue (problems.size () == 1 ? "spec problem" : "spec problems", problems.joinIntoString ("\n"));
}

/// What a non-JSON body is and how big: "image/png, 1200 bytes".
void addMediaSummary (RowBuilder& row, const scope::PeMessage& m, size_t decodedSize)
{
    row.addValue ("data", m.mediaType () + ", " + fmt::number (static_cast<int> (decodedSize)) + " bytes");
}

/// The body with its encoding undone: compact JSON cut to a line, or a summary of non-JSON or undecodable data.
void addBody (RowBuilder& row, const scope::PeMessage& m, const fmt::Settings& settings)
{
    const auto raw = m.propertyData ();
    if (raw.empty ())
        return;
    row.addLine ();

    const auto decoded = m.decodedData ();
    if (decoded.error.isNotEmpty ())
    {
        row.addValue ("data", decoded.error + ", " + fmt::number (static_cast<int> (raw.size ())) + " bytes");
        return;
    }

    if (row.full ())
    {
        // JSON pretty-printed, other text as it is, anything else as a hex dump of the decoded bytes
        auto label = juce::String ("data");
        if (!m.isJson ())
        {
            addMediaSummary (row, m, decoded.bytes.size ());
            row.addLine ();
            label = {};
        }
        else if (m.body ().isVoid ())
            label = "data (not JSON)";
        addDataView (row, label, scope::peDataView (m));
        return;
    }

    if (m.isJson ())
    {
        row.markExpandable ();
        const auto body = m.body ();
        if (body.isVoid ())
            addWrappable (row, "data", cutToLine (textOf (decoded.bytes), decoded.bytes.size ()) + " (not JSON)");
        else
            addWrappable (row, "data", cutToLine (juce::JSON::toString (body, true), decoded.bytes.size ()));
        return;
    }

    // other media types: what it is, how big, and how it starts
    constexpr int previewBytes = 16;
    auto preview               = settings;
    preview.maxDataBytes       = previewBytes;
    addMediaSummary (row, m, decoded.bytes.size ());
    row.addData ("", decoded.bytes, preview);
}

/// How many chunks a joined message came in, and whether it ended cleanly: "3 chunks — incomplete".
juce::String chunkSummary (const scope::PeMessage& m)
{
    const auto n     = m.chunkCount ();
    juce::String txt = fmt::number (n) + (n == 1 ? " chunk" : " chunks");
    if (m.incomplete)
        txt += juce::String::fromUTF8 (" — incomplete");
    else if (m.isUncertain ())
        txt += juce::String::fromUTF8 (" — uncertain end");
    return txt;
}
} // namespace

namespace peFields
{
void renderPeMessage (RowBuilder& row, const scope::PeMessage& message, const fmt::Settings& settings)
{
    addAddress (row, message);
    row.addValue ("", chunkSummary (message));
    addHeader (row, message.headerData ());
    addSpecProblems (row, message);
    addBody (row, message, settings);
}

void renderPeChunk (RowBuilder& row, const scope::CiPeData& chunk, const fmt::Settings& settings)
{
    const int number = chunk.chunkNumber ();
    const int total  = chunk.numberOfChunks ();
    addAddress (row, chunk);
    row.addValue ("chunk", fmt::number (number) + " of " + (total == 0 ? juce::String ("?") : fmt::number (total)));
    addHeader (row, chunk.headerData ());

    if (number == 1 && total == 1)
    {
        // a whole message in one chunk: decode it as its joined row does
        const auto payload = scope::PeMessage::makePayload (chunk.headerData (), chunk.propertyData (), 1);
        const scope::PeMessage whole { 0, scope::PeAddress {}, payload };
        addBody (row, whole, settings);
        return;
    }

    if (const auto data = chunk.propertyData (); !data.empty ())
    {
        row.addLine ();
        row.addValue ("bytes", fmt::number (static_cast<int> (data.size ())));
        row.addData ("data", data, settings);
    }
}
} // namespace peFields
