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

    /// The header button with this screen reader title, or nullptr.
    static HeaderButton* button (HeaderView& view, const juce::String& title)
    {
        for (auto* c : view.getChildren ())
            if (auto* b = dynamic_cast<HeaderButton*> (c); b != nullptr && b->getTitle () == title)
                return b;
        return nullptr;
    }

    /// Lays the header out in the app's own look and feel, and checks what holds at any size: the buttons showing
    /// these labels (or icons alone), each wide enough for its label, and nothing overlapping or off the edge.
    void checkLayout (int width, int sidebar, float textHeight, bool captureLabelled, bool filterLabelled)
    {
        AppContext context { juce::File () };
        RuntimeContext runtime { context };
        PersistentContext persistent { context };
        persistent.eventViewContext.textHeight = textHeight;
        runtime.sidebarWidth                   = sidebar;
        _10PinLookAndFeel lookAndFeel { context, juce::File {} };
        HeaderView view { context };
        view.setLookAndFeel (&lookAndFeel);
        view.setSize (width, HeaderView::kHeight);

        const auto where = juce::String (width) + " wide, sidebar " + juce::String (sidebar) + ", text "
                           + juce::String (textHeight);
        for (const bool paused : { false, true })
        {
            runtime.midiProperties.pause = paused;
            for (const auto& [title, labelled] : { std::pair { "Clear the capture", captureLabelled },
                                                   { "Save the capture", captureLabelled },
                                                   { "Pause recording", captureLabelled },
                                                   { "Filter & Display", filterLabelled } })
            {
                auto* b = button (view, title);
                expect (b != nullptr, title);
                if (b == nullptr)
                    continue;
                expect (b->isLabelShown () == labelled, where + ": " + title);
                expectGreaterOrEqual (b->getWidth (), b->isLabelShown () ? b->labelledWidth () : b->getHeight (),
                                      where + ": " + title);
                expect (view.getLocalBounds ().contains (b->getBounds ()), where + ": " + title);
                for (auto* other : view.getChildren ())
                    if (other != b && other->isVisible ())
                        expect (!other->getBounds ().intersects (b->getBounds ()), where + ": " + title);
            }
        }
        view.setLookAndFeel (nullptr);
    }

    /// The width of the Clear button, label and all, in a wide window at this sidebar width and text size.
    static int clearWidth (int sidebar, float textHeight)
    {
        AppContext context { juce::File () };
        RuntimeContext runtime { context };
        PersistentContext persistent { context };
        persistent.eventViewContext.textHeight = textHeight;
        runtime.sidebarWidth                   = sidebar;
        _10PinLookAndFeel lookAndFeel { context, juce::File {} };
        HeaderView view { context };
        view.setLookAndFeel (&lookAndFeel);
        view.setSize (900, HeaderView::kHeight);
        const int width = button (view, "Clear the capture")->getWidth ();
        view.setLookAndFeel (nullptr);
        return width;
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

        test ("every button is labelled at the default width, at any text size", [&] ()
              {
                  for (const float textHeight : { 8.0f, 14.0f, 24.0f })
                      checkLayout (900, 200, textHeight, true, true);
              });

        test ("labels grow with the text size, up to 16, where the sidebar has room", [&] ()
              {
                  expectGreaterThan (clearWidth (400, 16.0f), clearWidth (400, 14.0f));
                  expectEquals (clearWidth (400, 24.0f), clearWidth (400, 16.0f));
                  expectLessThan (clearWidth (400, 8.0f), clearWidth (400, 14.0f));
                  // in a narrower sidebar they grow only as far as they fit, and never turn into icons for it
                  bool grewPartWay = false;
                  for (int sidebar = 150; sidebar <= 200; sidebar += 2)
                  {
                      const int usual = clearWidth (sidebar, 14.0f);
                      const int large = clearWidth (sidebar, 24.0f);
                      expectGreaterOrEqual (large, usual, juce::String (sidebar));
                      grewPartWay = grewPartWay || (large > usual && large < clearWidth (400, 24.0f));
                  }
                  expect (grewPartWay);
              });

        test ("the capture buttons collapse to icons together where their labels don't fit the sidebar", [&] ()
              { checkLayout (900, 150, 14.0f, false, true); });

        test ("the filter button collapses to its icon in a window too narrow for its label", [&] ()
              { checkLayout (560, 400, 14.0f, true, false); });

        test ("the filter button gives up its label rather than cut off the filter counts", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  runtime.sidebarWidth = 400;
                  _10PinLookAndFeel lookAndFeel { context, juce::File {} };
                  HeaderView view { context };
                  view.setLookAndFeel (&lookAndFeel);
                  view.setSize (700, HeaderView::kHeight);
                  auto* filter = button (view, "Filter & Display");
                  expect (filter != nullptr && filter->isLabelShown ());

                  runtime.shownRecords   = 1234567;
                  runtime.totalRecords   = 7654321;
                  runtime.filterNarrowed = true;
                  expect (filter != nullptr && !filter->isLabelShown ());
                  expect (label (view, "1234567 of 7654321") != nullptr);
                  view.setLookAndFeel (nullptr);
              });

        test ("the pause button's label says what a click would do", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  auto* pause = button (view, "Pause recording");
                  expect (pause != nullptr);
                  if (pause == nullptr)
                      return;
                  expectEquals (pause->getButtonText (), juce::String ("Pause"));
                  runtime.midiProperties.pause = true;
                  expectEquals (pause->getButtonText (), juce::String ("Resume"));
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
