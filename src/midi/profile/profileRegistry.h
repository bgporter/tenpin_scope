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

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

#include "interpretation.h"
#include "midi/packet.h"
#include "profileCoverage.h"

namespace scope
{

/**
 * @brief What one profile does to the records it covers: the one place its meaning is written.
 *
 * The tracker makes one interpreter for each enabled profile it hears of, so a profile's running state (GM2's bank
 * on each channel, MPE's zone) is simply what its interpreter holds, and it ends when the profile is disabled.
 */
class ProfileInterpreter
{
public:
    virtual ~ProfileInterpreter () = default;

    /**
     * @brief What a channel voice packet means under this profile, if it means anything.
     *
     * Given the whole packet, so a field can depend on others in it (a Note On's attribute type and its attribute).
     * Only packets the profile covers are given, in capture order. \c profile is where it is enabled.
     */
    virtual std::optional<Interpretation> interpret (const Packet& packet, const EnabledProfile& profile) = 0;

    /// The words for something this interpreter made. Written from the Interpretation alone, with no state: a row
    /// is drawn long after the record arrived.
    virtual std::string describe (const Interpretation& interpretation) const = 0;
};

/**
 * @brief The profiles the app knows: their names, which kind each is and how to interpret what they cover.
 *
 * A profile is known by its first three bytes (for a standard one, its bank and number); the fourth is its version
 * and the fifth its level. Adding a profile is one add (); one that interprets events also gives its interpreter.
 */
class ProfileRegistry
{
public:
    using MakeInterpreter = std::function<std::unique_ptr<ProfileInterpreter> ()>;

    struct Entry
    {
        std::string name;
        ProfileKind kind { ProfileKind::singleChannel };
        /// Empty for a profile that does not interpret events.
        MakeInterpreter makeInterpreter;
        /// What an interpretation calls the profile, when the name is longer than a row wants.
        std::string shortName {};
    };

    /// Adds a profile, known by the first three bytes of \c id. One added again is replaced.
    void add (const ProfileId& id, Entry entry);

    /// The profile \c id is a version and level of, or nullptr if it is not known.
    const Entry* find (const ProfileId& id) const;

    /// The profile's name, such as "Piano", or empty if it is not known.
    std::string name (const ProfileId& id) const;
    /// Its name with its version and level, such as "Piano (v1, level 1)", or empty if it is not known.
    std::string label (const ProfileId& id) const;

    /// A new interpreter for the profile, or nullptr if it is not known or interprets nothing.
    std::unique_ptr<ProfileInterpreter> makeInterpreter (const ProfileId& id) const;

    /// The words for an interpretation: its profile's short name and "Profile", then what its interpreter says:
    /// "Piano Profile: key velocity 12004". Empty if the profile is not known to interpret.
    std::string describe (const Interpretation& interpretation) const;

    /// The profiles the specs define; those of Piano, Note On Orchestral Articulation,
    /// Default Control Change Mapping, Drawbar Organ, Rotary Speaker and MPE interpret events.
    static const ProfileRegistry& standard ();

private:
    struct Stored
    {
        Entry entry;
        /// Stands for the profile when only the words for an Interpretation are wanted.
        std::shared_ptr<ProfileInterpreter> describer;
    };

    static uint32_t keyOf (const ProfileId& id)
    {
        return static_cast<uint32_t> (id.byte1) << 16 | static_cast<uint32_t> (id.byte2) << 8 | id.byte3;
    }

    std::map<uint32_t, Stored> profiles;
};

} // namespace scope
