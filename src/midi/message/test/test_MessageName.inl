// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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

        test ("a MIDI-CI message is named by its CI type",
              [&] ()
              {
                  auto ci = [&] (int type)
                  {
                      const auto bytes = CiWriter (type, 1, 0x100, 0x200).take ();
                      return name (*classifyCi (Sysex7Message (0, bytes)));
                  };
                  const std::pair<int, const char*> expected[] {
                      { CiType::profileInquiry, "CI Profile Inquiry" },
                      { CiType::profileInquiryReply, "CI Profile Inquiry Reply" },
                      { CiType::profileSetOn, "CI Set Profile On" },
                      { CiType::profileSetOff, "CI Set Profile Off" },
                      { CiType::profileEnabled, "CI Profile Enabled" },
                      { CiType::profileDisabled, "CI Profile Disabled" },
                      { CiType::profileAdded, "CI Profile Added" },
                      { CiType::profileRemoved, "CI Profile Removed" },
                      { CiType::profileDetailsInquiry, "CI Profile Details Inquiry" },
                      { CiType::profileDetailsInquiryReply, "CI Profile Details Reply" },
                      { CiType::profileSpecificData, "CI Profile Specific Data" },
                      { CiType::peCapabilitiesInquiry, "CI PE Capabilities Inquiry" },
                      { CiType::peCapabilitiesReply, "CI PE Capabilities Reply" },
                      { CiType::peGetPropertyDataInquiry, "CI PE Get Property Data" },
                      { CiType::peGetPropertyDataReply, "CI PE Get Property Data Reply" },
                      { CiType::peSetPropertyDataInquiry, "CI PE Set Property Data" },
                      { CiType::peSetPropertyDataReply, "CI PE Set Property Data Reply" },
                      { CiType::peSubscriptionInquiry, "CI PE Subscription" },
                      { CiType::peSubscriptionReply, "CI PE Subscription Reply" },
                      { CiType::peNotify, "CI PE Notify (deprecated)" },
                      { CiType::piCapabilitiesInquiry, "CI PI Capabilities Inquiry" },
                      { CiType::piCapabilitiesReply, "CI PI Capabilities Reply" },
                      { CiType::piMessageReportInquiry, "CI PI Message Report Inquiry" },
                      { CiType::piMessageReportReply, "CI PI Message Report Reply" },
                      { CiType::piMessageReportEnd, "CI PI Message Report End" },
                      { CiType::discoveryInquiry, "CI Discovery Inquiry" },
                      { CiType::discoveryReply, "CI Discovery Reply" },
                      { CiType::endpointInquiry, "CI Endpoint Inquiry" },
                      { CiType::endpointReply, "CI Endpoint Reply" },
                      { CiType::ack, "CI ACK" },
                      { CiType::invalidateMuid, "CI Invalidate MUID" },
                      { CiType::nak, "CI NAK" },
                      { 0x10, "CI Initiate Protocol Negotiation" },
                      { 0x15, "CI Confirmation of New Protocol" },
                  };
                  for (const auto& [type, expectedName] : expected)
                      expectEquals (ci (type), juce::String (expectedName));
                  expectEquals (ci (0x01), juce::String ("MIDI-CI Message"));
              });

        test ("a joined Property Exchange message is named like its chunks, without the CI prefix",
              [&] ()
              {
                  expectEquals (juce::String (peTypeName (CiType::peGetPropertyDataReply)),
                                juce::String ("PE Get Property Data Reply"));
                  expectEquals (juce::String (peTypeName (CiType::discoveryInquiry)), juce::String ("PE Message"));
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
