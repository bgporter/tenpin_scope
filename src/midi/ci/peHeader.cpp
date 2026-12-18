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


#include "peHeader.h"

#include "ciMessage.h"

#include <algorithm>
#include <initializer_list>

namespace scope
{
namespace
{
// the header keys, here and nowhere else
const juce::Identifier kResource { "resource" };
const juce::Identifier kResId { "resId" };
const juce::Identifier kOffset { "offset" };
const juce::Identifier kLimit { "limit" };
const juce::Identifier kMutualEncoding { "mutualEncoding" };
const juce::Identifier kSetPartial { "setPartial" };
const juce::Identifier kCommand { "command" };
const juce::Identifier kSubscribeId { "subscribeId" };
const juce::Identifier kEndedBy { "endedBy" };
const juce::Identifier kStatus { "status" };
const juce::Identifier kMessage { "message" };
const juce::Identifier kTotalCount { "totalCount" };
const juce::Identifier kMediaType { "mediaType" };
const juce::Identifier kCacheTime { "cacheTime" };
const juce::Identifier kCanGet { "canGet" };
const juce::Identifier kCanSet { "canSet" };
const juce::Identifier kCanSubscribe { "canSubscribe" };
const juce::Identifier kRequireResId { "requireResId" };
const juce::Identifier kCanPaginate { "canPaginate" };
const juce::Identifier kFcOnGet { "fcOnGet" };
const juce::Identifier kFcOnSet { "fcOnSet" };
const juce::Identifier kMediaTypes { "mediaTypes" };
const juce::Identifier kEncodings { "encodings" };
const juce::Identifier kSchema { "schema" };
const juce::Identifier kColumns { "columns" };
const juce::Identifier kTitle { "title" };
const juce::Identifier kRole { "role" };

const juce::StringArray kCommands { "start", "partial", "full", "notify", "end" };
const juce::StringArray kCanSetValues { "none", "full", "partial" };
const juce::StringArray kEncodingValues { "ASCII", "Mcoded7", "zlib+Mcoded7" };
const juce::StringArray kEndedByValues { "initiator", "responder" };

const juce::String kDigits { "0123456789" };
const juce::String kLettersAndDigits { "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789" };

/// The most characters of a resource or resId, a mediaType and a property name, and the most bytes of a message once
/// escaped.
constexpr int maxNameLength      = 36;
constexpr int maxMediaTypeLength = 75;
constexpr int maxKeyLength       = 20;
constexpr int maxMessageBytes    = 512;

bool isNumber (const juce::var& v)
{
    return v.isInt () || v.isInt64 () || v.isDouble ();
}

juce::String quoted (const juce::Identifier& key)
{
    return "\"" + key.toString () + "\"";
}

SpecProblem peProblem (const juce::String& what, const char* section)
{
    return { what, section, "M2-103" };
}

/// What a Reader reads, and the section that says it is a JSON object.
struct Subject
{
    const char* name;
    const char* section;
};

/// Reads one header or entry, noting each spec problem.
class Reader
{
public:
    /// \c theSection defines the properties read, but for those sectionOf () places elsewhere.
    Reader (const juce::var& theValue, SpecProblems& theProblems, Subject subject, const char* theSection)
    : value { theValue }
    , problems { theProblems }
    , section { theSection }
    {
        // an array is an isObject () to juce::var, too
        if (value.getDynamicObject () == nullptr)
            problems.push_back (peProblem (juce::String (subject.name) + " is not a JSON object", subject.section));
    }

    juce::String string (const juce::Identifier& key, bool required = false)
    {
        const auto v = take (key);
        if (v.isVoid ())
        {
            if (required)
                note (key, "no " + quoted (key));
            return {};
        }
        if (!v.isString ())
            note (key, quoted (key) + " is not a string");
        return v.toString ();
    }

    bool flag (const juce::Identifier& key, bool otherwise)
    {
        const auto v = take (key);
        if (v.isVoid ())
            return otherwise;
        if (!v.isBool ())
        {
            note (key, quoted (key) + " is not true or false");
            return otherwise;
        }
        return static_cast<bool> (v);
    }

    std::optional<int> integer (const juce::Identifier& key)
    {
        const auto v = take (key);
        if (v.isVoid ())
            return std::nullopt;
        if (isNumber (v))
        {
            if (static_cast<double> (v) != static_cast<double> (static_cast<int> (v)))
                note (key, quoted (key) + " is not a whole number");
            return static_cast<int> (v);
        }
        if (v.isString () && v.toString ().trim ().containsOnly ("-0123456789") && v.toString ().isNotEmpty ())
        {
            note (key, quoted (key) + " is a string, not a number");
            return v.toString ().getIntValue ();
        }
        note (key, quoted (key) + " is not a number");
        return std::nullopt;
    }

    juce::StringArray strings (const juce::Identifier& key, const juce::String& otherwise)
    {
        const auto v = take (key);
        if (v.isVoid ())
            return { otherwise };
        const auto* items = v.getArray ();
        if (items == nullptr)
        {
            note (key, quoted (key) + " is not an array of strings");
            return { otherwise };
        }
        juce::StringArray list;
        for (const auto& item : *items)
        {
            if (!item.isString ())
                note (key, quoted (key) + " holds something that is not a string");
            list.add (item.toString ());
        }
        return list;
    }

    /// A Resource's name: letters and numbers, after the "X-" of a manufacturer's own.
    void checkResource (const juce::String& name)
    {
        checkLength (kResource, name, maxNameLength);
        if (!(name.startsWith ("X-") ? name.substring (2) : name).containsOnly (kLettersAndDigits))
            note (kResource, quoted (kResource) + " has characters other than letters and numbers");
    }

    /// M2-103 allows capitals in one place and not in another, so they are not marked.
    void checkResId (const juce::String& id)
    {
        checkLength (kResId, id, maxNameLength);
        if (!id.containsOnly (kLettersAndDigits + "_"))
            note (kResId, quoted (kResId) + " has characters other than letters, numbers and \"_\"");
    }

    /// Its length is not judged: 11.1 allows 8 characters, but the examples in 11.4 have 9.
    void checkSubscribeId (const juce::String& id)
    {
        if (!id.containsOnly ("abcdefghijklmnopqrstuvwxyz_" + kDigits))
            note (kSubscribeId, quoted (kSubscribeId) + " has characters other than a-z, 0-9 and \"_\"");
    }

    void checkLength (const juce::Identifier& key, const juce::String& text, int most)
    {
        if (text.length () > most)
            note (key, quoted (key) + " is longer than " + juce::String (most) + " characters");
    }

    void checkAtLeast (const juce::Identifier& key, std::optional<int> number, int least)
    {
        if (number && *number < least)
            note (key, quoted (key) + " is below " + juce::String (least));
    }

    /// A property that takes one of \c values, if present.
    void checkOneOf (const juce::Identifier& key, const juce::String& text, const juce::StringArray& values)
    {
        if (text.isNotEmpty () && !values.contains (text, true))
            note (key, "unknown " + key.toString () + " \"" + text + "\"");
    }

    /// A spec problem with this property.
    void note (const juce::Identifier& key, const juce::String& what)
    {
        problems.push_back (peProblem (what, sectionOf (key)));
    }

    /// The property as it is, whatever its type, or void.
    juce::var raw (const juce::Identifier& key) { return take (key); }

    /// The properties not read.
    juce::NamedValueSet rest () const
    {
        juce::NamedValueSet others;
        if (const auto* object = value.getDynamicObject ())
            for (const auto& p : object->getProperties ())
                if (std::find (read.begin (), read.end (), p.name) == read.end ())
                    others.set (p.name, p.value);
        return others;
    }

private:
    /// The section that defines a property.
    const char* sectionOf (const juce::Identifier& key) const
    {
        if (key == kOffset || key == kLimit || key == kTotalCount)
            return "8.6.2";
        if (key == kMediaType)
            return "7.5";
        if (key == kSetPartial)
            return "10";
        if (key == kCommand || key == kSubscribeId || key == kEndedBy)
            return "11.1";
        if (key == kCanPaginate)
            return "14.2.1";
        return section;
    }

    juce::var take (const juce::Identifier& key)
    {
        read.push_back (key);
        return value.isObject () ? value.getProperty (key, {}) : juce::var ();
    }

    const juce::var& value;
    SpecProblems& problems;
    const char* section;
    std::vector<juce::Identifier> read;
};

/// Builds an object in the order its properties are set.
class Writer
{
public:
    Writer& set (const juce::Identifier& key, const juce::var& v)
    {
        object->setProperty (key, v);
        return *this;
    }
    Writer& setIf (bool wanted, const juce::Identifier& key, const juce::var& v) { return wanted ? set (key, v) : *this; }
    Writer& add (const juce::NamedValueSet& custom)
    {
        for (const auto& p : custom)
            object->setProperty (p.name, p.value);
        return *this;
    }
    juce::var toVar () const { return juce::var { object.get () }; }
    /// On one line with no whitespace, in ASCII (7.1.1).
    juce::String toHeader () const
    {
        return juce::JSON::toString (toVar (), juce::JSON::FormatOptions {}
                                                   .withSpacing (juce::JSON::Spacing::none)
                                                   .withEncoding (juce::JSON::Encoding::ascii));
    }

private:
    juce::DynamicObject::Ptr object { new juce::DynamicObject () };
};

juce::var array (const juce::StringArray& strings)
{
    juce::Array<juce::var> items;
    for (const auto& s : strings)
        items.add (s);
    return items;
}

bool isAscii (const juce::String& encoding)
{
    return encoding.isEmpty () || encoding.equalsIgnoreCase ("ASCII");
}

/// M2-103 7.1.1 allows no whitespace at all, but its own example in 7.4 has spaces in a message, so those inside a
/// string are not marked.
bool hasWhitespaceOutsideStrings (std::string_view text)
{
    bool inString = false;
    bool escaped  = false;
    for (const char c : text)
    {
        if (escaped)
            escaped = false;
        else if (inString)
        {
            escaped  = c == '\\';
            inString = c != '"';
        }
        else if (c == '"')
            inString = true;
        else if (c == ' ' || c == '\t' || c == '\n' || c == '\r')
            return true;
    }
    return false;
}

/// The rules every header is held to (6.1, 7.1.1). \c first is the property it shall begin with, and \c custom its
/// properties that no parser reads.
void checkForm (std::string_view text, const juce::var& header, const juce::Identifier& first,
                const juce::NamedValueSet& custom, SpecProblems& problems)
{
    const auto* object = header.getDynamicObject ();
    if (object == nullptr) // the parser has said it is not a JSON object
        return;
    if (hasWhitespaceOutsideStrings (text))
        problems.push_back (peProblem ("whitespace in the header", "7.1.1"));

    const auto& properties = object->getProperties ();
    if (properties.contains (first) && properties.getName (0) != first)
        problems.push_back (peProblem (quoted (first) + " is not the first property", "7.1.1"));

    for (const auto& property : properties)
    {
        const auto name  = property.name.toString ();
        const auto named = "property name \"" + name + "\"";
        // "x-" marks a manufacturer's own
        const auto word = name.startsWith ("x-") ? name.substring (2) : name;
        if (name.length () > maxKeyLength)
            problems.push_back (peProblem (named + " is longer than 20 characters", "7.1.1"));
        if (word.isEmpty () || !word.containsOnly (kLettersAndDigits))
            problems.push_back (peProblem (named + " has characters other than letters and numbers", "6.1"));
        else if (word.containsOnly (kDigits))
            problems.push_back (peProblem (named + " is just a number", "6.1"));
    }

    for (const auto& property : custom)
        if (!isNumber (property.value) && !property.value.isBool () && !property.value.isString ())
            problems.push_back (
                peProblem (quoted (property.name) + " is not a number, boolean or string", "7.1.1"));
}
} // namespace

juce::String peMutualEncodingIn (const juce::var& header)
{
    return header.isObject () ? header.getProperty (kMutualEncoding, {}).toString () : juce::String {};
}

juce::String peMediaTypeIn (const juce::var& header)
{
    return header.isObject () ? header.getProperty (kMediaType, {}).toString () : juce::String {};
}

bool isPeReplyStatus (int status)
{
    static const std::initializer_list<int> table { 200, 201, 341, 342, 343, 400, 403, 404,
                                                    405, 406, 407, 413, 415, 445, 500 };
    return std::find (table.begin (), table.end (), status) != table.end ();
}

juce::String PeGetInquiry::encode () const
{
    Writer w;
    w.set (kResource, resource).setIf (resId.isNotEmpty (), kResId, resId);
    if (page)
        w.set (kOffset, page->offset).set (kLimit, page->limit);
    return w.setIf (!isAscii (mutualEncoding), kMutualEncoding, mutualEncoding).add (custom).toHeader ();
}

PeParsed<PeGetInquiry> PeGetInquiry::parse (const juce::var& header)
{
    PeParsed<PeGetInquiry> parsed;
    Reader r { header, parsed.problems, { "header", "7.1" }, "7.2" };
    auto& v          = parsed.value;
    v.resource       = r.string (kResource, true);
    v.resId          = r.string (kResId);
    const auto off   = r.integer (kOffset);
    const auto lim   = r.integer (kLimit);
    if (off || lim)
        v.page = PePage { off.value_or (0), lim.value_or (0) };
    v.mutualEncoding = r.string (kMutualEncoding);
    v.custom         = r.rest ();
    r.checkResource (v.resource);
    r.checkResId (v.resId);
    r.checkAtLeast (kOffset, off, 0);
    r.checkAtLeast (kLimit, lim, 1);
    if (off.has_value () != lim.has_value ())
        r.note (kOffset, off ? "\"offset\" without \"limit\"" : "\"limit\" without \"offset\"");
    r.checkOneOf (kMutualEncoding, v.mutualEncoding, kEncodingValues);
    return parsed;
}

juce::String PeSetInquiry::encode () const
{
    return Writer {}
        .set (kResource, resource)
        .setIf (resId.isNotEmpty (), kResId, resId)
        .setIf (setPartial, kSetPartial, true)
        .setIf (!isAscii (mutualEncoding), kMutualEncoding, mutualEncoding)
        .add (custom)
        .toHeader ();
}

PeParsed<PeSetInquiry> PeSetInquiry::parse (const juce::var& header)
{
    PeParsed<PeSetInquiry> parsed;
    Reader r { header, parsed.problems, { "header", "7.1" }, "7.2" };
    auto& v          = parsed.value;
    v.resource       = r.string (kResource, true);
    v.resId          = r.string (kResId);
    v.setPartial     = r.flag (kSetPartial, false);
    v.mutualEncoding = r.string (kMutualEncoding);
    v.custom         = r.rest ();
    r.checkResource (v.resource);
    r.checkResId (v.resId);
    r.checkOneOf (kMutualEncoding, v.mutualEncoding, kEncodingValues);
    return parsed;
}

PeSubscription PeSubscription::start (const juce::String& resource, const juce::String& resId)
{
    PeSubscription s;
    s.command  = PeCommand::start;
    s.resource = resource;
    s.resId    = resId;
    return s;
}

PeSubscription PeSubscription::end (const juce::String& subscribeId, const juce::String& endedBy)
{
    PeSubscription s;
    s.command     = PeCommand::end;
    s.subscribeId = subscribeId;
    s.endedBy     = endedBy;
    return s;
}

juce::String PeSubscription::encode () const
{
    jassert (command != PeCommand::unknown);
    return Writer {}
        .set (kCommand, kCommands[static_cast<int> (command)])
        .setIf (resource.isNotEmpty (), kResource, resource)
        .setIf (resId.isNotEmpty (), kResId, resId)
        .setIf (subscribeId.isNotEmpty (), kSubscribeId, subscribeId)
        .setIf (endedBy.isNotEmpty (), kEndedBy, endedBy)
        .add (custom)
        .toHeader ();
}

PeParsed<PeSubscription> PeSubscription::parse (const juce::var& header)
{
    PeParsed<PeSubscription> parsed;
    Reader r { header, parsed.problems, { "header", "7.1" }, "11.1" };
    auto& v            = parsed.value;
    const auto command = r.string (kCommand, true);
    const int index    = kCommands.indexOf (command);
    v.command          = index >= 0 ? static_cast<PeCommand> (index) : PeCommand::unknown;
    if (index < 0 && command.isNotEmpty ())
        r.note (kCommand, "unknown command \"" + command + "\"");
    v.resource    = r.string (kResource, v.command == PeCommand::start);
    v.resId       = r.string (kResId);
    v.subscribeId = r.string (kSubscribeId, index >= 0 && v.command != PeCommand::start);
    v.endedBy     = r.string (kEndedBy);
    v.custom      = r.rest ();
    r.checkResource (v.resource);
    r.checkResId (v.resId);
    r.checkSubscribeId (v.subscribeId);
    r.checkOneOf (kEndedBy, v.endedBy, kEndedByValues);
    return parsed;
}

juce::String PeReply::encode () const
{
    jassert (status.has_value ());
    Writer w;
    w.setIf (status.has_value (), kStatus, status.value_or (0))
        .setIf (message.isNotEmpty (), kMessage, message)
        .setIf (totalCount.has_value (), kTotalCount, totalCount.value_or (0))
        .setIf (subscribeId.isNotEmpty (), kSubscribeId, subscribeId)
        .setIf (mutualEncoding.isNotEmpty (), kMutualEncoding, mutualEncoding)
        .setIf (mediaType.isNotEmpty (), kMediaType, mediaType)
        .setIf (cacheTime.has_value (), kCacheTime, cacheTime.value_or (0));
    return w.add (custom).toHeader ();
}

PeParsed<PeReply> PeReply::parse (const juce::var& header)
{
    PeParsed<PeReply> parsed;
    Reader r { header, parsed.problems, { "header", "7.1" }, "7.3" };
    auto& v  = parsed.value;
    v.status = r.integer (kStatus);
    // a header that is not an object has been said to be one problem already
    if (header.getDynamicObject () != nullptr && !header.hasProperty (kStatus))
        parsed.problems.push_back (peNoStatusProblem);
    else if (v.status && !isPeReplyStatus (*v.status))
        parsed.problems.push_back (
            peProblem ("status " + juce::String (*v.status) + " is not one of the reply statuses", "7.4.1"));
    v.message        = r.string (kMessage);
    v.totalCount     = r.integer (kTotalCount);
    v.subscribeId    = r.string (kSubscribeId);
    v.mutualEncoding = r.string (kMutualEncoding);
    v.mediaType      = r.string (kMediaType);
    v.cacheTime      = r.integer (kCacheTime);
    v.custom         = r.rest ();
    const auto escaped = juce::JSON::toString (juce::var (v.message),
                                               juce::JSON::FormatOptions {}.withEncoding (juce::JSON::Encoding::ascii));
    // less its quotes
    if (static_cast<int> (escaped.length ()) - 2 > maxMessageBytes)
        r.note (kMessage, quoted (kMessage) + " is longer than 512 bytes");
    r.checkAtLeast (kTotalCount, v.totalCount, 0);
    r.checkSubscribeId (v.subscribeId);
    r.checkOneOf (kMutualEncoding, v.mutualEncoding, kEncodingValues);
    r.checkLength (kMediaType, v.mediaType, maxMediaTypeLength);
    r.checkAtLeast (kCacheTime, v.cacheTime, 0);
    return parsed;
}

juce::var PeResourceEntry::toVar () const
{
    const PeResourceEntry defaults;
    return Writer {}
        .set (kResource, resource)
        .setIf (canGet != defaults.canGet, kCanGet, canGet)
        .setIf (canSet != defaults.canSet, kCanSet, canSet)
        .setIf (canSubscribe != defaults.canSubscribe, kCanSubscribe, canSubscribe)
        .setIf (requireResId != defaults.requireResId, kRequireResId, requireResId)
        .setIf (canPaginate != defaults.canPaginate, kCanPaginate, canPaginate)
        .setIf (fcOnGet != defaults.fcOnGet, kFcOnGet, fcOnGet)
        .setIf (fcOnSet != defaults.fcOnSet, kFcOnSet, fcOnSet)
        .setIf (mediaTypes != defaults.mediaTypes, kMediaTypes, array (mediaTypes))
        .setIf (encodings != defaults.encodings, kEncodings, array (encodings))
        .setIf (!schema.isVoid (), kSchema, schema)
        .setIf (!columns.isVoid (), kColumns, columns)
        .add (custom)
        .toVar ();
}

PeParsed<PeResourceEntry> PeResourceEntry::parse (const juce::var& entry)
{
    PeParsed<PeResourceEntry> parsed;
    Reader r { entry, parsed.problems, { "ResourceList entry", "14.2" }, "14.2" };
    auto& v    = parsed.value;
    v.resource = r.string (kResource, true);
    v.canGet   = r.flag (kCanGet, true);
    const auto canSet = r.raw (kCanSet);
    if (!canSet.isVoid ())
    {
        if (canSet.isString () && kCanSetValues.contains (canSet.toString ()))
            v.canSet = canSet.toString ();
        else
            r.note (kCanSet, quoted (kCanSet) + " is not \"none\", \"full\" or \"partial\"");
    }
    v.canSubscribe = r.flag (kCanSubscribe, false);
    v.requireResId = r.flag (kRequireResId, false);
    v.canPaginate  = r.flag (kCanPaginate, false);
    v.fcOnGet      = r.flag (kFcOnGet, false);
    v.fcOnSet      = r.flag (kFcOnSet, false);
    v.mediaTypes   = r.strings (kMediaTypes, "application/json");
    v.encodings    = r.strings (kEncodings, "ASCII");
    v.schema       = r.raw (kSchema);
    v.columns      = r.raw (kColumns);
    v.custom       = r.rest ();
    return parsed;
}

juce::var PeLink::toVar () const
{
    return Writer {}
        .set (kResource, resource)
        .setIf (resId.isNotEmpty (), kResId, resId)
        .setIf (title.isNotEmpty (), kTitle, title)
        .setIf (role.isNotEmpty (), kRole, role)
        .add (custom)
        .toVar ();
}

PeParsed<PeLink> PeLink::parse (const juce::var& link)
{
    PeParsed<PeLink> parsed;
    Reader r { link, parsed.problems, { "link", "13" }, "13" };
    auto& v    = parsed.value;
    v.resource = r.string (kResource, true);
    v.resId    = r.string (kResId);
    v.title    = r.string (kTitle);
    v.role     = r.string (kRole);
    v.custom   = r.rest ();
    return parsed;
}

namespace
{
void addLink (std::vector<PeLink>& links, const juce::var& value)
{
    if (!value.isObject ())
        return;
    auto link = PeLink::parse (value).value;
    if (link.resource.isNotEmpty ())
        links.push_back (std::move (link));
}

void gatherLinks (std::vector<PeLink>& links, const juce::var& value)
{
    if (const auto* array = value.getArray ())
    {
        for (const auto& item : *array)
            gatherLinks (links, item);
        return;
    }
    const auto* object = value.getDynamicObject ();
    if (object == nullptr)
        return;
    for (const auto& property : object->getProperties ())
    {
        if (property.name == peLinksKey || property.name == peLinkKey)
        {
            if (const auto* items = property.value.getArray ())
                for (const auto& item : *items)
                    addLink (links, item);
            else
                addLink (links, property.value);
            continue;
        }
        gatherLinks (links, property.value);
    }
}
} // namespace

std::vector<PeLink> peLinksIn (const juce::var& data)
{
    std::vector<PeLink> links;
    gatherLinks (links, data);
    return links;
}

SpecProblems peSpecProblems (const PeMessage& message)
{
    const auto header = message.header ();
    const auto judged = [&] (const auto& parsed, const juce::Identifier& first)
    {
        auto problems = parsed.problems;
        checkForm (message.headerText (), header, first, parsed.value.custom, problems);
        return problems;
    };
    switch (message.ciType ())
    {
        case CiType::peGetPropertyDataInquiry: return judged (PeGetInquiry::parse (header), kResource);
        case CiType::peSetPropertyDataInquiry: return judged (PeSetInquiry::parse (header), kResource);
        case CiType::peSubscriptionInquiry: return judged (PeSubscription::parse (header), kCommand);
        case CiType::peGetPropertyDataReply:
        case CiType::peSetPropertyDataReply:
        case CiType::peSubscriptionReply: return judged (PeReply::parse (header), kStatus);
        default: return {};
    }
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_PeHeader.inl"
#endif
