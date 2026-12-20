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

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <optional>

#include <JuceHeader.h>

#include "model/persistentContext.h"

/**
 * @brief Every on/off filter toggle in the event list settings. The enum order is the table order, which is also
 * the order the settings panel shows them in.
 */
enum class Toggle : uint8_t
{
    rx,
    tx,

    packets,
    utility,
    systemCommonRealtime,
    channelVoice,
    noteOnOff,
    controlChange,
    programChange,
    channelPressure,
    pitchBend,
    perNote,
    sysex7,
    data8,
    sysex8Packets,
    mixedData,
    flexData,
    streamData,
    undefined,

    messages,
    sysex7Message,
    sysex8Message,
    mixedDataSetMessage,
    flexDataTextMessage,
    streamTextMessage,
    midiCi,
    peChunks,
    peMessages,
};

/// Where a toggle sits in the settings panel.
enum class ToggleSection : uint8_t
{
    direction,
    packets,
    messages,
};

/// One filter toggle: how it is saved, labelled and nested.
struct ToggleSpec
{
    Toggle toggle;
    /// The name of the EventViewContext property that saves it.
    const char* id;
    const char* label;
    /// A child toggle only counts when its parent (and its parent's parent...) is on.
    std::optional<Toggle> parent;
    ToggleSection section;
    bool defaultOn;
};

// clang-format off
/**
 * @brief The filter toggles, one spec each, in panel order. A child comes after its parent, among its parent's
 * other descendants. The ids are the names already saved in prefs files, so keep them.
 */
inline constexpr std::array toggleTable {
    ToggleSpec { Toggle::rx,                   "showRx",                   "Received (RX)",            {},                     ToggleSection::direction, true },
    ToggleSpec { Toggle::tx,                   "showTx",                   "Sent (TX)",                {},                     ToggleSection::direction, true },

    ToggleSpec { Toggle::packets,              "showUmpData",              "Packets",                  {},                     ToggleSection::packets,   true },
    ToggleSpec { Toggle::utility,              "showUtility",              "Utility",                  Toggle::packets,        ToggleSection::packets,   true },
    ToggleSpec { Toggle::systemCommonRealtime, "showSystemCommonRealtime", "System Common/Realtime",   Toggle::packets,        ToggleSection::packets,   true },
    ToggleSpec { Toggle::channelVoice,         "showChannelVoice",         "Channel Voice (MIDI 1/2)", Toggle::packets,        ToggleSection::packets,   true },
    ToggleSpec { Toggle::noteOnOff,            "showNoteOnOff",            "Note On/Off",              Toggle::channelVoice,   ToggleSection::packets,   true },
    ToggleSpec { Toggle::controlChange,        "showControlChange",        "CC",                       Toggle::channelVoice,   ToggleSection::packets,   true },
    ToggleSpec { Toggle::programChange,        "showProgramChange",        "Program Change",           Toggle::channelVoice,   ToggleSection::packets,   true },
    ToggleSpec { Toggle::channelPressure,      "showChannelPressure",      "Channel Pressure",         Toggle::channelVoice,   ToggleSection::packets,   true },
    ToggleSpec { Toggle::pitchBend,            "showPitchBend",            "Pitch Bend",               Toggle::channelVoice,   ToggleSection::packets,   true },
    ToggleSpec { Toggle::perNote,              "showPerNoteEvents",        "Per-Note",                 Toggle::channelVoice,   ToggleSection::packets,   true },
    ToggleSpec { Toggle::sysex7,               "showSysex7",               "Data 7 (SysEx 7)",         Toggle::packets,        ToggleSection::packets,   true },
    ToggleSpec { Toggle::data8,                "showSysex8",               "Data 8",                   Toggle::packets,        ToggleSection::packets,   true },
    ToggleSpec { Toggle::sysex8Packets,        "showSysex8Packets",        "SysEx 8",                  Toggle::data8,          ToggleSection::packets,   true },
    ToggleSpec { Toggle::mixedData,            "showMixedData",            "Mixed Data",               Toggle::data8,          ToggleSection::packets,   true },
    ToggleSpec { Toggle::flexData,             "showFlexData",             "Flex Data",                Toggle::packets,        ToggleSection::packets,   true },
    ToggleSpec { Toggle::streamData,           "showStreamData",           "Stream Data",              Toggle::packets,        ToggleSection::packets,   true },
    ToggleSpec { Toggle::undefined,            "showUndefined",            "Undefined",                Toggle::packets,        ToggleSection::packets,   true },

    ToggleSpec { Toggle::messages,             "showCombinedData",         "Messages",                 {},                     ToggleSection::messages,  true },
    ToggleSpec { Toggle::sysex7Message,        "showSysex7Message",        "SysEx 7",                  Toggle::messages,       ToggleSection::messages,  true },
    ToggleSpec { Toggle::sysex8Message,        "showSysex8Message",        "SysEx 8",                  Toggle::messages,       ToggleSection::messages,  true },
    ToggleSpec { Toggle::mixedDataSetMessage,  "showMixedDataSetMessage",  "Mixed Data Set",           Toggle::messages,       ToggleSection::messages,  true },
    ToggleSpec { Toggle::flexDataTextMessage,  "showFlexDataTextMessage",  "Flex Data Text",           Toggle::messages,       ToggleSection::messages,  true },
    ToggleSpec { Toggle::streamTextMessage,    "showStreamTextMessage",    "Stream Text",              Toggle::messages,       ToggleSection::messages,  true },
    ToggleSpec { Toggle::midiCi,               "showMidiCI",               "MIDI-CI",                  Toggle::messages,       ToggleSection::messages,  true },
    ToggleSpec { Toggle::peChunks,             "showPeChunks",             "PE chunks",                Toggle::midiCi,         ToggleSection::messages,  true },
    ToggleSpec { Toggle::peMessages,           "showPeMessages",           "PE messages",              Toggle::midiCi,         ToggleSection::messages,  true },
};
// clang-format on

inline constexpr std::size_t toggleCount = toggleTable.size ();

constexpr std::size_t indexOf (Toggle toggle)
{
    return static_cast<std::size_t> (toggle);
}

constexpr const ToggleSpec& specOf (Toggle toggle)
{
    return toggleTable[indexOf (toggle)];
}

/// Calls \p fn with each of a toggle's ancestors, nearest first.
template <typename Fn> constexpr void forEachAncestor (Toggle toggle, Fn&& fn)
{
    for (auto parent = specOf (toggle).parent; parent; parent = specOf (*parent).parent)
        fn (*parent);
}

/// How many ancestors a toggle has: 0 for a root.
constexpr int depthOf (Toggle toggle)
{
    int depth = 0;
    forEachAncestor (toggle, [&depth] (Toggle) { ++depth; });
    return depth;
}

/// The property that saves a toggle in EventViewContext.
const juce::Identifier& identifierOf (Toggle toggle);

/// What a screen reader calls a toggle's button: "Show " and its label.
juce::String titleOf (Toggle toggle);

namespace toggle_detail
{
/// True if \p ancestor is \p toggle's parent, or its parent's parent...
constexpr bool isAncestor (Toggle ancestor, Toggle toggle)
{
    bool found = false;
    forEachAncestor (toggle, [&found, ancestor] (Toggle each) { found = found || each == ancestor; });
    return found;
}

/**
 * Entry i is Toggle i; a child comes after its parent, in the same section, and every entry between them descends
 * from that parent too; each section's entries are together.
 */
constexpr bool tableIsInOrder ()
{
    for (std::size_t i = 0; i < toggleCount; ++i)
    {
        const auto& spec = toggleTable[i];
        if (indexOf (spec.toggle) != i)
            return false;
        if (i > 0 && spec.section != toggleTable[i - 1].section)
        {
            for (std::size_t j = 0; j < i - 1; ++j)
                if (toggleTable[j].section == spec.section)
                    return false;
        }
        if (!spec.parent)
            continue;
        const auto parent = indexOf (*spec.parent);
        if (parent >= i || toggleTable[parent].section != spec.section)
            return false;
        for (auto j = parent + 1; j < i; ++j)
            if (!isAncestor (*spec.parent, toggleTable[j].toggle))
                return false;
    }
    return true;
}
} // namespace toggle_detail

static_assert (toggle_detail::tableIsInOrder (), "toggleTable: entry i must be Toggle i, and each child must follow its "
                                                 "parent's other descendants within its section");

/// Which of the 16 groups or channels are shown, one bit per zero-based number.
using AddressMask = std::bitset<16>;

/**
 * @brief A plain copy of the filter settings, so filtering a record does not read the ValueTree.
 */
struct FilterSettings
{
    /// A saved mask (EventViewContext keeps them as ints) with every group or channel shown.
    static constexpr int allBits { 0xFFFF };

    /// Every toggle at its default.
    static std::bitset<toggleCount> defaults ();
    /// Reads every toggle and both masks from the context.
    static FilterSettings from (const EventViewContext& context);

    std::bitset<toggleCount> on { defaults () };
    /// Groups shown.
    AddressMask groupMask { allBits };
    /// Channels shown.
    AddressMask channelMask { allBits };

    bool isOn (Toggle toggle) const { return on.test (indexOf (toggle)); }
    void set (Toggle toggle, bool value) { on.set (indexOf (toggle), value); }

    /// True when the toggle and all of its ancestors are on: the one place the parent rule lives.
    bool isEffectivelyOn (Toggle toggle) const;

    /// True if any toggle is off, or either mask leaves out a group or channel.
    bool isNarrowed () const;
};

/**
 * @brief True if this EventViewContext property is a filter setting (a toggle or the group or channel mask): a change
 * to it changes which records are shown. Every other EventViewContext property only changes how they look.
 */
bool isFilterSetting (const juce::Identifier& id);

/// Turns every filter toggle and both masks back on. Muting an endpoint is not a setting here.
void showEverything (EventViewContext& context);
