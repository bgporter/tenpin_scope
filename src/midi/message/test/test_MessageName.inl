#include <juce_core/juce_core.h>

class Test_MessageName : public TestSuite
{
public:
    Test_MessageName ()
    : TestSuite ("MessageName", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        auto name = [] (const scope::Message& m) { return juce::String (messageName (m)); };
        const std::vector<uint8_t> none;

        test ("sysex and mixed data set",
              [&] ()
              {
                  expectEquals (name (Sysex7Message (0, none)), juce::String ("Sysex7 Message"));
                  expectEquals (name (Sysex8Message (0, 0, none)), juce::String ("Sysex8 Message"));
                  expectEquals (name (MixedDataSetMessage (0, 0, 0, 0, 0, 0, 0, none)), juce::String ("MDS Message"));
              });

        test ("flex data text by status bank and status",
              [&] ()
              {
                  const auto meta = static_cast<int> (FlexDataStatusBank::metadataText);
                  const auto perf = static_cast<int> (FlexDataStatusBank::performanceText);
                  expectEquals (name (TextMessage (0, 0, 0, meta, static_cast<int> (MetadataTextStatus::composerName), none)),
                                juce::String ("Composer Name"));
                  expectEquals (name (TextMessage (0, 0, 0, meta, static_cast<int> (MetadataTextStatus::recordingLocation), none)),
                                juce::String ("Recording Location"));
                  expectEquals (name (TextMessage (0, 0, 0, perf, static_cast<int> (PerformanceTextStatus::rubyLanguage), none)),
                                juce::String ("Ruby Language"));
                  expectEquals (name (TextMessage (0, 0, 0, meta, 0x7F, none)), juce::String ("Flex Data Text"));
              });

        test ("stream text by status",
              [&] ()
              {
                  expectEquals (name (TextMessage (StreamStatus::endpointNameNotification, 0, none)),
                                juce::String ("Endpoint Name"));
                  expectEquals (name (TextMessage (StreamStatus::productInstanceId, 0, none)),
                                juce::String ("Product Instance ID"));
                  expectEquals (name (TextMessage (StreamStatus::functionBlockNameNotification, 2, none)),
                                juce::String ("Function Block Name"));
              });
    }
};

static Test_MessageName testMessageName;
