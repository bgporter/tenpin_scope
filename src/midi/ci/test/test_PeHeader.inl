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

/**
 * The Property Exchange headers, checked against M2-103 (Common Rules for MIDI-CI Property Exchange v1.2): each
 * example below is copied from the section and table cited beside it, verbatim unless its comment says how it was
 * adapted (whitespace taken out of a header changes nothing, so is not mentioned).
 */
class Test_PeHeader : public TestSuite
{
public:
    Test_PeHeader ()
    : TestSuite ("PeHeader", "midi")
    {
    }

    static juce::var json (const juce::String& text) { return juce::JSON::parse (text); }

    /// The same JSON value, whatever the order of an object's properties.
    static bool same (const juce::var& a, const juce::var& b)
    {
        if (const auto* x = a.getDynamicObject ())
        {
            const auto* y = b.getDynamicObject ();
            if (y == nullptr || x->getProperties ().size () != y->getProperties ().size ())
                return false;
            for (const auto& p : x->getProperties ())
                if (!y->hasProperty (p.name) || !same (p.value, y->getProperty (p.name)))
                    return false;
            return true;
        }
        if (const auto* x = a.getArray ())
        {
            const auto* y = b.getArray ();
            if (y == nullptr || x->size () != y->size ())
                return false;
            for (int i = 0; i < x->size (); ++i)
                if (!same (x->getReference (i), y->getReference (i)))
                    return false;
            return true;
        }
        if (b.isObject () || b.isArray ())
            return false;
        return a == b;
    }

    /// True if there is whitespace between the JSON text's tokens (inside a string it is part of the value).
    static bool hasWhitespace (const juce::String& text)
    {
        bool inString = false;
        for (auto p = text.getCharPointer (); !p.isEmpty (); ++p)
        {
            const auto c = *p;
            if (inString && c == '\\')
                ++p;
            else if (c == '"')
                inString = !inString;
            else if (!inString && juce::CharacterFunctions::isWhitespace (c))
                return true;
        }
        return false;
    }

    /// True if the encoded header is the same JSON value as the spec's, and has no whitespace (7.1.1).
    bool encodesAs (const juce::String& encoded, const char* spec)
    {
        expect (!hasWhitespace (encoded), "no whitespace: " + encoded);
        return same (json (encoded), json (spec));
    }

    void runTest () override
    {
        using namespace scope;

        test ("Get inquiries: the spec's headers parse, and encode to the same values",
              [&] ()
              {
                  // 14.1, Table 78
                  const char* resourceList = R"({"resource":"ResourceList"})";
                  // 13, Table 66
                  const char* linked = R"({"resource":"CMList","resId":"singch1"})";
                  // 8.6.2, Table 21
                  const char* paged = R"({"resource":"ExampleList","offset":10,"limit":5})";

                  const auto a = PeGetInquiry::parse (json (resourceList));
                  expectEquals (a.value.resource, juce::String ("ResourceList"));
                  expect (a.value.resId.isEmpty () && !a.value.page && a.problems.empty ());
                  expect (encodesAs (a.value.encode (), resourceList));

                  const auto b = PeGetInquiry::parse (json (linked));
                  expectEquals (b.value.resId, juce::String ("singch1"));
                  expect (encodesAs (b.value.encode (), linked));

                  const auto c = PeGetInquiry::parse (json (paged));
                  expect (c.value.page.has_value () && c.value.page->offset == 10 && c.value.page->limit == 5);
                  expect (c.problems.empty ());
                  expect (encodesAs (PeGetInquiry { "ExampleList", {}, PePage { 10, 5 } }.encode (), paged));
              });

        test ("Set inquiries: full and partial, as the spec writes them",
              [&] ()
              {
                  // 10.1, Table 29
                  const char* full = R"({"resource":"X-ProgramEdit","resId":"abcd"})";
                  // 10.2, Table 33
                  const char* partial = R"({"resource":"X-ProgramEdit","resId":"abcd","setPartial":true})";

                  const auto f = PeSetInquiry::parse (json (full));
                  expect (!f.value.setPartial && f.problems.empty ());
                  expect (encodesAs (f.value.encode (), full));
                  const auto p = PeSetInquiry::parse (json (partial));
                  expect (p.value.setPartial);
                  expect (encodesAs (PeSetInquiry { "X-ProgramEdit", "abcd", true }.encode (), partial));
                  expect (encodesAs (PeSetInquiry { "X-Patch", {}, false, "Mcoded7" }.encode (),
                                     R"({"resource":"X-Patch","mutualEncoding":"Mcoded7"})"));
                  expect (encodesAs (PeSetInquiry { "X-Patch", {}, false, "ASCII" }.encode (), R"({"resource":"X-Patch"})"),
                          "ASCII is the default, and goes unsaid");
              });

        test ("Subscription messages: start, the device's full, partial and notify, and end",
              [&] ()
              {
                  // 11.3.1, Table 40
                  const char* start = R"({"command":"start","resource":"CurrentMode"})";
                  // 11.4, Table 46
                  const char* startResId = R"({"command":"start","resource":"X-ProgramEdit","resId":"abcd"})";
                  // 11.3.1, Table 42
                  const char* full = R"({"command":"full","subscribeId":"sub328"})";
                  // 11.4, Table 48
                  const char* partial = R"({"command":"partial","subscribeId":"sub138047"})";
                  // 11.4, Table 50
                  const char* notify = R"({"command":"notify","subscribeId":"sub138047"})";
                  // 11.4, Table 58
                  const char* end = R"({"command":"end","subscribeId":"sub138047"})";

                  const auto s = PeSubscription::parse (json (start));
                  expect (s.value.command == PeCommand::start && s.problems.empty ());
                  expectEquals (s.value.resource, juce::String ("CurrentMode"));
                  expect (encodesAs (PeSubscription::start ("CurrentMode").encode (), start));
                  expect (encodesAs (PeSubscription::start ("X-ProgramEdit", "abcd").encode (), startResId));

                  const auto f = PeSubscription::parse (json (full));
                  expect (f.value.command == PeCommand::full && f.problems.empty ());
                  expectEquals (f.value.subscribeId, juce::String ("sub328"));
                  expect (PeSubscription::parse (json (partial)).value.command == PeCommand::partial);
                  expect (PeSubscription::parse (json (notify)).value.command == PeCommand::notify);

                  const auto e = PeSubscription::parse (json (end));
                  expect (e.value.command == PeCommand::end && e.problems.empty ());
                  expect (encodesAs (PeSubscription::end ("sub138047").encode (), end));
                  expect (encodesAs (PeSubscription::end ("s1", "responder").encode (),
                                     R"({"command":"end","subscribeId":"s1","endedBy":"responder"})"));
              });

        test ("Reply headers: success, an error with its message, a page's total and a subscription's ID",
              [&] ()
              {
                  // 7.4
                  const char* ok = R"({"status":200})";
                  // 7.4
                  const char* error = R"({"status":400,"message":"Inquiry Header does not specify the Resource."})";
                  // 8.6.2, Table 22
                  const char* paged = R"({"status":200,"totalCount":128})";
                  // 11.3.1, Table 41
                  const char* subscribed = R"({"status":200,"subscribeId":"sub328"})";

                  const auto a = PeReply::parse (json (ok));
                  expect (a.value.status == 200 && a.value.ok () && a.problems.empty ());
                  expect (encodesAs (a.value.encode (), ok));

                  const auto b = PeReply::parse (json (error));
                  expect (b.value.status == 400 && !b.value.ok () && b.problems.empty ());
                  expectEquals (b.value.message, juce::String ("Inquiry Header does not specify the Resource."));
                  expect (encodesAs (b.value.encode (), error));

                  const auto c = PeReply::parse (json (paged));
                  expect (c.value.totalCount == 128);
                  expect (encodesAs (c.value.encode (), paged));

                  const auto d = PeReply::parse (json (subscribed));
                  expectEquals (d.value.subscribeId, juce::String ("sub328"));
                  expect (encodesAs (d.value.encode (), subscribed));
              });

        test ("ResourceList entries: the spec's list, its defaults spelled out, and minimized",
              [&] ()
              {
                  // 14.2.1, Table 82
                  const auto list = json (R"([
 {"resource": "DeviceInfo"},
 {"resource": "ChannelList","canSubscribe":true},
 {"resource": "ProgramList"},
 {"resource": "CMList"},
 {
 "resource": "BufferState",
 "canSet": "full",
 "mediaTypes": ["application/octet-stream"],
 "encodings": ["MCoded7"]
 }
 ])");
                  std::vector<PeResourceEntry> entries;
                  for (const auto& item : *list.getArray ())
                  {
                      const auto parsed = PeResourceEntry::parse (item);
                      expect (parsed.problems.empty (), citations (parsed.problems).joinIntoString ("; "));
                      entries.push_back (parsed.value);
                  }
                  expectEquals ((int) entries.size (), 5);
                  const auto& info = entries[0];
                  expect (info.canGet && info.canSet == "none" && !info.canSubscribe && !info.requireResId
                          && !info.canPaginate && !info.fcOnGet && !info.fcOnSet, "the defaults");
                  expect (info.mediaTypes == juce::StringArray { "application/json" });
                  expect (info.encodings == juce::StringArray { "ASCII" });
                  expect (entries[1].canSubscribe);
                  const auto& buffer = entries[4];
                  expectEquals (buffer.canSet, juce::String ("full"));
                  expect (buffer.mediaTypes == juce::StringArray { "application/octet-stream" });
                  expect (buffer.encodings == juce::StringArray { "MCoded7" });
                  for (size_t i = 0; i < entries.size (); ++i)
                      expect (same (entries[i].toVar (), list[(int) i]), "minimized, as the spec lists it");

                  // 14.3.1, Table 83: its one entry, taken out of the list (the schema's $ref is broken over two lines
                  // in the PDF, joined here)
                  const auto spelledOut = json (R"({
 "resource": "ChannelList",
 "canGet": true,
 "canSet": "none",
 "canSubscribe": false,
 "canPaginate": false,
 "schema":{
 "type": "array",
 "title": "Channel List",
 "$ref": "http://schema.midi.org/property-exchange/M2-105-S_v1-0_ChannelList.json"
 },
 "columns":[
 {"property": "title", "title": "Title"},
 {"property": "channel", "title": "MIDI Channel"},
 {"property": "programTitle", "title": "Program Title"},
 {"link": "ProgramList", "title": "Program List"} ]
 })");
                  // 14.3.1, Table 84: its one entry, taken out of the list
                  const auto minimized = json (R"({"resource":"ChannelList"})");
                  const auto a = PeResourceEntry::parse (spelledOut);
                  const auto b = PeResourceEntry::parse (minimized);
                  expect (a.problems.empty () && b.problems.empty ());
                  expect (a.value.canGet == b.value.canGet && a.value.canSet == b.value.canSet
                          && a.value.canSubscribe == b.value.canSubscribe && a.value.canPaginate == b.value.canPaginate);
                  expectEquals (a.value.schema["title"].toString (), juce::String ("Channel List"));
                  expectEquals (a.value.columns.size (), 4);
                  expect (b.value.schema.isVoid () && b.value.columns.isVoid ());
              });

        test ("Links: the spec's, with a resId and without",
              [&] ()
              {
                  // 13, Table 65
                  const auto data = json (R"([
 {
 "title":"Ch.1",
 "channel":1,
 "bankPC":[0,0,0],
 "programTitle":"Piano",
 "links":[
 {"resource":"CMList", "resId":"singch1"},
 {"resource":"X-ProgramEdit", "resId":"singch1"}
 ]
 }
 ])");
                  const auto links = peLinksIn (data);
                  expectEquals ((int) links.size (), 2);
                  if (links.size () == 2)
                  {
                      expectEquals (links[0].resource, juce::String ("CMList"));
                      expectEquals (links[1].resource, juce::String ("X-ProgramEdit"));
                      expectEquals (links[1].resId, juce::String ("singch1"));
                  }

                  // 13, Table 67 (only its links: the object around them is missing a comma in the spec)
                  const auto withTitles = json (R"({"links":[
 {"resource":"Tempo", "title":"BPM"},
 {"resource":"LocalOn", "title":"Local On/Off"}
 ]})");
                  const auto titled = peLinksIn (withTitles);
                  expectEquals ((int) titled.size (), 2);
                  if (titled.size () == 2)
                  {
                      expectEquals (titled[0].title, juce::String ("BPM"));
                      expect (titled[0].resId.isEmpty ());
                  }

                  // made up, after the "link" entries of 8.6.2, Table 22 (whose keys are not quoted, so it is not
                  // JSON as printed); one link alone, not in a list, is read as well
                  const auto single = json (R"([{"title":"Result 11","link":[{"resource":"X-Detail","resId":"detail11"}]},
                                               {"deeper":{"link":{"resource":"X-Detail","resId":"detail12"}}}])");
                  expectEquals ((int) peLinksIn (single).size (), 2);
              });

        test ("every value comes back from its own encoding as it was",
              [&] ()
              {
                  const PeGetInquiry get { "X-ProgramList", "p1", PePage { 50, 50 }, "Mcoded7" };
                  const auto g = PeGetInquiry::parse (json (get.encode ())).value;
                  expect (g.resource == get.resource && g.resId == get.resId && g.page == get.page
                          && g.mutualEncoding == get.mutualEncoding);

                  const PeSetInquiry set { "X-Settings", "s9", true, "zlib+Mcoded7" };
                  const auto s = PeSetInquiry::parse (json (set.encode ())).value;
                  expect (s.resource == set.resource && s.resId == set.resId && s.setPartial && s.mutualEncoding == set.mutualEncoding);

                  for (const auto& sub : { PeSubscription::start ("X-Program", "p3"), PeSubscription::end ("sub7", "initiator"),
                                           PeSubscription { PeCommand::partial, "sub7" } })
                  {
                      const auto back = PeSubscription::parse (json (sub.encode ()));
                      expect (back.problems.empty (), citations (back.problems).joinIntoString ("; "));
                      expect (back.value.command == sub.command && back.value.subscribeId == sub.subscribeId
                              && back.value.resource == sub.resource && back.value.resId == sub.resId
                              && back.value.endedBy == sub.endedBy);
                  }

                  PeReply reply;
                  reply.status      = 404;
                  reply.message     = "No such resource";
                  reply.totalCount  = 7;
                  reply.subscribeId = "sub1";
                  const auto r      = PeReply::parse (json (reply.encode ())).value;
                  expect (r.status == 404 && r.message == reply.message && r.totalCount == 7 && r.subscribeId == "sub1");

                  PeResourceEntry entry;
                  entry.resource     = "X-Program";
                  entry.canGet       = false;
                  entry.canSet       = "partial";
                  entry.canSubscribe = true;
                  entry.requireResId = true;
                  entry.canPaginate  = true;
                  entry.fcOnGet      = true;
                  entry.encodings    = { "ASCII", "Mcoded7" };
                  entry.columns      = json (R"([{"property":"title","title":"Title"}])");
                  const auto e       = PeResourceEntry::parse (entry.toVar ()).value;
                  expect (e.resource == entry.resource && !e.canGet && e.canSet == "partial" && e.canSubscribe
                          && e.requireResId && e.canPaginate && e.fcOnGet && !e.fcOnSet && e.encodings == entry.encodings
                          && same (e.columns, entry.columns) && e.mediaTypes == juce::StringArray { "application/json" });

                  const PeLink link { "X-Program", "p01", "Piano" };
                  const auto l = PeLink::parse (link.toVar ()).value;
                  expect (l.resource == link.resource && l.resId == link.resId && l.title == link.title);
              });

        test ("spec problems: a reply with no status, a status that is a string or not in the table",
              [&] ()
              {
                  const auto none = PeReply::parse (json (R"({"message":"hello"})"));
                  expect (!none.value.status.has_value () && !none.value.ok ());
                  expect (none.problems == SpecProblems { peNoStatusProblem });

                  const auto text = PeReply::parse (json (R"({"status":"200"})"));
                  expectEquals ((int) text.problems.size (), 1);
                  expect (text.value.status == 200, "still read as far as it can be");

                  const auto odd = PeReply::parse (json (R"({"status":299})"));
                  expect (odd.value.status == 299);
                  expectEquals ((int) odd.problems.size (), 1);
                  expect (odd.problems[0].what.contains ("299"));

                  const auto fraction = PeReply::parse (json (R"({"status":200.5})"));
                  expect (fraction.value.status == 200);
                  expectEquals ((int) fraction.problems.size (), 1, "Table 14: an integer");

                  for (const int status : { 200, 201, 341, 342, 343, 400, 403, 404, 405, 406, 407, 413, 415, 445, 500 })
                      expect (PeReply::parse (json (R"({"status":)" + juce::String (status) + "}")).problems.empty (),
                              juce::String (status));
              });

        test ("spec problems: a ResourceList entry's wrong-typed canSet takes the default; custom properties are kept",
              [&] ()
              {
                  const auto wrong = PeResourceEntry::parse (json (R"({"resource":"X-Thing","canSet":true})"));
                  expectEquals ((int) wrong.problems.size (), 1);
                  expectEquals (wrong.value.canSet, juce::String ("none"));

                  const auto flag = PeResourceEntry::parse (json (R"({"resource":"X-Thing","canSubscribe":"yes"})"));
                  expectEquals ((int) flag.problems.size (), 1);
                  expect (!flag.value.canSubscribe);

                  const auto custom = PeResourceEntry::parse (json (R"({"resource":"X-Thing","x-colour":"red"})"));
                  expect (custom.problems.empty ());
                  expectEquals (custom.value.custom["x-colour"].toString (), juce::String ("red"));
                  expect (same (custom.value.toVar (), json (R"({"resource":"X-Thing","x-colour":"red"})")), "and written back");

                  const auto nameless = PeResourceEntry::parse (json (R"({"canGet":true})"));
                  expectEquals ((int) nameless.problems.size (), 1);
              });

        test ("spec problems: each is worded as a row words any, and cites the M2-103 section it breaks",
              [&] ()
              {
                  const auto check = [this] (const SpecProblems& problems, const char* expected)
                  {
                      const auto cited = citations (problems).joinIntoString (" / ");
                      expectEquals (cited, juce::String::fromUTF8 (expected));
                  };
                  check (PeGetInquiry::parse (json (R"({"resId":"a"})")).problems, "no \"resource\" (M2-103 \xc2\xa7""7.2)");
                  check (PeGetInquiry::parse (json (R"({"resource":"a","offset":"1","limit":2})")).problems,
                         "\"offset\" is a string, not a number (M2-103 \xc2\xa7""8.6.2)");
                  check (PeSetInquiry::parse (json (R"({"resource":"a","setPartial":1})")).problems,
                         "\"setPartial\" is not true or false (M2-103 \xc2\xa7""10)");
                  check (PeSubscription::parse (json (R"({"command":"refresh","subscribeId":"s1"})")).problems,
                         "unknown command \"refresh\" (M2-103 \xc2\xa7""11.1)");
                  check (PeReply::parse (json (R"({"status":200,"cacheTime":"60"})")).problems,
                         "\"cacheTime\" is a string, not a number (M2-103 \xc2\xa7""7.3)");
                  check (PeReply::parse (json (R"({"status":299})")).problems,
                         "status 299 is not one of the reply statuses (M2-103 \xc2\xa7""7.4.1)");
                  check (PeReply::parse (json ("[1,2]")).problems, "header is not a JSON object (M2-103 \xc2\xa7""7.1)");
                  check (PeResourceEntry::parse (json (R"({"resource":"a","canSet":"no"})")).problems,
                         "\"canSet\" is not \"none\", \"full\" or \"partial\" (M2-103 \xc2\xa7""14.2)");
              });

        test ("spec problems: values out of the range or characters M2-103 gives them",
              [&] ()
              {
                  const auto found = [] (const SpecProblems& problems)
                  {
                      juce::StringArray what;
                      for (const auto& p : problems)
                          what.add (p.what + " [" + p.section + "]");
                      return what.joinIntoString (" / ");
                  };
                  const auto get = [&] (const juce::String& header)
                  { return found (PeGetInquiry::parse (json (header)).problems); };
                  const auto reply = [&] (const juce::String& header)
                  { return found (PeReply::parse (json (header)).problems); };
                  const auto message = [&] (const juce::String& header)
                  { return found (PeSubscription::parse (json (header)).problems); };
                  const auto of = [] (int n) { return juce::String::repeatedString ("a", n); };
                  const juce::String none;

                  expectEquals (get (R"({"resource":"X-Abc9","resId":"a_B9","offset":0,"limit":1})"), none);
                  expectEquals (get (R"({"resource":")" + of (36) + R"(","mutualEncoding":"zlib+Mcoded7"})"), none);
                  expectEquals (get (R"({"resource":")" + of (37) + R"("})"),
                                juce::String ("\"resource\" is longer than 36 characters [7.2]"));
                  expectEquals (get (R"({"resource":"Ab-c"})"),
                                juce::String ("\"resource\" has characters other than letters and numbers [7.2]"));
                  expectEquals (get (R"({"resource":"a","resId":"a-b"})"),
                                juce::String ("\"resId\" has characters other than letters, numbers and \"_\" [7.2]"));
                  expectEquals (get (R"({"resource":"a","offset":-1,"limit":0})"),
                                juce::String ("\"offset\" is below 0 [8.6.2] / \"limit\" is below 1 [8.6.2]"));
                  expectEquals (get (R"({"resource":"a","offset":0})"),
                                juce::String ("\"offset\" without \"limit\" [8.6.2]"));
                  expectEquals (get (R"({"resource":"a","limit":5})"),
                                juce::String ("\"limit\" without \"offset\" [8.6.2]"));
                  expectEquals (get (R"({"resource":"a","mutualEncoding":"gzip"})"),
                                juce::String ("unknown mutualEncoding \"gzip\" [7.2]"));

                  // the spec's own examples have 9 characters, though it allows 8, so the length is not judged
                  expectEquals (message (R"({"command":"end","subscribeId":"sub138047"})"), none);
                  expectEquals (message (R"({"command":"end","subscribeId":"Sub1"})"),
                                juce::String ("\"subscribeId\" has characters other than a-z, 0-9 and \"_\" [11.1]"));
                  expectEquals (message (R"({"command":"end","subscribeId":"s1","endedBy":"me"})"),
                                juce::String ("unknown endedBy \"me\" [11.1]"));

                  expectEquals (reply (R"({"status":200,"totalCount":0,"cacheTime":0})"), none);
                  expectEquals (reply (R"({"status":200,"totalCount":-1})"),
                                juce::String ("\"totalCount\" is below 0 [8.6.2]"));
                  expectEquals (reply (R"({"status":200,"cacheTime":-1})"),
                                juce::String ("\"cacheTime\" is below 0 [7.3]"));
                  expectEquals (reply (R"({"status":400,"message":")" + of (512) + R"("})"), none);
                  expectEquals (reply (R"({"status":400,"message":")" + of (513) + R"("})"),
                                juce::String ("\"message\" is longer than 512 bytes [7.3]"));
                  expectEquals (reply (R"({"status":200,"mediaType":")" + of (76) + R"("})"),
                                juce::String ("\"mediaType\" is longer than 75 characters [7.5]"));
              });

        test ("spec problems: what every header's text and properties are held to",
              [&] ()
              {
                  const auto found = [] (int ciType, const juce::String& header)
                  {
                      const auto text    = header.toStdString ();
                      const auto payload = PeMessage::makePayload (
                          { reinterpret_cast<const uint8_t*> (text.data ()), text.size () }, {}, 1);
                      PeAddress address;
                      address.ciType = ciType;
                      juce::StringArray what;
                      for (const auto& p : peSpecProblems (PeMessage { 0, address, payload }))
                          what.add (p.what + " [" + p.section + "]");
                      return what.joinIntoString (" / ");
                  };
                  const auto reply = [&] (const char* header) { return found (CiType::peGetPropertyDataReply, header); };
                  const juce::String none;
                  const juce::String space { "whitespace in the header [7.1.1]" };

                  expectEquals (reply (R"({"status":200,"x-note":"a b","n":1.5,"on":true})"), none);
                  // inside a string it is left alone: the spec's own example has it
                  expectEquals (reply (R"({"status":400,"message":"Inquiry Header does not specify the Resource."})"), none);
                  expectEquals (reply (R"({"status":400,"message":"a \"quoted\" word"})"), none);
                  expectEquals (reply (R"({"status": 200})"), space);
                  expectEquals (reply ("{\"status\":200}\n"), space);
                  expectEquals (reply ("{\"status\":200,\t\"a\":\"b\"}"), space);

                  expectEquals (reply (R"({"cacheTime":1,"status":200})"),
                                juce::String ("\"status\" is not the first property [7.1.1]"));
                  expectEquals (found (CiType::peGetPropertyDataInquiry, R"({"resId":"a","resource":"b"})"),
                                juce::String ("\"resource\" is not the first property [7.1.1]"));
                  expectEquals (found (CiType::peSubscriptionInquiry, R"({"resource":"b","command":"start"})"),
                                juce::String ("\"command\" is not the first property [7.1.1]"));
                  // a missing one is said once
                  expectEquals (found (CiType::peGetPropertyDataInquiry, R"({"resId":"a"})"),
                                juce::String ("no \"resource\" [7.2]"));

                  expectEquals (reply (R"({"status":200,"abcdefghijklmnopqrstu":1})"),
                                juce::String ("property name \"abcdefghijklmnopqrstu\" is longer than 20 characters [7.1.1]"));
                  expectEquals (reply (R"({"status":200,"a_b":1})"),
                                juce::String ("property name \"a_b\" has characters other than letters and numbers [6.1]"));
                  expectEquals (reply (R"({"status":200,"12":1})"),
                                juce::String ("property name \"12\" is just a number [6.1]"));
                  expectEquals (reply (R"({"status":200,"list":[1]})"),
                                juce::String ("\"list\" is not a number, boolean or string [7.1.1]"));
                  expectEquals (reply ("[1]"), juce::String ("header is not a JSON object [7.1]"));
              });

        test ("spec problems: a required property missing from an inquiry or a Subscription message",
              [&] ()
              {
                  expectEquals ((int) PeGetInquiry::parse (json (R"({"resId":"a"})")).problems.size (), 1);
                  expectEquals ((int) PeSubscription::parse (json (R"({"subscribeId":"s1"})")).problems.size (), 1, "no command");
                  expectEquals ((int) PeSubscription::parse (json (R"({"command":"notify"})")).problems.size (), 1,
                                "no subscribeId");
                  const auto unknown = PeSubscription::parse (json (R"({"command":"refresh","subscribeId":"s1"})"));
                  expect (unknown.value.command == PeCommand::unknown);
                  expectEquals ((int) unknown.problems.size (), 1);
                  expectEquals ((int) PeReply::parse (json ("[1,2]")).problems.size (), 1, "not an object");
              });
    }
};

static Test_PeHeader test_PeHeader;
