// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
