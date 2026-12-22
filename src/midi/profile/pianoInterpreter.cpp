// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <JuceHeader.h>

#include "midi/ump/channelVoice2.h"
#include "pianoInterpreter.h"

namespace scope
{

std::optional<Interpretation> PianoInterpreter::interpret (const Packet& packet, const EnabledProfile& profile)
{
    if (packet.messageType () != MessageTypes::midi2ChannelVoice)
        return std::nullopt;
    const Midi2Note note { packet };
    if (note.status () != UmpValues::ChannelVoice::noteOn || note.attributeType () != keyVelocityAttributeType)
        return std::nullopt;

    Interpretation result;
    result.profile = profile.id;
    result.value   = static_cast<uint16_t> (note.attributeValue ());
    return result;
}

std::string PianoInterpreter::describe (const Interpretation& interpretation) const
{
    return "key velocity " + std::to_string (interpretation.value);
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_PianoInterpreter.inl"
#endif
