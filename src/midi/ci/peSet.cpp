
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
#include "peSet.h"

namespace scope
{
namespace
{
/// A strict JSON checker: JUCE's parser takes a value with anything after it, and so would the device.
class JsonChecker
{
public:
    explicit JsonChecker (const juce::String& theText)
    : text { theText }
    {
    }

    juce::String check ()
    {
        skipSpace ();
        if (!value (0))
            return error;
        skipSpace ();
        if (!atEnd ())
            fail ("Nothing may follow the value");
        return error;
    }

private:
    static constexpr int maxDepth = 512;

    bool atEnd () const { return pos >= text.length (); }
    juce::juce_wchar peek () const { return atEnd () ? 0 : text[pos]; }

    bool fail (const juce::String& why)
    {
        if (error.isEmpty ())
            error = why + " at character " + juce::String (pos + 1);
        return false;
    }

    void skipSpace ()
    {
        while (!atEnd () && (peek () == ' ' || peek () == '\t' || peek () == '\n' || peek () == '\r'))
            ++pos;
    }

    bool literal (const char* word)
    {
        for (const char* c = word; *c != 0; ++c, ++pos)
            if (peek () != static_cast<juce::juce_wchar> (*c))
                return fail ("Expected \"" + juce::String (word) + "\"");
        return true;
    }

    bool value (int depth)
    {
        if (depth > maxDepth)
            return fail ("Nested too deeply");
        switch (peek ())
        {
            case '{': return object (depth);
            case '[': return array (depth);
            case '"': return string ();
            case 't': return literal ("true");
            case 'f': return literal ("false");
            case 'n': return literal ("null");
            default: break;
        }
        if (peek () == '-' || juce::CharacterFunctions::isDigit (peek ()))
            return number ();
        return fail (atEnd () ? "Expected a value" : "Unexpected character");
    }

    bool object (int depth)
    {
        ++pos; // {
        skipSpace ();
        if (peek () == '}')
            return ++pos, true;
        for (;;)
        {
            if (peek () != '"')
                return fail ("Expected a property name in double quotes");
            if (!string ())
                return false;
            skipSpace ();
            if (peek () != ':')
                return fail ("Expected ':'");
            ++pos;
            skipSpace ();
            if (!value (depth + 1))
                return false;
            skipSpace ();
            if (peek () == '}')
                return ++pos, true;
            if (peek () != ',')
                return fail ("Expected ',' or '}'");
            ++pos;
            skipSpace ();
        }
    }

    bool array (int depth)
    {
        ++pos; // [
        skipSpace ();
        if (peek () == ']')
            return ++pos, true;
        for (;;)
        {
            if (!value (depth + 1))
                return false;
            skipSpace ();
            if (peek () == ']')
                return ++pos, true;
            if (peek () != ',')
                return fail ("Expected ',' or ']'");
            ++pos;
            skipSpace ();
        }
    }

    bool string ()
    {
        ++pos; // "
        for (;;)
        {
            if (atEnd ())
                return fail ("Unterminated string");
            const auto c = peek ();
            if (c == '"')
                return ++pos, true;
            if (c < 0x20)
                return fail ("A control character in a string must be escaped");
            ++pos;
            if (c != '\\')
                continue;
            const auto escaped = peek ();
            ++pos;
            if (escaped == 'u')
            {
                for (int i = 0; i < 4; ++i, ++pos)
                    if (juce::CharacterFunctions::getHexDigitValue (peek ()) < 0)
                        return fail ("Expected four hex digits after \\u");
            }
            else if (juce::String ("\"\\/bfnrt").indexOfChar (escaped) < 0)
                return fail ("Unknown escape");
        }
    }

    bool digits ()
    {
        if (!juce::CharacterFunctions::isDigit (peek ()))
            return fail ("Expected a digit");
        while (juce::CharacterFunctions::isDigit (peek ()))
            ++pos;
        return true;
    }

    bool number ()
    {
        if (peek () == '-')
            ++pos;
        if (peek () == '0')
        {
            ++pos;
            if (juce::CharacterFunctions::isDigit (peek ()))
                return fail ("A number may not start with 0");
        }
        else if (!digits ())
            return false;
        if (peek () == '.')
        {
            ++pos;
            if (!digits ())
                return false;
        }
        if (peek () == 'e' || peek () == 'E')
        {
            ++pos;
            if (peek () == '+' || peek () == '-')
                ++pos;
            if (!digits ())
                return false;
        }
        return true;
    }

    const juce::String& text;
    int pos { 0 };
    juce::String error;
};

/// The text with every character past 7 bits written as a JSON \u escape.
std::string asciiEscaped (const juce::String& text)
{
    std::string out;
    const auto escape = [&] (uint32_t unit) { out += juce::String::formatted ("\\u%04x", unit).toStdString (); };
    for (auto p = text.getCharPointer (); !p.isEmpty ();)
    {
        const auto c = static_cast<uint32_t> (p.getAndAdvance ());
        if (c < 0x80)
            out += static_cast<char> (c);
        else if (c <= 0xFFFF)
            escape (c);
        else
        {
            const auto v = c - 0x10000;
            escape (0xD800 + (v >> 10));
            escape (0xDC00 + (v & 0x3FF));
        }
    }
    return out;
}
} // namespace

juce::String jsonError (const juce::String& text)
{
    return JsonChecker { text }.check ();
}

PeSetBody peSetBody (const juce::String& text, PeEncoding encoding)
{
    if (const auto why = jsonError (text); why.isNotEmpty ())
        return { {}, why };
    // outside strings JSON is all ASCII already, so escaping every character past 7 bits only touches strings
    const auto data = encoding == PeEncoding::ascii ? asciiEscaped (text) : text.toStdString ();
    return { { data.begin (), data.end () }, {} };
}

juce::String peSetHeader (const juce::String& resource, bool partial, const juce::String& encodingName,
                          const juce::String& resId)
{
    auto* header = new juce::DynamicObject ();
    header->setProperty ("resource", resource);
    if (resId.isNotEmpty ())
        header->setProperty ("resId", resId);
    if (partial)
        header->setProperty ("setPartial", true);
    if (peEncodingNamed (encodingName) != PeEncoding::ascii)
        header->setProperty ("mutualEncoding", encodingName);
    return juce::JSON::toString (juce::var { header }, true);
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_PeSet.inl"
#endif
