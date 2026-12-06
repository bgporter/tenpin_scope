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

class Test_DeviceInfo : public TestSuite
{
public:
    Test_DeviceInfo ()
    : TestSuite ("DeviceInfo", "model")
    {
    }

    void runTest () override
    {
        test ("a fresh DeviceInfo has not been queried",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  expect (props.deviceInfo.status (10.0) == DeviceInfo::Status::notQueried);
              });

        test ("after a query it waits, then reports no reply once the timeout has passed",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  props.deviceInfo.markQueried (10.0);
                  expect (props.deviceInfo.queried.get ());
                  expect (props.deviceInfo.status (10.5) == DeviceInfo::Status::waiting);
                  expect (props.deviceInfo.status (10.0 + kDeviceInfoNoReplySeconds + 0.1)
                          == DeviceInfo::Status::noReply);
              });

        test ("a reply ends the wait and the info is data",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  props.deviceInfo.markQueried (10.0);
                  props.deviceInfo.hasEndpointInfo = true;
                  props.deviceInfo.gotReply ();
                  expect (props.deviceInfo.status (99.0) == DeviceInfo::Status::data);
              });

        test ("a reconnect marks what we know stale and lets the next query go out; nothing known stays unqueried",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  props.deviceInfo.markReconnected ();
                  expect (props.deviceInfo.status (1.0) == DeviceInfo::Status::notQueried);

                  props.deviceInfo.markQueried (1.0);
                  props.deviceInfo.hasEndpointInfo = true;
                  props.deviceInfo.gotReply ();
                  props.deviceInfo.markReconnected ();
                  expect (!props.deviceInfo.queried.get ());
                  expect (props.deviceInfo.status (2.0) == DeviceInfo::Status::stale);

                  props.deviceInfo.markQueried (2.0);
                  props.deviceInfo.gotReply ();
                  expect (props.deviceInfo.status (3.0) == DeviceInfo::Status::data);
              });

        test ("function blocks are found by number and added once",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto& info = props.deviceInfo;
                  expect (!info.findFunctionBlock (2).has_value ());

                  auto fb = info.functionBlock (2);
                  fb.name = "Keys";
                  info.functionBlock (0);
                  info.functionBlock (2).active = true;

                  expectEquals ((int) info.functionBlocks ().size (), 2);
                  auto found = info.findFunctionBlock (2);
                  expect (found.has_value ());
                  expectEquals (found->name.get (), juce::String ("Keys"));
                  expect (found->active.get ());
              });

        test ("forgetWhatWeKnow drops the blocks and fields but not the query state",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  auto& info = props.deviceInfo;
                  info.markQueried (1.0);
                  info.hasEndpointInfo = true;
                  info.name            = "Old";
                  info.functionBlock (0);
                  info.functionBlock (1);
                  info.forgetWhatWeKnow ();
                  expect (!info.hasEndpointInfo.get ());
                  expectEquals (info.name.get (), juce::String ());
                  expectEquals ((int) info.functionBlocks ().size (), 0);
                  expect (info.queried.get ());
                  expect (info.awaiting.get ());
              });

        test ("the DeviceInfo is shared by copies of the endpoint properties",
              [&] ()
              {
                  MidiEndpointProperties props { juce::ump::EndpointId {} };
                  props.deviceInfo.name = "Orba";
                  MidiEndpointProperties copy { props };
                  expectEquals (copy.deviceInfo.name.get (), juce::String ("Orba"));
              });
    }
};

static Test_DeviceInfo test_DeviceInfo;
