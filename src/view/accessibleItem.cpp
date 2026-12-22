// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
