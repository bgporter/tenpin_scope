// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include <set>

#include "midi/midiTypes.h"
#include "midi/ump/channelVoice2.h"

class Test_MainComponent : public TestSuite
{
public:
    Test_MainComponent ()
    : TestSuite ("MainComponent", "app")
    {
    }

    /// Which part of the window a component is in.
    static juce::String areaOf (juce::Component* c)
    {
        for (; c != nullptr; c = c->getParentComponent ())
        {
            if (dynamic_cast<HeaderView*> (c) != nullptr)
                return "header";
            if (dynamic_cast<EventListSettingsView*> (c) != nullptr)
                return "settings";
            if (dynamic_cast<EndpointView*> (c) != nullptr || dynamic_cast<CondenseAllButton*> (c) != nullptr)
                return "endpoint";
            if (dynamic_cast<DataView*> (c) != nullptr)
                return "list";
            if (dynamic_cast<DetailPanel*> (c) != nullptr)
                return "detail";
        }
        return "elsewhere";
    }

    /// The Tab order from the window's start, as the areas it passes through (each once, in order), and every stop.
    static std::pair<juce::StringArray, std::vector<juce::Component*>> tabOrder (MainComponent& main)
    {
        const auto stops = juce::KeyboardFocusTraverser ().getAllComponents (&main);
        juce::StringArray areas;
        for (auto* stop : stops)
            if (areas.isEmpty () || areas[areas.size () - 1] != areaOf (stop))
                areas.add (areaOf (stop));
        return { areas, stops };
    }

    static juce::ApplicationCommandInfo infoFor (MainComponent& main, juce::CommandID id)
    {
        juce::ApplicationCommandInfo info { id };
        main.getCommandInfo (id, info);
        return info;
    }

    static bool ticked (MainComponent& main, juce::CommandID id)
    {
        return (infoFor (main, id).flags & juce::ApplicationCommandInfo::isTicked) != 0;
    }

    /// Stands in for the keyboard focus, which a headless run can't take.
    struct FakeFocus
    {
        explicit FakeFocus (MainComponent& main)
        {
            main.keyboardFocus.get  = [this] { return focused; };
            main.keyboardFocus.give = [this, &main] (juce::Component& c)
            {
                // as JUCE does, nothing hidden or disabled takes it
                if (!c.isEnabled ())
                    return;
                for (auto* shown = &c; shown != &main; shown = shown->getParentComponent ())
                    if (!shown->isVisible ())
                        return;
                focused = &c;
                ++moves;
            };
        }
        juce::Component* focused { nullptr };
        int moves { 0 };
    };

    /// Stands in for the window: the commands' target, and what hears which were invoked.
    struct Commands : juce::ApplicationCommandTarget, juce::ApplicationCommandManagerListener
    {
        explicit Commands (MainComponent& m)
        : main (m)
        {
            manager->registerAllCommandsForTarget (this);
            manager->getKeyMappings ()->resetToDefaultMappings ();
            manager->setFirstCommandTarget (this);
            manager->addListener (this);
            main.bindCommands ();
        }
        ~Commands () override
        {
            manager->removeListener (this);
            manager->setFirstCommandTarget (nullptr);
        }

        /// Clicks a button as a screen reader's toggle does, the one click that happens at once. The command it
        /// invokes would arrive later, so it is delivered here.
        void click (juce::Button& button)
        {
            invoked.clear ();
            button.setToggleState (!button.getToggleState (), juce::sendNotification);
            for (const auto id : invoked)
                main.perform (id, true);
        }

        ApplicationCommandTarget* getNextCommandTarget () override { return nullptr; }
        void getAllCommands (juce::Array<juce::CommandID>& ids) override
        {
            ids.addArray ({ AppCommands::saveCapture, AppCommands::pauseRecording, AppCommands::clearCapture,
                            AppCommands::filterAndDisplay, AppCommands::toggleDetailPanel, AppCommands::openCapture,
                            AppCommands::closeSavedCapture });
        }
        void getCommandInfo (juce::CommandID id, juce::ApplicationCommandInfo& info) override
        {
            // the window's own command, not the main view's
            if (id == AppCommands::toggleDetailPanel)
            {
                info.setInfo ("Detail Panel", "Show or hide the detail panel", "View", 0);
                info.addDefaultKeypress ('i', juce::ModifierKeys::commandModifier);
            }
            else
                main.getCommandInfo (id, info);
        }
        bool perform (const InvocationInfo& info) override { return main.perform (info.commandID); }
        void applicationCommandInvoked (const InvocationInfo& info) override { invoked.add (info.commandID); }
        void applicationCommandListChanged () override {}

        MainComponent& main;
        juce::SharedResourcePointer<juce::ApplicationCommandManager> manager;
        juce::Array<juce::CommandID> invoked;
    };

    /// Where the settings panel's first stop comes in the Tab order.
    size_t firstSettingsStop ()
    {
        const auto stops = tabOrder (*main).second;
        size_t i         = 0;
        while (i + 1 < stops.size () && areaOf (stops[i]) != "settings")
            ++i;
        return i;
    }

    /// What the settings panel scrolls in.
    EventListSettingsViewport& settingsViewport ()
    {
        const auto& children = main->getChildren ();
        const auto found     = std::find_if (children.begin (), children.end (), [] (juce::Component* child)
                                             { return dynamic_cast<EventListSettingsViewport*> (child) != nullptr; });
        jassert (found != children.end ());
        return *dynamic_cast<EventListSettingsViewport*> (*found);
    }

    juce::Button& button (const juce::String& title)
    {
        for (auto* stop : tabOrder (*main).second)
            if (stop->getTitle () == title)
                if (auto* found = dynamic_cast<juce::Button*> (stop))
                    return *found;
        jassertfalse;
        return missingButton;
    }

    void runTest () override
    {
        setup (
            [this] ()
            {
                context     = std::make_unique<AppContext> (juce::File ());
                lookAndFeel = std::make_unique<_10PinLookAndFeel> (*context, juce::File {});
                juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get ());
                endpoint = std::make_unique<MidiEndpointProperties> (juce::ump::EndpointId {});
                endpoint->name = "Synth";
                RuntimeContext runtime { *context };
                MidiProperties { runtime }.endpoints.append (endpoint.get ());
                PersistentContext { *context }.detailPanelVisible = false;
                main = std::make_unique<MainComponent> (*context);
                main->setSize (1200, 800);
                commands = std::make_unique<Commands> (*main);
            });

        tearDown (
            [this] ()
            {
                commands = nullptr;
                main     = nullptr;
                endpoint = nullptr;
                juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
                lookAndFeel = nullptr;
                context     = nullptr;
            });

        test ("Tab goes through the toolbar, the endpoints, then the event list as one stop",
              [this] ()
              {
                  const auto [areas, stops] = tabOrder (*main);
                  expectEquals (areas.joinIntoString (", "), juce::String ("header, endpoint, list"));
                  int listStops = 0;
                  for (auto* stop : stops)
                      listStops += areaOf (stop) == "list" ? 1 : 0;
                  expectEquals (listStops, 1);
                  expectEquals (stops.front ()->getTitle (), juce::String ("Pause recording"));
              });

        test ("an endpoint takes the focus itself, before its buttons",
              [this] ()
              {
                  const auto [areas, stops] = tabOrder (*main);
                  for (auto* stop : stops)
                      // the header's button comes ahead of the cards
                      if (areaOf (stop) == "endpoint" && dynamic_cast<CondenseAllButton*> (stop) == nullptr)
                      {
                          expect (dynamic_cast<EndpointView*> (stop) != nullptr);
                          return;
                      }
                  expect (false, "no endpoint stop");
              });

        test ("the open settings panel comes right after the toolbar; a closed one isn't a stop",
              [this] ()
              {
                  RuntimeContext { *context }.settingsPos = 1.f;
                  expectEquals (tabOrder (*main).first.joinIntoString (", "),
                                juce::String ("header, settings, endpoint, list"));
                  RuntimeContext { *context }.settingsPos = 0.f;
                  expectEquals (tabOrder (*main).first.joinIntoString (", "), juce::String ("header, endpoint, list"));
              });

        test ("while a saved capture is viewed there is nothing to pause, clear or save, only to close",
              [this] ()
              {
                  const auto active = [this] (juce::CommandID id)
                  { return (infoFor (*main, id).flags & juce::ApplicationCommandInfo::isDisabled) == 0; };
                  RuntimeContext runtime { *context };
                  const auto expectStates = [&] (bool viewing)
                  {
                      expect (active (AppCommands::openCapture));
                      expect (active (AppCommands::filterAndDisplay));
                      expect (active (AppCommands::closeSavedCapture) == viewing);
                      expect (active (AppCommands::pauseRecording) != viewing);
                      expect (active (AppCommands::clearCapture) != viewing);
                  };
                  context->capture->ingest.receive (scope::Packet {});
                  runtime.totalRecords = 1;
                  expect (active (AppCommands::saveCapture));
                  expectStates (false);

                  int changes                  = 0;
                  main->onCommandStatusChanged = [&] { ++changes; };
                  runtime.midiProperties.savedCapture = juce::String ("A.10-pin");
                  expectGreaterThan (changes, 0);
                  expectStates (true);
                  expect (!active (AppCommands::saveCapture));

                  int closes                 = 0;
                  main->onCloseSavedCapture = [&] { ++closes; };
                  expect (main->perform (AppCommands::closeSavedCapture));
                  expectEquals (closes, 1);
                  runtime.midiProperties.savedCapture = juce::String ();
                  expectStates (false);
              });

        test ("the detail panel comes last, and only while it shows",
              [this] ()
              {
                  PersistentContext { *context }.detailPanelVisible = true;
                  expectEquals (tabOrder (*main).first.joinIntoString (", "),
                                juce::String ("header, endpoint, list, detail"));
              });

        test ("Space or Return on an endpoint selects it, as a click does",
              [this] ()
              {
                  endpoint->endpointIndex = 3;
                  for (auto* stop : tabOrder (*main).second)
                      if (auto* view = dynamic_cast<EndpointView*> (stop))
                      {
                          expect (view->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
                          expectEquals (RuntimeContext { *context }.selectedEndpoint.get (), 3);
                          RuntimeContext { *context }.selectedEndpoint = -1;
                          expect (view->keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
                          expectEquals (RuntimeContext { *context }.selectedEndpoint.get (), 3);
                          expect (!view->keyPressed (juce::KeyPress ('a')));
                      }
              });

        test ("the open settings panel shows its whole width, beside the scroll bar when it has one",
              [this] ()
              {
                  RuntimeContext { *context }.settingsPos = 1.f;
                  auto& viewport = settingsViewport ();
                  for (int width : { 600, 1200 })
                  {
                      main->setSize (width, 2000);
                      expect (!viewport.getVerticalScrollBar ().isVisible ());
                      expectEquals (viewport.getWidth (), viewport.getViewedComponent ()->getWidth ());

                      main->setSize (width, 400);
                      expect (viewport.getVerticalScrollBar ().isVisible ());
                      expectEquals (viewport.getViewWidth (), viewport.getViewedComponent ()->getWidth ());
                  }
              });

        test ("the settings panel has a border in the divider colour, wherever it is scrolled to",
              [this] ()
              {
                  RuntimeContext { *context }.settingsPos = 1.f;
                  auto& viewport = settingsViewport ();
                  std::set<juce::uint32> borders;
                  for (const auto* spec : PaletteSpec::builtIns ())
                      for (auto appearance : { Appearance::light, Appearance::dark })
                          for (int height : { 400, 2000 })
                          {
                              lookAndFeel->choosePalette (spec->name);
                              lookAndFeel->chooseAppearance (appearance);
                              main->sendLookAndFeelChange ();
                              main->setSize (1200, height);
                              for (int y : { 0, 100 })
                              {
                                  viewport.setViewPosition (0, y);
                                  const juce::Colour border = lookAndFeel->getPalette ().divider.get ();
                                  borders.insert (border.getARGB ());
                                  const auto drawn = viewport.createComponentSnapshot (viewport.getLocalBounds ());
                                  const int right  = drawn.getWidth () - 1;
                                  const int bottom = drawn.getHeight () - 1;
                                  bool whole       = true;
                                  for (int in = 0; in < EventListSettingsViewport::kBorder; ++in)
                                  {
                                      for (int x = 0; x <= right; ++x)
                                          whole = whole && drawn.getPixelAt (x, in) == border
                                                  && drawn.getPixelAt (x, bottom - in) == border;
                                      for (int row = 0; row <= bottom; ++row)
                                          whole = whole && drawn.getPixelAt (in, row) == border
                                                  && drawn.getPixelAt (right - in, row) == border;
                                  }
                                  expect (whole, spec->name + ", " + juce::String (height) + " high, at "
                                                     + juce::String (y));
                                  // and the panel's own background just inside it: scrolled down, the top of the
                                  // scroll bar's strip has no thumb
                                  if (height == 2000 || y > 0)
                                      expect (drawn.getPixelAt (right - EventListSettingsViewport::kBorder,
                                                                EventListSettingsViewport::kBorder)
                                              == lookAndFeel->getPalette ().defaultFill.get ());
                              }
                          }
                  // each palette's two sets were really shown
                  expectEquals (static_cast<int> (borders.size ()), 4);
              });

        test ("Escape closes the settings panel, and does nothing while it is closed",
              [this] ()
              {
                  const juce::KeyPress escape { juce::KeyPress::escapeKey };
                  expect (!main->keyPressed (escape));
                  juce::Button* settingsButton = nullptr;
                  for (auto* stop : tabOrder (*main).second)
                      if (stop->getTitle () == "Filter & Display")
                          settingsButton = dynamic_cast<juce::Button*> (stop);
                  expect (settingsButton != nullptr);
                  if (settingsButton == nullptr)
                      return;
                  commands->click (*settingsButton);
                  expect (main->keyPressed (escape));
                  expect (!settingsButton->getToggleState ());
              });

        test ("the area shortcuts' targets: the first endpoint, the event list, the detail panel's first control",
              [this] ()
              {
                  using Area = MainComponent::Area;
                  expect (dynamic_cast<EndpointView*> (main->focusTarget (Area::sidebar)) != nullptr);
                  expectEquals (areaOf (main->focusTarget (Area::eventList)), juce::String ("list"));
                  expect (main->focusTarget (Area::eventList)->getWantsKeyboardFocus ());
                  expect (main->focusTarget (Area::detailPanel) == nullptr, "a hidden panel has none");
                  PersistentContext { *context }.detailPanelVisible = true;
                  expectEquals (areaOf (main->focusTarget (Area::detailPanel)), juce::String ("detail"));
              });

        test ("with no endpoints, the sidebar shortcut goes to the toolbar's first control",
              [this] ()
              {
                  RuntimeContext runtime { *context };
                  MidiProperties { runtime }.endpoints.remove (endpoint.get ());
                  auto* target = main->focusTarget (MainComponent::Area::sidebar);
                  expect (target != nullptr && target->getTitle () == "Pause recording");
              });

        test ("the toolbar's commands: their names and shortcuts, none disabled",
              [this] ()
              {
                  const auto command = juce::ModifierKeys::commandModifier;
                  const auto check   = [&] (juce::CommandID id, const juce::String& name, const juce::KeyPress& key)
                  {
                      const auto info = infoFor (*main, id);
                      expectEquals (info.shortName, name);
                      expect (info.defaultKeypresses.contains (key), name + " shortcut");
                      expectEquals (info.defaultKeypresses.size (), 1);
                      expect ((info.flags & juce::ApplicationCommandInfo::isDisabled) == 0, name + " enabled");
                  };
                  check (AppCommands::pauseRecording, "Pause Recording", { 'p', command, 0 });
                  check (AppCommands::clearCapture, "Clear Capture", { 'k', command, 0 });
                  check (AppCommands::filterAndDisplay, "Filter & Display",
                         { 'f', command | juce::ModifierKeys::shiftModifier, 0 });
              });

        test ("Save Capture is disabled while there is no packet to save",
              [this] ()
              {
                  RuntimeContext runtime { *context };
                  const auto disabled = [this]
                  {
                      return (infoFor (*main, AppCommands::saveCapture).flags & juce::ApplicationCommandInfo::isDisabled)
                             != 0;
                  };
                  int changes                  = 0;
                  main->onCommandStatusChanged = [&changes] { ++changes; };
                  expect (disabled (), "at launch");

                  using namespace midi_literals;
                  context->capture->ingest.receive (scope::Packet (scope::Midi2NoteOn (1_gr, 1_ch, 60, 0x8000)));
                  runtime.totalRecords = static_cast<int> (context->capture->log.size ());
                  expect (!disabled (), "once a packet is captured");
                  expectEquals (changes, 1);

                  // as the controller does on hearing a Clear
                  context->capture->ingest.clear ();
                  runtime.totalRecords = 0;
                  expect (disabled (), "after Clear");
                  expectEquals (changes, 2);
                  main->onCommandStatusChanged = nullptr;
              });

        test ("Pause Recording and the pause button stay in step, with the global pause",
              [this] ()
              {
                  RuntimeContext runtime { *context };
                  MidiProperties midi { runtime };
                  auto& pause = button ("Pause recording");
                  const auto icon = [&pause]
                  {
                      auto* drawn = dynamic_cast<HeaderButton&> (pause).getIcon ();
                      return drawn->getOutlineAsPath ().toString ();
                  };
                  const auto recordingIcon = icon ();
                  int changes = 0;
                  main->onCommandStatusChanged = [&changes] { ++changes; };

                  expect (main->perform (AppCommands::pauseRecording));
                  expect (midi.pause.get () && pause.getToggleState ());
                  expect (ticked (*main, AppCommands::pauseRecording));
                  expect (changes > 0);

                  expect (icon () != recordingIcon, "the play icon while paused");

                  commands->click (pause);
                  expect (icon () == recordingIcon);
                  expect (!midi.pause.get ());
                  expect (!ticked (*main, AppCommands::pauseRecording));

                  midi.pause = true;
                  expect (pause.getToggleState (), "the button follows the value");
              });

        test ("Clear Capture does what the clear button does",
              [this] ()
              {
                  RuntimeContext runtime { *context };
                  const int before = runtime.clearEvents.get ();
                  expect (main->perform (AppCommands::clearCapture));
                  expectEquals (runtime.clearEvents.get (), before + 1);
                  commands->click (button ("Clear the capture"));
                  expectEquals (runtime.clearEvents.get (), before + 2);
              });

        test ("Filter & Display is ticked while the settings panel is open, however it was opened or closed",
              [this] ()
              {
                  auto& filter = button ("Filter & Display");
                  int changes  = 0;
                  main->onCommandStatusChanged = [&changes] { ++changes; };

                  expect (main->perform (AppCommands::filterAndDisplay));
                  expect (filter.getToggleState () && ticked (*main, AppCommands::filterAndDisplay));
                  expectEquals (changes, 1);
                  expect (main->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)));
                  expect (!ticked (*main, AppCommands::filterAndDisplay));
                  expectEquals (changes, 2);

                  commands->click (filter);
                  expect (ticked (*main, AppCommands::filterAndDisplay));
                  expect (main->perform (AppCommands::filterAndDisplay));
                  expect (!filter.getToggleState ());
              });

        test ("opening the settings panel by command moves the focus to its first toggle; closing gives it back",
              [this] ()
              {
                  FakeFocus focus { *main };
                  auto* list    = main->focusTarget (MainComponent::Area::eventList);
                  focus.focused = list;

                  main->perform (AppCommands::filterAndDisplay);
                  expectEquals (areaOf (focus.focused), juce::String ("settings"));
                  expect (focus.focused == tabOrder (*main).second[firstSettingsStop ()], "the first toggle");

                  main->perform (AppCommands::filterAndDisplay);
                  expect (focus.focused == list, "back where it was");
              });

        test ("closing by command gives the filter button the focus when what had it is gone",
              [this] ()
              {
                  FakeFocus focus { *main };
                  auto gone = std::make_unique<juce::TextEditor> ();
                  main->addAndMakeVisible (*gone);
                  focus.focused = gone.get ();
                  main->perform (AppCommands::filterAndDisplay);
                  auto* inPanel = focus.focused;
                  gone          = nullptr;
                  focus.focused = inPanel;
                  main->perform (AppCommands::filterAndDisplay);
                  expect (focus.focused == &button ("Filter & Display"));
              });

        test ("closing by command gives the filter button the focus when what had it is now disabled",
              [this] ()
              {
                  FakeFocus focus { *main };
                  juce::TextEditor editor;
                  main->addAndMakeVisible (editor);
                  focus.focused = &editor;
                  main->perform (AppCommands::filterAndDisplay);
                  editor.setEnabled (false);
                  main->perform (AppCommands::filterAndDisplay);
                  expect (focus.focused == &button ("Filter & Display"));
              });

        test ("closing by command leaves the focus alone when it is outside the panel",
              [this] ()
              {
                  FakeFocus focus { *main };
                  auto* list = main->focusTarget (MainComponent::Area::eventList);
                  commands->click (button ("Filter & Display"));
                  focus.focused = list;
                  main->perform (AppCommands::filterAndDisplay);
                  expect (focus.focused == list);
                  expectEquals (focus.moves, 0);
              });

        test ("clicking the filter button leaves the focus where it is",
              [this] ()
              {
                  FakeFocus focus { *main };
                  auto& filter = button ("Filter & Display");
                  commands->click (filter);
                  expect (filter.getToggleState ());
                  commands->click (filter);
                  expect (!filter.getToggleState ());
                  expectEquals (focus.moves, 0);
              });

        test ("each toolbar button's tooltip is its name and its command's shortcut",
              [this] ()
              {
                  const auto check = [this] (const juce::String& title, const juce::String& tip, juce::CommandID id)
                  {
                      auto& b         = button (title);
                      const auto keys = commands->manager->getKeyMappings ()->getKeyPressesAssignedToCommand (id);
                      expect (b.isEnabled (), title);
                      expectEquals (b.getCommandID (), id);
                      expectEquals (keys.size (), 1);
                      expectEquals (b.getTooltip (),
                                    tip + " [" + keys.getFirst ().getTextDescriptionWithIcons () + "]");
#if JUCE_MAC
                      expect (b.getTooltip ().containsChar (0x2318), "the Command symbol");
                      expect (!b.getTooltip ().contains ("command +"), b.getTooltip ());
#endif
                  };
                  // Save is disabled with nothing captured, and a disabled button is not what this is about
                  using namespace midi_literals;
                  context->capture->ingest.receive (scope::Packet (scope::Midi2NoteOn (1_gr, 1_ch, 60, 0x8000)));
                  RuntimeContext { *context }.totalRecords = static_cast<int> (context->capture->log.size ());
                  // a button hears of a command change later, but of a binding at once
                  main->bindCommands ();
                  check ("Clear the capture", "Clear the capture", AppCommands::clearCapture);
                  check ("Save the capture", "Save the capture", AppCommands::saveCapture);
                  check ("Pause recording", "Pause recording", AppCommands::pauseRecording);
                  check ("Detail panel", "Show or hide the detail panel", AppCommands::toggleDetailPanel);
                  check ("Filter & Display", "Display and filter settings", AppCommands::filterAndDisplay);
              });

        test ("the pause button's tooltip says Resume while paused; its title stays",
              [this] ()
              {
                  auto& pause = button ("Pause recording");
                  main->perform (AppCommands::pauseRecording);
                  // the manager tells its buttons later; binding again reads the command now
                  main->bindCommands ();
                  expect (pause.getTooltip ().startsWith ("Resume recording ["), pause.getTooltip ());
                  expectEquals (pause.getTitle (), juce::String ("Pause recording"));
                  main->perform (AppCommands::pauseRecording);
                  main->bindCommands ();
                  expect (pause.getTooltip ().startsWith ("Pause recording ["), pause.getTooltip ());
              });

        test ("a click only invokes the button's command, so its action runs once",
              [this] ()
              {
                  RuntimeContext runtime { *context };
                  MidiProperties midi { runtime };
                  auto& pause = button ("Pause recording");
                  commands->invoked.clear ();
                  pause.setToggleState (true, juce::sendNotification);
                  expect (commands->invoked == juce::Array<juce::CommandID> { AppCommands::pauseRecording });
                  expect (!midi.pause.get (), "not until the command arrives");

                  const int before = runtime.clearEvents.get ();
                  commands->click (button ("Clear the capture"));
                  expectEquals (runtime.clearEvents.get (), before + 1);
              });

        test ("other commands are not the toolbar's",
              [this] ()
              {
                  expect (!main->perform (AppCommands::zoomIn));
                  expect (infoFor (*main, AppCommands::zoomIn).shortName.isEmpty ());
              });
    }

private:
    juce::TextButton missingButton;
    std::unique_ptr<AppContext> context;
    std::unique_ptr<_10PinLookAndFeel> lookAndFeel;
    std::unique_ptr<MidiEndpointProperties> endpoint;
    std::unique_ptr<MainComponent> main;
    std::unique_ptr<Commands> commands;
};

static Test_MainComponent testMainComponent;
