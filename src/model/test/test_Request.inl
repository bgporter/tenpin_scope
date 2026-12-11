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

class Test_Request : public TestSuite
{
public:
    Test_Request ()
    : TestSuite ("Request", "model")
    {
    }

    void runTest () override
    {
        constexpr double late = kNoReplySeconds + 0.1;

        test ("a new request is not asked",
              [&] ()
              {
                  Request r { "get", true };
                  expect (r.status (100.0) == RequestStatus::none);
                  expect (!r.isOpen ());
                  expect (!r.wentOut ());
              });

        test ("one asked and never sent reads as not sent after the timeout, and is not out",
              [&] ()
              {
                  Request r { "switch", false };
                  r.ask (10.0, false);
                  expect (r.status (10.5) == RequestStatus::pending);
                  expect (!r.on ());
                  expect (r.status (10.0 + late) == RequestStatus::notSent);
                  expect (!r.isOut ());
                  expect (!r.wentOut ());
              });

        test ("one queued waits its turn without timing out",
              [&] ()
              {
                  Request r { "get", true };
                  r.queue ();
                  expect (r.status (1000.0) == RequestStatus::pending);
                  r.releaseIfTimedOut (1000.0);
                  expect (r.isPending ());
              });

        test ("one sent waits, reads as no reply after the timeout, and a reply after that still answers it",
              [&] ()
              {
                  Request r { "get", true };
                  r.sent (10.0, 5);
                  expect (r.status (10.5) == RequestStatus::waiting);
                  expect (r.isOut ());
                  expect (r.requestId () == 5);
                  expect (r.status (10.0 + late) == RequestStatus::noReply);
                  expect (r.answered ());
                  expect (r.status (10.0 + late) == RequestStatus::answered);
              });

        test ("a timed-out one released no longer holds its ID, still reads as no reply and is still answerable",
              [&] ()
              {
                  Request r { "set", true };
                  r.sent (10.0, 7);
                  r.releaseIfTimedOut (11.0);
                  expect (r.isOut ());
                  r.releaseIfTimedOut (10.0 + late);
                  expect (!r.isOut ());
                  expect (r.awaitsReply ());
                  expect (r.status (10.0 + late) == RequestStatus::noReply);
                  expect (Request::mayBeAnsweredBy (r, 7));
                  expect (r.answered ());
                  expect (!r.awaitsReply ());
              });

        test ("one asked and released is not sent late",
              [&] ()
              {
                  Request r { "set", true };
                  r.ask (10.0);
                  r.releaseIfTimedOut (10.0 + late);
                  expect (!r.isPending ());
                  expect (r.status (10.0 + late) == RequestStatus::notSent);
                  expect (r.status (100.0) == RequestStatus::notSent);
              });

        test ("one the send path refused reads as not sent at once, holds no ID, and nothing answers it",
              [&] ()
              {
                  Request r { "subscribe", true };
                  r.ask (10.0);
                  r.sent (10.0, 6);
                  expect (r.notSent ());
                  expect (r.status (10.0) == RequestStatus::notSent);
                  expect (!r.wentOut ());
                  expect (!r.isOpen ());
                  expect (!r.awaitsReply ());
                  expect (!Request::holdsId (r));
                  expect (!Request::mayBeAnsweredBy (r, 6));
                  expect (!Request::canTimeOut (r));
                  expect (!r.answered ());
                  expect (!r.failed ("too late"));
                  expect (r.status (100.0) == RequestStatus::notSent);
              });

        test ("only one asked or out can turn out not sent",
              [&] ()
              {
                  Request r { "switch", false };
                  expect (!r.notSent ());
                  r.ask (1.0);
                  expect (r.notSent ());
                  r.sent (2.0);
                  r.answered ();
                  expect (!r.notSent ());
                  expect (r.status (2.0) == RequestStatus::answered);
              });

        test ("an answer or a failure only lands where it can",
              [&] ()
              {
                  Request r { "get", true };
                  expect (!r.answered ());
                  expect (!r.failed ("nothing asked"));
                  expect (r.status (1.0) == RequestStatus::none);

                  r.ask (1.0);
                  expect (!r.answered ());
                  expect (r.failed ("Status 400"));
                  expect (r.status (1.0) == RequestStatus::failed);
                  expect (r.failure () == "Status 400");

                  r.sent (2.0, 1);
                  expect (r.failure ().isEmpty ());
                  expect (r.answered ());
                  expect (!r.answered ());
                  expect (!r.failed ("too late"));
                  expect (r.status (2.0) == RequestStatus::answered);
              });

        test ("asking again replaces the last request: its reply then matches nothing",
              [&] ()
              {
                  Request r { "get", true };
                  r.sent (1.0, 3);
                  r.releaseIfTimedOut (1.0 + late);
                  r.ask (20.0);
                  expect (r.status (20.0) == RequestStatus::pending);
                  expect (!Request::mayBeAnsweredBy (r, 3));
                  expect (!r.answered ());
              });

        test ("reset forgets it",
              [&] ()
              {
                  Request r { "discovery", false };
                  r.sent (1.0);
                  r.reset ();
                  expect (r.status (100.0) == RequestStatus::none);
                  expect (!r.wentOut ());
              });

        test ("an owner has one request of each kind, added when first asked for",
              [&] ()
              {
                  juce::ValueTree owner { "Owner" };
                  auto get = Request::of (owner, "get", true);
                  auto set = Request::of (owner, "set", true);
                  expect (owner.getNumChildren () == 2);
                  get.sent (1.0, 4);
                  expect (Request::of (owner, "get", true).requestId () == 4);
                  expect (Request::of (owner, "set", true).status (1.0) == RequestStatus::none);
                  expect (owner.getNumChildren () == 2);
                  expect (get.owner () == owner);
                  expect (Request::isNumbered (get));
                  expect (!Request::isNumbered (Request::of (owner, "switch", false)));
              });

        test ("the tree peeks agree with the request",
              [&] ()
              {
                  Request r { "get", true };
                  const juce::ValueTree tree = r;
                  expect (!Request::canTimeOut (tree));
                  r.queue ();
                  expect (Request::isPending (tree));
                  expect (!Request::canTimeOut (tree));
                  r.ask (1.0);
                  expect (Request::canTimeOut (tree));
                  r.sent (1.0, 9);
                  expect (Request::isOut (tree));
                  expect (Request::canTimeOut (tree));
                  expect (!Request::readsTimedOut (tree, 2.0));
                  expect (Request::readsTimedOut (tree, 1.0 + late));
                  expect (Request::mayBeAnsweredBy (tree, 9));
                  expect (!Request::mayBeAnsweredBy (tree, 8));
              });
    }
};

static Test_Request test_Request;
