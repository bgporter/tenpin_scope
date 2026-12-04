#include <juce_core/juce_core.h>

class Test_Dispatcher : public TestSuite
{
public:
    Test_Dispatcher ()
    : TestSuite ("Dispatcher", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;
        using Result = Handler::Result;

        struct Packets : PacketHandler
        {
            std::vector<std::string> calls;
            void* lastCtx { nullptr };
            bool ignoreAll { false };

            using PacketHandler::handle;
            Result handle (const Packet& p, void* ctx) override
            {
                lastCtx = ctx;
                return PacketHandler::handle (p, ctx);
            }
            Result preDispatch (const Packet&) override { return ignoreAll ? Result::ignore : Result::ok; }
            Result onMidi2NoteOn (const Midi2NoteOn& n) override
            {
                calls.push_back ("noteOn " + std::to_string (n.note ()));
                return Result::ok;
            }
            Result onMidi2Note (const Midi2Note&) override
            {
                calls.push_back ("note");
                return Result::ok;
            }
            Result onMidi2ChannelVoice (const Midi2ChannelVoice&) override
            {
                calls.push_back ("cv2");
                return Result::ok;
            }
            Result onPacket (const Packet& p) override
            {
                calls.push_back ("packet " + std::to_string (p.messageType ()));
                return Result::ok;
            }
        };
        struct Messages : MessageHandler
        {
            std::vector<std::string> calls;
            Result onSysex8Message (const Sysex8Message& m) override
            {
                calls.push_back ("sysex8 " + std::to_string (m.streamId ()));
                return Result::ok;
            }
            Result onPeMessage (const PeMessage& m) override
            {
                calls.push_back ("pe " + std::to_string (m.requestId ()));
                return Result::ok;
            }
            Result onMessage (const scope::Message&) override
            {
                calls.push_back ("message");
                return Result::ok;
            }
        };
        struct Ci : CiHandler
        {
            std::vector<std::string> calls;
            Result onCiInvalidateMuid (const CiInvalidateMuid& m) override
            {
                calls.push_back ("invalidate " + std::to_string (m.targetMuid ()));
                return Result::ok;
            }
            Result onCiPiCapabilitiesInquiry (const CiPiCapabilitiesInquiry&) override
            {
                calls.push_back ("pi capabilities inquiry");
                return Result::ok;
            }
            Result onCiPiCapabilitiesReply (const CiPiCapabilitiesReply& m) override
            {
                calls.push_back ("pi capabilities reply " + std::to_string (m.features ()));
                return Result::ok;
            }
            Result onCiPiMessageReportInquiry (const CiPiMessageReportInquiry& m) override
            {
                calls.push_back ("pi report inquiry " + std::to_string (m.dataControl ()));
                return Result::ok;
            }
            Result onCiPiMessageReportReply (const CiPiMessageReportReply& m) override
            {
                calls.push_back ("pi report reply " + std::to_string (m.bitmaps ().channel));
                return Result::ok;
            }
            Result onCiPiMessageReportEnd (const CiPiMessageReportEnd&) override
            {
                calls.push_back ("pi report end");
                return Result::ok;
            }
            Result onCiMessage (const CiMessage& m) override
            {
                calls.push_back ("ci " + std::to_string (m.ciType ()));
                return Result::ok;
            }
        };

        test ("packet hooks fall back from specific to family to any packet",
              [&] ()
              {
                  Packets h;
                  h.handle (Midi2NoteOn (1_gr, 1_ch, 60, 0x8000));
                  h.handle (Midi2NoteOff (1_gr, 1_ch, 60, 0));
                  h.handle (Midi2PitchBend (1_gr, 1_ch, 0));
                  h.handle (TimingClock (1_gr));
                  expect (h.calls == std::vector<std::string> { "noteOn 60", "note", "cv2", "packet 1" });
              });

        test ("preDispatch can skip a packet",
              [&] ()
              {
                  Packets h;
                  h.ignoreAll = true;
                  expect (h.handle (Midi2NoteOn (1_gr, 1_ch, 60, 0x8000)) == Result::ignore);
                  expect (h.calls.empty ());
              });

        test ("the dispatcher routes log records by kind and message type, passing the context",
              [&] ()
              {
                  auto packets  = std::make_unique<Packets> ();
                  auto messages = std::make_unique<Messages> ();
                  auto ci       = std::make_unique<Ci> ();
                  auto* p       = packets.get ();
                  auto* m       = messages.get ();
                  auto* c       = ci.get ();
                  Dispatcher dispatcher { std::move (packets), std::move (messages), std::move (ci) };

                  CaptureLog log;
                  const std::vector<uint8_t> data { 1, 2, 3 };
                  const auto invalidate = CiInvalidateMuid::make (1, 1, 77);
                  const auto profile    = CiProfileInquiry::make (1, 1, 2);
                  log.append (Packet (Midi2NoteOn (1_gr, 1_ch, 61, 0x8000)));
                  log.append (Sysex8Message (0, 4, data));
                  log.append (Sysex7Message (0, data));
                  log.append (*classifyCi (Sysex7Message (0, invalidate)));
                  log.append (*classifyCi (Sysex7Message (0, profile)));
                  const auto pePayload = PeMessage::make ("{}", "");
                  log.append (PeMessage (0, PeAddress { CiType::peNotify, 2, 0x7F, 1, 2, 12 }, pePayload));

                  int ctx = 0;
                  for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                      dispatcher.dispatch (log, seq, &ctx);

                  expect (p->calls == std::vector<std::string> { "noteOn 61" });
                  expect (p->lastCtx == &ctx);
                  expect (m->calls == std::vector<std::string> { "sysex8 4", "message", "pe 12" });
                  expect (c->calls == std::vector<std::string> { "invalidate 77", "ci 32" });
              });

        test ("each Process Inquiry message reaches its own hook",
              [&] ()
              {
                  Ci h;
                  const CiPiMessageBitmaps b { 0, 0, CiPiChannel::controlChange, 0 };
                  for (const auto& bytes : { CiPiCapabilitiesInquiry::make (1, 1, 2),
                                             CiPiCapabilitiesReply::make (1, 2, 1, CiPiFeature::messageReport),
                                             CiPiMessageReportInquiry::make (1, 1, 2, 0, CiPiDataControl::full, b),
                                             CiPiMessageReportReply::make (1, 2, 1, 0, b),
                                             CiPiMessageReportEnd::make (1, 2, 1, 0) })
                      h.handle (*classifyCi (Sysex7Message (0, bytes)));
                  expect (h.calls == std::vector<std::string> { "pi capabilities inquiry", "pi capabilities reply 1",
                                                                "pi report inquiry 127", "pi report reply 2",
                                                                "pi report end" });
              });
    }
};

static Test_Dispatcher testDispatcher;
