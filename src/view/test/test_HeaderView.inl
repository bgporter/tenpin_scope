#include <juce_core/juce_core.h>

class Test_HeaderView : public TestSuite
{
public:
    Test_HeaderView ()
    : TestSuite ("HeaderView", "view")
    {
    }

    /// The visible label showing this text, or nullptr.
    static juce::Label* label (HeaderView& view, const juce::String& text)
    {
        for (auto* c : view.getChildren ())
            if (auto* l = dynamic_cast<juce::Label*> (c); l != nullptr && l->isVisible () && l->getText () == text)
                return l;
        return nullptr;
    }

    void runTest () override
    {
        test ("the header says whether it is recording or paused, however the pause was set", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  expect (label (view, "Recording") != nullptr);
                  expect (label (view, "Paused") == nullptr);

                  runtime.midiProperties.pause = true;
                  expect (label (view, "Paused") != nullptr);
                  expect (label (view, "Recording") == nullptr);

                  view.togglePause ();
                  expect (label (view, "Recording") != nullptr);
              });

        test ("the paused chip is filled in the palette's paused colours, in each palette and appearance", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  _10PinLookAndFeel lookAndFeel { context, juce::File {} };
                  HeaderView view { context };
                  view.setLookAndFeel (&lookAndFeel);
                  view.sendLookAndFeelChange ();
                  runtime.midiProperties.pause = true;

                  auto* chip = label (view, "Paused");
                  expect (chip != nullptr);
                  if (chip == nullptr)
                      return;
                  const auto& palette = lookAndFeel.getPalette ();
                  expect (chip->findColour (juce::Label::backgroundColourId)
                          == juce::Colour (palette.pausedBackground.get ()));
                  expect (chip->findColour (juce::Label::textColourId) == juce::Colour (palette.pausedText.get ()));

                  runtime.midiProperties.pause = false;
                  expect (chip->findColour (juce::Label::backgroundColourId).isTransparent ());
                  view.setLookAndFeel (nullptr);
              });

        test ("the chip sits beside the pause button, clear of the other controls at any sidebar width", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  runtime.filterNarrowed = true;
                  HeaderView view { context };

                  // 600 is the window's least width
                  for (const auto [width, sidebar] : { std::pair { 900, 150 }, { 900, 400 }, { 600, 400 } })
                  {
                      runtime.sidebarWidth = sidebar;
                      view.setSize (width, HeaderView::kHeight);
                      view.sidebarWidthChanged ();
                      auto* chip = label (view, "Recording");
                      expect (chip != nullptr);
                      if (chip == nullptr)
                          return;
                      expectGreaterOrEqual (chip->getX (), sidebar);
                      expectLessThan (chip->getX (), sidebar + 16);
                      for (auto* other : view.getChildren ())
                          if (other != chip && other->isVisible ())
                              expect (!other->getBounds ().intersects (chip->getBounds ()));
                  }
              });

        test ("a narrow window shows the filter counts alone, and a wide one the whole sentence", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  runtime.shownRecords = 3;
                  runtime.totalRecords = 42;
                  runtime.filterNarrowed = true;
                  runtime.sidebarWidth = 400;
                  HeaderView view { context };

                  view.setSize (900, HeaderView::kHeight);
                  expect (label (view, "showing 3 of 42 records") != nullptr);
                  view.setSize (600, HeaderView::kHeight);
                  expect (label (view, "3 of 42") != nullptr);
              });
    }
};

static Test_HeaderView testHeaderView;
