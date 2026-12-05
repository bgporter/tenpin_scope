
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

#include <algorithm>
#include <cmath>

#include "midi/packet.h"
#include "midi/midiTypes.h"

namespace scope
{

/// UMP message type 0x2: MIDI 1.0 channel voice messages.
struct Midi1ChannelVoice : public Packet
{
    explicit Midi1ChannelVoice (const Packet& p)
    : Packet (p)
    {
    }

    Midi1ChannelVoice (MidiGroup theGroup, MidiNibble theStatus, MidiChannel theChannel)
    {
        messageType (MessageTypes::midi1ChannelVoice);
        userGroup (theGroup);
        status (theStatus);
        userChannel (theChannel);
    }

    SCOPE_FIELD (int, status, 0, 4, 20)
    SCOPE_FIELD (int, channel, 0, 4, 16)

    /// Channel as shown to users (1-16).
    int userChannel () const { return channel () + 1; }
    void userChannel (int value) { channel (value - 1); }
};

struct Midi1Note : public Midi1ChannelVoice
{
    explicit Midi1Note (const Packet& p)
    : Midi1ChannelVoice (p)
    {
    }
    Midi1Note (MidiGroup theGroup, MidiNibble theStatus, MidiChannel theChannel, MidiByte theNote,
               MidiByte theVelocity)
    : Midi1ChannelVoice (theGroup, theStatus, theChannel)
    {
        note (theNote);
        velocity (theVelocity);
    }

    SCOPE_FIELD (int, note, 0, 7, 8)
    SCOPE_FIELD (int, velocity, 0, 7, 0)
};

struct Midi1NoteOff : public Midi1Note
{
    explicit Midi1NoteOff (const Packet& p)
    : Midi1Note (p)
    {
    }
    Midi1NoteOff (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, MidiByte theVelocity)
    : Midi1Note (theGroup, UmpValues::ChannelVoice::noteOff, theChannel, theNote, theVelocity)
    {
    }
};

struct Midi1NoteOn : public Midi1Note
{
    explicit Midi1NoteOn (const Packet& p)
    : Midi1Note (p)
    {
    }
    Midi1NoteOn (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, MidiByte theVelocity)
    : Midi1Note (theGroup, UmpValues::ChannelVoice::noteOn, theChannel, theNote, theVelocity)
    {
    }
};

struct Midi1PolyPressure : public Midi1ChannelVoice
{
    explicit Midi1PolyPressure (const Packet& p)
    : Midi1ChannelVoice (p)
    {
    }
    Midi1PolyPressure (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, MidiByte thePressure)
    : Midi1ChannelVoice (theGroup, UmpValues::ChannelVoice::polyPressure, theChannel)
    {
        note (theNote);
        pressure (thePressure);
    }

    SCOPE_FIELD (int, note, 0, 7, 8)
    SCOPE_FIELD (int, pressure, 0, 7, 0)
};

struct Midi1ControlChange : public Midi1ChannelVoice
{
    explicit Midi1ControlChange (const Packet& p)
    : Midi1ChannelVoice (p)
    {
    }
    Midi1ControlChange (MidiGroup theGroup, MidiChannel theChannel, MidiByte theController, MidiByte theValue)
    : Midi1ChannelVoice (theGroup, UmpValues::ChannelVoice::controlChange, theChannel)
    {
        controller (theController);
        value (theValue);
    }

    SCOPE_FIELD (int, controller, 0, 7, 8)
    SCOPE_FIELD (int, value, 0, 7, 0)
};

struct Midi1ProgramChange : public Midi1ChannelVoice
{
    explicit Midi1ProgramChange (const Packet& p)
    : Midi1ChannelVoice (p)
    {
    }
    Midi1ProgramChange (MidiGroup theGroup, MidiChannel theChannel, MidiByte theProgram)
    : Midi1ChannelVoice (theGroup, UmpValues::ChannelVoice::programChange, theChannel)
    {
        program (theProgram);
    }

    SCOPE_FIELD (int, program, 0, 7, 8)
};

struct Midi1ChannelPressure : public Midi1ChannelVoice
{
    explicit Midi1ChannelPressure (const Packet& p)
    : Midi1ChannelVoice (p)
    {
    }
    Midi1ChannelPressure (MidiGroup theGroup, MidiChannel theChannel, MidiByte thePressure)
    : Midi1ChannelVoice (theGroup, UmpValues::ChannelVoice::channelPressure, theChannel)
    {
        pressure (thePressure);
    }

    SCOPE_FIELD (int, pressure, 0, 7, 8)
};

struct Midi1PitchBend : public Midi1ChannelVoice
{
    explicit Midi1PitchBend (const Packet& p)
    : Midi1ChannelVoice (p)
    {
    }
    Midi1PitchBend (MidiGroup theGroup, MidiChannel theChannel, MidiWord theValue)
    : Midi1ChannelVoice (theGroup, UmpValues::ChannelVoice::pitchBend, theChannel)
    {
        value (theValue);
    }

    SCOPE_FIELD (int, lsb, 0, 7, 8)
    SCOPE_FIELD (int, msb, 0, 7, 0)

    /// The raw 14-bit bend value, 0-16383 with 8192 as center.
    int value () const { return (msb () << 7) | lsb (); }
    void value (MidiWord w)
    {
        lsb (w.getLsb ());
        msb (w.getMsb ());
    }

    /// Bend relative to center, -8192 to 8191.
    int userValue () const { return value () - 8192; }
    void userValue (int v) { value (std::clamp (v + 8192, 0, 16383)); }

    /// Bend as a float, -1.0 to just under 1.0.
    float userFloat () const { return static_cast<float> (userValue ()) / 8192.0f; }
    void userFloat (float v)
    {
        userValue (static_cast<int> (std::round (std::clamp (v, -1.0f, 1.0f) * 8192.0f)));
    }
};

} // namespace scope
