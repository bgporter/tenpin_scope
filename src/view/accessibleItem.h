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
#include <memory>
#include <vector>

#include <JuceHeader.h>

/**
 * @brief What a screen reader finds in place of something a view paints itself, such as a table row or a section
 * title: an invisible child over where it is drawn, whose title is its text. If clicking it does something, it has
 * a press action that does the same.
 *
 * It takes no clicks and draws nothing, so the view looks and works as before.
 */
class AccessibleItem final : public juce::Component
{
public:
    /**
     * @param onPress what clicking it does; none for an item that only reads. It runs after the press, from the
     * message loop, so it may rebuild the items (and delete this one) safely.
     */
    AccessibleItem (juce::AccessibilityRole role, const juce::String& title, const juce::String& help = {},
                    std::function<void ()> onPress = {});

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override;

private:
    juce::AccessibilityRole role;
    std::function<void ()> onPress;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AccessibleItem)
};

/**
 * @brief A component (a viewport, a holder) that a screen reader passes over, finding its children in its parent;
 * otherwise JUCE shows it as a group with no name.
 */
template <typename Base> class PassThrough : public Base
{
public:
    using Base::Base;

    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return juce::Component::createIgnoredAccessibilityHandler (*this);
    }
};

/**
 * @brief The AccessibleItems of one view, made again as a whole when what the view paints changes.
 */
class AccessibleItems
{
public:
    explicit AccessibleItems (juce::Component& theOwner)
    : owner { theOwner }
    {
    }

    void clear () { items.clear (); }

    /// Adds an item over \c area of the owner.
    void add (juce::Rectangle<int> area, juce::AccessibilityRole role, const juce::String& title,
              const juce::String& help = {}, std::function<void ()> onPress = {});

private:
    juce::Component& owner;
    std::vector<std::unique_ptr<AccessibleItem>> items;
};
