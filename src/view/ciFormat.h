
/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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

#pragma once

#include <JuceHeader.h>

#include "midi/ci/ciMessage.h"
#include "view/eventNameUtils.h"

/// A MIDI-CI MUID for display: "broadcast", or the value in the given format.
inline juce::String formatMuid (int muid, ValueFormatType fmt)
{
    if (muid == scope::ciBroadcastMuid)
        return "broadcast";
    return formatValue (static_cast<uint32_t> (muid), 28, fmt);
}

/// A MIDI-CI device ID for display: "function block", "group", or the channel it addresses.
inline juce::String formatDeviceId (int deviceId)
{
    if (deviceId == scope::CiDeviceId::functionBlock)
        return "function block";
    if (deviceId == scope::CiDeviceId::group)
        return "group";
    if (deviceId >= 0 && deviceId <= 0x0F)
        return "ch " + juce::String (deviceId + 1);
    return juce::String::toHexString (deviceId);
}
