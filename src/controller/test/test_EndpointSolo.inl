#include <juce_core/juce_core.h>

class Test_EndpointSolo : public TestSuite
{
public:
    Test_EndpointSolo ()
    : TestSuite ("EndpointSolo", "controller")
    {
    }

    void runTest () override
    {
        using Hidden = EndpointSolo::Hidden;
        using Event  = EndpointSolo::Event;

        test ("a solo shows its endpoint, even a hidden one, and hides every other",
              [&] ()
              {
                  EndpointSolo solo;
                  const auto out = solo.solo (2, Hidden { { 0, false }, { 1, true }, { 2, true } });
                  expect (out.hidden == (Hidden { { 0, true }, { 1, true }, { 2, false } }));
                  expect (out.event == Event::started);
                  expectEquals (out.endpoint, 2);
                  expect (solo.soloed () == 2);
              });

        test ("a solo on another endpoint moves the solo; ending it brings back the flags from before the first",
              [&] ()
              {
                  EndpointSolo solo;
                  const Hidden before { { 0, false }, { 1, true }, { 2, false } };
                  solo.solo (0, before);
                  const auto moved = solo.solo (2, Hidden { { 0, true }, { 1, true }, { 2, true } });
                  expect (moved.hidden == (Hidden { { 0, true }, { 1, true }, { 2, false } }));
                  expect (moved.event == Event::moved);
                  expectEquals (moved.endpoint, 2);
                  expect (solo.soloed () == 2);

                  const auto ended = solo.solo (2, moved.hidden);
                  expect (ended.hidden == before);
                  expect (ended.event == Event::ended);
                  expectEquals (ended.endpoint, 2);
                  expect (!solo.soloed ().has_value ());
              });

        test ("showing every endpoint opens every eye and ends a solo without bringing the old flags back",
              [&] ()
              {
                  EndpointSolo solo;
                  const Hidden all { { 0, false }, { 1, false }, { 2, false } };
                  expect (solo.showAll (Hidden { { 0, false }, { 1, true }, { 2, false } }).hidden == all);

                  const auto soloed = solo.solo (0, Hidden { { 0, false }, { 1, true }, { 2, false } });
                  const auto out    = solo.showAll (soloed.hidden);
                  expect (out.hidden == all);
                  expect (out.endedSolo);
                  expect (!solo.soloed ().has_value ());
              });

        test ("a click on any eye during a solo ends it and brings back the flags from before; with no solo it does nothing",
              [&] ()
              {
                  EndpointSolo solo;
                  expect (!solo.eyeClicked (Hidden { { 0, false } }).has_value ());

                  const Hidden before { { 0, false }, { 1, true }, { 2, false } };
                  solo.solo (1, before);
                  // the click on endpoint 2's eye has already opened it
                  const auto out = solo.eyeClicked (Hidden { { 0, true }, { 1, false }, { 2, false } });
                  expect (out.has_value ());
                  if (!out)
                      return;
                  expect (out->hidden == before);
                  expect (out->event == Event::ended);
                  expectEquals (out->endpoint, 1);
                  expect (!solo.soloed ().has_value ());
                  expect (!solo.eyeClicked (before).has_value (), "the solo is over");
              });

        test ("an endpoint that appears during a solo is hidden, and shows when the solo ends; with no solo, it is left",
              [&] ()
              {
                  EndpointSolo solo;
                  expect (!solo.endpointAdded (3, Hidden { { 0, false } }).has_value ());

                  solo.solo (0, Hidden { { 0, false }, { 1, true } });
                  const auto added = solo.endpointAdded (2, Hidden { { 0, false }, { 1, true }, { 2, false } });
                  expect (added.has_value ());
                  if (!added)
                      return;
                  expect (*added == (Hidden { { 0, false }, { 1, true }, { 2, true } }));

                  const auto ended = solo.solo (0, *added);
                  expect (ended.hidden == (Hidden { { 0, false }, { 1, true }, { 2, false } }));
              });

        test ("the soloed endpoint's row removed ends the solo and brings back the others; another's is forgotten",
              [&] ()
              {
                  EndpointSolo solo;
                  expect (!solo.endpointRemoved (1, Hidden { { 0, false } }).has_value ());

                  solo.solo (1, Hidden { { 0, false }, { 1, false }, { 2, true } });
                  // another endpoint's row going changes nothing, and its flag is not brought back
                  expect (!solo.endpointRemoved (2, Hidden { { 0, true }, { 1, false } }).has_value ());
                  expect (solo.soloed () == 1);

                  const auto out = solo.endpointRemoved (1, Hidden { { 0, true } });
                  expect (out.has_value ());
                  if (!out)
                      return;
                  expect (out->hidden == (Hidden { { 0, false } }));
                  expect (out->event == Event::endedByRemoval);
                  expectEquals (out->endpoint, 1);
                  expect (!solo.soloed ().has_value ());
              });
    }
};

static Test_EndpointSolo testEndpointSolo;
