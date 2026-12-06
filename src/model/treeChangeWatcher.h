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

#include <functional>

#include <JuceHeader.h>

/**
 * @brief Calls a function whenever anything changes in a value tree or below it (a property set, a child added,
 * removed or moved). A burst of changes calls it many times: whoever listens coalesces them, for example by
 * triggering a juce::AsyncUpdater, which runs once after the burst.
 */
class TreeChangeWatcher : private juce::ValueTree::Listener
{
public:
    explicit TreeChangeWatcher (std::function<void ()> onChange) : changed { std::move (onChange) } {}
    ~TreeChangeWatcher () override { watch ({}); }

    /// Starts watching this tree instead of the one watched until now. An invalid tree watches nothing.
    void watch (const juce::ValueTree& newTree)
    {
        if (tree.isValid ())
            tree.removeListener (this);
        tree = newTree;
        if (tree.isValid ())
            tree.addListener (this);
    }

private:
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override { notify (); }
    void valueTreeChildAdded (juce::ValueTree&, juce::ValueTree&) override { notify (); }
    void valueTreeChildRemoved (juce::ValueTree&, juce::ValueTree&, int) override { notify (); }
    void valueTreeChildOrderChanged (juce::ValueTree&, int, int) override { notify (); }
    void notify ()
    {
        if (changed)
            changed ();
    }

    juce::ValueTree tree;
    std::function<void ()> changed;
};
