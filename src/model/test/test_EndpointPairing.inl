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

class Test_EndpointPairing : public TestSuite
{
public:
    Test_EndpointPairing ()
    : TestSuite ("EndpointPairing", "model")
    {
    }

    using Summary = endpointPairing::Summary;
    using Kind    = DeviceKind;

    void runTest () override
    {
        const Summary orbaIn { 1, "Orba", true, false };
        const Summary orbaOut { 2, "Orba", false, true };
        const Summary midi2 { 3, "Synth", true, true };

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

        test ("halves with different names do not pair",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, Summary { 4, "Other", false, true } };
                  expect (endpointPairing::pair (all, 1).kind == Kind::midi1Unpaired);
                  expect (endpointPairing::pair (all, 4).kind == Kind::midi1Unpaired);
              });

        test ("three ports sharing a name are ambiguous, from each of them",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, orbaOut, Summary { 5, "Orba", true, false } };
                  for (int i : { 1, 2, 5 })
                      expect (endpointPairing::pair (all, i).kind == Kind::midi1Ambiguous);
              });

        test ("two devices with the same name are ambiguous, and nothing is paired",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, orbaOut, Summary { 5, "Orba", true, false },
                                                   Summary { 6, "Orba", false, true } };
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
