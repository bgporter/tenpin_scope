// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "valueFormat.h"

#include "midi/capture/capture.h"
#include "midi/ci/ciMessage.h"
#include "midi/ci/ciParser.h"
#include "midi/ump/sysex8.h"

#include <array>
#include <limits>
#include <string>
#include <vector>

namespace
{

const std::vector<std::string> controllerNames = {
    "Bank Select",           // 0
    "Modulation Wheel",      // 1
    "Breath Controller",     // 2
    "",                      // 3 (Undefined)
    "Foot Controller",       // 4
    "Portamento Time",       // 5
    "Data Entry MSB",        // 6
    "Main Volume",           // 7
    "Balance",               // 8
    "",                      // 9 (Undefined)
    "Pan",                   // 10
    "Expression",            // 11
    "Effect Control 1",      // 12
    "Effect Control 2",      // 13
    "",                      // 14
    "",                      // 15 (Undefined)
    "General Purpose 1",     // 16
    "General Purpose 2",     // 17
    "General Purpose 3",     // 18
    "General Purpose 4",     // 19
    "",                      // 20
    "",                      // 21
    "",                      // 22
    "",                      // 23 (Undefined)
    "",                      // 24
    "",                      // 25
    "",                      // 26
    "",                      // 27 (Undefined)
    "",                      // 28
    "",                      // 29
    "",                      // 30
    "",                      // 31 (Undefined)
    "Bank Select LSB",       // 32
    "Modulation Wheel LSB",  // 33
    "Breath Controller LSB", // 34
    "",                     // 35 (undefined)
    "Foot Controller LSB",   // 36
    "Portamento Time LSB",   // 37
    "Data Entry LSB",        // 38
    "Main Volume LSB",       // 39
    "Balance LSB",           // 40
    "",                     // 41 (undefined)
    "Pan LSB",               // 42
    "Expression LSB",        // 43
    "Effect Control 1 LSB",  // 44
    "Effect Control 2 LSB",  // 45
    "",                     // 46 (undefined)
    "",                     // 47 (undefined)
    "General Purpose 1 LSB", // 48
    "General Purpose 2 LSB", // 49
    "General Purpose 3 LSB", // 50
    "General Purpose 4 LSB", // 51
    "",                     // 52 (undefined)
    "",                     // 53 (undefined)
    "",                     // 54 (undefined)
    "",                     // 55 (undefined)
    "",                     // 56 (undefined)
    "",                     // 57 (undefined)
    "",                     // 58 (undefined)
    "",                     // 59 (undefined)
    "",                     // 60 (undefined)
    "",                     // 61 (undefined)
    "",                     // 62 (undefined)
    "",                     // 63 (undefined)
    "Sustain Pedal",         // 64
    "Portamento",            // 65
    "Sostenuto",             // 66
    "Soft Pedal",            // 67
    "Legato Footswitch",     // 68
    "Hold 2",                // 69
    "Sound Variation",       // 70
    "Resonance",             // 71
    "Release Time",          // 72
    "Attack Time",           // 73
    "Brightness",            // 74
    "Sound Controller 6",    // 75
    "Sound Controller 7",    // 76
    "Sound Controller 8",    // 77
    "Sound Controller 9",    // 78
    "Sound Controller 10",   // 79
    "General Purpose 5",     // 80
    "General Purpose 6",     // 81
    "General Purpose 7",     // 82
    "General Purpose 8",     // 83
    "Portamento Control",    // 84
    "",                      // 85
    "",                      // 86
    "",                      // 87
    "High Resolution Velocity Prefix", // 88
    "",                      // 89
    "",                      // 90 (Undefined)
    "Effects 1 Depth",       // 91 (Reverb)
    "Effects 2 Depth",       // 92 (Tremolo)
    "Effects 3 Depth",       // 93 (Chorus)
    "Effects 4 Depth",       // 94 (Detune)
    "Effects 5 Depth",       // 95 (Phaser)
    "Data Increment",        // 96
    "Data Decrement",        // 97
    "NRPN LSB",              // 98
    "NRPN MSB",              // 99
    "RPN LSB",               // 100
    "RPN MSB",               // 101
    "",                      // 102
    "",                      // 103
    "",                      // 104
    "",                      // 105
    "",                      // 106
    "",                      // 107
    "",                      // 108
    "",                      // 109
    "",                      // 110
    "",                      // 111
    "",                      // 112
    "",                      // 113
    "",                      // 114
    "",                      // 115
    "",                      // 116
    "",                      // 117
    "",                      // 118
    "",                      // 119 (Undefined)
    "All Sound Off",         // 120
    "Reset All Controllers", // 121
    "Local Control",         // 122
    "All Notes Off",         // 123
    "Omni Mode Off",         // 124
    "Omni Mode On",          // 125
    "Mono Mode On",          // 126
    "Poly Mode On"           // 127
};

const std::array<juce::String, 12> noteNames = {
    "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

} // namespace

namespace fmt
{
namespace
{
juce::String hexDigits (uint64_t value, int digits)
{
    return juce::String::toHexString (static_cast<juce::int64> (value)).toUpperCase ().paddedLeft ('0', digits);
}

juce::String fixed (double value, int precision)
{
    return juce::String (value, std::max (0, precision));
}
} // namespace

juce::String identifier (uint32_t raw, int bitWidth)
{
    return "0x" + hexDigits (raw, (std::clamp (bitWidth, 1, 32) + 3) / 4);
}

juce::String identifierBytes (std::span<const uint8_t> bytes)
{
    juce::StringArray parts;
    for (const auto b : bytes)
        parts.add (hexDigits (b, 2));
    return parts.joinIntoString (" ");
}

juce::String bytesLeftOut (size_t count)
{
    return "(+" + juce::String (static_cast<juce::int64> (count)) + juce::String::fromUTF8 (" bytes\u2026)");
}

juce::String data (std::span<const uint8_t> bytes, const Settings& settings)
{
    const auto shown = std::min (bytes.size (), static_cast<size_t> (std::max (0, settings.maxDataBytes)));
    juce::StringArray parts;
    for (size_t i = 0; i < shown; ++i)
        parts.add (settings.data == DataFormat::Decimal ? juce::String (bytes[i]) : hexDigits (bytes[i], 2));
    if (bytes.size () > shown)
        parts.add (bytesLeftOut (bytes.size () - shown));
    return parts.joinIntoString (" ");
}

juce::String words (std::span<const uint32_t> words)
{
    juce::StringArray parts;
    for (const auto w : words)
        parts.add (hexDigits (w, 8));
    return parts.joinIntoString (" ");
}

juce::String number (int value)
{
    return juce::String (value);
}

juce::String text (std::span<const uint8_t> bytes)
{
    juce::String out { "\"" };
    for (const auto b : bytes)
    {
        if (b == 0)
            break;
        if (b >= 0x20 && b <= 0x7E)
            out += juce::String::charToString (static_cast<juce::juce_wchar> (b));
        else
            out += "\\x" + hexDigits (b, 2);
    }
    return out + "\"";
}

juce::String flag (bool value)
{
    return value ? "Y" : "N";
}

namespace
{
juce::String named (const juce::String& name, const juce::String& n)
{
    return name + " (" + n + ")";
}

juce::String reserved (int n)
{
    return named ("Reserved", juce::String (n));
}

juce::String reservedHex (int n, int bitWidth)
{
    return named ("Reserved", identifier (static_cast<uint32_t> (n), bitWidth));
}

/// The four statuses a sysex packet and a text packet share.
juce::String fourStatus (int status)
{
    static const char* const names[] { "Complete", "Start", "Continue", "End" };
    const auto n = identifier (static_cast<uint32_t> (status), 4);
    if (status >= 0 && status < 4)
        return named (names[status], n);
    return named ("Unknown", n);
}
} // namespace

juce::String note (int number, OctaveType octave)
{
    if (number < 0 || number > 127)
        return reserved (number);
    const int octaveNumber = number / 12 - (octave == OctaveType::Yamaha ? 2 : 1);
    return named (noteNames[static_cast<size_t> (number % 12)] + juce::String (octaveNumber), juce::String (number));
}

juce::String controller (int number)
{
    if (number < 0 || number > 127)
        return reserved (number);
    const auto& name = controllerNames[static_cast<size_t> (number)];
    if (name.empty ())
        return juce::String (number);
    return named (name, juce::String (number));
}

juce::String registeredController (int bank, int number)
{
    // M1 (table IIIa) names 0-4 of bank 0, GM2 (3.4) names 5 and the MPE specification 6
    static const char* const names[] { "Pitch Bend Sensitivity", "Fine Tuning",            "Coarse Tuning",
                                       "Tuning Program Select",  "Tuning Bank Select",     "Modulation Depth Range",
                                       "MPE Configuration" };
    if (bank == 0 && number >= 0 && number < static_cast<int> (std::size (names)))
        return named (names[number], juce::String (number));
    return juce::String (number);
}

juce::String registeredPerNoteController (int number)
{
    // M2-104 table 22
    const auto name = [number] () -> const char*
    {
        switch (number)
        {
            case 1: return "Modulation";
            case 2: return "Breath";
            case 3: return "Pitch 7.25";
            case 7: return "Volume";
            case 8: return "Balance";
            case 10: return "Pan";
            case 11: return "Expression";
            case 70: return "Sound Variation";
            case 71: return "Timbre/Harmonic Intensity";
            case 72: return "Release Time";
            case 73: return "Attack Time";
            case 74: return "Brightness";
            case 75: return "Decay Time";
            case 76: return "Vibrato Rate";
            case 77: return "Vibrato Depth";
            case 78: return "Vibrato Delay";
            case 79: return "Sound Controller 10";
            case 91: return "Effects 1 Depth";
            case 92: return "Effects 2 Depth";
            case 93: return "Effects 3 Depth";
            case 94: return "Effects 4 Depth";
            case 95: return "Effects 5 Depth";
            default: return nullptr;
        }
    }();
    return name != nullptr ? named (name, juce::String (number)) : juce::String (number);
}

juce::String noteAttribute (int type, const Settings& settings)
{
    static const char* const names[] { "None", "Mfr Specific", "Profile Specific", "Pitch 7.9" };
    if (type >= 0 && type < 4)
        return named (names[type], juce::String (type));
    return integer (static_cast<uint32_t> (type), 8, settings);
}

juce::String sysexStatus (SysexStatus status)
{
    return fourStatus (static_cast<int> (status));
}

juce::String textFormat (int format)
{
    return fourStatus (format);
}

juce::String mtcType (MtcMessageType type)
{
    static const char* const names[] { "Frame LSB",   "Frame MSB",   "Seconds LSB", "Seconds MSB",
                                       "Minutes LSB", "Minutes MSB", "Hours LSB",   "Hours/Type MSB" };
    const int n = static_cast<int> (type);
    if (n >= 0 && n < 8)
        return named (names[n], juce::String (n));
    return reserved (n);
}

juce::String keySignature (int sharpsFlats)
{
    if (sharpsFlats == -8)
        return named ("Unknown", "-8");
    if (sharpsFlats < -7 || sharpsFlats > 7)
        return reserved (sharpsFlats);
    if (sharpsFlats == 0)
        return named ("No accidentals", "0");
    const int count = std::abs (sharpsFlats);
    const auto name = juce::String (count) + (sharpsFlats > 0 ? " sharp" : " flat") + (count == 1 ? "" : "s");
    return named (name, (sharpsFlats > 0 ? "+" : "") + juce::String (sharpsFlats));
}

juce::String tonic (int note, int sharpsFlats)
{
    static const char* const letters[] { "unknown", "A", "B", "C", "D", "E", "F", "G" };
    if (note < 0 || note > 7)
        return reserved (note);
    juce::String accidental;
    switch (sharpsFlats)
    {
        case -2: accidental = "bb"; break;
        case -1: accidental = "b"; break;
        case 1: accidental = "#"; break;
        case 2: accidental = "x"; break;
        default: break;
    }
    return letters[note] + accidental;
}

juce::String keyTonic (int note, int sharpsFlats)
{
    // the letters in the order a key signature sharpens them; it flattens them in the reverse order
    static const juce::String sharpened { "FCGDAEB" };
    const auto letter = tonic (note, 0);
    const int place   = letter.length () == 1 ? sharpened.indexOf (letter) : -1;
    // -8 is a key signature that is unknown or not a standard one
    if (place < 0 || sharpsFlats < -7 || sharpsFlats > 7)
        return letter;
    if (sharpsFlats > 0 && place < sharpsFlats)
        return tonic (note, 1);
    if (sharpsFlats < 0 && 6 - place < -sharpsFlats)
        return tonic (note, -1);
    return letter;
}

juce::String timeSignature (int numerator, int denominatorPower)
{
    const auto top = juce::String (numerator) + "/";
    if (denominatorPower == 0)
        return top + "? (non-standard)";
    // a byte can hold a power far past any note there is
    if (denominatorPower > 30)
        return top + "2^" + juce::String (denominatorPower);
    return top + juce::String (1 << denominatorPower);
}

juce::String chordType (ChordType type)
{
    switch (type)
    {
        case ChordType::noChord: return "No Chord";
        case ChordType::major: return "Major";
        case ChordType::major6th: return "Major 6th";
        case ChordType::major7th: return "Major 7th";
        case ChordType::major9th: return "Major 9th";
        case ChordType::major11th: return "Major 11th";
        case ChordType::major13th: return "Major 13th";
        case ChordType::minor: return "Minor";
        case ChordType::minor6th: return "Minor 6th";
        case ChordType::minor7th: return "Minor 7th";
        case ChordType::minor9th: return "Minor 9th";
        case ChordType::minor11th: return "Minor 11th";
        case ChordType::minor13th: return "Minor 13th";
        case ChordType::dominant: return "Dominant";
        case ChordType::dominant9th: return "Dominant 9th";
        case ChordType::dominant11th: return "Dominant 11th";
        case ChordType::dominant13th: return "Dominant 13th";
        case ChordType::augmented: return "Augmented";
        case ChordType::augmented7th: return "Augmented 7th";
        case ChordType::diminished: return "Diminished";
        case ChordType::diminished7th: return "Diminished 7th";
        case ChordType::halfDiminished: return "Half Dim.";
        case ChordType::majorMinor: return "Major-Minor";
        case ChordType::pedal: return "Pedal";
        case ChordType::power: return "Power";
        case ChordType::suspended2nd: return "Sus2";
        case ChordType::suspended4th: return "Sus4";
        case ChordType::sevenSuspended4th: return "7Sus4";
    }
    return reservedHex (static_cast<int> (type), 8);
}

juce::String alteration (AlterationType type, int degree)
{
    switch (type)
    {
        case AlterationType::none: return {};
        case AlterationType::add: return "add " + juce::String (degree);
        case AlterationType::subtract: return "sub " + juce::String (degree);
        case AlterationType::raise: return "raise " + juce::String (degree);
        case AlterationType::lower: return "lower " + juce::String (degree);
    }
    return reserved (static_cast<int> (type));
}

juce::String protocol (int protocol)
{
    const auto n = identifier (static_cast<uint32_t> (protocol), 8);
    if (protocol == 1)
        return named ("MIDI 1.0", n);
    if (protocol == 2)
        return named ("MIDI 2.0", n);
    return named ("Reserved", n);
}

juce::String direction (int direction)
{
    static const char* const names[] { "Reserved", "Input", "Output", "Bidirectional" };
    if (direction >= 0 && direction < 4)
        return named (names[direction], juce::String (direction));
    return reserved (direction);
}

juce::String uiHint (int hint)
{
    static const char* const names[] { "unknown", "receiver", "sender", "sender and receiver" };
    return hint >= 0 && hint < 4 ? named (names[hint], juce::String (hint)) : reserved (hint);
}

juce::String midi1Port (int value)
{
    static const char* const names[] { "no", "yes", "yes, 31.25 kbps" };
    return value >= 0 && value < 3 ? named (names[value], juce::String (value)) : reserved (value);
}

juce::String ciVersion (int version)
{
    static const char* const names[] { "none", "1.1", "1.2" };
    return version >= 0 && version < 3 ? named (names[version], juce::String (version)) : juce::String (version);
}

juce::String ciMessageType (int subId)
{
    const auto n     = identifier (static_cast<uint32_t> (subId), 7);
    const auto* name = scope::ciTypeName (subId);
    return named (name != nullptr ? name : "Unknown", n);
}

juce::String ackStatus (int status)
{
    const auto n = identifier (static_cast<uint32_t> (status), 7);
    switch (status)
    {
        case scope::CiAckStatus::ack: return named ("ACK", n);
        case scope::CiAckStatus::timeout: return named ("Timeout wait", n);
        case scope::CiAckStatus::flowControl: return named ("Flow control: send next chunks", n);
        default: return named ("Unknown", n);
    }
}

juce::String nakStatus (int status, int statusData)
{
    const auto n = identifier (static_cast<uint32_t> (status), 7);
    switch (status)
    {
        case scope::CiNakStatus::nak: return named ("NAK", n);
        case scope::CiNakStatus::messageNotSupported: return named ("MIDI-CI message not supported", n);
        case scope::CiNakStatus::versionNotSupported: return named ("MIDI-CI version not supported", n);
        case scope::CiNakStatus::channelNotInUse: return named ("Channel/Group/Function Block not in use", n);
        case scope::CiNakStatus::profileNotSupported: return named ("Profile not supported", n);
        case scope::CiNakStatus::flowControlResend: return named ("Flow control: resend the most recent chunk", n);
        case scope::CiNakStatus::responderTerminates:
            return named (statusData == 0   ? "Responder terminates transaction"
                          : statusData == 1 ? "Initiator terminates transaction"
                                            : "Transaction terminated",
                          n);
        case scope::CiNakStatus::chunksOutOfSequence: return named ("Chunks are out of sequence", n);
        case scope::CiNakStatus::retryError: return named ("Error occurred, please retry", n);
        case scope::CiNakStatus::malformed: return named ("Message was malformed", n);
        case scope::CiNakStatus::timeout: return named ("Timeout has occurred", n);
        case scope::CiNakStatus::busy: return named ("Busy, try again", n);
        default: return named ("Unknown", n);
    }
}

juce::String ciEndpointStatus (int status)
{
    return status == 0 ? named ("product instance ID", identifier (0, 7)) : reservedHex (status, 7);
}

juce::String deviceId (int deviceId)
{
    const auto n = identifier (static_cast<uint32_t> (deviceId), 7);
    if (deviceId == scope::CiDeviceId::functionBlock)
        return named ("function block", n);
    if (deviceId == scope::CiDeviceId::group)
        return named ("group", n);
    if (deviceId >= 0 && deviceId <= 0x0F)
        return named ("ch " + juce::String (deviceId + 1), n);
    return named ("Reserved", n);
}

juce::String manufacturerId (int byte0, int byte1, int byte2)
{
    if (byte0 != 0)
        return identifier (static_cast<uint32_t> (byte0), 7);
    const uint8_t bytes[] { 0, static_cast<uint8_t> (byte1), static_cast<uint8_t> (byte2) };
    return identifierBytes (bytes);
}

juce::String manufacturerId16 (int packed)
{
    const auto [byte0, byte1, byte2] = scope::mdsFormatToMfrId (packed);
    // 0 is reserved, and a value with other bits set does not come back the same
    if (packed == 0 || scope::mfrIdToMdsFormat (byte0, byte1, byte2) != packed)
        return reservedHex (packed, 16);
    return manufacturerId (byte0, byte1, byte2);
}

juce::String muid (int muid)
{
    if (muid == scope::ciBroadcastMuid)
        return "broadcast";
    return identifier (static_cast<uint32_t> (muid), 28);
}

juce::String integer (uint32_t raw, int bitWidth, const Settings& settings)
{
    return settings.data == DataFormat::Hex ? identifier (raw, bitWidth) : juce::String (static_cast<juce::int64> (raw));
}

juce::String jrTicks (int ticks)
{
    return named (juce::String (ticks), fixed (ticks * 1000.0 / 31250.0, 3) + " ms");
}

juce::String chunkOf (int number, int total)
{
    return juce::String (number) + " of " + (total == 0 ? juce::String ("?") : juce::String (total));
}

juce::String ciWait (int statusData)
{
    return named (juce::String (statusData), juce::String (statusData * 100) + " ms");
}

juce::String relative (int32_t change, const Settings& settings)
{
    const auto size     = static_cast<uint32_t> (std::abs (static_cast<int64_t> (change)));
    const auto sign     = juce::String (change < 0 ? "-" : change > 0 ? "+" : "");
    const auto fraction = static_cast<double> (size) / static_cast<double> (std::numeric_limits<uint32_t>::max ());
    switch (settings.value)
    {
        case ValueFormatType::Hex: return sign + identifier (size, 32);
        case ValueFormatType::Float: return sign + fixed (fraction, settings.precision);
        case ValueFormatType::Percent: return sign + fixed (fraction * 100.0, settings.precision) + "%";
        case ValueFormatType::Midi: return sign + quantity (size, 32, Scale::unipolar, settings);
        case ValueFormatType::Decimal: break;
    }
    return sign + juce::String (static_cast<juce::int64> (size));
}

juce::String pitch79 (uint16_t raw, const Settings& settings)
{
    auto asMidi  = settings;
    asMidi.value = ValueFormatType::Midi;
    // 7 bits of note number and 9 of fraction, which is how a 16-bit Midi quantity splits
    const auto pitch = quantity (raw, 16, Scale::unipolar, asMidi);
    if (settings.value == ValueFormatType::Midi)
        return pitch;
    return integer (raw, 16, settings) + " (" + pitch + ")";
}

juce::String quantity (uint32_t raw, int bitWidth, Scale scale, const Settings& settings)
{
    bitWidth              = std::clamp (bitWidth, 1, 32);
    const uint64_t maxVal = (uint64_t { 1 } << bitWidth) - 1;
    const uint64_t centre = uint64_t { 1 } << (bitWidth - 1);
    const uint64_t value  = std::min<uint64_t> (raw, maxVal);

    // 0..1 for a unipolar value; -1..1 for a bipolar one, with the centre exactly 0
    const auto normalised = [&] () -> double
    {
        if (scale == Scale::unipolar)
            return static_cast<double> (value) / static_cast<double> (maxVal);
        if (value >= centre)
            return static_cast<double> (value - centre) / static_cast<double> (maxVal - centre);
        return -static_cast<double> (centre - value) / static_cast<double> (centre);
    };

    switch (settings.value)
    {
        case ValueFormatType::Decimal: return juce::String (static_cast<juce::uint64> (value));

        case ValueFormatType::Hex: return identifier (static_cast<uint32_t> (value), bitWidth);

        case ValueFormatType::Float:
            // minimum, centre and maximum are the three points Min-Center-Max scaling keeps exact at every
            // resolution (M2-115 §3), unipolar or bipolar, so they read the same whatever the width
            if (value == maxVal)
                return "MAX";
            if (value == centre)
                return "MID";
            if (value == 0)
                return "MIN";
            return fixed (normalised (), settings.precision);

        case ValueFormatType::Percent: return fixed (normalised () * 100.0, settings.precision) + "%";

        case ValueFormatType::Midi:
        {
            // the top 7 bits are the MIDI 1.0 value, so a bipolar centre is 64 like a MIDI 1.0 pitch bend
            const int fracBits = std::max (0, bitWidth - 7);
            const auto intPart = juce::String (static_cast<int> (value >> fracBits));
            if (fracBits == 0 || settings.precision <= 0)
                return intPart;

            const double fraction = static_cast<double> (value & ((uint64_t { 1 } << fracBits) - 1))
                                    / static_cast<double> (uint64_t { 1 } << fracBits);
            int scaleBy = 1;
            for (int i = 0; i < settings.precision; ++i)
                scaleBy *= 10;
            const int fracDigits = static_cast<int> (fraction * scaleBy); // truncate, so 127.99... never shows 128
            return intPart + "." + juce::String (fracDigits).paddedLeft ('0', settings.precision);
        }
    }
    return juce::String (static_cast<juce::uint64> (value));
}

juce::String time (double seconds)
{
    const int totalMs  = static_cast<int> (seconds * 1000.0f + 0.5f);
    const int ms       = totalMs % 1000;
    const int totalSec = totalMs / 1000;
    const int sec      = totalSec % 60;
    const int totalMin = totalSec / 60;
    const int min      = totalMin % 60;
    const int hours    = totalMin / 60;

    const auto msStr  = juce::String (ms).paddedLeft ('0', 3);
    const auto secStr = juce::String (sec).paddedLeft ('0', 2);

    if (hours > 0)
        return juce::String (hours) + ":" + juce::String (min).paddedLeft ('0', 2) + ":" + secStr + "." + msStr;

    if (min > 0)
        return juce::String (min) + ":" + secStr + "." + msStr;

    if (sec >= 10)
        return secStr + "." + msStr;

    return juce::String (sec) + "." + msStr;
}

juce::String endpoint (const scope::Capture& capture, const scope::RecordInfo& record)
{
    const auto name = capture.endpointName (record.endpointIndex);
    // sent: an arrow to the endpoint; received: an arrow from it
    const auto tag  = juce::String::fromUTF8 (record.direction == scope::Direction::tx ? "\u2192 " : "\u2190 ");
    return tag + juce::String::fromUTF8 (name.data (), static_cast<int> (name.size ()));
}
} // namespace fmt

#if RUN_UNIT_TESTS
#include "test/test_ValueFormat.inl"
#endif