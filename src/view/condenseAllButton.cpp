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
    static const juce::Identifier condensed { "condensed" };
    if (property == condensed)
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
