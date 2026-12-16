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

#include <algorithm>
#include <span>

#include "gm2Sounds.h"

namespace scope::gm2
{
namespace
{
struct Timbre
{
    int program;
    int bankLsb;
    const char* name;
};

/// Appendix A.
constexpr Timbre timbres[] {
    { 0, 0, "Acoustic Grand Piano" },
    { 0, 1, "Acoustic Grand Piano (wide)" },
    { 0, 2, "Acoustic Grand Piano (dark)" },
    { 1, 0, "Bright Acoustic Piano" },
    { 1, 1, "Bright Acoustic Piano (wide)" },
    { 2, 0, "Electric Grand Piano" },
    { 2, 1, "Electric Grand Piano (wide)" },
    { 3, 0, "Honky-tonk Piano" },
    { 3, 1, "Honky-tonk Piano (wide)" },
    { 4, 0, "Electric Piano 1" },
    { 4, 1, "Detuned Electric Piano 1" },
    { 4, 2, "Electric Piano 1 (velocity mix)" },
    { 4, 3, "60's Electric Piano" },
    { 5, 0, "Electric Piano 2" },
    { 5, 1, "Detuned Electric Piano 2" },
    { 5, 2, "Electric Piano 2 (velocity mix)" },
    { 5, 3, "EP Legend" },
    { 5, 4, "EP Phase" },
    { 6, 0, "Harpsichord" },
    { 6, 1, "Harpsichord (octave mix)" },
    { 6, 2, "Harpsichord (wide)" },
    { 6, 3, "Harpsichord (with key off)" },
    { 7, 0, "Clavi" },
    { 7, 1, "Pulse Clavi" },
    { 8, 0, "Celesta" },
    { 9, 0, "Glockenspiel" },
    { 10, 0, "Music Box" },
    { 11, 0, "Vibraphone" },
    { 11, 1, "Vibraphone (wide)" },
    { 12, 0, "Marimba" },
    { 12, 1, "Marimba (wide)" },
    { 13, 0, "Xylophone" },
    { 14, 0, "Tubular Bells" },
    { 14, 1, "Church Bell" },
    { 14, 2, "Carillon" },
    { 15, 0, "Dulcimer" },
    { 16, 0, "Drawbar Organ" },
    { 16, 1, "Detuned Drawbar Organ" },
    { 16, 2, "Italian 60's Organ" },
    { 16, 3, "Drawbar Organ 2" },
    { 17, 0, "Percussive Organ" },
    { 17, 1, "Detuned Percussive Organ" },
    { 17, 2, "Percussive Organ 2" },
    { 18, 0, "Rock Organ" },
    { 19, 0, "Church Organ" },
    { 19, 1, "Church Organ (octave mix)" },
    { 19, 2, "Detuned Church Organ" },
    { 20, 0, "Reed Organ" },
    { 20, 1, "Puff Organ" },
    { 21, 0, "Accordion" },
    { 21, 1, "Accordion 2" },
    { 22, 0, "Harmonica" },
    { 23, 0, "Tango Accordion" },
    { 24, 0, "Acoustic Guitar (nylon)" },
    { 24, 1, "Ukulele" },
    { 24, 2, "Acoustic Guitar (nylon + key off)" },
    { 24, 3, "Acoustic Guitar (nylon 2)" },
    { 25, 0, "Acoustic Guitar (steel)" },
    { 25, 1, "12-Strings Guitar" },
    { 25, 2, "Mandolin" },
    { 25, 3, "Steel Guitar with Body Sound" },
    { 26, 0, "Electric Guitar (jazz)" },
    { 26, 1, "Electric Guitar (pedal steel)" },
    { 27, 0, "Electric Guitar (clean)" },
    { 27, 1, "Electric Guitar (detuned clean)" },
    { 27, 2, "Mid Tone Guitar" },
    { 28, 0, "Electric Guitar (muted)" },
    { 28, 1, "Electric Guitar (funky cutting)" },
    { 28, 2, "Electric Guitar (muted velo-sw)" },
    { 28, 3, "Jazz Man" },
    { 29, 0, "Overdriven Guitar" },
    { 29, 1, "Guitar Pinch" },
    { 30, 0, "Distortion Guitar" },
    { 30, 1, "Distortion Guitar (with feedback)" },
    { 30, 2, "Distorted Rhythm Guitar" },
    { 31, 0, "Guitar Harmonics" },
    { 31, 1, "Guitar Feedback" },
    { 32, 0, "Acoustic Bass" },
    { 33, 0, "Electric Bass (finger)" },
    { 33, 1, "Finger Slap Bass" },
    { 34, 0, "Electric Bass (pick)" },
    { 35, 0, "Fretless Bass" },
    { 36, 0, "Slap Bass 1" },
    { 37, 0, "Slap Bass 2" },
    { 38, 0, "Synth Bass 1" },
    { 38, 1, "Synth Bass (warm)" },
    { 38, 2, "Synth Bass 3 (resonance)" },
    { 38, 3, "Clavi Bass" },
    { 38, 4, "Hammer" },
    { 39, 0, "Synth Bass 2" },
    { 39, 1, "Synth Bass 4 (attack)" },
    { 39, 2, "Synth Bass (rubber)" },
    { 39, 3, "Attack Pulse" },
    { 40, 0, "Violin" },
    { 40, 1, "Violin (slow attack)" },
    { 41, 0, "Viola" },
    { 42, 0, "Cello" },
    { 43, 0, "Contrabass" },
    { 44, 0, "Tremolo Strings" },
    { 45, 0, "Pizzicato Strings" },
    { 46, 0, "Orchestral Harp" },
    { 46, 1, "Yang Chin" },
    { 47, 0, "Timpani" },
    { 48, 0, "String Ensembles 1" },
    { 48, 1, "Strings and Brass" },
    { 48, 2, "60s Strings" },
    { 49, 0, "String Ensembles 2" },
    { 50, 0, "SynthStrings 1" },
    { 50, 1, "SynthStrings 3" },
    { 51, 0, "SynthStrings 2" },
    { 52, 0, "Choir Aahs" },
    { 52, 1, "Choir Aahs 2" },
    { 53, 0, "Voice Oohs" },
    { 53, 1, "Humming" },
    { 54, 0, "Synth Voice" },
    { 54, 1, "Analog Voice" },
    { 55, 0, "Orchestra Hit" },
    { 55, 1, "Bass Hit Plus" },
    { 55, 2, "6th Hit" },
    { 55, 3, "Euro Hit" },
    { 56, 0, "Trumpet" },
    { 56, 1, "Dark Trumpet Soft" },
    { 57, 0, "Trombone" },
    { 57, 1, "Trombone 2" },
    { 57, 2, "Bright Trombone" },
    { 58, 0, "Tuba" },
    { 59, 0, "Muted Trumpet" },
    { 59, 1, "Muted Trumpet 2" },
    { 60, 0, "French Horn" },
    { 60, 1, "French Horn 2 (warm)" },
    { 61, 0, "Brass Section" },
    { 61, 1, "Brass Section 2 (octave mix)" },
    { 62, 0, "Synth Brass 1" },
    { 62, 1, "Synth Brass 3" },
    { 62, 2, "Analog Synth Brass 1" },
    { 62, 3, "Jump Brass" },
    { 63, 0, "Synth Brass 2" },
    { 63, 1, "Synth Brass 4" },
    { 63, 2, "Analog Synth Brass 2" },
    { 64, 0, "Soprano Sax" },
    { 65, 0, "Alto Sax" },
    { 66, 0, "Tenor Sax" },
    { 67, 0, "Baritone Sax" },
    { 68, 0, "Oboe" },
    { 69, 0, "English Horn" },
    { 70, 0, "Bassoon" },
    { 71, 0, "Clarinet" },
    { 72, 0, "Piccolo" },
    { 73, 0, "Flute" },
    { 74, 0, "Recorder" },
    { 75, 0, "Pan Flute" },
    { 76, 0, "Blown Bottle" },
    { 77, 0, "Shakuhachi" },
    { 78, 0, "Whistle" },
    { 79, 0, "Ocarina" },
    { 80, 0, "Lead 1 (square)" },
    { 80, 1, "Lead 1a (square 2)" },
    { 80, 2, "Lead 1b (sine)" },
    { 81, 0, "Lead 2 (sawtooth)" },
    { 81, 1, "Lead 2a (sawtooth 2)" },
    { 81, 2, "Lead 2b (saw + pulse)" },
    { 81, 3, "Lead 2c (double sawtooth)" },
    { 81, 4, "Lead 2d (sequenced analog)" },
    { 82, 0, "Lead 3 (calliope)" },
    { 83, 0, "Lead 4 (chiff)" },
    { 84, 0, "Lead 5 (charang)" },
    { 84, 1, "Lead 5a (wire lead)" },
    { 85, 0, "Lead 6 (voice)" },
    { 86, 0, "Lead 7 (fifths)" },
    { 87, 0, "Lead 8 (bass + lead)" },
    { 87, 1, "Lead 8a (soft wrl)" },
    { 88, 0, "Pad 1 (new age)" },
    { 89, 0, "Pad 2 (warm)" },
    { 89, 1, "Pad 2a (sine pad)" },
    { 90, 0, "Pad 3 (polysynth)" },
    { 91, 0, "Pad 4 (choir)" },
    { 91, 1, "Pad 4a (itopia)" },
    { 92, 0, "Pad 5 (bowed)" },
    { 93, 0, "Pad 6 (metallic)" },
    { 94, 0, "Pad 7 (halo)" },
    { 95, 0, "Pad 8 (sweep)" },
    { 96, 0, "FX 1 (rain)" },
    { 97, 0, "FX 2 (soundtrack)" },
    { 98, 0, "FX 3 (crystal)" },
    { 98, 1, "FX 3a (synth mallet)" },
    { 99, 0, "FX 4 (atmosphere)" },
    { 100, 0, "FX 5 (brightness)" },
    { 101, 0, "FX 6 (goblins)" },
    { 102, 0, "FX 7 (echoes)" },
    { 102, 1, "FX 7a (echo bell)" },
    { 102, 2, "FX 7b (echo pan)" },
    { 103, 0, "FX 8 (sci-fi)" },
    { 104, 0, "Sitar" },
    { 104, 1, "Sitar 2 (bend)" },
    { 105, 0, "Banjo" },
    { 106, 0, "Shamisen" },
    { 107, 0, "Koto" },
    { 107, 1, "Taisho Koto" },
    { 108, 0, "Kalimba" },
    { 109, 0, "Bag pipe" },
    { 110, 0, "Fiddle" },
    { 111, 0, "Shanai" },
    { 112, 0, "Tinkle Bell" },
    { 113, 0, "Agogo" },
    { 114, 0, "Steel Drums" },
    { 115, 0, "Woodblock" },
    { 115, 1, "Castanets" },
    { 116, 0, "Taiko Drum" },
    { 116, 1, "Concert Bass Drum" },
    { 117, 0, "Melodic Tom" },
    { 117, 1, "Melodic Tom 2 (power)" },
    { 118, 0, "Synth Drum" },
    { 118, 1, "Rhythm Box Tom" },
    { 118, 2, "Electric Drum" },
    { 119, 0, "Reverse Cymbal" },
    { 120, 0, "Guitar Fret Noise" },
    { 120, 1, "Guitar Cutting Noise" },
    { 120, 2, "Acoustic Bass String Slap" },
    { 121, 0, "Breath Noise" },
    { 121, 1, "Flute Key Click" },
    { 122, 0, "Seashore" },
    { 122, 1, "Rain" },
    { 122, 2, "Thunder" },
    { 122, 3, "Wind" },
    { 122, 4, "Stream" },
    { 122, 5, "Bubble" },
    { 123, 0, "Bird Tweet" },
    { 123, 1, "Dog" },
    { 123, 2, "Horse Gallop" },
    { 123, 3, "Bird Tweet 2" },
    { 124, 0, "Telephone Ring" },
    { 124, 1, "Telephone Ring 2" },
    { 124, 2, "Door Creaking" },
    { 124, 3, "Door" },
    { 124, 4, "Scratch" },
    { 124, 5, "Wind Chime" },
    { 125, 0, "Helicopter" },
    { 125, 1, "Car Engine" },
    { 125, 2, "Car Stop" },
    { 125, 3, "Car Pass" },
    { 125, 4, "Car Crash" },
    { 125, 5, "Siren" },
    { 125, 6, "Train" },
    { 125, 7, "Jetplane" },
    { 125, 8, "Starship" },
    { 125, 9, "Burst Noise" },
    { 126, 0, "Applause" },
    { 126, 1, "Laughing" },
    { 126, 2, "Screaming" },
    { 126, 3, "Punch" },
    { 126, 4, "Heart Beat" },
    { 126, 5, "Footsteps" },
    { 127, 0, "Gunshot" },
    { 127, 1, "Machine Gun" },
    { 127, 2, "Lasergun" },
    { 127, 3, "Explosion" },
};

struct Note
{
    int number;
    const char* name;
};

/// Appendix B: each set lists the notes it does not take from the Standard Set.
constexpr Note standard[] {
    { 27, "High Q" },
    { 28, "Slap" },
    { 29, "Scratch Push" },
    { 30, "Scratch Pull" },
    { 31, "Sticks" },
    { 32, "Square Click" },
    { 33, "Metronome Click" },
    { 34, "Metronome Bell" },
    { 35, "Acoustic Bass Drum" },
    { 36, "Bass Drum 1" },
    { 37, "Side Stick" },
    { 38, "Acoustic Snare" },
    { 39, "Hand Clap" },
    { 40, "Electric Snare" },
    { 41, "Low Floor Tom" },
    { 42, "Closed Hi-hat" },
    { 43, "High Floor Tom" },
    { 44, "Pedal Hi-hat" },
    { 45, "Low Tom" },
    { 46, "Open Hi-hat" },
    { 47, "Low-Mid Tom" },
    { 48, "High Mid Tom" },
    { 49, "Crash Cymbal 1" },
    { 50, "High Tom" },
    { 51, "Ride Cymbal 1" },
    { 52, "Chinese Cymbal" },
    { 53, "Ride Bell" },
    { 54, "Tambourine" },
    { 55, "Splash Cymbal" },
    { 56, "Cowbell" },
    { 57, "Crash Cymbal 2" },
    { 58, "Vibra-slap" },
    { 59, "Ride Cymbal 2" },
    { 60, "High Bongo" },
    { 61, "Low Bongo" },
    { 62, "Mute Hi Conga" },
    { 63, "Open Hi Conga" },
    { 64, "Low Conga" },
    { 65, "High Timbale" },
    { 66, "Low Timbale" },
    { 67, "High Agogo" },
    { 68, "Low Agogo" },
    { 69, "Cabasa" },
    { 70, "Maracas" },
    { 71, "Short Whistle" },
    { 72, "Long Whistle" },
    { 73, "Short Guiro" },
    { 74, "Long Guiro" },
    { 75, "Claves" },
    { 76, "Hi Wood Block" },
    { 77, "Low Wood Block" },
    { 78, "Mute Cuica" },
    { 79, "Open Cuica" },
    { 80, "Mute Triangle" },
    { 81, "Open Triangle" },
    { 82, "Shaker" },
    { 83, "Jingle Bell" },
    { 84, "Bell Tree" },
    { 85, "Castanets" },
    { 86, "Mute Surdo" },
    { 87, "Open Surdo" },
};

constexpr Note room[] {
    { 41, "Room Low Tom 2" },
    { 43, "Room Low Tom 1" },
    { 45, "Room Mid Tom 2" },
    { 47, "Room Mid Tom 1" },
    { 48, "Room Hi Tom 2" },
    { 50, "Room Hi Tom 1" },
};

constexpr Note power[] {
    { 36, "Power Kick Drum" },
    { 38, "Power Snare Drum" },
    { 41, "Power Low Tom 2" },
    { 43, "Power Low Tom 1" },
    { 45, "Power Mid Tom 2" },
    { 47, "Power Mid Tom 1" },
    { 48, "Power Hi Tom 2" },
    { 50, "Power Hi Tom 1" },
};

constexpr Note electronic[] {
    { 36, "Electric Bass Drum" },
    { 38, "Electric Snare 1" },
    { 40, "Electric Snare 2" },
    { 41, "Electric Low Tom 2" },
    { 43, "Electric Low Tom 1" },
    { 45, "Electric Mid Tom 2" },
    { 47, "Electric Mid Tom 1" },
    { 48, "Electric Hi Tom 2" },
    { 50, "Electric Hi Tom 1" },
    { 52, "Reverse Cymbal" },
};

constexpr Note analog[] {
    { 36, "Analog Bass Drum" },
    { 37, "Analog Rim Shot" },
    { 38, "Analog Snare 1" },
    { 41, "Analog Low Tom 2" },
    { 42, "Analog CHH 1" },
    { 43, "Analog Low Tom 1" },
    { 44, "Analog CHH 2" },
    { 45, "Analog Mid Tom 2" },
    { 46, "Analog OHH" },
    { 47, "Analog Mid Tom 1" },
    { 48, "Analog Hi Tom 2" },
    { 49, "Analog Cymbal" },
    { 50, "Analog Hi Tom 1" },
    { 56, "Analog Cowbell" },
    { 62, "Analog High Conga" },
    { 63, "Analog Mid Conga" },
    { 64, "Analog Low Conga" },
    { 70, "Analog Maracas" },
    { 75, "Analog Claves" },
};

constexpr Note jazz[] {
    { 35, "Jazz Kick 2" },
    { 36, "Jazz Kick 1" },
};

constexpr Note brush[] {
    { 35, "Jazz Kick 2" },
    { 36, "Jazz Kick 1" },
    { 38, "Brush Tap" },
    { 39, "Brush Slap" },
    { 40, "Brush Swirl" },
};

constexpr Note orchestra[] {
    { 27, "Closed Hi-hat 2" },
    { 28, "Pedal Hi-hat" },
    { 29, "Open Hi-hat 2" },
    { 30, "Ride Cymbal 1" },
    { 35, "Concert BD 2" },
    { 36, "Concert BD 1" },
    { 38, "Concert SD" },
    { 39, "Castanets" },
    { 40, "Concert SD" },
    { 41, "Timpani F" },
    { 42, "Timpani F#" },
    { 43, "Timpani G" },
    { 44, "Timpani G#" },
    { 45, "Timpani A" },
    { 46, "Timpani A#" },
    { 47, "Timpani B" },
    { 48, "Timpani c" },
    { 49, "Timpani c#" },
    { 50, "Timpani d" },
    { 51, "Timpani d#" },
    { 52, "Timpani e" },
    { 53, "Timpani f" },
    { 57, "Concert Cymbal 2" },
    { 59, "Concert Cymbal 1" },
    { 88, "Applause" },
};

constexpr Note sfx[] {
    { 39, "High Q" },
    { 40, "Slap" },
    { 41, "Scratch Push" },
    { 42, "Scratch Pull" },
    { 43, "Sticks" },
    { 44, "Square Click" },
    { 45, "Metronome Click" },
    { 46, "Metronome Bell" },
    { 47, "Guitar Fret Noise" },
    { 48, "Guitar Cutting Noise Up" },
    { 49, "Guitar Cutting Noise Down" },
    { 50, "String Slap of Double Bass" },
    { 51, "Fl.Key Click" },
    { 52, "Laughing" },
    { 53, "Scream" },
    { 54, "Punch" },
    { 55, "Heart Beat" },
    { 56, "Footsteps 1" },
    { 57, "Footsteps 2" },
    { 58, "Applause" },
    { 59, "Door Creaking" },
    { 60, "Door" },
    { 61, "Scratch" },
    { 62, "Wind Chimes" },
    { 63, "Car-Engine" },
    { 64, "Car-Stop" },
    { 65, "Car-Pass" },
    { 66, "Car-Crash" },
    { 67, "Siren" },
    { 68, "Train" },
    { 69, "Jetplane" },
    { 70, "Helicopter" },
    { 71, "Starship" },
    { 72, "Gun Shot" },
    { 73, "Machine Gun" },
    { 74, "Lasergun" },
    { 75, "Explosion" },
    { 76, "Dog" },
    { 77, "Horse-Gallop" },
    { 78, "Birds" },
    { 79, "Rain" },
    { 80, "Thunder" },
    { 81, "Wind" },
    { 82, "Seashore" },
    { 83, "Stream" },
    { 84, "Bubble" },
};

struct DrumSet
{
    /// Zero-based: the appendix counts from 1.
    int program;
    const char* name;
    std::span<const Note> notes;
};

constexpr DrumSet drumSets[] {
    { 0, "Standard Set", standard },  { 8, "Room Set", room },        { 16, "Power Set", power },
    { 24, "Electronic Set", electronic }, { 25, "Analog Set", analog },  { 32, "Jazz Set", jazz },
    { 40, "Brush Set", brush },       { 48, "Orchestra Set", orchestra }, { 56, "SFX Set", sfx },
};

constexpr int sfxProgram = 56;
/// The range of notes the appendix lists.
constexpr int firstNote = 27;
constexpr int lastNote  = 88;

const DrumSet* findSet (int program)
{
    const auto* it = std::find_if (std::begin (drumSets), std::end (drumSets),
                                   [program] (const DrumSet& set) { return set.program == program; });
    return it == std::end (drumSets) ? nullptr : it;
}

const char* findNote (std::span<const Note> notes, int number)
{
    const auto it = std::find_if (notes.begin (), notes.end (), [number] (const Note& n) { return n.number == number; });
    return it == notes.end () ? nullptr : it->name;
}
} // namespace

const char* timbreName (int program, int bankLsb)
{
    for (const auto& timbre : timbres)
        if (timbre.program == program && timbre.bankLsb == bankLsb)
            return timbre.name;
    return nullptr;
}

const char* drumSetName (int program)
{
    const auto* set = findSet (program);
    return set == nullptr ? nullptr : set->name;
}

const char* percussionName (int drumSet, int note)
{
    if (note < firstNote || note > lastNote)
        return nullptr;
    const auto* set = findSet (drumSet);
    if (set == nullptr)
        set = findSet (0);
    if (const auto* name = findNote (set->notes, note))
        return name;
    // the SFX Set takes nothing from the Standard Set
    if (set->program != sfxProgram)
        if (const auto* name = findNote (standard, note))
            return name;
    return "no sound";
}

} // namespace scope::gm2
