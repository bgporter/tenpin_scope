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

#pragma once

#include <JuceHeader.h>

/**
 * @brief Which palette shows, given the one chosen and what the operating system asks for. While the chosen palette
 * is Default and the system asks for more contrast, High Contrast shows in its place (the contrast override), until
 * the user turns that off by choosing a palette from the menu while it is showing.
 */
namespace paletteChoice
{
/// The palette to show, and whether it is there because of the contrast override.
struct Shown
{
    juce::String name;
    bool overridden { false };
};

/**
 * @param systemWantsMoreContrast the operating system's increased-contrast setting
 * @param savedName the palette chosen from the menu, as saved
 * @param contrastOverrideOff the user has turned the contrast override off (PersistentContext::contrastOverrideOff)
 */
Shown shownPalette (bool systemWantsMoreContrast, const juce::String& savedName, bool contrastOverrideOff);
} // namespace paletteChoice
