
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

#include <cstdint>

#include "midi/packet.h"
#include "midi/midiTypes.h"

namespace scope
{

/// UMP message type 0x4: MIDI 2.0 channel voice messages.
struct Midi2ChannelVoice : public Packet
{
    explicit Midi2ChannelVoice (const Packet& p)
    : Packet (p)
    {
    }

    Midi2ChannelVoice (MidiGroup theGroup, MidiNibble theStatus, MidiChannel theChannel)
    {
        messageType (MessageTypes::midi2ChannelVoice);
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

/// Adds float access to a 32-bit unsigned \c value field (0.0 to 1.0).
#define SCOPE_UNIPOLAR_VALUE                                                                         \
    SCOPE_FIELD (uint32_t, value, 1, 32, 0)                                                         \
    float valueFloat () const { return MidiUnipolarFloat::fromUint32 (value ()); }                \
    void valueFloat (MidiUnipolarFloat v) { value (v.toUint32 ()); }

/// Adds float access to a 32-bit signed \c value field (-1.0 to 1.0).
#define SCOPE_BIPOLAR_VALUE                                                                          \
    SCOPE_FIELD (int32_t, value, 1, 32, 0)                                                          \
    float valueFloat () const { return MidiBipolarFloat::fromInt32 (value ()); }                  \
    void valueFloat (MidiBipolarFloat v) { value (v.toInt32 ()); }

/// Per-note controllers: registered (status 0x0) and assignable (status 0x1).
struct Midi2PerNote : public Midi2ChannelVoice
{
    explicit Midi2PerNote (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2PerNote (MidiGroup theGroup, MidiNibble theStatus, MidiChannel theChannel, MidiByte theNote,
                  uint8_t theController, uint32_t theValue)
    : Midi2ChannelVoice (theGroup, theStatus, theChannel)
    {
        note (theNote);
        controller (theController);
        value (theValue);
    }

    SCOPE_FIELD (int, note, 0, 8, 8)
    SCOPE_FIELD (int, controller, 0, 8, 0)
    SCOPE_UNIPOLAR_VALUE
};

struct Midi2RegisteredPerNoteController : public Midi2PerNote
{
    explicit Midi2RegisteredPerNoteController (const Packet& p)
    : Midi2PerNote (p)
    {
    }
    Midi2RegisteredPerNoteController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, uint8_t theController,
          uint32_t theValue)
    : Midi2PerNote (theGroup, UmpValues::ChannelVoice::registeredPerNoteController, theChannel, theNote, theController, theValue)
    {
    }
    Midi2RegisteredPerNoteController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, uint8_t theController,
          MidiUnipolarFloat theValue)
    : Midi2RegisteredPerNoteController (theGroup, theChannel, theNote, theController, theValue.toUint32 ())
    {
    }
};

struct Midi2AssignablePerNoteController : public Midi2PerNote
{
    explicit Midi2AssignablePerNoteController (const Packet& p)
    : Midi2PerNote (p)
    {
    }
    Midi2AssignablePerNoteController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, uint8_t theController,
          uint32_t theValue)
    : Midi2PerNote (theGroup, UmpValues::ChannelVoice::assignablePerNoteController, theChannel, theNote, theController, theValue)
    {
    }
    Midi2AssignablePerNoteController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, uint8_t theController,
          MidiUnipolarFloat theValue)
    : Midi2AssignablePerNoteController (theGroup, theChannel, theNote, theController, theValue.toUint32 ())
    {
    }
};

struct Midi2PerNotePitchBend : public Midi2ChannelVoice
{
    explicit Midi2PerNotePitchBend (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2PerNotePitchBend (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, int32_t theValue)
    : Midi2ChannelVoice (theGroup, UmpValues::ChannelVoice::perNotePitchBend, theChannel)
    {
        note (theNote);
        value (theValue);
    }
    Midi2PerNotePitchBend (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, MidiBipolarFloat theValue)
    : Midi2PerNotePitchBend (theGroup, theChannel, theNote, theValue.toInt32 ())
    {
    }

    SCOPE_FIELD (int, note, 0, 8, 8)
    SCOPE_BIPOLAR_VALUE
};

struct Midi2ControlChange : public Midi2ChannelVoice
{
    explicit Midi2ControlChange (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2ControlChange (MidiGroup theGroup, MidiChannel theChannel, MidiByte theController, uint32_t theValue)
    : Midi2ChannelVoice (theGroup, UmpValues::ChannelVoice::controlChange, theChannel)
    {
        controller (theController);
        value (theValue);
    }
    Midi2ControlChange (MidiGroup theGroup, MidiChannel theChannel, MidiByte theController, MidiUnipolarFloat theValue)
    : Midi2ControlChange (theGroup, theChannel, theController, theValue.toUint32 ())
    {
    }

    SCOPE_FIELD (int, controller, 0, 8, 8)
    SCOPE_UNIPOLAR_VALUE
};

struct Midi2ProgramChange : public Midi2ChannelVoice
{
    explicit Midi2ProgramChange (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    /// Program change with a bank select.
    Midi2ProgramChange (MidiGroup theGroup, MidiChannel theChannel, MidiWord theBank, MidiByte theProgram)
    : Midi2ChannelVoice (theGroup, UmpValues::ChannelVoice::programChange, theChannel)
    {
        bankValid (true);
        bank (theBank);
        program (theProgram);
    }
    /// Program change without a bank select.
    Midi2ProgramChange (MidiGroup theGroup, MidiChannel theChannel, MidiByte theProgram)
    : Midi2ChannelVoice (theGroup, UmpValues::ChannelVoice::programChange, theChannel)
    {
        program (theProgram);
    }

    SCOPE_FIELD (bool, bankValid, 0, 1, 0)
    SCOPE_FIELD (int, program, 1, 7, 24)
    SCOPE_FIELD (int, bankMsb, 1, 7, 8)
    SCOPE_FIELD (int, bankLsb, 1, 7, 0)

    int bank () const { return (bankMsb () << 7) | bankLsb (); }
    void bank (MidiWord w)
    {
        bankMsb (w.getMsb ());
        bankLsb (w.getLsb ());
    }
};

struct Midi2PerNoteManagement : public Midi2ChannelVoice
{
    explicit Midi2PerNoteManagement (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2PerNoteManagement (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, bool theDetach,
                            bool theReset)
    : Midi2ChannelVoice (theGroup, UmpValues::ChannelVoice::perNoteManagement, theChannel)
    {
        note (theNote);
        detach (theDetach);
        reset (theReset);
    }

    SCOPE_FIELD (int, note, 0, 8, 8)
    SCOPE_FIELD (bool, detach, 0, 1, 1)
    SCOPE_FIELD (bool, reset, 0, 1, 0)
};

struct Midi2PolyPressure : public Midi2ChannelVoice
{
    explicit Midi2PolyPressure (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2PolyPressure (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, uint32_t theValue)
    : Midi2ChannelVoice (theGroup, UmpValues::ChannelVoice::polyPressure, theChannel)
    {
        note (theNote);
        value (theValue);
    }
    Midi2PolyPressure (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, MidiUnipolarFloat theValue)
    : Midi2PolyPressure (theGroup, theChannel, theNote, theValue.toUint32 ())
    {
    }

    SCOPE_FIELD (int, note, 0, 8, 8)
    SCOPE_UNIPOLAR_VALUE
};

struct Midi2ChannelPressure : public Midi2ChannelVoice
{
    explicit Midi2ChannelPressure (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2ChannelPressure (MidiGroup theGroup, MidiChannel theChannel, uint32_t theValue)
    : Midi2ChannelVoice (theGroup, UmpValues::ChannelVoice::channelPressure, theChannel)
    {
        value (theValue);
    }
    Midi2ChannelPressure (MidiGroup theGroup, MidiChannel theChannel, MidiUnipolarFloat theValue)
    : Midi2ChannelPressure (theGroup, theChannel, theValue.toUint32 ())
    {
    }

    SCOPE_UNIPOLAR_VALUE
};

struct Midi2PitchBend : public Midi2ChannelVoice
{
    explicit Midi2PitchBend (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2PitchBend (MidiGroup theGroup, MidiChannel theChannel, int32_t theValue)
    : Midi2ChannelVoice (theGroup, UmpValues::ChannelVoice::pitchBend, theChannel)
    {
        value (theValue);
    }
    Midi2PitchBend (MidiGroup theGroup, MidiChannel theChannel, MidiBipolarFloat theValue)
    : Midi2PitchBend (theGroup, theChannel, theValue.toInt32 ())
    {
    }

    SCOPE_BIPOLAR_VALUE
};

/// Registered/assignable controllers (RPN/NRPN), status 0x2 and 0x3.
struct Midi2Controller : public Midi2ChannelVoice
{
    explicit Midi2Controller (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2Controller (MidiGroup theGroup, MidiNibble theStatus, MidiChannel theChannel, MidiByte theBank,
            uint8_t theController, uint32_t theValue)
    : Midi2ChannelVoice (theGroup, theStatus, theChannel)
    {
        bank (theBank);
        controller (theController);
        value (theValue);
    }

    SCOPE_FIELD (int, bank, 0, 8, 8)
    SCOPE_FIELD (int, controller, 0, 8, 0)
    SCOPE_UNIPOLAR_VALUE
};

struct Midi2RegisteredController : public Midi2Controller
{
    explicit Midi2RegisteredController (const Packet& p)
    : Midi2Controller (p)
    {
    }
    Midi2RegisteredController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theBank, uint8_t theController,
          uint32_t theValue)
    : Midi2Controller (theGroup, UmpValues::ChannelVoice::registeredController, theChannel, theBank, theController, theValue)
    {
    }
    Midi2RegisteredController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theBank, uint8_t theController,
          MidiUnipolarFloat theValue)
    : Midi2RegisteredController (theGroup, theChannel, theBank, theController, theValue.toUint32 ())
    {
    }
};

struct Midi2AssignableController : public Midi2Controller
{
    explicit Midi2AssignableController (const Packet& p)
    : Midi2Controller (p)
    {
    }
    Midi2AssignableController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theBank, uint8_t theController,
          uint32_t theValue)
    : Midi2Controller (theGroup, UmpValues::ChannelVoice::assignableController, theChannel, theBank, theController, theValue)
    {
    }
    Midi2AssignableController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theBank, uint8_t theController,
          MidiUnipolarFloat theValue)
    : Midi2AssignableController (theGroup, theChannel, theBank, theController, theValue.toUint32 ())
    {
    }
};

/// Relative registered/assignable controllers, status 0x4 and 0x5.
struct Midi2RelativeController : public Midi2ChannelVoice
{
    explicit Midi2RelativeController (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2RelativeController (MidiGroup theGroup, MidiNibble theStatus, MidiChannel theChannel, MidiByte theBank,
            uint8_t theController, int32_t theValue)
    : Midi2ChannelVoice (theGroup, theStatus, theChannel)
    {
        bank (theBank);
        controller (theController);
        value (theValue);
    }

    SCOPE_FIELD (int, bank, 0, 8, 8)
    SCOPE_FIELD (int, controller, 0, 8, 0)
    SCOPE_BIPOLAR_VALUE
};

struct Midi2RelativeRegisteredController : public Midi2RelativeController
{
    explicit Midi2RelativeRegisteredController (const Packet& p)
    : Midi2RelativeController (p)
    {
    }
    Midi2RelativeRegisteredController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theBank, uint8_t theController,
          int32_t theValue)
    : Midi2RelativeController (theGroup, UmpValues::ChannelVoice::relativeRegisteredController, theChannel, theBank, theController, theValue)
    {
    }
    Midi2RelativeRegisteredController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theBank, uint8_t theController,
          MidiBipolarFloat theValue)
    : Midi2RelativeRegisteredController (theGroup, theChannel, theBank, theController, theValue.toInt32 ())
    {
    }
};

struct Midi2RelativeAssignableController : public Midi2RelativeController
{
    explicit Midi2RelativeAssignableController (const Packet& p)
    : Midi2RelativeController (p)
    {
    }
    Midi2RelativeAssignableController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theBank, uint8_t theController,
          int32_t theValue)
    : Midi2RelativeController (theGroup, UmpValues::ChannelVoice::relativeAssignableController, theChannel, theBank, theController, theValue)
    {
    }
    Midi2RelativeAssignableController (MidiGroup theGroup, MidiChannel theChannel, MidiByte theBank, uint8_t theController,
          MidiBipolarFloat theValue)
    : Midi2RelativeAssignableController (theGroup, theChannel, theBank, theController, theValue.toInt32 ())
    {
    }
};

struct Midi2Note : public Midi2ChannelVoice
{
    explicit Midi2Note (const Packet& p)
    : Midi2ChannelVoice (p)
    {
    }
    Midi2Note (MidiGroup theGroup, MidiNibble theStatus, MidiChannel theChannel, MidiByte theNote,
               uint16_t theVelocity)
    : Midi2ChannelVoice (theGroup, theStatus, theChannel)
    {
        note (theNote);
        velocity (theVelocity);
    }

    SCOPE_FIELD (int, note, 0, 8, 8)
    SCOPE_FIELD (int, attributeType, 0, 8, 0)
    SCOPE_FIELD (int, velocity, 1, 16, 16)
    SCOPE_FIELD (int, attributeValue, 1, 16, 0)

    float velocityFloat () const { return static_cast<float> (velocity ()) / 65535.0f; }
    void velocityFloat (MidiUnipolarFloat v) { velocity (v.toUint16 ()); }
};

struct Midi2NoteOff : public Midi2Note
{
    explicit Midi2NoteOff (const Packet& p)
    : Midi2Note (p)
    {
    }
    Midi2NoteOff (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, uint16_t theVelocity)
    : Midi2Note (theGroup, UmpValues::ChannelVoice::noteOff, theChannel, theNote, theVelocity)
    {
    }
    Midi2NoteOff (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, MidiUnipolarFloat theVelocity)
    : Midi2NoteOff (theGroup, theChannel, theNote, theVelocity.toUint16 ())
    {
    }
};

struct Midi2NoteOn : public Midi2Note
{
    explicit Midi2NoteOn (const Packet& p)
    : Midi2Note (p)
    {
    }
    Midi2NoteOn (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, uint16_t theVelocity)
    : Midi2Note (theGroup, UmpValues::ChannelVoice::noteOn, theChannel, theNote, theVelocity)
    {
    }
    Midi2NoteOn (MidiGroup theGroup, MidiChannel theChannel, MidiByte theNote, MidiUnipolarFloat theVelocity)
    : Midi2NoteOn (theGroup, theChannel, theNote, theVelocity.toUint16 ())
    {
    }
};

#undef SCOPE_UNIPOLAR_VALUE
#undef SCOPE_BIPOLAR_VALUE

} // namespace scope
