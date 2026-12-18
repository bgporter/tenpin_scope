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

#include <JuceHeader.h>

#include <span>

#include "midi/umpConstants.h"
#include "model/displayFormat.h"

namespace scope
{
struct Capture;
struct RecordInfo;
} // namespace scope

/**
 * @brief The value formatting module: every display string for a field value comes from here.
 *
 * Callers say what kind of field they have and pass the typed value and a settings snapshot; they never build
 * value strings themselves. Every field belongs to exactly one kind, and the kind decides which setting applies:
 *
 *  - identifier (status, raw words, manufacturer / sub IDs, device identity, profile IDs, MUID): always hex,
 *    fixed width; ignores every setting.
 *  - data (payload bytes, CI extra and detail bytes, PE body preview): the Data format setting, Hex or Decimal.
 *  - number (group, channel, ids, counts): always plain decimal.
 *  - pitch 7.9 (the attribute value of attribute type 3): the Midi quantity, after the integer unless the Value
 *    format is Midi.
 *  - integer (a note's attribute value, and an attribute type with no name): the Data format setting, never scaled.
 *  - quantity (velocity, controller value, pressure, pitch bend, ...): the Value format setting and precision.
 *  - named (note, controller, enums, device ID): `Name (n)`.
 *
 * Rules:
 *  - Hex is always upper case, for every kind.
 *  - A single hex value is `0x` + digits, padded to the field's width, `(bitWidth + 3) / 4` digits: `0x7F`,
 *    `0x0ABCDEF` (a 28-bit MUID).
 *  - Byte lists and raw words have no prefix: `F0 41 10 42`, `40903C00 7FFF0000`; each byte is 2 digits.
 *  - Decimal byte lists are unpadded, separated by single spaces: `240 65 16 66`.
 *  - A byte list stops at `maxDataBytes` bytes and then says how many it left out: `F0 41 (+6 bytes…)`.
 *  - Named fields read `Name (n)`, with `n` in the radix the spec uses for that field: `Main Volume (7)`,
 *    `C3 (60)`, `Start (0x1)`. A controller with no name shows just its number.
 *  - No asserts on wire data: an unknown value formats as `Reserved (n)`, or `Unknown (n)` for a status.
 *  - Float shows MIN, MID and MAX at a quantity's minimum, centre and maximum, unipolar or bipolar; between them it
 *    is 0..1, or -1..1 for a bipolar quantity.
 *  - A bipolar quantity is centred at 64 in Midi format and 0.00% in Percent.
 */
namespace fmt
{
/// A snapshot of the display settings that change how values are written.
struct Settings
{
    ValueFormatType value { ValueFormatType::Hex };
    DataFormat data { DataFormat::Hex };
    /// Digits after the decimal point for Float, Midi and Percent quantities.
    int precision { 2 };
    OctaveType octave { OctaveType::Yamaha };
    /// The most bytes a byte list shows.
    int maxDataBytes { 32 };
};

/// Whether a quantity's range is 0..max (unipolar) or centred on its midpoint (bipolar, like pitch bend).
enum class Scale
{
    unipolar,
    bipolar
};

/// @name Field kinds
///@{
/// An identifier: `0x` + upper-case hex, `(bitWidth + 3) / 4` digits.
juce::String identifier (uint32_t raw, int bitWidth);
/// A multi-byte identifier (a 3-byte manufacturer ID, a software revision): upper-case hex bytes, no prefix.
juce::String identifierBytes (std::span<const uint8_t> bytes);
/// What stands for the bytes a row leaves out of a byte list: "(+N bytes…)".
juce::String bytesLeftOut (size_t count);
/// A byte list in the Data format, capped at maxDataBytes.
juce::String data (std::span<const uint8_t> bytes, const Settings& settings);
/// Raw UMP words: 8 upper-case hex digits each, no prefix.
juce::String words (std::span<const uint32_t> words);
/// A plain decimal number.
juce::String number (int value);
/// A value nothing is read into (a note's attribute): a plain integer, in hex or decimal as the Data format says.
juce::String integer (uint32_t raw, int bitWidth, const Settings& settings);
/// A note's Pitch 7.9 attribute: the pitch as a note number and its fraction, written as a Midi quantity. In the
/// Midi Value format that is all; otherwise the integer () comes first, `0x7900 (60.50)`.
juce::String pitch79 (uint16_t raw, const Settings& settings);
/// A quantity in the Value format.
juce::String quantity (uint32_t raw, int bitWidth, Scale scale, const Settings& settings);
/// Text bytes (flex data or stream text, up to the first zero byte), in quotes, with any byte outside printable
/// ASCII written as `\xNN`.
juce::String text (std::span<const uint8_t> bytes);
/// A yes / no flag.
juce::String flag (bool value);
///@}

/// @name Named fields
///@{
/// `C3 (60)`, its octave number set by the octave convention.
juce::String note (int number, OctaveType octave);
/// `Main Volume (7)`; a controller with no name is just its number.
juce::String controller (int number);
/// A MIDI 2.0 note attribute type: `Pitch 7.9 (3)`; one the spec gives no name is just its integer ().
juce::String noteAttribute (int type, const Settings& settings);
/// A sysex packet's status: `Start (0x1)`.
juce::String sysexStatus (SysexStatus status);
/// A flex data or stream text packet's format, which uses the same four values as a sysex status.
juce::String textFormat (int format);
/// A MIDI Time Code quarter frame's message type: `Seconds LSB (2)`.
juce::String mtcType (MtcMessageType type);
/// A key signature: `2 sharps (+2)`.
juce::String keySignature (int sharpsFlats);
/// A tonic or bass note letter with its accidental: `C#`.
juce::String tonic (int note, int sharpsFlats);
/// A chord type: `Minor 7th`.
juce::String chordType (ChordType type);
/// A chord alteration: `raise 5`.
juce::String alteration (AlterationType type, int degree);
/// A stream configuration protocol: `MIDI 2.0 (0x02)`.
juce::String protocol (int protocol);
/// A function block's direction: `Output (2)`.
juce::String direction (int direction);
/// A MIDI-CI device ID: `ch 3 (0x02)`, `group (0x7E)`, `function block (0x7F)`.
juce::String deviceId (int deviceId);
/// A MIDI-CI MUID: `broadcast`, or a 28-bit identifier.
juce::String muid (int muid);
/// A sysex manufacturer ID: `0x41`, or the three bytes `00 21 09` when the first byte is zero.
juce::String manufacturerId (int byte0, int byte1, int byte2);
///@}

/**
 * @brief Formats a time value in seconds as a compact string, expanding the number of displayed fields only as
 * needed: s.mmm / ss.mmm / M:ss.mmm / MM:ss.mmm / H:ss.mmm / HH:ss.mmm
 */
juce::String time (double seconds);

/// An arrow for the record's direction (\u2190 received, \u2192 sent), then the name of the endpoint it came from or went to.
juce::String endpoint (const scope::Capture& capture, const scope::RecordInfo& record);
} // namespace fmt
