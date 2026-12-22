// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "condenseAllButton.h"

#include <ImageData.h>

CondenseAllButton::CondenseAllButton (AppContext& theAppContext)
: PanelIconButton { "Condense all endpoint cards", ImageData::unfold_less_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
                    ImageData::unfold_less_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize }
, runtimeContext { theAppContext }
, midiProperties { runtimeContext }
, endpoints { static_cast<juce::ValueTree> (midiProperties.endpoints) }
{
    endpoints.addListener (this);
    onClick = [this]
    {
        const bool condense = anyFullSize ();
        for (const auto& tree : midiProperties.endpoints)
            MidiEndpointProperties { tree }.condensed = condense;
    };
    update ();
}

CondenseAllButton::~CondenseAllButton ()
{
    endpoints.removeListener (this);
}

bool CondenseAllButton::anyFullSize () const
{
    for (const auto& tree : endpoints)
        if (!MidiEndpointProperties { tree }.condensed.get ())
            return true;
    return false;
}

void CondenseAllButton::update ()
{
    const bool condense = anyFullSize ();
    const juce::String title { condense ? "Condense all endpoint cards" : "Expand all endpoint cards" };
    if (title == getTooltip ())
        return;
    setTitle (title);
    setTooltip (title);
    if (condense)
        setIcon (ImageData::unfold_less_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
                 ImageData::unfold_less_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize);
    else
        setIcon (ImageData::unfold_more_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
                 ImageData::unfold_more_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize);
}

void CondenseAllButton::valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier& property)
{
    // the tree also carries the counts, which change on every tick
    if (property == MidiEndpointProperties::condensedId)
        update ();
}

void CondenseAllButton::valueTreeChildAdded (juce::ValueTree& parent, juce::ValueTree&)
{
    // only an endpoint: each one's own tree grows as its device answers
    if (parent == endpoints)
        update ();
}

void CondenseAllButton::valueTreeChildRemoved (juce::ValueTree& parent, juce::ValueTree&, int)
{
    if (parent == endpoints)
        update ();
}

#if RUN_UNIT_TESTS
#include "test/test_CondenseAllButton.inl"
#endif
