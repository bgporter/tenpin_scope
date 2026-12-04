

#include <juce_core/juce_core.h>

#include "model/appContext.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/utility.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"

class Test_EventFilter : public TestSuite
{
public:
    Test_EventFilter ()
    : TestSuite ("EventFilter", "!!! category !!!")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        setup (
            [this] ()
            {
                context = std::make_unique<AppContext> (juce::File ());
                filter  = std::make_unique<EventFilter> (*context);
                PersistentContext pc { *context };
                evc = std::make_unique<EventViewContext> (pc);
            });

        tearDown (
            [this] ()
            {
                evc     = nullptr;
                filter  = nullptr;
                context = nullptr;
            });

        test ("note on/off - passes by default",
              [&] ()
              {
                  expect (filter->filterPacket (scope::Midi2NoteOn (1, 1, 60, uint16_t (32768))));
                  expect (filter->filterPacket (scope::Midi2NoteOff (1, 1, 60, uint16_t (32768))));
              });

        test ("note on/off - showNoteOnOff blocks notes",
              [&] ()
              {
                  evc->showNoteOnOff = false;
                  expect (!filter->filterPacket (scope::Midi2NoteOn (1, 1, 60, uint16_t (32768))));
                  expect (!filter->filterPacket (scope::Midi2NoteOff (1, 1, 60, uint16_t (32768))));
              });

        test ("showChannelVoice blocks all channel voice events",
              [&] ()
              {
                  evc->showChannelVoice = false;
                  expect (!filter->filterPacket (scope::Midi2NoteOn (1, 1, 60, uint16_t (32768))));
                  expect (!filter->filterPacket (scope::Midi2NoteOff (1, 1, 60, uint16_t (32768))));
                  expect (!filter->filterPacket (scope::Midi2PolyPressure (1, 1, 60, uint32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2ControlChange (1, 1, 7, uint32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2ProgramChange (1, 1, 0)));
                  expect (!filter->filterPacket (scope::Midi2ChannelPressure (1, 1, uint32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2PitchBend (1, 1, int32_t (0))));
              });

        test ("per-note events - passes by default",
              [&] ()
              {
                  expect (filter->filterPacket (scope::Midi2PolyPressure (1, 1, 60, uint32_t (0))));
                  expect (filter->filterPacket (scope::Midi2PerNotePitchBend (1, 1, 60, int32_t (0))));
                  expect (filter->filterPacket (scope::Midi2PerNoteManagement (1, 1, 60, true, false)));
                  expect (filter->filterPacket (scope::Midi2RegisteredPerNoteController (1, 1, 60, 0, uint32_t (0))));
                  expect (filter->filterPacket (scope::Midi2AssignablePerNoteController (1, 1, 60, 0, uint32_t (0))));
              });

        test ("per-note events - showPerNoteEvents blocks all per-note types",
              [&] ()
              {
                  evc->showPerNoteEvents = false;
                  expect (!filter->filterPacket (scope::Midi2PolyPressure (1, 1, 60, uint32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2PerNotePitchBend (1, 1, 60, int32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2PerNoteManagement (1, 1, 60, true, false)));
                  expect (!filter->filterPacket (scope::Midi2RegisteredPerNoteController (1, 1, 60, 0, uint32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2AssignablePerNoteController (1, 1, 60, 0, uint32_t (0))));
              });

        test ("control change - passes by default",
              [&] ()
              {
                  expect (filter->filterPacket (scope::Midi2ControlChange (1, 1, 7, uint32_t (0))));
                  expect (filter->filterPacket (scope::Midi2RegisteredController (1, 1, 0, 7, uint32_t (0))));
                  expect (filter->filterPacket (scope::Midi2AssignableController (1, 1, 0, 7, uint32_t (0))));
                  expect (filter->filterPacket (scope::Midi2RelativeRegisteredController (1, 1, 0, 7, int32_t (0))));
                  expect (filter->filterPacket (scope::Midi2RelativeAssignableController (1, 1, 0, 7, int32_t (0))));
              });

        test ("control change - showControlChange blocks all controller types",
              [&] ()
              {
                  evc->showControlChange = false;
                  expect (!filter->filterPacket (scope::Midi2ControlChange (1, 1, 7, uint32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2RegisteredController (1, 1, 0, 7, uint32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2AssignableController (1, 1, 0, 7, uint32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2RelativeRegisteredController (1, 1, 0, 7, int32_t (0))));
                  expect (!filter->filterPacket (scope::Midi2RelativeAssignableController (1, 1, 0, 7, int32_t (0))));
              });

        test ("program change - passes by default",
              [&] () { expect (filter->filterPacket (scope::Midi2ProgramChange (1, 1, 0))); });

        test ("program change - showProgramChange blocks program change",
              [&] ()
              {
                  evc->showProgramChange = false;
                  expect (!filter->filterPacket (scope::Midi2ProgramChange (1, 1, 0)));
              });

        test ("channel pressure - passes by default",
              [&] () { expect (filter->filterPacket (scope::Midi2ChannelPressure (1, 1, uint32_t (0)))); });

        test ("channel pressure - showChannelPressure blocks channel pressure",
              [&] ()
              {
                  evc->showChannelPressure = false;
                  expect (!filter->filterPacket (scope::Midi2ChannelPressure (1, 1, uint32_t (0))));
              });

        test ("pitch bend - passes by default",
              [&] () { expect (filter->filterPacket (scope::Midi2PitchBend (1, 1, int32_t (0)))); });

        test ("pitch bend - showPitchBend blocks pitch bend",
              [&] ()
              {
                  evc->showPitchBend = false;
                  expect (!filter->filterPacket (scope::Midi2PitchBend (1, 1, int32_t (0))));
              });
    }

private:
    std::unique_ptr<AppContext> context;
    std::unique_ptr<EventFilter> filter;
    std::unique_ptr<EventViewContext> evc;
};

static Test_EventFilter testEventFilter;
