// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_EndpointPairing : public TestSuite
{
public:
    Test_EndpointPairing ()
    : TestSuite ("EndpointPairing", "model")
    {
    }

    using Summary = endpointPairing::Summary;
    using Kind    = DeviceKind;

    using Listed   = endpointPairing::Listed;
    using Recorded = endpointPairing::Recorded;
    using Id       = juce::ump::EndpointId;

    static Id input (const juce::String& id) { return Id::make (juce::ump::IOKind::src, id); }
    static Id output (const juce::String& id) { return Id::make (juce::ump::IOKind::dst, id); }
    static Id both (const juce::String& in, const juce::String& out) { return Id::makeSrcDst (in, out); }

    void runTest () override
    {
        testPair ();
        testArrange ();
    }

    void testArrange ()
    {
        // the IDs JUCE gives an Artiphon Orba 3's ports on macOS: the device's unique ID, then the port's
        const Listed orbaIn { input ("-1739564321 1696114874"), "Orba 3" };
        const Listed orbaOut { output ("-1739564321 -1078832023"), "Orba 3" };
        const auto orbaId = both ("-1739564321 1696114874", "-1739564321 -1078832023");

        test ("the In and Out of a MIDI 1.0 device are one new endpoint, holding both IDs, where the In is listed",
              [&] ()
              {
                  const auto entries = endpointPairing::arrange (
                      { orbaIn, { both ("s", "d"), "Synth" }, orbaOut }, {});
                  expectEquals (entries.size (), size_t { 2 });
                  if (entries.size () != 2)
                      return;
                  expectEquals (entries[0].endpointIndex, -1);
                  expect (entries[0].id == orbaId);
                  expect (entries[0].twoPorts);
                  expectEquals (entries[0].name, juce::String ("Orba 3"));
                  expect (entries[1].id == both ("s", "d"));
                  expect (!entries[1].twoPorts);
                  expectEquals (entries[1].name, juce::String ("Synth"));
              });

        test ("two identical devices are told apart by their device IDs",
              [&] ()
              {
                  const auto entries = endpointPairing::arrange (
                      { { input ("10 11"), "Orba" }, { input ("20 21"), "Orba" }, { output ("20 22"), "Orba" },
                        { output ("10 12"), "Orba" } }, {});
                  expectEquals (entries.size (), size_t { 2 });
                  if (entries.size () != 2)
                      return;
                  expect (entries[0].id == both ("10 11", "10 12"));
                  expect (entries[1].id == both ("20 21", "20 22"));
              });

        test ("one In and one Out on a device pair whatever their names, under the words both names start with",
              [&] ()
              {
                  const auto entries = endpointPairing::arrange (
                      { { input ("30 31"), "EASYPLAY MIDI intstrument" },
                        { output ("30 32"), "EASYPLAY MIDI Control" } },
                      {});
                  expectEquals (entries.size (), size_t { 1 });
                  expect (entries.front ().id == both ("30 31", "30 32"));
                  expectEquals (entries.front ().name, juce::String ("EASYPLAY MIDI"));

                  const auto nothingShared = endpointPairing::arrange (
                      { { input ("30 31"), "Keys" }, { output ("30 32"), "Lights" } }, {});
                  expectEquals (nothingShared.front ().name, juce::String ("Keys"));
              });

        test ("the ports of a multi-port interface pair by name within the device, and the odd one out stays alone",
              [&] ()
              {
                  const auto entries = endpointPairing::arrange (
                      { { input ("40 1"), "Hub Port 1" }, { input ("40 2"), "Hub Port 2" },
                        { input ("40 3"), "Hub Extra" },
                        { output ("40 4"), "Hub Port 2" }, { output ("40 5"), "Hub Port 1" },
                        { input ("50 1"), "Hub Port 1" }, { input ("50 2"), "Hub Port 2" },
                        { output ("50 3"), "Hub Port 1" }, { output ("50 4"), "Hub Port 2" } }, {});
                  expectEquals (entries.size (), size_t { 5 });
                  if (entries.size () != 5)
                      return;
                  expect (entries[0].id == both ("40 1", "40 5"));
                  expect (entries[1].id == both ("40 2", "40 4"));
                  expect (entries[2].id == input ("40 3") && !entries[2].twoPorts);
                  expect (entries[3].id == both ("50 1", "50 3"));
                  expect (entries[4].id == both ("50 2", "50 4"));
              });

        test ("ports with no device ID, or with IDs in some other format, pair by name alone",
              [&] ()
              {
                  // a lone number; ALSA's; words; more parts; too big for a unique ID; joined by JUCE for a connection
                  for (const juce::String form : { "%", "128-%", "abc %", "7 8 %", "99999999999 %", "7  %",
                                                   "7 8%, 9 1", " %" })
                  {
                      const auto in  = input (form.replace ("%", "1"));
                      const auto out = output (form.replace ("%", "2"));
                      expectEquals (endpointPairing::arrange ({ { in, "App" }, { out, "App" } }, {}).size (),
                                    size_t { 1 }, form);
                      expectEquals (endpointPairing::arrange ({ { in, "App In" }, { out, "App Out" } }, {}).size (),
                                    size_t { 2 }, form);
                  }
              });

        test ("a port with a device ID pairs by name with one that has none, but not with another device's",
              [&] ()
              {
                  expectEquals (endpointPairing::arrange ({ { input ("60 1"), "Box Port" },
                                                            { output ("2"), "Box Port" } }, {}).size (),
                                size_t { 1 });
                  expectEquals (endpointPairing::arrange ({ { input ("60 1"), "Box Port" },
                                                            { output ("70 2"), "Box Port" } }, {}).size (),
                                size_t { 2 });
                  // which of the two Outs it goes with can't be told
                  expectEquals (endpointPairing::arrange ({ { input ("1"), "Box Port" },
                                                            { output ("60 2"), "Box Port" },
                                                            { output ("70 2"), "Box Port" } }, {}).size (),
                                size_t { 3 });
              });

        // JUCE leaves the device out of a port's ID when the port's name starts with the device's
        test ("the only In and Out with a device's ID don't pair by it if a port without one may be on the device too",
              [&] ()
              {
                  const Listed keys { input ("80 1"), "Launch Keys" };
                  const Listed lights { output ("80 2"), "Launch Lights" };
                  expectEquals (endpointPairing::arrange ({ keys, { input ("3"), "Launch A" }, lights }, {}).size (),
                                size_t { 3 });
                  expectEquals (endpointPairing::arrange ({ keys, { input ("3"), "Other" }, lights }, {}).size (),
                                size_t { 2 }, "the other is not on it");
                  // one name for both leaves no doubt
                  expectEquals (endpointPairing::arrange ({ { input ("80 1"), "Launch Keys" },
                                                            { input ("3"), "Launch A" },
                                                            { output ("80 2"), "Launch Keys" } }, {}).size (),
                                size_t { 2 });
              });

        test ("ports that share a name and have no device ID stay apart",
              [&] ()
              {
                  const auto entries = endpointPairing::arrange (
                      { { input ("1"), "Orba" }, { input ("2"), "Orba" },
                        { output ("3"), "Orba" }, { output ("4"), "Orba" } },
                      {});
                  expectEquals (entries.size (), size_t { 4 });
                  for (const auto& entry : entries)
                      expect (!entry.twoPorts);
              });

        test ("a device plugged back in is the endpoint it was, also while only one of its ports is listed",
              [&] ()
              {
                  const std::vector<Recorded> recorded { { 5, orbaId } };
                  expect (endpointPairing::arrange ({}, recorded).empty ());

                  const auto half = endpointPairing::arrange ({ orbaOut }, recorded);
                  expectEquals (half.size (), size_t { 1 });
                  expectEquals (half.front ().endpointIndex, 5);
                  expect (half.front ().id == orbaId);
                  expect (half.front ().twoPorts);
                  expect (half.front ().name.isEmpty (), "it keeps the name it has");

                  const auto whole = endpointPairing::arrange ({ orbaIn, orbaOut }, recorded);
                  expectEquals (whole.size (), size_t { 1 });
                  expectEquals (whole.front ().endpointIndex, 5);
                  expectEquals (whole.front ().name, juce::String ("Orba 3"));
              });

        test ("a port recorded on its own gains its partner when that is listed, whichever came first",
              [&] ()
              {
                  for (const auto& first : { orbaIn, orbaOut })
                  {
                      const auto entries = endpointPairing::arrange ({ orbaIn, orbaOut }, { { 5, first.id } });
                      expectEquals (entries.size (), size_t { 1 });
                      expectEquals (entries.front ().endpointIndex, 5);
                      expect (entries.front ().id == orbaId);
                      expect (entries.front ().twoPorts);
                  }
              });

        test ("two ports already recorded apart stay apart",
              [&] ()
              {
                  const auto entries = endpointPairing::arrange ({ orbaIn, orbaOut },
                                                                 { { 5, orbaIn.id }, { 6, orbaOut.id } });
                  expectEquals (entries.size (), size_t { 2 });
                  if (entries.size () != 2)
                      return;
                  expectEquals (entries[0].endpointIndex, 5);
                  expectEquals (entries[1].endpointIndex, 6);
                  expect (!entries[0].twoPorts && !entries[1].twoPorts);
              });

        test ("a recorded pair takes no part in matching new ports, but still counts as ports of its device",
              [&] ()
              {
                  // a second device by the same name, with no device IDs
                  const std::vector<Recorded> recorded { { 5, both ("1", "2") } };
                  const auto second = endpointPairing::arrange (
                      { { input ("1"), "Orba" }, { input ("3"), "Orba" },
                        { output ("2"), "Orba" }, { output ("4"), "Orba" } },
                      recorded);
                  expectEquals (second.size (), size_t { 2 });
                  expect (second.back ().id == both ("3", "4"));

                  const auto hub = endpointPairing::arrange (
                      { { input ("40 1"), "Hub A" }, { input ("40 2"), "Hub B" }, { output ("40 3"), "Hub A" },
                        { output ("40 4"), "Hub C" } }, { { 5, both ("40 1", "40 3") } });
                  expectEquals (hub.size (), size_t { 3 }, "B and C are not the only In and Out");
              });

        test ("an endpoint listed whole is the one recorded as two ports with the same IDs, and the other way round",
              [&] ()
              {
                  const std::vector<Recorded> recorded { { 5, both ("s", "d") } };
                  const auto whole = endpointPairing::arrange ({ { both ("s", "d"), "Bench" } }, recorded);
                  expectEquals (whole.size (), size_t { 1 });
                  expectEquals (whole.front ().endpointIndex, 5);
                  expect (!whole.front ().twoPorts);

                  const auto halves = endpointPairing::arrange (
                      { { input ("s"), "Bench" }, { output ("d"), "Bench" } }, recorded);
                  expectEquals (halves.size (), size_t { 1 });
                  expectEquals (halves.front ().endpointIndex, 5);
                  expect (halves.front ().twoPorts);
              });
    }

    void testPair ()
    {
        const Summary orbaIn { 1, "Orba", input ("i") };
        const Summary orbaOut { 2, "Orba", output ("o") };
        const Summary midi2 { 3, "Synth", both ("b", "b") };

        test ("the two halves of a MIDI 1.0 device pair with each other, from either side",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, midi2, orbaOut };
                  const auto fromIn  = endpointPairing::pair (all, 1);
                  const auto fromOut = endpointPairing::pair (all, 2);
                  expect (fromIn.kind == Kind::midi1Paired);
                  expectEquals (fromIn.partner, 2);
                  expect (fromOut.kind == Kind::midi1Paired);
                  expectEquals (fromOut.partner, 1);
              });

        test ("a bidirectional endpoint is UMP, and so is an unknown index",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, midi2, orbaOut };
                  expect (endpointPairing::pair (all, 3).kind == Kind::ump);
                  expect (endpointPairing::pair (all, 99).kind == Kind::ump);
              });

        test ("a lone input or a lone output is an unpaired MIDI 1.0 half, not UMP",
              [&] ()
              {
                  const auto loneIn = endpointPairing::pair ({ orbaIn, midi2 }, 1);
                  expect (loneIn.kind == Kind::midi1Unpaired);
                  expectEquals (loneIn.partner, -1);
                  expect (endpointPairing::pair ({ orbaOut, midi2 }, 2).kind == Kind::midi1Unpaired);
              });

        test ("an endpoint that goes both ways over a byte stream is a MIDI 1.0 device on its own, whatever its name",
              [&] ()
              {
                  const Summary windowsOrba { 7, "Orba", both ("b", "b"), true };
                  const std::vector<Summary> all { windowsOrba, midi2, orbaIn, orbaOut,
                                                   Summary { 8, "Orba", both ("b", "b"), true } };
                  const auto result = endpointPairing::pair (all, 7);
                  expect (result.kind == Kind::midi1Single);
                  expectEquals (result.partner, -1);
                  expect (endpointPairing::pair (all, 8).kind == Kind::midi1Single);
                  expect (endpointPairing::pair (all, 3).kind == Kind::ump);
                  expect (endpointPairing::pair (all, 1).kind == Kind::midi1Paired, "it does not get in a pair's way");
              });

        test ("one-way ports pair as before over a byte stream, as older macOS reports them",
              [&] ()
              {
                  const std::vector<Summary> all { Summary { 1, "Orba", input ("i"), true },
                                                   Summary { 2, "Orba", output ("o"), true } };
                  expect (endpointPairing::pair (all, 1).kind == Kind::midi1Paired);
                  expectEquals (endpointPairing::pair (all, 1).partner, 2);
              });

        test ("two ports recorded as one endpoint are a MIDI 1.0 device on its own, and get in no other's way",
              [&] ()
              {
                  const Summary joined { 7, "Orba", both ("1", "2"), false, true };
                  const std::vector<Summary> all { joined, orbaIn, orbaOut };
                  expect (endpointPairing::pair (all, 7).kind == Kind::midi1Single);
                  expect (endpointPairing::pair (all, 1).kind == Kind::midi1Paired);
              });

        test ("ports recorded apart pair by device ID, whatever they are called",
              [&] ()
              {
                  const std::vector<Summary> all { Summary { 1, "Orba", input ("10 11") },
                                                   Summary { 2, "Orba", input ("20 21") },
                                                   Summary { 3, "Orba", output ("20 22") },
                                                   Summary { 4, "Other", output ("10 12") } };
                  expectEquals (endpointPairing::pair (all, 1).partner, 4);
                  expectEquals (endpointPairing::pair (all, 4).partner, 1);
                  expectEquals (endpointPairing::pair (all, 2).partner, 3);
              });

        test ("halves with different names do not pair",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, Summary { 4, "Other", output ("o") } };
                  expect (endpointPairing::pair (all, 1).kind == Kind::midi1Unpaired);
                  expect (endpointPairing::pair (all, 4).kind == Kind::midi1Unpaired);
              });

        test ("three ports sharing a name are ambiguous, from each of them",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, orbaOut, Summary { 5, "Orba", input ("i") } };
                  for (int i : { 1, 2, 5 })
                      expect (endpointPairing::pair (all, i).kind == Kind::midi1Ambiguous);
              });

        test ("two devices with the same name are ambiguous, and nothing is paired",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, orbaOut, Summary { 5, "Orba", input ("i") },
                                                   Summary { 6, "Orba", output ("o") } };
                  for (int i : { 1, 2, 5, 6 })
                  {
                      const auto result = endpointPairing::pair (all, i);
                      expect (result.kind == Kind::midi1Ambiguous);
                      expectEquals (result.partner, -1);
                  }
              });
    }
};

static Test_EndpointPairing test_EndpointPairing;
