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

#include <juce_core/juce_core.h>

#include "model/appContext.h"

class Test_FilterToggles : public TestSuite
{
public:
    Test_FilterToggles ()
    : TestSuite ("FilterToggles", "model")
    {
    }

    void runTest () override
    {
        setup (
            [this] ()
            {
                context = std::make_unique<AppContext> (juce::File ());
                PersistentContext pc { *context };
                evc = std::make_unique<EventViewContext> (pc);
            });

        tearDown (
            [this] ()
            {
                evc     = nullptr;
                context = nullptr;
            });

        // ---- the table -------------------------------------------------------------------------------------

        test ("table - the saved names are the ones existing prefs files use",
              [&] ()
              {
                  const juce::StringArray expected {
                      "showRx",
                      "showTx",
                      "showUmpData",
                      "showUtility",
                      "showSystemCommonRealtime",
                      "showChannelVoice",
                      "showNoteOnOff",
                      "showControlChange",
                      "showProgramChange",
                      "showChannelPressure",
                      "showPitchBend",
                      "showPerNoteEvents",
                      "showSysex7",
                      "showSysex8",
                      "showSysex8Packets",
                      "showMixedData",
                      "showFlexData",
                      "showStreamData",
                      "showUndefined",
                      "showCombinedData",
                      "showSysex7Message",
                      "showSysex8Message",
                      "showMixedDataSetMessage",
                      "showFlexDataTextMessage",
                      "showStreamTextMessage",
                      "showMidiCI",
                      "showPeChunks",
                      "showPeMessages",
                  };
                  expectEquals (static_cast<int> (toggleCount), expected.size ());
                  for (std::size_t i = 0; i < toggleCount; ++i)
                      expectEquals (identifierOf (toggleTable[i].toggle).toString (), expected[static_cast<int> (i)]);
              });

        test ("table - depth counts ancestors",
              [&] ()
              {
                  expectEquals (depthOf (Toggle::rx), 0);
                  expectEquals (depthOf (Toggle::packets), 0);
                  expectEquals (depthOf (Toggle::channelVoice), 1);
                  expectEquals (depthOf (Toggle::noteOnOff), 2);
                  expectEquals (depthOf (Toggle::mixedData), 2);
                  expectEquals (depthOf (Toggle::messages), 0);
                  expectEquals (depthOf (Toggle::peChunks), 2);
              });

        test ("isFilterSetting - true for every toggle and both masks",
              [&] ()
              {
                  for (const auto& spec : toggleTable)
                      expect (isFilterSetting (identifierOf (spec.toggle)), spec.id);
                  expect (isFilterSetting (evc->groupMask.getId ()));
                  expect (isFilterSetting (evc->channelMask.getId ()));
              });

        test ("isFilterSetting - false for every display setting",
              [&] ()
              {
                  for (const auto& id : { evc->textHeight.getId (), evc->col1Width.getId (), evc->col2Width.getId (),
                                          evc->col3Width.getId (), evc->octaveType.getId (),
                                          evc->valueFormatType.getId (), evc->dataFormat.getId (),
                                          evc->precision.getId (), evc->umpShowParsedData.getId (),
                                          evc->umpShowRawData.getId (), evc->maxDataBytes.getId (),
                                          evc->showProfileInterpretation.getId () })
                      expect (!isFilterSetting (id), id.toString ());
              });

        // ---- FilterSettings --------------------------------------------------------------------------------

        test ("isEffectivelyOn - a toggle counts only when every ancestor is on",
              [&] ()
              {
                  FilterSettings s;
                  expect (s.isEffectivelyOn (Toggle::noteOnOff));

                  s.set (Toggle::channelVoice, false);
                  expect (s.isOn (Toggle::noteOnOff));
                  expect (!s.isEffectivelyOn (Toggle::noteOnOff));
                  expect (s.isEffectivelyOn (Toggle::utility));

                  s.set (Toggle::channelVoice, true);
                  s.set (Toggle::packets, false);
                  expect (!s.isEffectivelyOn (Toggle::noteOnOff));
                  expect (!s.isEffectivelyOn (Toggle::utility));
                  expect (s.isEffectivelyOn (Toggle::peChunks));

                  s.set (Toggle::midiCi, false);
                  expect (!s.isEffectivelyOn (Toggle::peChunks));
                  expect (s.isEffectivelyOn (Toggle::sysex7Message));

                  s.set (Toggle::noteOnOff, false);
                  s.set (Toggle::packets, true);
                  expect (!s.isEffectivelyOn (Toggle::noteOnOff));
              });

        test ("isNarrowed - false for defaults, true when any toggle or either mask is off",
              [&] ()
              {
                  expect (!FilterSettings {}.isNarrowed ());
                  for (const auto& spec : toggleTable)
                  {
                      FilterSettings s;
                      s.set (spec.toggle, false);
                      expect (s.isNarrowed (), spec.id);
                  }
                  FilterSettings groups;
                  groups.groupMask = 0xFFFE;
                  expect (groups.isNarrowed ());
                  FilterSettings channels;
                  channels.channelMask = 0x7FFF;
                  expect (channels.isNarrowed ());
              });

        test ("from - reads every toggle",
              [&] ()
              {
                  for (const auto& spec : toggleTable)
                  {
                      for (const auto& other : toggleTable)
                          evc->setattr<bool> (identifierOf (other.toggle), true);
                      evc->setattr<bool> (identifierOf (spec.toggle), false);

                      const auto s = FilterSettings::from (*evc);
                      for (const auto& other : toggleTable)
                          expect (s.isOn (other.toggle) == (other.toggle != spec.toggle), spec.id);
                  }
              });

        test ("from - reads both masks, and a toggle never saved is at its default",
              [&] ()
              {
                  evc->groupMask   = 0x0003;
                  evc->channelMask = 0x0100;
                  const auto s     = FilterSettings::from (*evc);
                  expect (s.groupMask == AddressMask (0x0003));
                  expect (s.channelMask == AddressMask (0x0100));
                  for (const auto& spec : toggleTable)
                      expect (s.isOn (spec.toggle), spec.id);
              });

        test ("showEverything - writes nothing when nothing is narrowed",
              [&] ()
              {
                  // a fresh context has never saved a toggle; they are all at their defaults already, so nothing
                  // should be written (and so nothing reaches the prefs undo history)
                  showEverything (*evc);
                  for (const auto& spec : toggleTable)
                      expect (!evc->hasattr (identifierOf (spec.toggle)), spec.id);
              });

        test ("showEverything - turns every toggle and both masks back on",
              [&] ()
              {
                  for (const auto& spec : toggleTable)
                      evc->setattr<bool> (identifierOf (spec.toggle), false);
                  evc->groupMask   = 0x0002;
                  evc->channelMask = 0;
                  expect (FilterSettings::from (*evc).isNarrowed ());

                  showEverything (*evc);
                  for (const auto& spec : toggleTable)
                      expect (evc->getattr<bool> (identifierOf (spec.toggle), false), spec.id);
                  expectEquals (evc->groupMask.get (), 0xFFFF);
                  expectEquals (evc->channelMask.get (), 0xFFFF);
                  expect (!FilterSettings::from (*evc).isNarrowed ());
              });

        test ("titleOf - a toggle's title says what it shows, from its label",
              [&] ()
              {
                  expectEquals (titleOf (Toggle::channelVoice), juce::String ("Show Channel Voice (MIDI 1/2)"));
                  expectEquals (titleOf (Toggle::rx), juce::String ("Show Received (RX)"));
                  for (const auto& spec : toggleTable)
                      expect (titleOf (spec.toggle).endsWith (spec.label), spec.id);
              });
    }

private:
    std::unique_ptr<AppContext> context;
    std::unique_ptr<EventViewContext> evc;
};

static Test_FilterToggles testFilterToggles;
