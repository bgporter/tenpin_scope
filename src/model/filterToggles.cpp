// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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

juce::String titleOf (Toggle toggle)
{
    return "Show " + juce::String (specOf (toggle).label);
}

std::bitset<toggleCount> FilterSettings::defaults ()
{
    std::bitset<toggleCount> bits;
    for (const auto& spec : toggleTable)
        bits.set (indexOf (spec.toggle), spec.defaultOn);
    return bits;
}

FilterSettings FilterSettings::from (const EventViewContext& context)
{
    FilterSettings settings;
    for (const auto& spec : toggleTable)
        settings.set (spec.toggle, context.getattr<bool> (identifierOf (spec.toggle), spec.defaultOn));
    // a mask keeps only its 16 bits
    settings.groupMask   = AddressMask (static_cast<unsigned> (context.groupMask.get ()));
    settings.channelMask = AddressMask (static_cast<unsigned> (context.channelMask.get ()));
    return settings;
}

bool FilterSettings::isEffectivelyOn (Toggle toggle) const
{
    bool allOn = isOn (toggle);
    forEachAncestor (toggle, [this, &allOn] (Toggle ancestor) { allOn = allOn && isOn (ancestor); });
    return allOn;
}

bool FilterSettings::isNarrowed () const
{
    return !on.all () || !groupMask.all () || !channelMask.all ();
}

bool isFilterSetting (const juce::Identifier& id)
{
    if (id == EventViewContext::groupMaskId || id == EventViewContext::channelMaskId)
        return true;
    for (const auto& spec : toggleTable)
        if (id == identifierOf (spec.toggle))
            return true;
    return false;
}

void showEverything (EventViewContext& context)
{
    // only write what changes, so an already-clear filter adds nothing to the prefs undo history
    for (const auto& spec : toggleTable)
    {
        const auto& id = identifierOf (spec.toggle);
        if (!context.getattr<bool> (id, spec.defaultOn))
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
