#include <juce_core/juce_core.h>

#include "midi/capture/ingest.h"
#include "midi/ci/management.h"
#include "midi/ci/peMessage.h"
#include "midi/ci/propertyExchange.h"
#include "midi/message/message.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"
#include "midi/ump/systemCommon.h"

class Test_SequenceCheck : public TestSuite
{
public:
    Test_SequenceCheck ()
    : TestSuite ("SequenceCheck", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        constexpr int app    = 0x100;
        constexpr int device = 0x200;
        const std::vector<uint8_t> twelve { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
        const std::vector<uint8_t> thirty (30, 1);

        // one for each problem: "what [section]", and "earlier: what" for an unfinished message
        const auto hear = [] (SequenceCheck& check, const Packet& p)
        {
            const auto found = check.hear (p);
            juce::StringArray out;
            for (const auto& problem : found.problems)
                out.add (problem.what + " [" + problem.section + "]");
            if (found.unfinished)
                out.add ("earlier: " + found.unfinished->what + " [" + found.unfinished->section + "]");
            return out.joinIntoString (" / ");
        };
        // each packet's findings, numbered from 0, only those with any
        const auto heard = [hear] (SequenceCheck& check, const std::vector<Packet>& packets)
        {
            juce::StringArray out;
            for (size_t i = 0; i < packets.size (); ++i)
                if (const auto found = hear (check, packets[i]); found.isNotEmpty ())
                    out.add (juce::String (static_cast<int> (i)) + ": " + found);
            return out.joinIntoString ("\n");
        };
        const auto fresh = [heard] (const std::vector<Packet>& packets)
        {
            SequenceCheck check;
            return heard (check, packets);
        };

        const auto sysex7 = [] (SysexStatus status, int group = 1)
        { return Packet { Sysex7 (MidiGroup { group }, status, 2, 1, 2) }; };
        const auto start = sysex7 (SysexStatus::start);
        const auto more  = sysex7 (SysexStatus::continue_);
        const auto stop  = sysex7 (SysexStatus::end);
        const auto whole = sysex7 (SysexStatus::complete);
        const Packet note { Midi2NoteOn (1_gr, 1_ch, 60, 0x8000) };

        test ("messages sent whole and in order have no problem",
              [&] ()
              {
                  std::vector<Packet> packets;
                  const auto add = [&packets] (const auto& more)
                  {
                      for (const auto& p : more)
                          packets.emplace_back (p);
                  };
                  add (makeSysex7Packets (1_gr, thirty));
                  add (makeSysex7Packets (1_gr, twelve));
                  add (makeSysex8Packets (1_gr, 0, thirty));
                  add (makeStreamTextPackets (StreamStatus::endpointNameNotification, 0,
                                              "a name that is longer than one packet"));
                  add (makeStreamTextPackets (StreamStatus::productInstanceId, 0, "serial-number-0123456789"));
                  add (makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 3,
                                              "a block name that is long"));
                  add (makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, 1,
                                                "a title longer than one packet"));
                  expectEquals (fresh (packets), juce::String ());
              });

        test ("only its own Continue and System Real Time may come inside a SysEx 7 message on its group",
              [&] ()
              {
                  // another group's, and the messages with no group, are free to
                  expectEquals (fresh ({ start, Packet { TimingClock (1) }, sysex7 (SysexStatus::complete, 2),
                                         Packet { Midi2NoteOn (2_gr, 1_ch, 60, 0x8000) },
                                         makeStreamTextPackets (StreamStatus::endpointNameNotification, 0, "x")[0], more,
                                         stop }),
                                juce::String ());
                  expectEquals (fresh ({ start, note, more, stop, whole }),
                                juce::String ("1: sent in the middle of a SysEx 7 message [7.7.1]"),
                                "said once, of the packet that ended the message; what follows of it is not blamed");
                  expectEquals (fresh ({ start, Packet { SongSelect (1_gr, 3) }, stop }),
                                juce::String ("1: sent in the middle of a SysEx 7 message [7.7.1]"));
                  expectEquals (fresh ({ start, more, start, stop }),
                                juce::String ("2: sent in the middle of a SysEx 7 message [7.7.1] / earlier: message has no "
                                              "End [7.7]"));
                  expectEquals (fresh ({ start, whole }),
                                juce::String ("1: sent in the middle of a SysEx 7 message [7.7.1] / earlier: message has no "
                                              "End [7.7]"));
                  expectEquals (fresh ({ start, note, start, stop }),
                                juce::String ("1: sent in the middle of a SysEx 7 message [7.7.1]\n2: earlier: message has no "
                                              "End [7.7]"));
              });

        test ("a Continue or End with no Start is a problem",
              [&] ()
              {
                  expectEquals (fresh ({ more, stop }),
                                juce::String ("0: Continue with no Start [7.7]\n1: End with no Start [7.7]"));
                  expectEquals (fresh ({ whole, stop }), juce::String ("1: End with no Start [7.7]"));
              });

        test ("SysEx 8 messages are followed by stream ID, and other packets may come inside them",
              [&] ()
              {
                  const auto eight = [] (SysexStatus status, int streamId)
                  { return Packet { Sysex8 (1_gr, status, streamId, std::vector<uint8_t> { 1 }) }; };
                  expectEquals (fresh ({ eight (SysexStatus::start, 0), eight (SysexStatus::start, 1), note,
                                         eight (SysexStatus::end, 0), eight (SysexStatus::end, 1) }),
                                juce::String ());
                  expectEquals (fresh ({ eight (SysexStatus::start, 0), eight (SysexStatus::continue_, 1),
                                         eight (SysexStatus::start, 0) }),
                                juce::String ("1: Continue with no Start [7.8]\n2: sent before the last message's End [7.8] / "
                                              "earlier: message has no End [7.8]"));
              });

        test ("text messages, in Flex Data and in UMP Stream, need a Start and an End",
              [&] ()
              {
                  const auto title = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, 1,
                                                              "a title that needs three packets");
                  expectEquals (fresh ({ Packet { title[2] } }), juce::String ("0: End with no Start [7.5.1]"));
                  expectEquals (fresh ({ Packet { title[0] }, Packet { title[0] } }),
                                juce::String ("1: sent before the last message's End [7.5.1] / earlier: message has no End "
                                              "[7.5.1]"));

                  const auto name = makeStreamTextPackets (StreamStatus::endpointNameNotification, 0,
                                                           "a name that needs three whole packets");
                  const auto id   = makeStreamTextPackets (StreamStatus::productInstanceId, 0, "0123456789012345678");
                  expectEquals (fresh ({ Packet { name[1] } }), juce::String ("0: Continue with no Start [7.1.4]"));
                  expectEquals (fresh ({ Packet { id[1] } }), juce::String ("0: End with no Start [7.1.5]"));
                  const auto block1 = makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 1,
                                                             "a block name that is long");
                  const auto block2 = makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 2,
                                                             "a block name that is long");
                  expectEquals (fresh ({ Packet { block1[0] }, Packet { block2[1] } }),
                                juce::String ("1: End with no Start [7.1.9]"), "each block's name is its own");
              });

        test ("after packets were missed, nothing is blamed until a message is seen to start or end",
              [&] ()
              {
                  SequenceCheck check;
                  expectEquals (heard (check, { start }), juce::String ());
                  check.missed ();
                  expectEquals (heard (check, { more, more, start }), juce::String (), "the open one may have ended");
                  expectEquals (heard (check, { stop, stop }), juce::String ("1: End with no Start [7.7]"));
                  check.missed ();
                  expectEquals (heard (check, { note, stop, more }), juce::String ("2: Continue with no Start [7.7]"));
              });

        // ---- Property Exchange chunks
        const auto chunk = [] (int number, int total, int requestId = 1)
        { return CiPeGetPropertyDataReply::make (2, device, app, requestId, "", total, number, "data"); };
        const auto chunks = [] (SequenceCheck& check, const std::vector<std::vector<uint8_t>>& messages)
        {
            juce::StringArray out;
            for (size_t i = 0; i < messages.size (); ++i)
                for (const auto& problem : check.hear (scope::Message { MessageType::ci, 0, messages[i] }))
                    out.add (juce::String (static_cast<int> (i)) + ": " + problem.what + " [" + problem.section + "]");
            return out.joinIntoString ("\n");
        };
        const auto freshChunks = [chunks] (const std::vector<std::vector<uint8_t>>& messages)
        {
            SequenceCheck check;
            return chunks (check, messages);
        };

        test ("Property Exchange chunks that follow the rules have no problem",
              [&] ()
              {
                  expectEquals (freshChunks ({ chunk (1, 3), chunk (2, 3), chunk (3, 3), chunk (1, 1), chunk (1, 1) }),
                                juce::String ());
                  expectEquals (freshChunks ({ chunk (1, 0), chunk (2, 0), chunk (3, 3) }), juce::String (),
                                "a count not known until the end");
                  expectEquals (freshChunks ({ chunk (1, 6), chunk (2, 2), chunk (1, 6), chunk (0, 6) }), juce::String (),
                                "cut short, saying the data is good, or that it may not be");
                  expectEquals (freshChunks ({ chunk (1, 2, 1), chunk (1, 2, 2), chunk (2, 2, 1), chunk (2, 2, 2) }),
                                juce::String (), "two requests at once");
              });

        test ("a chunk that is missing, out of order or left unfinished is a problem",
              [&] ()
              {
                  expectEquals (freshChunks ({ chunk (2, 3) }), juce::String ("0: chunk with no first chunk [8.3]"));
                  expectEquals (freshChunks ({ chunk (1, 4), chunk (3, 4), chunk (4, 4), chunk (1, 1) }),
                                juce::String ("1: chunk 3 follows chunk 1 [8.3]"), "said once for the message");
                  expectEquals (freshChunks ({ chunk (1, 4), chunk (2, 5) }),
                                juce::String ("1: number of chunks changed from 4 to 5 [8.3]"));
                  expectEquals (freshChunks ({ chunk (1, 4), chunk (1, 1) }),
                                juce::String ("1: new message before the last one's final chunk [8.3]"));
              });

        test ("a request that was ended is not expected to finish",
              [&] ()
              {
                  const auto terminate = CiNak::make (2, app, device, CiType::peGetPropertyDataInquiry,
                                                      CiNakStatus::responderTerminates, 0, { 1, 0, 0, 0, 0 }, "");
                  expectEquals (freshChunks ({ chunk (1, 4), terminate, chunk (1, 4) }), juce::String ());
                  const auto notify = CiPeNotify::make (2, app, device, 1, R"({"status":144})", 1, 1, "");
                  expectEquals (freshChunks ({ chunk (1, 4), notify, chunk (1, 4) }), juce::String ());
              });

        test ("after packets were missed, a chunk is not blamed for one that went before it",
              [&] ()
              {
                  SequenceCheck check;
                  expectEquals (chunks (check, { chunk (1, 4) }), juce::String ());
                  check.missed ();
                  expectEquals (chunks (check, { chunk (3, 4), chunk (4, 4) }), juce::String ());
                  expectEquals (chunks (check, { chunk (2, 4) }), juce::String ("0: chunk with no first chunk [8.3]"));
              });

        // ---- the length of a joined message
        test ("a joined message longer than M2-104 allows is a problem",
              [&] ()
              {
                  const std::vector<uint8_t> text (99, 'a');
                  const auto lengthOf = [&text] (int status, size_t bytes)
                  {
                      TextMessage m { status, 0, std::span { text }.first (bytes) };
                      juce::StringArray out;
                      for (const auto& problem : assembledSpecProblems (m))
                          out.add (problem.what + " [" + problem.section + "]");
                      return out.joinIntoString (" / ");
                  };
                  expectEquals (lengthOf (StreamStatus::endpointNameNotification, 98), juce::String ());
                  expectEquals (lengthOf (StreamStatus::endpointNameNotification, 99),
                                juce::String ("endpoint name is longer than 98 bytes [7.1.4]"));
                  expectEquals (lengthOf (StreamStatus::productInstanceId, 43),
                                juce::String ("product instance ID is longer than 42 bytes [7.1.5]"));
                  expectEquals (lengthOf (StreamStatus::functionBlockNameNotification, 92),
                                juce::String ("function block name is longer than 91 bytes [7.1.9]"));

                  TextMessage flex { 0, 0, 1, 1, 1, std::span { text }.first (10) };
                  flex.packetCount = 32;
                  expect (assembledSpecProblems (flex).empty ());
                  flex.packetCount = 33;
                  expectEquals ((int) assembledSpecProblems (flex).size (), 1);
              });

        // ---- what Ingest keeps
        const auto kept = [] (const CaptureLog& log)
        {
            juce::StringArray out;
            for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                for (const auto& problem : log.specProblems (seq))
                    out.add (juce::String (static_cast<int> (seq - log.firstSequence ()))
                             + (log.kind (seq) == RecordKind::packet ? "p: " : "m: ") + problem.what);
            return out.joinIntoString ("\n");
        };

        test ("Ingest keeps a problem with the record that shows it",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  ingest.receive (start);
                  ingest.receive (start);
                  ingest.receive (stop);
                  // the second Start, then what was kept of the first
                  expectEquals (kept (log), juce::String ("1p: sent in the middle of a SysEx 7 message\n2m: message has no End"));
                  expect (log.message (log.firstSequence () + 2).incomplete);

                  ingest.clear ();
                  expectEquals (kept (log), juce::String ());
                  ingest.receive (stop);
                  expectEquals (kept (log), juce::String (), "what was open went with the log");
              });

        test ("Ingest follows the chunks of what each endpoint sends",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto receive = [&ingest] (const std::vector<uint8_t>& bytes, int endpoint)
                  {
                      for (const auto& s : makeSysex7Packets (1_gr, bytes))
                      {
                          Packet p { s };
                          p.endpointIndex = endpoint;
                          ingest.receive (p);
                      }
                  };
                  receive (chunk (1, 2), 0);
                  receive (chunk (2, 2), 1);
                  const auto found = kept (log);
                  expect (found.endsWith ("m: chunk with no first chunk"), found);
                  expectEquals (juce::StringArray::fromLines (found).size (), 1);
                  const auto last = log.endSequence () - 1;
                  expect (log.message (last).type == MessageType::ci, "on the CI record");

                  ingest.clear ();
                  ingest.missed (2);
                  receive (chunk (2, 2), 2);
                  expectEquals (kept (log), juce::String ());
              });
    }
};

static Test_SequenceCheck testSequenceCheck;
