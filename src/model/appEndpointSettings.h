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

/// The app's own endpoint: the one it publishes for other MIDI 2.0 apps and devices to find.
namespace appEndpoint
{
/// The name it has until the user changes it.
inline const juce::String defaultName { "10-Pin Scope" };
/// The most UTF-8 bytes in an endpoint name (M2-104-UM §7.1.4) and in a Function Block name (§7.1.10).
constexpr int maxNameBytes { 98 };
constexpr int maxBlockNameBytes { 91 };

/// The text, cut to at most this many UTF-8 bytes, never in the middle of a character.
juce::String cutToBytes (const juce::String& text, int maxBytes);
/// The name of the endpoint's one Function Block: the endpoint's, cut to maxBlockNameBytes.
juce::String blockName (const juce::String& endpointName);
} // namespace appEndpoint

/**
 * @brief The saved settings of the app's own endpoint: whether to publish it, its name, and the Product Instance ID
 * it was first given. Off by default: a published endpoint shows in every MIDI app's port list on the machine.
 */
class AppEndpointSettings : public cello::Object
{
public:
    static const inline juce::Identifier type { "AppEndpointSettings" };

    AppEndpointSettings (const cello::Object& parentOrSelf)
    : cello::Object { type.toString (), parentOrSelf }
    {
        // a prefs file edited by hand can hold anything
        name.onSet = [] (const juce::String& value)
        {
            const auto trimmed = value.trim ();
            return trimmed.isEmpty () ? appEndpoint::defaultName : appEndpoint::cutToBytes (trimmed, appEndpoint::maxNameBytes);
        };
    }

    /// Publish the endpoint (and, at launch, as the app starts).
    MAKE_VALUE_MEMBER (bool, publish, false);
    /// The endpoint name, which also names its Function Block; at most appEndpoint::maxNameBytes.
    MAKE_VALUE_MEMBER (juce::String, name, appEndpoint::defaultName);
    /// The Product Instance ID first chosen for it: 16 hex digits, or empty until it is first published.
    MAKE_VALUE_MEMBER (juce::String, productInstanceId, {});

    /// Renames the endpoint, cut to appEndpoint::maxNameBytes; refused (false) while publishing is on, since the
    /// published block can't be renamed and the endpoint and block names stay the same.
    bool rename (const juce::String& newName)
    {
        if (publish.get ())
            return false;
        name = newName;
        return true;
    }
};
