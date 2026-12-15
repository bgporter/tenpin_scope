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
