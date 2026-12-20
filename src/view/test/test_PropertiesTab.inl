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

#include "midi/ci/ciMessage.h"
#include "midi/ci/peHeader.h"

class Test_PropertiesTab : public TestSuite
{
public:
    Test_PropertiesTab ()
    : TestSuite ("PropertiesTab", "view")
    {
    }

    /// A device whose block 0 has answered with a ResourceList.
    struct Fixture
    {
        MidiEndpointProperties props { juce::ump::EndpointId {} };
        DeviceInfo& info { props.deviceInfo };
        FunctionBlockInfo block { info.functionBlock (0) };

        Fixture ()
        {
            block.hasInfo         = true;
            block.hasCiReply      = true;
            block.ciCategories    = scope::CiCategory::propertyExchange;
            block.ciMuid          = 0x42;
            block.hasResourceList = true;
        }

        ResourceInfo resource (const juce::String& name, const juce::String& canSet = "none")
        {
            auto r   = block.resource (name);
            r.canSet = canSet;
            return r;
        }

        /// Gives a resource data the device sent, as a Get reply.
        static void answer (ResourceInfo& r, const juce::String& json)
        {
            r.ask (1.0, 1);
            r.getRequest ().answered ();
            r.hasReply  = true;
            r.status    = 200;
            r.mediaType = "application/json";
            r.body      = juce::MemoryBlock (json.toRawUTF8 (), json.getNumBytesAsUTF8 ());
            r.text      = json;
        }

        /// Makes a list read in pages, 50 of 128 so far.
        static void partlyRead (ResourceInfo& r)
        {
            r.paged       = true;
            r.totalCount  = 128;
            r.entriesRead = 50;
        }
    };

    using Tab = PropertiesTab;

    void runTest () override
    {
        constexpr double now = 10.0;
        constexpr double late = 100.0;

        test ("the first resource is selected when nothing is",
              [&] ()
              {
                  Fixture d;
                  d.resource ("X-State");
                  d.resource ("X-Other");
                  Tab tab;
                  tab.sync (&d.info, now);
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expectEquals ((int) snap.lines.size (), 3, "the block's title and its resources");
                  expectEquals (snap.selectedLine, 1);
              });

        test ("with no resources, nothing is selected and the detail is empty",
              [&] ()
              {
                  Fixture d;
                  Tab tab;
                  tab.sync (&d.info, now);
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expectEquals (snap.selectedLine, -1);
                  expect (snap.capabilities.isEmpty ());
                  expect (!snap.edit.visible);
              });

        test ("a resource not read yet says so; one that cannot be read says that",
              [&] ()
              {
                  Fixture d;
                  d.resource ("A");
                  d.resource ("B").canGet = false;
                  Tab tab;
                  tab.select (d.info, { 0, "A", {} });
                  expectEquals (tab.snapshot (&d.info, SendReason::canSend, now).summary, juce::String ("Not asked for yet"));
                  tab.select (d.info, { 0, "B", {} });
                  expectEquals (tab.snapshot (&d.info, SendReason::canSend, now).summary,
                                juce::String ("This resource cannot be read"));
              });

        test ("the status line is the Set's, then the full-Set note, then the subscription's, at the highest level",
              [&] ()
              {
                  Fixture d;
                  auto r = d.resource ("X-List", "partial");
                  r.canSubscribe = true;
                  Fixture::answer (r, "[]");
                  Fixture::partlyRead (r);
                  Tab tab;
                  tab.select (d.info, { 0, "X-List", {} });
                  expect (tab.startEdit (d.info, SendReason::canSend, 1.0));

                  r.requestSet ("{}", true, "ASCII", 1.0);
                  r.setSent (1.0, 3);
                  r.requestSubscribe (true, 1.0);
                  auto sub = *r.subscription ();
                  sub.sent (1.0, 5);
                  sub.answered (405, {}, {});
                  tab.sync (&d.info, late);
                  const auto status = tab.snapshot (&d.info, SendReason::canSend, late).editStatus;
                  expectEquals (status.text, juce::String ("Set: no reply;  Read the whole list to send a full Set: 50 of "
                                                           "128 read;  Subscribe failed: Status 405"));
                  expect (status.level == StatusLevel::error, "the subscription's error outranks the Set's warning");
              });

        test ("while nothing can be sent, the edit status says why, and Send is off",
              [&] ()
              {
                  Fixture d;
                  auto r = d.resource ("X-State", "full");
                  Fixture::answer (r, R"({"a":1})");
                  Tab tab;
                  tab.select (d.info, { 0, "X-State", {} });
                  expect (tab.startEdit (d.info, SendReason::canSend, now));
                  const std::pair<SendReason, juce::String> reasons[] {
                      { SendReason::paused, "Recording is paused, so nothing can be sent to the device." },
                      { SendReason::offline, "The device is offline, so nothing can be sent to it." },
                      { SendReason::cantBeAsked, "This device can't be asked, so nothing can be sent to it." }
                  };
                  for (const auto& [reason, words] : reasons)
                  {
                      const auto snap = tab.snapshot (&d.info, reason, now);
                      expectEquals (snap.editStatus.text, words);
                      expect (!snap.send.enabled);
                      expect (!tab.send (d.info, reason, now), "the command does not send either");
                  }
                  expect (tab.snapshot (&d.info, SendReason::canSend, now).send.enabled);
              });

        test ("text that is not JSON can't be sent, and says why",
              [&] ()
              {
                  Fixture d;
                  auto r = d.resource ("X-State", "full");
                  Fixture::answer (r, R"({"a":1})");
                  Tab tab;
                  tab.select (d.info, { 0, "X-State", {} });
                  tab.startEdit (d.info, SendReason::canSend, now);
                  expectEquals (tab.snapshot (&d.info, SendReason::canSend, now).text, juce::String (R"({"a":1})"),
                                "the edit starts from the device's value");
                  tab.editText ("{oops");
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expect (!snap.send.enabled);
                  expect (snap.editStatus.text.startsWith ("Not JSON: "));
                  expect (!tab.send (d.info, SendReason::canSend, now));
              });

        test ("Send sends the text as typed, in the encoding chosen; the edit ends when the device takes it",
              [&] ()
              {
                  Fixture d;
                  auto r = d.resource ("X-State", "full");
                  r.encodings = juce::StringArray { "ASCII", "Mcoded7" };
                  Fixture::answer (r, R"({"a":1})");
                  Tab tab;
                  tab.select (d.info, { 0, "X-State", {} });
                  tab.startEdit (d.info, SendReason::canSend, now);
                  const auto offered = tab.snapshot (&d.info, SendReason::canSend, now).encodings;
                  expectEquals (offered.joinIntoString (","), juce::String ("ASCII,Mcoded7"));
                  tab.chooseEncoding ("Mcoded7");
                  tab.editText (R"({ "a" : 2 })");
                  expect (tab.send (d.info, SendReason::canSend, now));
                  expectEquals (r.setBody.get (), juce::String (R"({ "a" : 2 })"));
                  expectEquals (r.setEncoding.get (), juce::String ("Mcoded7"));
                  expect (!r.setPartial.get ());

                  tab.sync (&d.info, now);
                  expect (tab.isEditing (), "still editing while the Set is on its way");
                  r.setSent (now, 7);
                  r.setAnswered (200, {});
                  tab.sync (&d.info, now);
                  expect (!tab.isEditing ());
                  expect (tab.snapshot (&d.info, SendReason::canSend, now).edit.visible);
              });

        test ("the edit ends when another resource is selected",
              [&] ()
              {
                  Fixture d;
                  d.resource ("A", "full");
                  d.resource ("B");
                  Tab tab;
                  tab.select (d.info, { 0, "A", {} });
                  expect (tab.startEdit (d.info, SendReason::canSend, now));
                  tab.select (d.info, { 0, "B", {} });
                  tab.sync (&d.info, now);
                  expect (!tab.isEditing ());
                  tab.select (d.info, { 0, "A", {} });
                  tab.sync (&d.info, now);
                  expect (!tab.isEditing (), "and does not come back with the selection");
              });

        test ("a selection whose resource goes moves to the first, and stays there if it comes back",
              [&] ()
              {
                  Fixture d;
                  d.resource ("A");
                  d.resource ("B");
                  Tab tab;
                  tab.select (d.info, { 0, "B", {} });
                  tab.sync (&d.info, now);
                  expectEquals (tab.snapshot (&d.info, SendReason::canSend, now).selectedLine, 2);

                  d.block.keepResources ({ "A" });
                  tab.sync (&d.info, now);
                  expectEquals (tab.snapshot (&d.info, SendReason::canSend, now).selectedLine, 1);
                  d.resource ("B");
                  tab.sync (&d.info, now);
                  expectEquals (tab.snapshot (&d.info, SendReason::canSend, now).selectedLine, 1);
              });

        test ("a full edit turns partial when the list is only partly read, and stays partial",
              [&] ()
              {
                  Fixture d;
                  auto r = d.resource ("X-List", "partial");
                  Fixture::answer (r, "[1,2]");
                  Tab tab;
                  tab.select (d.info, { 0, "X-List", {} });
                  tab.startEdit (d.info, SendReason::canSend, now);
                  auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expect (snap.full.toggled && !snap.partial.toggled);
                  expectEquals (snap.text, juce::String ("[1,2]"));

                  Fixture::partlyRead (r);
                  tab.sync (&d.info, now);
                  snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expect (snap.partial.toggled && !snap.full.toggled);
                  expect (!snap.full.enabled, "no full Set of a list partly read");
                  expectEquals (snap.text, juce::String ("{}"), "a partial Set starts from nothing");

                  r.entriesRead = 128;
                  tab.sync (&d.info, now);
                  snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expect (snap.partial.toggled, "stays partial once the whole list is read");
                  expect (snap.full.enabled);
              });

        test ("selecting a resId line wants it, and it is wanted again when a rebuilt list links it",
              [&] ()
              {
                  Fixture d;
                  auto r         = d.resource ("X-Program", "partial");
                  r.requireResId = true;
                  r.addLinkedResId ("p01", "Warm Pad");
                  r.setExpanded (true);
                  Tab tab;
                  tab.select (d.info, { 0, "X-Program", {} });
                  expect (!r.findResId ("p01")->wanted.get (), "selecting the resource wants nothing");
                  tab.select (d.info, { 0, "X-Program", "p01" });
                  expect (r.findResId ("p01")->wanted.get ());

                  d.info.forgetWhatWeKnow ();
                  auto block = d.info.functionBlock (0);
                  auto back  = block.resource ("X-Program");
                  back.requireResId = true;
                  d.info.restoreResIds (block);
                  back.addLinkedResId ("p01", "Warm Pad");
                  auto p01 = back.findResId ("p01");
                  expect (p01.has_value () && p01->wanted.get ());
              });

        test ("a typed resId is added to the selected resource and selected, which wants it",
              [&] ()
              {
                  Fixture d;
                  auto r         = d.resource ("X-Program", "partial");
                  r.requireResId = true;
                  Tab tab;
                  tab.select (d.info, { 0, "X-Program", {} });
                  expect (!tab.snapshot (&d.info, SendReason::canSend, now).add.enabled);
                  tab.typeResId ("mine");
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expect (snap.resIdField.visible && snap.add.enabled);
                  tab.addResId (d.info);
                  expect (r.findResId ("mine").has_value () && r.findResId ("mine")->wanted.get ());
                  expect (tab.selection () == Tab::Selection { 0, "X-Program", "mine" });
                  expectEquals (tab.snapshot (&d.info, SendReason::canSend, now).resIdField.text, juce::String ());
              });

        test ("a ResourceList entry's spec problem is a warning beside the resource's status, which keeps its value",
              [&] ()
              {
                  Fixture d;
                  auto r          = d.resource ("X-State");
                  r.entryProblems = "\"canSet\" is not one of none, full or partial";
                  Fixture::answer (r, R"({"a":1})");
                  Tab tab;
                  tab.checkSpecProblems = true;
                  tab.select (d.info, { 0, "X-State", {} });
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  const auto& line = snap.lines[1];
                  expectEquals (line.status, juce::String (), "the read status is still what it was");
                  expect (line.level == StatusLevel::none);
                  expect (line.specProblems == juce::StringArray { "\"canSet\" is not one of none, full or partial" });
                  expectEquals (line.specProblemWarning (), juce::String ("1 spec problem"));
                  expectEquals (snap.text, juce::String (R"({"a":1})"), "the value is still shown");
                  expect (snap.specProblems == line.specProblems, "the detail writes them out");
              });

        test ("a resource's line gathers the problems in the replies to its Get, Set and subscription",
              [&] ()
              {
                  Fixture d;
                  auto r         = d.resource ("X-State", "full");
                  r.canSubscribe = true;
                  Fixture::answer (r, R"({"a":1})");
                  r.getRequest ().noteSpecProblems ({ "get problem" });
                  r.requestSet ("{}", false, "ASCII", 1.0);
                  r.setSent (1.0, 3);
                  r.setAnswered (200, {});
                  r.setRequest ().noteSpecProblems ({ "set problem" });
                  r.requestSubscribe (true, 1.0);
                  auto sub = *r.subscription ();
                  sub.sent (1.0, 5);
                  sub.answered (200, {}, "sub1");
                  sub.subscribeRequest ().noteSpecProblems ({ "subscription problem" });
                  Tab tab;
                  tab.checkSpecProblems = true;
                  tab.select (d.info, { 0, "X-State", {} });
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expect (snap.lines[1].specProblems
                          == juce::StringArray { "get problem", "set problem", "subscription problem" },
                          snap.lines[1].specProblems.joinIntoString ("|"));
                  expectEquals (snap.lines[1].specProblemWarning (), juce::String ("3 spec problems"));
                  expect (snap.specProblems == snap.lines[1].specProblems);
              });

        test ("a resource with no spec problems has no warning, and the detail lists none",
              [&] ()
              {
                  Fixture d;
                  auto r = d.resource ("X-State");
                  Fixture::answer (r, R"({"a":1})");
                  Tab tab;
                  tab.checkSpecProblems = true;
                  tab.select (d.info, { 0, "X-State", {} });
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expectEquals (snap.lines[1].specProblemWarning (), juce::String ());
                  expect (snap.specProblems.isEmpty ());
              });

        test ("a resId's line shows its own requests' problems, not its resource's entry's again",
              [&] ()
              {
                  Fixture d;
                  auto r          = d.resource ("X-Program");
                  r.requireResId  = true;
                  r.entryProblems = "entry problem";
                  r.addLinkedResId ("p01", "Warm Pad");
                  r.setExpanded (true);
                  auto p01 = *r.findResId ("p01");
                  Fixture::answer (p01, R"({"a":1})");
                  p01.getRequest ().noteSpecProblems ({ "get problem" });
                  Tab tab;
                  tab.checkSpecProblems = true;
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expect (snap.lines[1].specProblems == juce::StringArray { "entry problem" });
                  expect (snap.lines[2].specProblems == juce::StringArray { "get problem" });
              });

        test ("a problem in the ResourceList reply shows on the block's line, beside its status",
              [&] ()
              {
                  Fixture d;
                  d.resource ("X-State");
                  d.block.listRequest ().noteSpecProblems ({ scope::peNoStatus });
                  Tab tab;
                  tab.checkSpecProblems = true;
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  expect (snap.lines[0].kind == Tab::Line::Kind::block);
                  expect (snap.lines[0].specProblems == juce::StringArray { scope::peNoStatus });
                  expectEquals (snap.lines[0].specProblemWarning (), juce::String ("1 spec problem"));
              });

        test ("a line's accessible text says its warning after its status",
              [&] ()
              {
                  Tab::Line line;
                  line.kind         = Tab::Line::Kind::resource;
                  line.text         = "X-ProgramList";
                  line.status       = "ok";
                  line.subscribed   = true;
                  line.specProblems = { "one" };
                  expectEquals (line.accessibleText (), juce::String ("X-ProgramList, subscribed, ok, 1 spec problem"));
                  line.specProblems.clear ();
                  expectEquals (line.accessibleText (), juce::String ("X-ProgramList, subscribed, ok"));
              });

        test ("each line shows its own spec problems, and a closed resource's resIds show none",
              [&] ()
              {
                  Fixture d;
                  Tab tab;
                  tab.checkSpecProblems = true;
                  expectEquals (deviceInfoText::specProblemCountText (0), juce::String ());

                  auto r          = d.resource ("X-Program");
                  r.requireResId  = true;
                  r.entryProblems = "entry one\nentry two";
                  r.addLinkedResId ("p01", "Warm Pad");
                  r.setExpanded (true);
                  auto p01 = *r.findResId ("p01");
                  Fixture::answer (p01, R"({"a":1})");
                  p01.getRequest ().noteSpecProblems ({ "get problem" });
                  d.block.listRequest ().noteSpecProblems ({ "list problem" });

                  int shown = 0;
                  for (const auto& line : tab.snapshot (&d.info, SendReason::canSend, now).lines)
                      shown += line.specProblems.size ();
                  expectEquals (shown, 4);
                  expectEquals (deviceInfoText::specProblemCountText (4), juce::String ("4 spec problems"));

                  // closed, its resIds' lines are not shown, so neither are their problems
                  r.setExpanded (false);
                  shown = 0;
                  for (const auto& line : tab.snapshot (&d.info, SendReason::canSend, now).lines)
                      shown += line.specProblems.size ();
                  expectEquals (shown, 3);
              });

        test ("with the check off, no line or detail has a spec problem",
              [&] ()
              {
                  Fixture d;
                  auto r          = d.resource ("X-State");
                  r.entryProblems = "entry problem";
                  Fixture::answer (r, R"({"a":1})");
                  d.block.listRequest ().noteSpecProblems ({ "list problem" });
                  Tab tab;
                  tab.select (d.info, { 0, "X-State", {} });
                  const auto snap = tab.snapshot (&d.info, SendReason::canSend, now);
                  for (const auto& line : snap.lines)
                      expect (line.specProblems.isEmpty (), line.text);
                  expect (snap.specProblems.isEmpty ());
              });

        test ("a snapshot writes nothing to the DeviceInfo",
              [&] ()
              {
                  Fixture d;
                  auto r         = d.resource ("X-Program", "partial");
                  r.requireResId = true;
                  r.canSubscribe = true;
                  r.addLinkedResId ("p01", "Warm Pad");
                  r.setExpanded (true);
                  auto p01 = *r.findResId ("p01");
                  Fixture::answer (p01, R"({"a":1})");
                  Tab tab;
                  tab.select (d.info, { 0, "X-Program", "p01" });
                  tab.startEdit (d.info, SendReason::canSend, now);
                  tab.sync (&d.info, now);
                  const auto before = juce::ValueTree (d.info).createCopy ();
                  const Tab& constTab = tab;
                  constTab.snapshot (&d.info, SendReason::canSend, now);
                  constTab.snapshot (&d.info, SendReason::paused, late);
                  expect (juce::ValueTree (d.info).isEquivalentTo (before));
              });
    }
};

static Test_PropertiesTab test_PropertiesTab;
