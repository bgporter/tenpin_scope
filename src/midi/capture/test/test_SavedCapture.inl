// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/midiTypes.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/utility.h"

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

        // reads a stream file the way a reader of the format would, knowing nothing of the writer
        auto readPackets = [this] (const juce::File& file)
        {
            juce::MemoryBlock data;
            expect (file.loadFileAsData (data), "can't read " + file.getFullPathName ());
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
        auto captured = [this, readPackets] (const juce::File& file)
        {
            auto all = readPackets (file);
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

        // the file the manifest lists for an endpoint and direction
        auto fileFor = [this] (const juce::File& directory, int endpoint, const juce::String& direction)
        {
            const auto manifest = juce::JSON::parse (directory.getChildFile ("manifest.json"));
            if (const auto* files = manifest["files"].getArray ())
                for (const auto& entry : *files)
                    if ((int) entry["endpoint"] == endpoint && entry["direction"].toString () == direction)
                        return directory.getChildFile (entry["file"].toString ());
            expect (false, "no file listed for endpoint " + juce::String (endpoint) + " " + direction);
            return juce::File {};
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

                  const auto directory = root.getChildFile ("basic");
                  const auto result    = write (snapshotOf (capture), directory);
                  expect (result.wasOk (), result.getErrorMessage ());

                  const auto manifest = juce::JSON::parse (directory.getChildFile ("manifest.json"));
                  expectEquals ((int) manifest["formatVersion"], 1);
                  expectEquals (manifest["files"].size (), 3);
                  for (int i = 0; i < manifest["files"].size (); ++i)
                      expectEquals (manifest["files"][i]["name"].toString (), juce::String ("Keyboard"));

                  const auto received = captured (fileFor (directory, first, "received"));
                  expectEquals (notesOf (received), juce::String ("1 4"));
                  expectEquals (notesOf (captured (fileFor (directory, first, "sent"))), juce::String ("3"));
                  expectEquals (notesOf (captured (fileFor (directory, second, "received"))), juce::String ("2"));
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
            const auto directory = root.getChildFile (name);
            const auto result    = write (snapshotOf (capture), directory);
            expect (result.wasOk (), result.getErrorMessage ());
            return captured (fileFor (directory, endpoint, "received"));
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
                  const auto directory = root.getChildFile ("zero");
                  expect (write (snapshotOf (capture), directory).wasOk ());
                  const auto a = captured (fileFor (directory, first, "received"));
                  const auto b = captured (fileFor (directory, second, "received"));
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
                  const auto directory = root.getChildFile ("framing");
                  expect (write (snapshotOf (capture), directory).wasOk ());
                  const auto read = captured (fileFor (directory, endpoint, "received"));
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
                  const auto saved = snapshotOf (capture);
                  capture.ingest.receive (at (note (2), endpoint, 1.0));
                  capture.ingest.clear ();
                  const auto directory = root.getChildFile ("snapshot");
                  expect (write (saved, directory).wasOk ());
                  expectEquals (notesOf (captured (fileFor (directory, endpoint, "received"))), juce::String ("1"));
              });

        test ("a second save leaves the first intact; saving over one replaces it",
              [&] ()
              {
                  saveNotesAt ("first", { 0.0 });
                  saveNotesAt ("second", { 0.0, 1.0 });
                  const auto first = root.getChildFile ("first");
                  expectEquals ((int) captured (fileFor (first, 0, "received")).size (), 1);
                  expectEquals ((int) saveNotesAt ("first", { 0.0, 1.0, 2.0 }).size (), 3);
              });

        test ("only a folder holding nothing but a saved capture is replaced",
              [&] ()
              {
                  Capture capture;
                  const auto extension = root.getChildFile ("extension");
                  expect (extension.getChildFile ("manifest.json").create ().wasOk ());
                  expect (extension.getChildFile ("manifest.json").replaceWithText ("{ \"formatVersion\": 1 }"));
                  expect (write (snapshotOf (capture), extension).failed ());

                  saveNotesAt ("annotated", { 0.0 });
                  const auto annotated = root.getChildFile ("annotated");
                  expect (annotated.getChildFile ("notes.txt").create ().wasOk ());
                  expect (write (snapshotOf (capture), annotated).failed ());
                  expect (annotated.getChildFile ("notes.txt").existsAsFile ());

                  // what the Finder leaves in a folder is not the user's
                  saveNotesAt ("browsed", { 0.0 });
                  const auto browsed = root.getChildFile ("browsed");
                  expect (browsed.getChildFile (".DS_Store").create ().wasOk ());
                  expect (write (snapshotOf (capture), browsed).wasOk ());
              });

        test ("a failed write is reported and leaves nothing that looks saved",
              [&] ()
              {
                  const auto notADirectory = root.getChildFile ("plainFile");
                  expect (notADirectory.create ().wasOk ());
                  expect (notADirectory.replaceWithText ("keep me"));
                  Capture capture;
                  expect (write (snapshotOf (capture), notADirectory.getChildFile ("save")).failed ());
                  expect (write (snapshotOf (capture), notADirectory).failed ());
                  expectEquals (notADirectory.loadFileAsString (), juce::String ("keep me"));

                  const auto folder = root.getChildFile ("folder");
                  expect (folder.getChildFile ("theirs.txt").create ().wasOk ());
                  expect (write (snapshotOf (capture), folder).failed ());
                  expect (folder.getChildFile ("theirs.txt").existsAsFile ());
                  expectEquals (root.getNumberOfChildFiles (juce::File::findFilesAndDirectories, "*.saving-*"), 0);
              });

        root.deleteRecursively ();
    }
};

static Test_SavedCapture testSavedCapture;
