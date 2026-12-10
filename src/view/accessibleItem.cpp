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

#include "accessibleItem.h"

AccessibleItem::AccessibleItem (juce::AccessibilityRole theRole, const juce::String& title, const juce::String& help,
                                std::function<void ()> theOnPress)
: role { theRole }
, onPress { std::move (theOnPress) }
{
    setTitle (title);
    setHelpText (help);
    setInterceptsMouseClicks (false, false);
}

std::unique_ptr<juce::AccessibilityHandler> AccessibleItem::createAccessibilityHandler ()
{
    juce::AccessibilityActions actions;
    if (onPress)
    {
        actions.addAction (juce::AccessibilityActionType::press,
                           [this]
                           {
                               // the press may rebuild the owner's items, this one included, so it runs once the
                               // handler is done with
                               juce::Component::SafePointer<juce::Component> owner { getParentComponent () };
                               juce::MessageManager::callAsync (
                                   [owner, fn = onPress]
                                   {
                                       if (owner != nullptr)
                                           fn ();
                                   });
                           });
    }
    return std::make_unique<juce::AccessibilityHandler> (*this, role, std::move (actions));
}

void AccessibleItems::add (juce::Rectangle<int> area, juce::AccessibilityRole role, const juce::String& title,
                           const juce::String& help, std::function<void ()> onPress)
{
    auto item = std::make_unique<AccessibleItem> (role, title, help, std::move (onPress));
    item->setBounds (area);
    owner.addAndMakeVisible (*item);
    items.push_back (std::move (item));
}
