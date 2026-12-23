// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/midiTypes.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/utility.h"
#include "midi/ci/profile.h"
#include "midi/ci/test/ciTestHelpers.h"
#include "midi/ump/sysex7.h"

class Test_SavedCapture : public TestSuite
{
public:
    Test_SavedCapture ()
    : TestSuite ("SavedCapture", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        auto note = [] (int n) { return Packet (Midi2NoteOn (1_gr, 1_ch, static_cast<uint8_t> (n), 0x8000)); };
        auto at   = [] (Packet p, int endpoint, double time)
        {
            p.endpointIndex = endpoint;
            p.timestamp     = time;
            return p;
        };

        /// One captured packet as read back from a file: its words and its time in ticks from the shared zero.
        struct Read
        {
            Packet::Words words;
            int64_t ticks;
        };

        const auto entryIn = [this] (const juce::File& file, const juce::String& name)
        {
            juce::MemoryBlock data;
            juce::ZipFile zip { file };
            const std::unique_ptr<juce::InputStream> in { zip.createStreamForEntry (zip.getIndexOfFileName (name)) };
            expect (in != nullptr, "no " + name + " in " + file.getFullPathName ());
            if (in != nullptr)
                in->readIntoMemoryBlock (data);
            return data;
        };
        const auto manifestIn = [this, entryIn] (const juce::File& file)
        {
            const auto text = entryIn (file, "manifest.xml").toString ();
            if (auto manifest = juce::parseXML (text))
                return *manifest;
            expect (false, "the manifest is not XML");
            return juce::XmlElement { "none" };
        };
        // the children of one of the manifest's lists
        const auto listed = [] (const juce::XmlElement& manifest, const juce::String& list)
        {
            std::vector<juce::XmlElement> all;
            if (const auto* parent = manifest.getChildByName (list))
                for (const auto* child : parent->getChildIterator ())
                    all.push_back (*child);
            return all;
        };

        // reads a packet file the way a reader of the format would, knowing nothing of the writer
        auto readPackets = [this] (const juce::MemoryBlock& data)
        {
            std::vector<Read> all;
            if (data.getSize () < 8)
                return all;
            expect (std::memcmp (data.getData (), "SMF2CLIP", 8) == 0);
            juce::MemoryInputStream in (data, false);
            in.setPosition (8);
            int64_t ticks = 0;
            while (!in.isExhausted ())
            {
                for (;;)
                {
                    const auto clockstamp = static_cast<uint32_t> (in.readIntBigEndian ());
                    expectEquals ((int) (clockstamp >> 20), 0x004, "a Delta Clockstamp in front of every packet");
                    ticks += clockstamp & 0xFFFFF;
                    if ((clockstamp & 0xFFFFF) != 0xFFFFF)
                        break;
                    // M2-116 3.2.2: a Null restarts the count after that long without a message
                    expectEquals (in.readIntBigEndian (), 0, "a NOOP after a maximum Delta Clockstamp");
                }
                Packet::Words words {};
                words[0] = static_cast<uint32_t> (in.readIntBigEndian ());
                for (int i = 1; i < Packet::sizeForMessageType (static_cast<int> (words[0] >> 28)); ++i)
                    words[static_cast<size_t> (i)] = static_cast<uint32_t> (in.readIntBigEndian ());
                all.push_back ({ words, ticks });
            }
            return all;
        };

        // what was captured: the clip's configuration header, Start of Clip and End of Clip are not
        auto captured = [this, readPackets] (const juce::MemoryBlock& data)
        {
            auto all = readPackets (data);
            expect (all.size () >= 4);
            if (all.size () < 4)
                return std::vector<Read> {};
            expectEquals ((int) all[0].words[0], (int) 0x00301388); // 5000 ticks per quarter note
            expectEquals ((int) all[1].words[0], (int) 0xD0100000); // Set Tempo
            expectEquals ((int) all[1].words[1], 50000000);         // 120 BPM in units of 10 ns
            expectEquals ((int) (all[2].words[0] >> 16), 0xF020);   // Start of Clip
            expectEquals ((int) (all.back ().words[0] >> 16), 0xF021); // End of Clip
            return std::vector<Read> (all.begin () + 3, all.end () - 1);
        };

        const auto root = juce::File::createTempFile ("savedCaptureTest");

        expect (root.createDirectory ().wasOk ());

        // the packet file the manifest lists for an endpoint and direction, whose count must be the manifest's
        auto fileFor = [&] (const juce::File& file, int endpoint, const juce::String& direction)
        {
            for (const auto& entry : listed (manifestIn (file), "Files"))
                if (entry.getIntAttribute ("endpoint") == endpoint
                    && entry.getStringAttribute ("direction") == direction)
                {
                    auto data = entryIn (file, entry.getStringAttribute ("name"));
                    expectEquals (entry.getIntAttribute ("packets"), (int) captured (data).size ());
                    return data;
                }
            expect (false, "no file listed for endpoint " + juce::String (endpoint) + " " + direction);
            return juce::MemoryBlock {};
        };

        // the manifest of a capture saved under this name
        const auto manifestOf = [&] (const Capture& capture, const juce::String& name)
        {
            const auto file = root.getChildFile (name + ".10-pin");
            expect (write (snapshotOf (capture, {}), file).wasOk ());
            return manifestIn (file);
        };

        auto notesOf = [] (const std::vector<Read>& read)
        {
            juce::StringArray notes;
            for (const auto& r : read)
                notes.add (juce::String ((int) ((r.words[0] >> 8) & 0x7F)));
            return notes.joinIntoString (" ");
        };

        test ("every packet is in the file for its endpoint and direction, in order",
              [&] ()
              {
                  Capture capture;
                  const int first  = capture.addEndpoint ("Keyboard");
                  const int second = capture.addEndpoint ("Keyboard");
                  capture.ingest.receive (at (note (1), first, 0.0));
                  capture.ingest.receive (at (note (2), second, 0.001));
                  capture.ingest.transmit (at (note (3), first, 0.002));
                  capture.ingest.receive (at (note (4), first, 0.0035));

                  const auto file   = root.getChildFile ("basic.10-pin");
                  const auto result = write (snapshotOf (capture, {}), file);
                  expect (result.wasOk (), result.getErrorMessage ());

                  const auto manifest = manifestIn (file);
                  expectEquals (manifest.getStringAttribute ("format"), juce::String ("10-Pin Scope capture"));
                  expectEquals (manifest.getIntAttribute ("formatVersion"), 1);
                  expectEquals ((int) listed (manifest, "Files").size (), 3);
                  expectEquals (juce::ZipFile { file }.getNumEntries (), 4);

                  const auto received = captured (fileFor (file, first, "received"));
                  expectEquals (notesOf (received), juce::String ("1 4"));
                  expectEquals (notesOf (captured (fileFor (file, first, "sent"))), juce::String ("3"));
                  expectEquals (notesOf (captured (fileFor (file, second, "received"))), juce::String ("2"));
                  if (received.size () == 2)
                  {
                      expectEquals ((int) received[0].ticks, 0);
                      expectEquals ((int) received[1].ticks, 35);
                  }
              });

        // one stream of notes received at these times, saved and read back
        auto saveNotesAt = [&] (const juce::String& name, const std::vector<double>& times)
        {
            Capture capture;
            const int endpoint = capture.addEndpoint ("Keyboard");
            for (const auto time : times)
                capture.ingest.receive (at (note (1), endpoint, time));
            const auto file   = root.getChildFile (name + ".10-pin");
            const auto result = write (snapshotOf (capture, {}), file);
            expect (result.wasOk (), result.getErrorMessage ());
            return captured (fileFor (file, endpoint, "received"));
        };

        test ("times survive gaps too long for one Delta Clockstamp",
              [&] ()
              {
                  // a clockstamp holds up to 1048575 ticks of 100 us: under, exactly, over, and twice over
                  const auto read = saveNotesAt ("gaps", { 0.0, 104.8574, 209.7149, 314.6, 524.4 });
                  expectEquals ((int) read.size (), 5);
                  const int64_t expected[] { 0, 1048574, 2097149, 3146000, 5244000 };
                  for (size_t i = 0; i < std::min<size_t> (read.size (), 5); ++i)
                      expectEquals (read[i].ticks, expected[i]);
                  const auto exact = saveNotesAt ("exact", { 0.0, 104.8575 });
                  expectEquals ((int) exact.size (), 2);
                  if (exact.size () == 2)
                      expectEquals (exact[1].ticks, (int64_t) 1048575);
              });

        test ("every stream is timed from the same zero",
              [&] ()
              {
                  Capture capture;
                  const int first  = capture.addEndpoint ("A");
                  const int second = capture.addEndpoint ("B");
                  capture.ingest.receive (at (note (1), first, 0.0));
                  // arrived before the first recorded packet, and was recorded after it
                  capture.ingest.receive (at (note (2), second, -0.002));
                  const auto file = root.getChildFile ("zero.10-pin");
                  expect (write (snapshotOf (capture, {}), file).wasOk ());
                  const auto a = captured (fileFor (file, first, "received"));
                  const auto b = captured (fileFor (file, second, "received"));
                  if (a.size () == 1 && b.size () == 1)
                      expectEquals (a[0].ticks - b[0].ticks, (int64_t) 20);
              });

        test ("captured clockstamps, clip markers and Property Exchange packets are read back as captured",
              [&] ()
              {
                  Capture capture;
                  const int endpoint = capture.addEndpoint ("Keyboard");
                  // a PE Get inquiry's SysEx 7 start, between packets that look like the file's own framing
                  const std::vector<Packet> sent { Packet (DeltaTicksSinceLast (0xFFFFF)), Packet (EndOfClip ()),
                                                   Packet (Packet::Words { 0x30167E7F, 0x0D340200, 0, 0 }),
                                                   Packet (DeltaTicksPerQuarter (96)),
                                                   Packet () };
                  // the last two come after a gap, so the captured NOOP follows the file's own
                  for (size_t i = 0; i < sent.size (); ++i)
                      capture.ingest.receive (at (sent[i], endpoint, i < sent.size () - 1 ? 0.0 : 200.0));
                  const auto file = root.getChildFile ("framing.10-pin");
                  expect (write (snapshotOf (capture, {}), file).wasOk ());
                  const auto read = captured (fileFor (file, endpoint, "received"));
                  expectEquals ((int) read.size (), (int) sent.size ());
                  for (size_t i = 0; i < std::min (read.size (), sent.size ()); ++i)
                      expect (read[i].words == sent[i].words ());
              });

        test ("the snapshot is the capture as it was, however it changes afterwards",
              [&] ()
              {
                  Capture capture;
                  const int endpoint = capture.addEndpoint ("Keyboard");
                  capture.ingest.receive (at (note (1), endpoint, 0.0));
                  const auto saved = snapshotOf (capture, {});
                  capture.ingest.receive (at (note (2), endpoint, 1.0));
                  capture.ingest.clear ();
                  const auto file = root.getChildFile ("snapshot.10-pin");
                  expect (write (saved, file).wasOk ());
                  expectEquals (notesOf (captured (fileFor (file, endpoint, "received"))), juce::String ("1"));
              });

        test ("a second save leaves the first intact; saving over one replaces it",
              [&] ()
              {
                  saveNotesAt ("first", { 0.0 });
                  saveNotesAt ("second", { 0.0, 1.0 });
                  const auto first = root.getChildFile ("first.10-pin");
                  expectEquals ((int) captured (fileFor (first, 0, "received")).size (), 1);
                  expectEquals ((int) saveNotesAt ("first", { 0.0, 1.0, 2.0 }).size (), 3);
              });

        test ("a failed write is reported, leaves what was there and nothing that looks saved",
              [&] ()
              {
                  Capture capture;
                  const auto plainFile = root.getChildFile ("plainFile");
                  expect (plainFile.replaceWithText ("keep me"));
                  expect (write (snapshotOf (capture, {}), plainFile.getChildFile ("save.10-pin")).failed ());
                  expectEquals (plainFile.loadFileAsString (), juce::String ("keep me"));

                  // a folder can't be replaced by a file, so the last step fails
                  const auto folder = root.getChildFile ("folder.10-pin");
                  expect (folder.getChildFile ("theirs.txt").create ().wasOk ());
                  expect (write (snapshotOf (capture, {}), folder).failed ());
                  expect (folder.getChildFile ("theirs.txt").existsAsFile ());
                  expectEquals (root.getNumberOfChildFiles (juce::File::findFilesAndDirectories, "*.saving-*"), 0);

#if !JUCE_WINDOWS
                  // nowhere to write beside the file: it stays as it was
                  expect (root.getChildFile ("locked").createDirectory ().wasOk ());
                  saveNotesAt ("locked/first", { 0.0 });
                  const auto locked = root.getChildFile ("locked");
                  const auto first  = locked.getChildFile ("first.10-pin");
                  expect (locked.setReadOnly (true));
                  expect (write (snapshotOf (capture, {}), first).failed ());
                  expect (locked.setReadOnly (false));
                  expectEquals (locked.getNumberOfChildFiles (juce::File::findFilesAndDirectories), 1);
                  expectEquals ((int) captured (fileFor (first, 0, "received")).size (), 1);
#endif
              });

        test ("the order of packets across files is kept, even in the same tick",
              [&] ()
              {
                  Capture capture;
                  const int first  = capture.addEndpoint ("A");
                  const int second = capture.addEndpoint ("B");
                  // a request, its reply, and another endpoint, all at the same time
                  capture.ingest.transmit (at (note (1), first, 0.0));
                  capture.ingest.receive (at (note (2), first, 0.0));
                  capture.ingest.receive (at (note (3), first, 0.0));
                  capture.ingest.receive (at (note (4), second, 0.0));
                  capture.ingest.transmit (at (note (5), first, 0.0));
                  const auto manifest = manifestOf (capture, "order");

                  const auto files = listed (manifest, "Files");
                  std::vector<std::vector<Read>> packets;
                  for (const auto& entry : files)
                      packets.push_back (
                          captured (entryIn (root.getChildFile ("order.10-pin"), entry.getStringAttribute ("name"))));
                  std::vector<size_t> next (files.size (), 0);
                  std::vector<Read> merged;
                  for (const auto& run : juce::StringArray::fromTokens (
                           manifest.getChildByName ("Order")->getAllSubText (), " ", {}))
                  {
                      const auto from =
                          static_cast<size_t> (run.upToFirstOccurrenceOf (":", false, false).getIntValue ());
                      for (int i = run.fromFirstOccurrenceOf (":", false, false).getIntValue (); --i >= 0;)
                          merged.push_back (packets.at (from).at (next.at (from)++));
                  }
                  expectEquals (notesOf (merged), juce::String ("1 2 3 4 5"));
              });

        // the gaps as "endpoint@packets before"
        const auto gapsIn = [&] (const juce::XmlElement& manifest)
        {
            juce::StringArray gaps;
            for (const auto& gap : listed (manifest, "Gaps"))
                gaps.add (gap.getStringAttribute ("endpoint") + "@" + gap.getStringAttribute ("packetsBefore"));
            return gaps.joinIntoString (" ");
        };

        test ("gaps are recorded where they began, one for each stretch missed; none survive a clear",
              [&] ()
              {
                  Capture capture;
                  const int first  = capture.addEndpoint ("A");
                  const int second = capture.addEndpoint ("B");
                  // a SysEx 7 start: the gap cuts it off, which records a message but no packet
                  capture.ingest.receive (at (Packet (Packet::Words { 0x30167E7F, 0x0D340200, 0, 0 }), first, 0.0));
                  capture.ingest.missed (first);
                  capture.ingest.receive (at (note (1), second, 0.1));
                  capture.ingest.transmit (at (note (1), first, 0.1));
                  capture.ingest.missed (first); // still the same gap
                  capture.ingest.receive (at (note (2), first, 0.2));
                  capture.ingest.missed (second);
                  capture.ingest.missed (first);
                  expectEquals (gapsIn (manifestOf (capture, "missed")), juce::String ("0@1 1@4 0@4"));

                  capture.ingest.clear ();
                  capture.ingest.receive (at (note (1), first, 0.0));
                  expectEquals (gapsIn (manifestOf (capture, "cleared")), juce::String ());
                  // an endpoint that is still missing packets has a gap in the new capture too
                  capture.ingest.missed (second);
                  expectEquals (gapsIn (manifestOf (capture, "again")), juce::String ("1@1"));
              });

        test ("the profiles on at the start are those enabled before the last clear",
              [&] ()
              {
                  const ProfileId piano { 0x7E, 0x20, 0x00, 0x01, 0x01 };
                  const ProfileId mpe { 0x7E, 0x31, 0x00, 0x01, 0x01 };
                  expect (ProfileRegistry::standard ().find (piano) != nullptr);
                  expect (ProfileRegistry::standard ().find (mpe) != nullptr);
                  Capture capture;
                  const int endpoint = capture.addEndpoint ("Piano");
                  const auto report  = [&] (const std::vector<uint8_t>& bytes)
                  {
                      for (auto packet : makeSysex7Packets (3_gr, bytes))
                          capture.ingest.receive (at (packet, endpoint, 0.0));
                  };
                  report (CiProfileEnabled::make (2, 0x100, piano, 1, 4));
                  expect (listed (manifestOf (capture, "launch"), "StartingProfiles").empty ());

                  capture.ingest.clear ();
                  report (CiProfileEnabled::make (2, 0x100, mpe, 5, 2));
                  report (CiProfileDisabled::make (2, 0x100, piano, 1, 4));
                  const auto profiles = listed (manifestOf (capture, "profiles"), "StartingProfiles");
                  expectEquals ((int) profiles.size (), 1);
                  if (profiles.size () == 1)
                  {
                      expectEquals (profiles[0].getStringAttribute ("id"), juce::String ("7E20000101"));
                      expectEquals (profiles[0].getIntAttribute ("endpoint"), endpoint);
                      expectEquals (profiles[0].getIntAttribute ("address"), 4);
                      expectEquals (profiles[0].getIntAttribute ("group"), 2);
                      expectEquals (profiles[0].getIntAttribute ("channels"), 1);
                      expect (!profiles[0].getBoolAttribute ("foundOn"));
                  }
                  capture.ingest.clear ();
                  const auto later = listed (manifestOf (capture, "later"), "StartingProfiles");
                  expectEquals ((int) later.size (), 1);
                  if (later.size () == 1)
                      expectEquals (later[0].getStringAttribute ("id"), juce::String ("7E31000101"));
              });

        test ("forgotten profiles are recorded where they were forgotten, if any were on; none survive a clear",
              [&] ()
              {
                  const ProfileId piano { 0x7E, 0x20, 0x00, 0x01, 0x01 };
                  Capture capture;
                  const int first     = capture.addEndpoint ("A");
                  const int second    = capture.addEndpoint ("B");
                  const auto enableOn = [&] (int endpoint, MidiGroup group)
                  {
                      for (auto packet : makeSysex7Packets (group, CiProfileEnabled::make (2, 0x100, piano, 1, 0)))
                          capture.ingest.receive (at (packet, endpoint, 0.0));
                  };
                  const auto packets = [&] { return (int) (capture.ingest.counts (first).received
                                                           + capture.ingest.counts (second).received); };
                  // each as "endpoint:first group+groups@packets before"
                  const auto forgottenIn = [&] (const juce::String& name)
                  {
                      juce::StringArray all;
                      for (const auto& f : listed (manifestOf (capture, name), "ForgottenProfiles"))
                          all.add (f.getStringAttribute ("endpoint") + ":" + f.getStringAttribute ("firstGroup") + "+"
                                   + f.getStringAttribute ("numGroups") + "@" + f.getStringAttribute ("packetsBefore"));
                      return all.joinIntoString (" ");
                  };

                  capture.ingest.forgetProfiles (first); // nothing is on yet
                  enableOn (first, 1_gr);
                  enableOn (second, 5_gr);
                  capture.ingest.forgetProfiles (second, 0, 4); // not where it is on
                  capture.ingest.forgetProfiles (second, 4, 2);
                  const auto block = packets ();
                  capture.ingest.receive (at (note (1), second, 0.1));
                  capture.ingest.forgetProfiles (first);
                  capture.ingest.forgetProfiles (first); // already forgotten
                  capture.ingest.receive (at (note (2), first, 0.2));
                  expectEquals (forgottenIn ("forgotten"), "1:4+2@" + juce::String (block) + " 0:0+16@"
                                                               + juce::String (block + 1));

                  enableOn (second, 5_gr);
                  capture.ingest.clear ();
                  expectEquals (forgottenIn ("forgottenCleared"), juce::String ());
                  const auto starting = listed (manifestOf (capture, "stillOn"), "StartingProfiles");
                  expectEquals ((int) starting.size (), 1, "one forgotten before the clear is not on at the start");
                  capture.ingest.forgetProfiles (second);
                  expectEquals (forgottenIn ("forgottenAgain"), juce::String ("1:0+16@0"));
              });

        test ("the endpoint list is in the manifest as it was given",
              [&] ()
              {
                  juce::ValueTree endpoints { "Endpoints" };
                  juce::ValueTree endpoint { "Endpoint" };
                  const juce::String name { juce::CharPointer_UTF8 ("\xe9\x9f\xb3 <\"&'>\n\t\x01") };
                  endpoint.setProperty ("name", name, nullptr);
                  endpoint.setProperty ("body", juce::MemoryBlock ("\0\xff{}", 4), nullptr);
                  endpoints.appendChild (endpoint, nullptr);
                  const auto file = root.getChildFile ("endpoints.10-pin");
                  expect (write (snapshotOf (Capture {}, endpoints), file).wasOk ());

                  const auto manifest = manifestIn (file);
                  const auto* saved   = manifest.getChildByName ("Endpoints");
                  expect (saved != nullptr);
                  if (saved != nullptr)
                      expect (juce::ValueTree::fromXml (*saved).isEquivalentTo (endpoints));
              });

        root.deleteRecursively ();
    }
};

static Test_SavedCapture testSavedCapture;
