#include <juce_core/juce_core.h>

#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"

class Test_PianoInterpreter : public TestSuite
{
public:
    Test_PianoInterpreter ()
    : TestSuite ("PianoInterpreter", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;
        // M2-126 section 8.1: Attribute Type 0x04 and a 16-bit Key Velocity in the Attribute field
        const auto& registry = ProfileRegistry::standard ();
        const ProfileId piano { 0x7E, 0x20, 0x00, 0x01, 0x01 };
        const EnabledProfile where { piano };

        const auto noteOn = [] (int attributeType, int attribute)
        {
            Midi2NoteOn n { 1_gr, 1_ch, 60, uint16_t { 0x8000 } };
            n.attributeType (attributeType);
            n.attributeValue (attribute);
            return Packet { n };
        };

        test ("a Note On with attribute type 4 shows its key velocity",
              [&] ()
              {
                  auto interpreter = registry.makeInterpreter (piano);
                  expect (interpreter != nullptr);
                  const auto i = interpreter->interpret (noteOn (0x04, 12345), where);
                  expect (i.has_value ());
                  expect (registry.describe (*i) == "Piano: key velocity 12345");
                  expect (registry.describe (*interpreter->interpret (noteOn (0x04, 0), where)) == "Piano: key velocity 0");
                  expect (registry.describe (*interpreter->interpret (noteOn (0x04, 0xFFFF), where))
                          == "Piano: key velocity 65535");
              });

        test ("any other attribute type shows nothing extra",
              [&] ()
              {
                  auto interpreter = registry.makeInterpreter (piano);
                  for (const int type : { 0x00, 0x01, 0x02, 0x03, 0x05, 0x10, 0xFF })
                      expect (! interpreter->interpret (noteOn (type, 12345), where).has_value ());
              });

        test ("a Note Off, and anything that is not a MIDI 2.0 Note On, shows nothing",
              [&] ()
              {
                  auto interpreter = registry.makeInterpreter (piano);
                  Midi2NoteOff off { 1_gr, 1_ch, 60, uint16_t { 0 } };
                  off.attributeType (0x04);
                  off.attributeValue (123);
                  expect (! interpreter->interpret (Packet { off }, where).has_value ());
                  const Packet midi1 = Midi1NoteOn { 1_gr, 1_ch, 60, 100 };
                  expect (! interpreter->interpret (midi1, where).has_value ());
                  expect (! interpreter->interpret (Packet {}, where).has_value ());
              });
    }
};

static Test_PianoInterpreter testPianoInterpreter;
