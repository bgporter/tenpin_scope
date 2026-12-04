#include <juce_core/juce_core.h>

#include "assemblyTestHelpers.h"

class Test_MixedDataSetAssembler : public TestSuite
{
public:
    Test_MixedDataSetAssembler ()
    : TestSuite ("MixedDataSetAssembler", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        auto seq = [] (int n)
        {
            std::vector<uint8_t> v;
            for (int i = 0; i < n; ++i)
                v.push_back (static_cast<uint8_t> (i + 1));
            return v;
        };

        test ("a single-chunk message keeps its header fields",
              [&] ()
              {
                  const auto out = assemble<MixedDataSetAssembler> (
                      makeMixedDataSetPackets (2_gr, 3, 0x0041, 0x10, 0x01, 0x02, seq (5)));
                  expectEquals ((int) out.size (), 1);
                  const MixedDataSetMessage m { out[0].message };
                  expect (m.type == MessageType::mixedDataSet);
                  expectEquals (m.userGroup (), 2);
                  expectEquals (m.mdsId (), 3);
                  expectEquals (m.manufacturerId (), 0x0041);
                  expectEquals (m.deviceId (), 0x10);
                  expectEquals (m.subId1 (), 1);
                  expectEquals (m.subId2 (), 2);
                  expectEquals (m.numChunks (), 1);
                  expect (out[0].bytes == seq (5));
                  expectEquals ((int) m.packetCount, 2);
              });

        test ("a multi-chunk message joins only the valid bytes",
              [&] ()
              {
                  const auto out = assemble<MixedDataSetAssembler> (makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (30)));
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].bytes == seq (30));
                  expectEquals (MixedDataSetMessage (out[0].message).numChunks (), 3);
              });

        test ("a payload with no header is ignored",
              [&] ()
              {
                  const auto packets = makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (5));
                  expect (assemble<MixedDataSetAssembler> ({ packets[1] }).empty ());
              });

        test ("MDS IDs on the same group are assembled independently",
              [&] ()
              {
                  const auto a   = makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (20));
                  const auto b   = makeMixedDataSetPackets (1_gr, 2, 0, 0, 0, 0, seq (3));
                  const auto out = assemble<MixedDataSetAssembler> ({ a[0], b[0], a[1], b[1], a[2] });
                  expectEquals ((int) out.size (), 2);
                  expectEquals (MixedDataSetMessage (out[0].message).mdsId (), 2);
                  expectEquals (MixedDataSetMessage (out[1].message).mdsId (), 1);
                  expect (out[1].bytes == seq (20));
              });

        test ("a new header emits the unfinished message as incomplete",
              [&] ()
              {
                  const auto a   = makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (20));
                  const auto b   = makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (3));
                  const auto out = assemble<MixedDataSetAssembler> ({ a[0], a[1], b[0], b[1] });
                  expectEquals ((int) out.size (), 2);
                  expect (out[0].message.incomplete);
                  expect (out[0].bytes == seq (14));
                  expect (!out[1].message.incomplete);
                  expect (out[1].bytes == seq (3));
              });

        test ("sysex8 packets are ignored",
              [&] ()
              {
                  const std::vector<uint8_t> data { 1, 2, 3 };
                  expect (assemble<MixedDataSetAssembler> (asPackets (makeSysex8Packets (1_gr, 0, data))).empty ());
              });
    }
};

static Test_MixedDataSetAssembler testMixedDataSetAssembler;
