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


#include "profilesTab.h"

#include "deviceInfoText.h"
#include "model/requestStatus.h"

ProfilesSnapshot profilesSnapshot (DeviceInfo& info, SendReason sendReason, double now)
{
    ProfilesSnapshot snap;
    const bool canSend = sendReason == SendReason::canSend;
    for (auto& block : info.functionBlocks ())
    {
        // a block only known by name has no groups and nothing to say yet
        if (!block.hasInfo.get ())
            continue;
        ProfilesSnapshot::Section section;
        section.title = block.ciAssumed.get () ? juce::String ("MIDI 1.0 device")
                                               : "Function block " + juce::String (block.number.get ());
        if (block.name.get ().isNotEmpty ())
            section.title += ": " + block.name.get ();

        const auto status = block.profileStatus (now);
        for (auto& profile : block.profiles ())
        {
            ProfilesSnapshot::Profile entry;
            entry.cells          = deviceInfoText::profileRow (profile);
            entry.block          = block.number.get ();
            entry.profileId      = profile.profileId.get ();
            entry.address        = profile.address.get ();
            entry.switchLabel    = deviceInfoText::profileSwitchLabel (profile, now);
            entry.note           = requestStatus::profileSwitchLine (profile, now);
            entry.switchUsable   = canSend && profile.canRequestSwitch (now);
            entry.disabledReason = sendReasonText (sendReason);
            entry.switchDescription = entry.disabledReason.isNotEmpty () ? entry.disabledReason : entry.note.text;
            section.profiles.push_back (std::move (entry));
        }
        // profiles are the answer when there are some, even if the block has not answered everything
        if (section.profiles.empty ())
            section.status = status == FeatureStatus::data
                                 ? StatusLine { "No profiles", StatusLevel::none }
                                 : StatusLine { deviceInfoText::profileStatusText (status),
                                                deviceInfoText::featureStatusLevel (status) };
        snap.sections.push_back (std::move (section));
    }
    if (snap.sections.empty ())
        snap.emptyMessage = "No function blocks reported yet.";
    return snap;
}

bool requestProfileSwitch (DeviceInfo& info, int block, const juce::String& profileId, int address,
                           SendReason sendReason, double now)
{
    auto blockInfo = info.findFunctionBlock (block);
    if (!blockInfo || sendReason != SendReason::canSend)
        return false;
    for (auto& profile : blockInfo->profiles ())
        if (profile.profileId.get () == profileId && profile.address.get () == address)
            return profile.requestSwitch (!profile.enabled.get (), now);
    return false;
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_ProfilesTab.inl"
#endif
