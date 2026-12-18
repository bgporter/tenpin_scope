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

#include <optional>
#include <vector>

#include <JuceHeader.h>

namespace scope
{
/**
 * @file
 * The Property Exchange header data (M2-103, Common Rules for MIDI-CI Property Exchange, section 7 on), as typed
 * values: one for each header the app or the Synthetic Device builds or reads, each with an encoder and a parser.
 *
 * A parser is lenient. It reads what it can, applies the spec's default where one is given (a default is not a
 * problem), keeps any property it does not know (the spec allows custom ones), and lists each spec problem it found
 * (see the glossary) with the section that says so: a required property missing, a value of the wrong type, a status
 * not in 7.4.1's table.
 * An encoder writes the header as 7.1.1 asks: on one line with no whitespace, its first property the resource, the
 * status or the command.
 */

/// One way a header breaks M2-103.
struct PeSpecProblem
{
    /// What is wrong, in the words a row uses for any spec problem.
    juce::String what;
    /// The M2-103 section that says so.
    juce::String section;

    /// Both, for the detail panel: "no status in the reply (M2-103 §7.4)".
    juce::String cited () const;
    bool operator== (const PeSpecProblem&) const = default;
};

using PeSpecProblems = std::vector<PeSpecProblem>;

/// Each problem as cited (), in order.
juce::StringArray peCited (const PeSpecProblems& problems);

/// What a parser read, and the spec problems it found reading it (none if the header follows the spec).
template <typename Value> struct PeParsed
{
    Value value;
    PeSpecProblems problems;
};

/// The part of a List Resource a Get asks for (8.6.2).
struct PePage
{
    /// The (0-based) position of the first entry.
    int offset { 0 };
    /// The most entries to send.
    int limit { 0 };
    bool operator== (const PePage&) const = default;
};

/// The header of an Inquiry: Get Property Data (7.2, 8.6.2).
struct PeGetInquiry
{
    juce::String resource;
    /// Empty for a resource that needs none.
    juce::String resId;
    /// The part of a list to send; none for all of it.
    std::optional<PePage> page;
    /// The encoding asked for; empty for ASCII.
    juce::String mutualEncoding;
    /// Properties this module does not know, kept as they came.
    juce::NamedValueSet custom;

    juce::String encode () const;
    static PeParsed<PeGetInquiry> parse (const juce::var& header);
};

/// The header of an Inquiry: Set Property Data (7.2, 10).
struct PeSetInquiry
{
    juce::String resource;
    juce::String resId;
    /// A partial Set: the data is JSON Pointers to the values that change.
    bool setPartial { false };
    /// The encoding of the data; empty or "ASCII" for ASCII, which goes unsaid.
    juce::String mutualEncoding;
    juce::NamedValueSet custom;

    juce::String encode () const;
    static PeParsed<PeSetInquiry> parse (const juce::var& header);
};

/// What a Subscription message is for (11.1).
enum class PeCommand
{
    /// The initiator starts a subscription.
    start,
    /// The responder sends the values that changed, as a partial Set does.
    partial,
    /// The responder sends all of the data.
    full,
    /// The responder asks the initiator to read the data again.
    notify,
    /// Either side ends the subscription.
    end,
    /// A command the spec does not have.
    unknown
};

/// The header of a Subscription message, from either side (11.1).
struct PeSubscription
{
    PeCommand command { PeCommand::unknown };
    /// The responder's ID for the subscription; empty in a start.
    juce::String subscribeId;
    /// The resource a start subscribes to, and its resId.
    juce::String resource;
    juce::String resId;
    /// Who ends it ("initiator" or "responder"), if an end says.
    juce::String endedBy;
    juce::NamedValueSet custom;

    static PeSubscription start (const juce::String& resource, const juce::String& resId = {});
    static PeSubscription end (const juce::String& subscribeId, const juce::String& endedBy = {});

    juce::String encode () const;
    static PeParsed<PeSubscription> parse (const juce::var& header);
};

/// The header of a reply to any Property Exchange inquiry or Subscription message (7.3, 7.4, 8.6.2, 11.1).
struct PeReply
{
    /// The status (7.4.1); none if the reply had none, which counts as a failure.
    std::optional<int> status;
    /// Why the status, for a person to read.
    juce::String message;
    /// How many entries a paged list has in all.
    std::optional<int> totalCount;
    /// The ID a subscription start was given.
    juce::String subscribeId;
    juce::String mutualEncoding;
    juce::String mediaType;
    std::optional<int> cacheTime;
    juce::NamedValueSet custom;

    /// True for a status of 200.
    bool ok () const { return status == 200; }

    juce::String encode () const;
    static PeParsed<PeReply> parse (const juce::var& header);
};

/// One entry of a ResourceList (14.2, 14.2.1), with the spec's defaults for what it leaves out (14.3).
struct PeResourceEntry
{
    juce::String resource;
    bool canGet { true };
    /// "none", "full" or "partial".
    juce::String canSet { "none" };
    bool canSubscribe { false };
    bool requireResId { false };
    bool canPaginate { false };
    bool fcOnGet { false };
    bool fcOnSet { false };
    juce::StringArray mediaTypes { "application/json" };
    juce::StringArray encodings { "ASCII" };
    /// A JSON Schema, or void.
    juce::var schema;
    /// The columns to show a list in, or void.
    juce::var columns;
    juce::NamedValueSet custom;

    /// The entry as property data, minimized: what equals its default is left out (14.3).
    juce::var toVar () const;
    static PeParsed<PeResourceEntry> parse (const juce::var& entry);
};

/// A link to another resource, in a resource's data (13).
struct PeLink
{
    juce::String resource;
    juce::String resId;
    juce::String title;
    juce::String role;
    juce::NamedValueSet custom;

    juce::var toVar () const;
    static PeParsed<PeLink> parse (const juce::var& link);
};

/// The property a list entry's links go in: "links", an array of links (13).
inline const juce::Identifier peLinksKey { "links" };
/// The same, as some devices (and 8.6.2's example) write it.
inline const juce::Identifier peLinkKey { "link" };

/**
 * @brief Every link in a resource's data, at any depth: each "links" or "link" property, an array of links or one
 * link. One that names no resource is passed over.
 */
std::vector<PeLink> peLinksIn (const juce::var& data);

/// Why a request whose reply had no status failed.
inline const juce::String peNoStatus { "No status in the reply" };

/// The spec problem of that reply.
inline const PeSpecProblem peNoStatusProblem { "no status in the reply", "7.4" };

/// The spec problem of a successful reply to a subscription start that gives no subscribeId (Table 39).
inline const PeSpecProblem peNoSubscribeId { "no subscribeId in the reply to a start", "11.1" };

/// Any header's "mutualEncoding", or empty if it has none (or is not a header).
juce::String peMutualEncodingIn (const juce::var& header);
/// Any header's "mediaType", or empty if it has none (or is not a header).
juce::String peMediaTypeIn (const juce::var& header);

/**
 * @brief The spec problems in the header of a PE message of this MIDI-CI type, read with the parser for it: a Get or
 * Set inquiry's, a Subscription message's, or a reply's. None for a type with no header parser here (a Notify).
 */
PeSpecProblems peSpecProblems (int ciType, const juce::var& header);

/// True for a status 7.4.1's table has.
bool isPeReplyStatus (int status);

} // namespace scope
