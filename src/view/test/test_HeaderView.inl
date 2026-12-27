// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "view/paletteContrast.h"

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

    /// The "Clear filters" link, or nullptr.
    static juce::HyperlinkButton* link (HeaderView& view)
    {
        for (auto* child : view.getChildren ())
            if (auto* found = dynamic_cast<juce::HyperlinkButton*> (child))
                return found;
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

    /// Lays the header out in the app's own look and feel, and checks what holds at any size: each button wide
    /// enough for what it shows, and nothing overlapping or off the edge. Returns how many buttons are labelled.
    int checkLayout (int width, float textHeight, bool narrowed)
    {
        AppContext context { juce::File () };
        RuntimeContext runtime { context };
        PersistentContext persistent { context };
        persistent.eventViewContext.textHeight = textHeight;
        runtime.shownRecords                   = 1234;
        runtime.totalRecords                   = 98765;
        runtime.filterNarrowed                 = narrowed;
        _10PinLookAndFeel lookAndFeel { context, juce::File {} };
        HeaderView view { context };
        view.setLookAndFeel (&lookAndFeel);
        view.setSize (width, HeaderView::kHeight);

        const auto where = juce::String (width) + " wide, text " + juce::String (textHeight);
        int labelled     = 0;
        for (const auto [paused, viewing] : { std::pair { false, true }, { false, false }, { true, false } })
        {
            runtime.midiProperties.pause        = paused;
            runtime.midiProperties.savedCapture = juce::String (viewing ? "A.10-pin" : "");
            labelled                     = 0;
            for (const auto* title : { "Pause recording", "Clear the capture", "Save the capture", "Detail panel",
                                       "Filter & Display" })
            {
                auto* b = button (view, title);
                expect (b != nullptr, title);
                if (b == nullptr)
                    continue;
                labelled += b->isLabelShown () ? 1 : 0;
                expectGreaterOrEqual (b->getWidth (), b->isLabelShown () ? b->labelledWidth () : b->getHeight (),
                                      where + ": " + title);
            }
            for (auto* one : view.getChildren ())
            {
                if (!one->isVisible ())
                    continue;
                expect (view.getLocalBounds ().contains (one->getBounds ()), where + ": " + one->getTitle ());
                for (auto* other : view.getChildren ())
                    if (other != one && other->isVisible ())
                        expect (!other->getBounds ().intersects (one->getBounds ()), where + ": overlap");
            }
        }
        view.setLookAndFeel (nullptr);
        return labelled;
    }

    /// The width of the Clear button, label and all, in a wide window at this text size.
    static int clearWidth (float textHeight)
    {
        AppContext context { juce::File () };
        PersistentContext persistent { context };
        persistent.eventViewContext.textHeight = textHeight;
        _10PinLookAndFeel lookAndFeel { context, juce::File {} };
        HeaderView view { context };
        view.setLookAndFeel (&lookAndFeel);
        view.setSize (1100, HeaderView::kHeight);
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

        test ("while a saved capture is viewed the chip says so, with a button beside it that closes it", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  view.setSize (1200, HeaderView::kHeight);
                  auto* close = button (view, "Close the saved capture");
                  expect (close != nullptr);
                  if (close == nullptr)
                      return;
                  expect (!close->isVisible ());
                  const int pauseX = button (view, "Pause recording")->getX ();

                  runtime.midiProperties.savedCapture = juce::String ("A.10-pin");
                  auto* chip = label (view, "Saved capture");
                  expect (chip != nullptr);
                  expect (close->isVisible ());
                  if (chip != nullptr)
                      expectGreaterThan (close->getX (), chip->getRight ());
                  int closes   = 0;
                  view.onClose = [&] { ++closes; };
                  view.closeSavedCapture ();
                  expectEquals (closes, 1);

                  runtime.midiProperties.savedCapture = juce::String ();
                  expect (label (view, "Recording") != nullptr);
                  expect (!close->isVisible ());
                  expectEquals (button (view, "Pause recording")->getX (), pauseX);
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

        test ("capture controls sit together at the left, and save, detail and filter at the right", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  view.setSize (1100, HeaderView::kHeight);
                  auto* chip   = label (view, "Recording");
                  auto* pause  = button (view, "Pause recording");
                  auto* clear  = button (view, "Clear the capture");
                  auto* save   = button (view, "Save the capture");
                  auto* detail = button (view, "Detail panel");
                  auto* filter = button (view, "Filter & Display");
                  if (chip == nullptr || pause == nullptr || clear == nullptr || save == nullptr || detail == nullptr
                      || filter == nullptr)
                  {
                      expect (false, "a control is missing");
                      return;
                  }
                  expectLessThan (chip->getRight (), pause->getX ());
                  expectLessThan (pause->getRight (), clear->getX ());
                  expectLessThan (clear->getRight (), view.getWidth () / 2);
                  expectGreaterThan (save->getX (), view.getWidth () / 2);
                  expectLessThan (save->getRight (), detail->getX ());
                  expectLessThan (detail->getRight (), filter->getX ());
              });

        test ("the record count shows with no filter, and as shown of total with one", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  view.setSize (1100, HeaderView::kHeight);
                  expect (label (view, "0 records") != nullptr);
                  runtime.totalRecords = 1;
                  expect (label (view, "1 record") != nullptr);
                  runtime.totalRecords = 1234567;
                  expect (label (view, "1,234,567 records") != nullptr);

                  runtime.shownRecords   = 40;
                  runtime.filterNarrowed = true;
                  expect (label (view, "showing 40 of 1,234,567 records") != nullptr);
              });

        test ("clear filters shows only while narrowed, and turns the filters and muted endpoints back on", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  PersistentContext persistent { context };
                  HeaderView view { context };
                  view.setSize (1100, HeaderView::kHeight);
                  auto* clear = link (view);
                  expect (clear != nullptr && !clear->isVisible ());
                  if (clear == nullptr)
                      return;

                  persistent.eventViewContext.groupMask = 1;
                  runtime.filterNarrowed                = true;
                  expect (clear->isVisible ());

                  clear->onClick ();
                  expectEquals (persistent.eventViewContext.groupMask.get (), FilterSettings::allBits);
                  expectEquals (runtime.showAllEndpoints.get (), 1);
              });

        test ("the filter button is dotted while a filter is narrowing the list", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  auto* filter = button (view, "Filter & Display");
                  expect (filter != nullptr && !filter->isDotted ());
                  runtime.filterNarrowed = true;
                  expect (filter != nullptr && filter->isDotted ());
              });

        test ("the detail button is down while the detail panel shows", [&] ()
              {
                  AppContext context { juce::File () };
                  PersistentContext persistent { context };
                  persistent.detailPanelVisible = false;
                  HeaderView view { context };
                  auto* detail = button (view, "Detail panel");
                  expect (detail != nullptr && !detail->getToggleState ());
                  persistent.detailPanelVisible = true;
                  expect (detail != nullptr && detail->getToggleState ());
              });

        test ("every button is labelled where there is room, at any text size", [&] ()
              {
                  for (const float textHeight : { 8.0f, 14.0f, 24.0f })
                      for (const bool narrowed : { false, true })
                          expectEquals (checkLayout (1100, textHeight, narrowed), 5);
              });

        test ("the layout holds at the window's least width", [&] ()
              {
                  for (const float textHeight : { 8.0f, 14.0f, 24.0f })
                      for (const bool narrowed : { false, true })
                          checkLayout (600, textHeight, narrowed);
              });

        test ("labels give way filter first, then save and detail, then pause and clear", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  runtime.shownRecords   = 1234;
                  runtime.totalRecords   = 98765;
                  runtime.filterNarrowed = true;
                  HeaderView view { context };
                  int last = 5;
                  for (int width = 1100; width >= 600; width -= 4)
                  {
                      view.setSize (width, HeaderView::kHeight);
                      const auto shown = [&view] (const char* title) { return button (view, title)->isLabelShown (); };
                      const bool filter = shown ("Filter & Display"), save = shown ("Save the capture");
                      const bool detail = shown ("Detail panel"), pause = shown ("Pause recording");
                      const bool clear  = shown ("Clear the capture");
                      expect (save == detail && pause == clear);
                      expect (!filter || save);
                      expect (!save || pause);
                      const int count = filter + save + detail + pause + clear;
                      expectLessOrEqual (count, last);
                      last = count;
                  }
                  expectLessThan (last, 5);
              });

        test ("the buttons stay put as the counts grow during a capture", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  for (const bool narrowed : { false, true })
                  {
                      runtime.filterNarrowed = narrowed;
                      for (int width = 600; width <= 1100; width += 20)
                      {
                          view.setSize (width, HeaderView::kHeight);
                          juce::String first;
                          for (const int count : { 1, 9999, 999999 })
                          {
                              runtime.shownRecords = count;
                              runtime.totalRecords = count;
                              juce::String bounds;
                              for (const auto* title : { "Pause recording", "Clear the capture", "Save the capture",
                                                         "Detail panel", "Filter & Display" })
                                  bounds << button (view, title)->getBounds ().toString () << "; ";
                              if (first.isEmpty ())
                                  first = bounds;
                              expectEquals (bounds, first, juce::String (width) + " wide");
                          }
                      }
                  }
              });

        test ("a new count lays out the count alone, until it is longer than the buttons leave room for", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  view.setSize (1100, HeaderView::kHeight);
                  auto* clear     = button (view, "Clear the capture");
                  const auto home = clear->getBounds ();

                  // moved away, it stays there until the buttons are laid out again
                  clear->setBounds (home.translated (1, 0));
                  runtime.totalRecords = 12345;
                  expect (clear->getBounds () == home.translated (1, 0));
                  auto* count = label (view, "12,345 records");
                  expect (count != nullptr);
                  if (count != nullptr)
                      expectGreaterOrEqual (count->getWidth (), juce::GlyphArrangement::getStringWidthInt (
                                                                    count->getFont (), count->getText ()));

                  runtime.totalRecords = 12345678;
                  expect (clear->getBounds () == home);
                  // and again when a clear makes the count short
                  clear->setBounds (home.translated (1, 0));
                  runtime.totalRecords = 0;
                  expect (clear->getBounds () == home);
              });

        test ("past six digits, the buttons are laid out again only when a count gains or loses a digit", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  view.setSize (1100, HeaderView::kHeight);
                  auto* clear     = button (view, "Clear the capture");
                  const auto home = clear->getBounds ();
                  runtime.totalRecords = 888888;

                  // moved away, it stays there until the buttons are laid out again
                  const auto laidOutAt = [&] (int count)
                  {
                      clear->setBounds (home.translated (1, 0));
                      runtime.totalRecords = count;
                      return clear->getBounds () == home;
                  };
                  expect (!laidOutAt (999999));
                  expect (laidOutAt (1000000));
                  expect (!laidOutAt (1000001));
                  expect (!laidOutAt (9999999));
                  expect (laidOutAt (10000000));
                  expect (laidOutAt (1000000000), "ten digits");
                  expect (!laidOutAt (std::numeric_limits<int>::max ()));
                  expect (laidOutAt (0), "cleared");
              });

        test ("the count says when it is only the last of the records", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  HeaderView view { context };
                  view.setSize (1400, HeaderView::kHeight);
                  runtime.shownRecords   = 312;
                  runtime.totalRecords   = 10000;
                  runtime.recordsDropped = true;
                  expect (label (view, "last 10,000 records") != nullptr);
                  runtime.filterNarrowed = true;
                  expect (label (view, "showing 312 of last 10,000 records") != nullptr);
                  runtime.recordsDropped = false;
                  expect (label (view, "showing 312 of 10,000 records") != nullptr);
              });

        test ("the line under the header is the palette's divider, which shows against the window", [&] ()
              {
                  for (const auto appearance : { Appearance::dark, Appearance::light })
                  {
                      AppContext context { juce::File () };
                      PersistentContext persistent { context };
                      persistent.appearance = appearance;
                      _10PinLookAndFeel lookAndFeel { context, juce::File {} };
                      HeaderView view { context };
                      view.setLookAndFeel (&lookAndFeel);
                      view.setSize (900, HeaderView::kHeight);

                      const auto& palette      = lookAndFeel.getPalette ();
                      const juce::Colour rule   = palette.divider.get ();
                      const juce::Colour window = palette.windowBackground.get ();
                      const auto drawn          = view.createComponentSnapshot (view.getLocalBounds ());
                      expect (drawn.getPixelAt (450, HeaderView::kHeight - 1) == rule);
                      expectGreaterThan (paletteContrast::ratio (rule, window), 2.0);
                      view.setLookAndFeel (nullptr);
                  }
              });

        test ("labels grow with the text size, up to 16", [&] ()
              {
                  expectGreaterThan (clearWidth (16.0f), clearWidth (14.0f));
                  expectEquals (clearWidth (24.0f), clearWidth (16.0f));
                  expectLessThan (clearWidth (8.0f), clearWidth (14.0f));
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
                  runtime.shownRecords   = 1234567;
                  runtime.totalRecords   = 7654321;
                  runtime.filterNarrowed = true;
                  HeaderView view { context };

                  view.setSize (1100, HeaderView::kHeight);
                  expect (label (view, "showing 1,234,567 of 7,654,321 records") != nullptr);
                  view.setSize (460, HeaderView::kHeight);
                  expect (label (view, "1,234,567 of 7,654,321") != nullptr);
              });
    }
};

static Test_HeaderView testHeaderView;
