// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#import <AppKit/AppKit.h>

#include "systemContrast.h"

namespace systemContrast
{
bool wantsMore ()
{
    return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldIncreaseContrast;
}

juce::String settingName ()
{
    return "System: Increase contrast";
}

struct Watcher::Impl
{
    id observer { nil };
};

Watcher::Watcher (std::function<void ()> onChange)
: impl { std::make_unique<Impl> () }
{
    // posted to the workspace's own notification centre, not the default one
    impl->observer = [NSWorkspace.sharedWorkspace.notificationCenter
        addObserverForName:NSWorkspaceAccessibilityDisplayOptionsDidChangeNotification
                    object:nil
                     queue:NSOperationQueue.mainQueue
                usingBlock:^(NSNotification*) {
                  onChange ();
                }];
}

Watcher::~Watcher ()
{
    [NSWorkspace.sharedWorkspace.notificationCenter removeObserver:impl->observer];
}
} // namespace systemContrast
