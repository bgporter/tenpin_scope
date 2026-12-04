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

#include "filterToggles.h"

const juce::Identifier& identifierOf (Toggle toggle)
{
    static const auto identifiers = [] ()
    {
        std::array<juce::Identifier, toggleCount> ids;
        for (std::size_t i = 0; i < toggleCount; ++i)
            ids[i] = toggleTable[i].id;
        return ids;
    }();
    return identifiers[indexOf (toggle)];
}

std::bitset<toggleCount> FilterSettings::defaults ()
{
    std::bitset<toggleCount> bits;
    for (const auto& row : toggleTable)
        bits.set (indexOf (row.toggle), row.defaultOn);
    return bits;
}

FilterSettings FilterSettings::from (const EventViewContext& context)
{
    FilterSettings settings;
    for (const auto& row : toggleTable)
        settings.set (row.toggle, context.getattr<bool> (identifierOf (row.toggle), row.defaultOn));
    settings.groupMask   = context.groupMask.get () & allBits;
    settings.channelMask = context.channelMask.get () & allBits;
    return settings;
}

bool FilterSettings::isEffectivelyOn (Toggle toggle) const
{
    for (std::optional<Toggle> t = toggle; t; t = rowOf (*t).parent)
        if (!isOn (*t))
            return false;
    return true;
}

bool FilterSettings::isNarrowed () const
{
    return !on.all () || groupMask != allBits || channelMask != allBits;
}

bool isFilterSetting (const juce::Identifier& id)
{
    // the names of EventViewContext's groupMask and channelMask members
    static const juce::Identifier groupMask { "groupMask" };
    static const juce::Identifier channelMask { "channelMask" };
    if (id == groupMask || id == channelMask)
        return true;
    for (const auto& row : toggleTable)
        if (id == identifierOf (row.toggle))
            return true;
    return false;
}

void showEverything (EventViewContext& context)
{
    // only write what changes, so an already-clear filter adds nothing to the prefs undo history
    for (const auto& row : toggleTable)
    {
        const auto& id = identifierOf (row.toggle);
        if (!context.getattr<bool> (id, row.defaultOn))
            context.setattr<bool> (id, true);
    }
    if (context.groupMask.get () != FilterSettings::allBits)
        context.groupMask = FilterSettings::allBits;
    if (context.channelMask.get () != FilterSettings::allBits)
        context.channelMask = FilterSettings::allBits;
}

#if RUN_UNIT_TESTS
#include "test/test_FilterToggles.inl"
#endif
