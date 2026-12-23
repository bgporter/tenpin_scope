// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_ReadSavedCapture : public TestSuite
{
public:
    Test_ReadSavedCapture ()
    : TestSuite ("ReadSavedCapture", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        const juce::TemporaryFile folder;
        const auto root = folder.getFile ();
        expect (root.createDirectory ().wasOk ());

        const auto at = [] (Packet p, int endpoint, Direction direction, double time)
        {
            p.endpointIndex = endpoint;
            p.direction     = direction;
            p.timestamp     = time;
            return p;
        };
        const auto note = [] (int n) { return Packet (Midi2NoteOn (1_gr, 1_ch, static_cast<uint8_t> (n), 0x8000)); };

        /// A capture with two endpoints of the same name, one without packets, and one of everything the manifest lists.
        const auto example = [&]
        {
            SavedCapture saved;
            saved.endpoints = juce::ValueTree { "Endpoints" };
            for (int i = 0; i < 3; ++i)
                saved.endpoints.appendChild (
                    juce::ValueTree { "MidiEndpointProperties", { { "endpointIndex", i }, { "name", "Synth" } } }, nullptr);
            // one captured packet of each kind that reading by position must not take for framing
            saved.streams = {
                { 0, Direction::rx,
                  { at (note (1), 0, Direction::rx, 0.0), at (Packet {}, 0, Direction::rx, 0.0),
                    at (DeltaTicksSinceLast (0xFFFFF), 0, Direction::rx, 300.0),
                    at (EndOfClip (), 0, Direction::rx, 300.0) } },
                { 1, Direction::tx, { at (note (2), 1, Direction::tx, 0.0123) } },
            };
            saved.order             = { { 0, 1 }, { 1, 1 }, { 0, 3 } };
            saved.gaps              = { { 1, 0 }, { 0, 5 } };
            saved.forgottenProfiles = { { 0, 3, 2, 1 } };
            EnabledProfile profile;
            profile.id         = { 0x7E, 0x20, 0x00, 0x01, 0x01 };
            profile.address    = 0x7E;
            profile.group      = 2;
            profile.channels   = 3;
            profile.firstGroup = 2;
            profile.numGroups  = 4;
            profile.foundOn    = true;
            saved.startingProfiles = { { 1, profile } };
            return saved;
        };
        const auto written = [&]
        {
            const auto file = root.getNonexistentChildFile ("capture", ".10-pin");
            expect (write (example (), file).wasOk ());
            return file;
        };

        test ("what was saved is read back",
              [&] ()
              {
                  const auto was = example ();
                  SavedCapture now;
                  const auto result = read (written (), now);
                  expect (result.wasOk (), result.getErrorMessage ());
                  expect (now.endpoints.isEquivalentTo (
                      juce::ValueTree::fromXml (was.endpoints.toXmlString ())));

                  expectEquals (now.streams.size (), was.streams.size ());
                  for (size_t s = 0; s < std::min (now.streams.size (), was.streams.size ()); ++s)
                  {
                      const auto& a = now.streams[s];
                      const auto& b = was.streams[s];
                      expectEquals (a.endpointIndex, b.endpointIndex);
                      expect (a.direction == b.direction);
                      expectEquals (a.packets.size (), b.packets.size ());
                      for (size_t i = 0; i < std::min (a.packets.size (), b.packets.size ()); ++i)
                      {
                          expect (a.packets[i].words () == b.packets[i].words ());
                          expect (a.packets[i].direction == b.direction);
                          expectEquals (a.packets[i].endpointIndex, b.endpointIndex);
                          expectWithinAbsoluteError (a.packets[i].timestamp, b.packets[i].timestamp, 0.0001);
                      }
                  }
                  juce::StringArray order;
                  for (const auto& run : now.order)
                      order.add (juce::String (run.stream) + ":" + juce::String (run.numPackets));
                  expectEquals (order.joinIntoString (" "), juce::String ("0:1 1:1 0:3"));

                  expectEquals ((int) now.gaps.size (), 2);
                  if (now.gaps.size () == 2)
                  {
                      expectEquals (now.gaps[0].endpointIndex, 1);
                      expectEquals ((int) now.gaps[1].packetsBefore, 5);
                  }
                  expectEquals ((int) now.forgottenProfiles.size (), 1);
                  if (!now.forgottenProfiles.empty ())
                  {
                      expectEquals (now.forgottenProfiles[0].firstGroup, 3);
                      expectEquals (now.forgottenProfiles[0].numGroups, 2);
                      expectEquals ((int) now.forgottenProfiles[0].packetsBefore, 1);
                  }
                  expectEquals ((int) now.startingProfiles.size (), 1);
                  if (!now.startingProfiles.empty ())
                  {
                      const auto& [endpoint, profile] = now.startingProfiles[0];
                      const auto& expected            = was.startingProfiles[0].profile;
                      expectEquals (endpoint, 1);
                      expect (profile.id == expected.id);
                      expectEquals (profile.address, expected.address);
                      expectEquals (profile.group, expected.group);
                      expectEquals (profile.channels, expected.channels);
                      expectEquals (profile.firstGroup, expected.firstGroup);
                      expectEquals (profile.numGroups, expected.numGroups);
                      expect (profile.foundOn);
                  }
              });

        test ("an empty capture, and any extension, can be read",
              [&] ()
              {
                  const auto file = root.getChildFile ("empty.dat");
                  expect (write (snapshotOf (Capture {}, juce::ValueTree { "Endpoints" }), file).wasOk ());
                  SavedCapture now;
                  const auto result = read (file, now);
                  expect (result.wasOk (), result.getErrorMessage ());
                  expect (now.streams.empty ());
              });

        /// Refused with a reason, leaving what it was to be read into alone.
        const auto expectRefused = [&] (const juce::File& file, const juce::String& what, const juce::String& reason = {})
        {
            SavedCapture into;
            into.gaps         = { { 7, 7 } };
            const auto result = read (file, into);
            expect (result.failed (), what + " was read");
            expect (result.getErrorMessage ().isNotEmpty ());
            expect (result.getErrorMessage ().contains (reason), what + ": " + result.getErrorMessage ());
            expectEquals ((int) into.gaps.size (), 1);
            expect (into.streams.empty ());
        };

        test ("a file that isn't a whole 10-Pin Scope capture is refused",
              [&] ()
              {
                  expectRefused (root.getChildFile ("missing.10-pin"), "a missing file");
                  expectRefused (root, "a folder");

                  const auto text = root.getChildFile ("text.10-pin");
                  text.replaceWithText ("not a zip");
                  expectRefused (text, "a text file", "isn't a 10-Pin Scope capture");

                  juce::MemoryBlock whole;
                  written ().loadFileAsData (whole);
                  const auto cut = root.getChildFile ("cut.10-pin");
                  for (const auto size : { whole.getSize () / 4, whole.getSize () / 2, whole.getSize () - 30 })
                  {
                      cut.replaceWithData (whole.getData (), size);
                      expectRefused (cut, "a file cut to " + juce::String (size) + " bytes");
                  }
              });

        /// The example written again with one entry changed: \c change gets each entry's name and content, and gives what
        /// goes in its place, or nothing to leave it out.
        using Change = std::function<std::optional<juce::MemoryBlock> (const juce::String&, const juce::MemoryBlock&)>;
        const auto rewritten = [&] (const Change& change)
        {
            juce::ZipFile zip { written () };
            juce::ZipFile::Builder builder;
            for (int i = 0; i < zip.getNumEntries (); ++i)
            {
                juce::MemoryBlock content;
                const std::unique_ptr<juce::InputStream> in { zip.createStreamForEntry (i) };
                in->readIntoMemoryBlock (content);
                const auto name = zip.getEntry (i)->filename;
                if (auto changed = change (name, content))
                    builder.addEntry (std::make_unique<juce::MemoryInputStream> (std::move (*changed)), 6, name,
                                      juce::Time::getCurrentTime ());
            }
            const auto file = root.getNonexistentChildFile ("changed", ".10-pin");
            juce::FileOutputStream out { file };
            builder.writeToStream (out, nullptr);
            return file;
        };
        const auto withManifest = [&] (const juce::String& from, const juce::String& to)
        {
            return rewritten (
                [&] (const juce::String& name, const juce::MemoryBlock& content) -> std::optional<juce::MemoryBlock>
                {
                    if (name != "manifest.xml")
                        return content;
                    const auto text = content.toString ();
                    expect (text.contains (from), "no " + from + " in the manifest");
                    const auto changed = text.replace (from, to);
                    return juce::MemoryBlock { changed.toRawUTF8 (), changed.getNumBytesAsUTF8 () };
                });
        };

        test ("a manifest that is missing, malformed or of an unknown version is refused",
              [&] ()
              {
                  expectRefused (rewritten (
                                     [] (const juce::String& name, const juce::MemoryBlock& content)
                                     {
                                         return name == "manifest.xml" ? std::nullopt : std::optional { content };
                                     }),
                                 "no manifest", "isn't a 10-Pin Scope capture");
                  expectRefused (withManifest ("</Capture>", ""), "a manifest that isn't XML");
                  expectRefused (withManifest ("10-Pin Scope capture", "Another app's"), "another format");
                  expectRefused (withManifest ("formatVersion=\"1\"", "formatVersion=\"2\""), "a later version",
                                 "another version");
                  expectRefused (withManifest ("formatVersion=\"1\"", ""), "no version");
                  for (const auto* section : { "Files", "Order", "Gaps", "StartingProfiles", "Endpoints" })
                      expectRefused (withManifest (juce::String ("<") + section + ">", juce::String ("<X><") + section + ">"),
                                     juce::String ("a broken ") + section);
              });

        test ("a file saved before forgotten profiles were kept has none",
              [&] ()
              {
                  // renamed, tag for tag, so the reader finds no list of that name
                  SavedCapture now;
                  const auto result = read (withManifest ("ForgottenProfiles", "Unknown"), now);
                  expect (result.wasOk (), result.getErrorMessage ());
                  expect (now.forgottenProfiles.empty ());
                  expectEquals ((int) now.gaps.size (), 2);
              });

        test ("a manifest whose parts don't agree is refused",
              [&] ()
              {
                  expectRefused (withManifest ("0:1 1:1 0:3", "0:1 1:1 0:2"), "an order that leaves a packet out");
                  expectRefused (withManifest ("0:1 1:1 0:3", "0:1 1:1 0:4"), "an order with a packet too many");
                  expectRefused (withManifest ("0:1 1:1 0:3", "0:1 2:1 0:3"), "an order with an unknown file");
                  expectRefused (withManifest ("0:1 1:1 0:3", "0:1 -1:1 0:3"), "an order with a negative file");
                  expectRefused (withManifest ("packetsBefore=\"5\"", "packetsBefore=\"6\""), "a gap past the end");
                  expectRefused (withManifest ("packetsBefore=\"0\"", "packetsBefore=\"6\""), "gaps out of order");
                  expectRefused (withManifest ("endpointIndex=\"2\"", "endpointIndex=\"1\""), "an endpoint listed twice");
                  expectRefused (withManifest ("endpointIndex=\"1\"", "endpointIndex=\"5\""),
                                 "packets of an endpoint that isn't listed");
                  expectRefused (withManifest ("endpointIndex=\"2\"", "endpointIndex=\"2000000000\""),
                                 "an endpoint index out of range");
                  expectRefused (withManifest ("direction=\"sent\"", "direction=\"lost\""), "an unknown direction");
                  expectRefused (withManifest ("7E20000101", "7E2000"), "a bad profile ID");
              });

        test ("a packet file that is missing, damaged or has another number of packets is refused",
              [&] ()
              {
                  const juce::String clip { "endpoint-0-received.midi2" };
                  const auto changed = [&] (const std::function<void (juce::MemoryBlock&)>& change)
                  {
                      return rewritten (
                          [&] (const juce::String& name, const juce::MemoryBlock& content)
                          {
                              auto copy = content;
                              if (name == clip)
                                  change (copy);
                              return std::optional { copy };
                          });
                  };
                  expectRefused (rewritten ([&] (const juce::String& name, const juce::MemoryBlock& content)
                                            { return name == clip ? std::nullopt : std::optional { content }; }),
                                 "a missing packet file", clip);
                  // a clockstamp and the End of Clip are 20 bytes
                  expectRefused (changed ([] (auto& data) { data.setSize (data.getSize () - 20); }), "no End of Clip", clip);
                  expectRefused (changed ([] (auto& data) { data.setSize (data.getSize () - 2); }), "a cut packet", clip);
                  expectRefused (changed ([] (auto& data) { data.append ("\0\0\0\0", 4); }), "bytes after the end", clip);
                  expectRefused (changed ([] (auto& data) { data[0] = 'X'; }), "another file header", clip);
                  // the first captured packet's clockstamp, after the header, 3 clockstamps, the tick, the tempo and
                  // Start of Clip
                  expectRefused (changed ([] (auto& data) { data[8 + 3 * 4 + 4 + 16 + 16] = 0x40; }), "no clockstamp",
                                 clip);
                  expectRefused (withManifest ("packets=\"4\"", "packets=\"3\""), "a packet too many", clip);
                  expectRefused (withManifest ("packets=\"4\"", "packets=\"5\""), "a packet too few", clip);
              });

        root.deleteRecursively ();
    }
};

static Test_ReadSavedCapture testReadSavedCapture;
