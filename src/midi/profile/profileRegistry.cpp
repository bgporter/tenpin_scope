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

#include <JuceHeader.h>

#include "controllerInterpreter.h"
#include "gm2Interpreter.h"
#include "mpeInterpreter.h"
#include "orchestralInterpreter.h"
#include "pianoInterpreter.h"
#include "profileRegistry.h"

namespace scope
{

void ProfileRegistry::add (const ProfileId& id, Entry entry)
{
    Stored stored { std::move (entry), nullptr };
    if (stored.entry.makeInterpreter)
        stored.describer = stored.entry.makeInterpreter ();
    profiles.insert_or_assign (keyOf (id), std::move (stored));
}

const ProfileRegistry::Entry* ProfileRegistry::find (const ProfileId& id) const
{
    const auto it = profiles.find (keyOf (id));
    return it == profiles.end () ? nullptr : &it->second.entry;
}

std::string ProfileRegistry::name (const ProfileId& id) const
{
    const auto* entry = find (id);
    return entry == nullptr ? std::string {} : entry->name;
}

std::string ProfileRegistry::label (const ProfileId& id) const
{
    const auto* entry = find (id);
    if (entry == nullptr)
        return {};
    return entry->name + " (v" + std::to_string (id.byte4) + ", level " + std::to_string (id.byte5) + ")";
}

std::unique_ptr<ProfileInterpreter> ProfileRegistry::makeInterpreter (const ProfileId& id) const
{
    const auto* entry = find (id);
    return entry != nullptr && entry->makeInterpreter ? entry->makeInterpreter () : nullptr;
}

std::string ProfileRegistry::describe (const Interpretation& interpretation) const
{
    const auto it = profiles.find (keyOf (interpretation.profile));
    if (it == profiles.end () || it->second.describer == nullptr)
        return {};
    const auto words = it->second.describer->describe (interpretation);
    const auto& entry = it->second.entry;
    const auto title  = (entry.shortName.empty () ? entry.name : entry.shortName) + " Profile";
    return words.empty () ? title : title + ": " + words;
}

const ProfileRegistry& ProfileRegistry::standard ()
{
    static const ProfileRegistry registry = []
    {
        // The Profile IDs of the profile specs: M2-113, M2-118 to M2-123 and M2-126. Each is 7EH, the profile's
        // bank and number, then its version and level, which the registry does not key on.
        ProfileRegistry r;
        const auto standardProfile = [&r] (uint8_t bank, uint8_t number, ProfileKind kind, const char* name,
                                                   ProfileRegistry::MakeInterpreter make = {},
                                                   const char* shortName = "")
        { r.add ({ 0x7E, bank, number, 0x01, 0x01 }, { name, kind, std::move (make), shortName }); };
        standardProfile (0x00, 0x00, ProfileKind::functionBlock, "General MIDI 2", []
                         { return std::make_unique<Gm2Interpreter> (Gm2Interpreter::Channels::melodyAndRhythm); });
        standardProfile (0x20, 0x00, ProfileKind::singleChannel, "Piano",
                         [] { return std::make_unique<PianoInterpreter> (); });
        standardProfile (0x20, 0x01, ProfileKind::singleChannel, "Drawbar Organ",
                         [] { return std::make_unique<ControllerInterpreter> (drawbarOrganControls ()); });
        standardProfile (0x20, 0x02, ProfileKind::singleChannel, "General MIDI 2 Single Channel",
                         [] { return std::make_unique<Gm2Interpreter> (Gm2Interpreter::Channels::melodyOnly); },
                         "GM2 Single Channel");
        standardProfile (0x21, 0x00, ProfileKind::singleChannel, "Default Control Change Mapping",
                         [] { return std::make_unique<ControllerInterpreter> (defaultControlChangeControls ()); },
                         "Default CC Mapping");
        standardProfile (0x21, 0x01, ProfileKind::singleChannel, "Note On Orchestral Articulation",
                         [] { return std::make_unique<OrchestralArticulationInterpreter> (); },
                         "Orchestral Articulation");
        standardProfile (0x22, 0x00, ProfileKind::singleChannel, "Rotary Speaker",
                         [] { return std::make_unique<ControllerInterpreter> (rotarySpeakerControls ()); });
        standardProfile (0x31, 0x00, ProfileKind::multiChannel, "MPE",
                         [] { return std::make_unique<MpeInterpreter> (); });
        return r;
    }();
    return registry;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_ProfileRegistry.inl"
#endif
