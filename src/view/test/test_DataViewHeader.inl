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

#include "midi/ump/channelVoice2.h"

class Test_DataViewHeader : public TestSuite
{
public:
    Test_DataViewHeader ()
    : TestSuite ("DataViewHeader", "view")
    {
    }

    void runTest () override
    {
        test ("the Source title's tooltip names the one endpoint, with both arrows",
              [&] ()
              {
                  using namespace scope;
                  using namespace midi_literals;
                  AppContext context { juce::File () };
                  const int endpoint = context.capture->addEndpoint ("Keyboard");
                  DataViewHeader header { context };
                  expect (tooltipOf (header, "Source").contains (juce::String::fromUTF8 ("(\u2190)")));

                  Packet packet { Midi2NoteOn (1_gr, 1_ch, 60, 0x8000) };
                  packet.endpointIndex = endpoint;
                  context.capture->log.append (packet);
                  expectEquals (tooltipOf (header, "Source"),
                                juce::String::fromUTF8 ("Every record is from (\u2190) or to (\u2192) Keyboard"));
              });
    }

private:
    /// The tooltip of the header's title with this text.
    static juce::String tooltipOf (DataViewHeader& header, const juce::String& text)
    {
        for (auto* child : header.getChildren ())
            if (auto* label = dynamic_cast<juce::Label*> (child); label != nullptr && label->getText () == text)
                return label->getTooltip ();
        return {};
    }
};

static Test_DataViewHeader testDataViewHeader;
