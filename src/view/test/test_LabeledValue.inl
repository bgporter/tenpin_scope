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

#include "view/labeledValue.h"
#include "view/lookAndFeel.h"
#include "model/persistentContext.h"

class Test_LabeledValue : public TestSuite
{
public:
    Test_LabeledValue ()
    : TestSuite ("LabeledValue", "view")
    {
    }

    void runTest () override
    {
        setup (
            [this] ()
            {
                context     = std::make_unique<AppContext> (juce::File ());
                lookAndFeel = std::make_unique<_10PinLookAndFeel> (*context, juce::File {});
                juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get ());
            });

        tearDown (
            [this] ()
            {
                juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
                lookAndFeel = nullptr;
                context     = nullptr;
            });

        test ("values sit on one baseline, whichever of the two fonts their text uses",
              [&] ()
              {
                  for (float textHeight : { 11.f, 14.f, 20.f, 32.f })
                  {
                      PersistentContext { *context }.eventViewContext.textHeight = textHeight;
                      const auto size     = " at text height " + juce::String (textHeight);
                      const auto expected = lowestInk ("", "x", textHeight);
                      expectWithinAbsoluteError (lowestInk ("x", "", textHeight), expected, 1, "label only" + size);
                      expectWithinAbsoluteError (lowestInk ("x", "x", textHeight), expected, 1, "label, value" + size);
                  }
              });
    }

private:
    /// The lowest pixel row a value inks, drawn four times size in a box as high as EventView gives it. An "x"
    /// stands on the baseline in both fonts.
    int lowestInk (const juce::String& label, const juce::String& value, float textHeight)
    {
        LabeledValue labeled { *context, label, juce::Colours::white, value, juce::Colours::white };
        labeled.setBounds (0, 0, 200, static_cast<int> (std::ceil (textHeight)));
        const auto image = labeled.createComponentSnapshot (labeled.getLocalBounds (), true, 4.0f);
        for (int y = image.getHeight () - 1; y >= 0; --y)
            for (int x = 0; x < image.getWidth (); ++x)
                if (image.getPixelAt (x, y).getAlpha () > 127)
                    return y;
        return -1;
    }

    std::unique_ptr<AppContext> context;
    std::unique_ptr<_10PinLookAndFeel> lookAndFeel;
};

static Test_LabeledValue testLabeledValue;
