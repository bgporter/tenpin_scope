// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
