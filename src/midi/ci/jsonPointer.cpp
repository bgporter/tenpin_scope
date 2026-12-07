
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

#include "jsonPointer.h"

namespace scope
{
namespace
{
/// The pointer's reference tokens, unescaped (~1 is /, then ~0 is ~); nothing if it is not a pointer.
std::optional<juce::StringArray> tokensOf (const juce::String& pointer)
{
    juce::StringArray tokens;
    if (pointer.isEmpty ())
        return tokens;
    if (!pointer.startsWithChar ('/'))
        return std::nullopt;
    tokens.addTokens (pointer.substring (1), "/", {});
    for (auto& token : tokens)
        token = token.replace ("~1", "/").replace ("~0", "~");
    return tokens;
}

/// An array index token: digits with no leading zero, below \c size.
std::optional<int> indexOf (const juce::String& token, int size)
{
    if (token.isEmpty () || !token.containsOnly ("0123456789") || (token.length () > 1 && token[0] == '0'))
        return std::nullopt;
    const auto index = token.getLargeIntValue ();
    if (index >= size)
        return std::nullopt;
    return static_cast<int> (index);
}

/// Puts \c value where the tokens lead from \c target; false if they do not lead to a place it has.
bool place (juce::var& target, const juce::StringArray& tokens, int from, const juce::var& value)
{
    if (from == tokens.size ())
    {
        target = value;
        return true;
    }
    const auto& token = tokens[from];
    if (auto* object = target.getDynamicObject ())
    {
        const juce::Identifier key { token.isEmpty () ? juce::String (" ") : token };
        if (token.isEmpty () || !object->hasProperty (key))
            return false;
        auto child = object->getProperty (key);
        if (!place (child, tokens, from + 1, value))
            return false;
        object->setProperty (key, child);
        return true;
    }
    if (auto* array = target.getArray ())
    {
        const auto index = indexOf (token, array->size ());
        if (!index)
            return false;
        return place (array->getReference (*index), tokens, from + 1, value);
    }
    return false;
}
} // namespace

std::optional<juce::var> applyJsonPointers (const juce::var& document, const juce::var& update)
{
    const auto* changes = update.getDynamicObject ();
    if (changes == nullptr || document.isVoid () || document.isUndefined ())
        return std::nullopt;

    // a copy all the way down: the document's objects and arrays are shared, not copied, by a plain var copy
    auto result = document.clone ();
    for (const auto& change : changes->getProperties ())
    {
        const auto tokens = tokensOf (change.name.toString ());
        if (!tokens || !place (result, *tokens, 0, change.value))
            return std::nullopt;
    }
    return result;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_JsonPointer.inl"
#endif
