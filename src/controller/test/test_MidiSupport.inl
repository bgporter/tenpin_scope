// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

class Test_MidiSupport : public TestSuite
{
public:
    Test_MidiSupport ()
    : TestSuite ("MidiSupport", "controller")
    {
    }

    void runTest () override
    {
        using namespace midiSupport;
        const auto expectProblem = [this] (const Facts& facts, Problem expected)
        { expect (problemIn (facts) == expected, messageFor (problemIn (facts))); };

        test ("there is no problem while Windows MIDI Services is in use, from Windows 11 25H2 on",
              [&] ()
              {
                  expectProblem ({ 26200, true, false, false }, Problem::none);
                  expectProblem ({ 26300, true, true, false }, Problem::none);
              });

        test ("an older Windows is the problem, even where the API loads or something else is wrong too",
              [&] ()
              {
                  expectProblem ({ 26100, true, true, false }, Problem::windowsTooOld);
                  expectProblem ({ 26100, false, false, false }, Problem::windowsTooOld);
                  expectProblem ({ 19045, false, true, true }, Problem::windowsTooOld);
                  expectProblem ({}, Problem::windowsTooOld);
              });

        test ("a missing API, legacy mode and a service that is not there are told apart",
              [&] ()
              {
                  expectProblem ({ 26200, false, false, false }, Problem::apiMissing);
                  expectProblem ({ 26200, false, true, true }, Problem::legacyMode);
                  expectProblem ({ 26200, false, true, false }, Problem::serviceUnavailable);
              });

        test ("each problem has its own message, which names Windows MIDI Services",
              [&] ()
              {
                  juce::StringArray messages;
                  for (const auto problem : { Problem::windowsTooOld, Problem::apiMissing, Problem::legacyMode,
                                              Problem::serviceUnavailable })
                  {
                      expect (messageFor (problem).contains ("needs Windows MIDI Services"));
                      expect (messages.addIfNotAlreadyThere (messageFor (problem)));
                  }
                  expect (messageFor (Problem::none).isEmpty ());
              });

        test ("only legacy mode's message has a link, whose words are in it and whose address is not",
              [&] ()
              {
                  const auto link = linkFor (Problem::legacyMode);
                  expect (link.text.isNotEmpty () && messageFor (Problem::legacyMode).contains (link.text));
                  expect (link.address.startsWith ("https://"));
                  // the dialog cuts off an address too long for one line
                  expect (!messageFor (Problem::legacyMode).contains ("://"));
                  for (const auto problem : { Problem::none, Problem::windowsTooOld, Problem::apiMissing,
                                              Problem::serviceUnavailable })
                      expect (linkFor (problem).address.isEmpty ());
              });
    }
};

static Test_MidiSupport testMidiSupport;
