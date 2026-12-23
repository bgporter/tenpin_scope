// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#import <AppKit/AppKit.h>

#include "aboutDialog.h"

namespace aboutDialog
{

void show (juce::Component&)
{
    const auto toNative = [] (const juce::String& text) { return [NSString stringWithUTF8String:text.toRawUTF8 ()]; };

    NSMutableParagraphStyle* centred = [[[NSMutableParagraphStyle alloc] init] autorelease];
    centred.alignment                = NSTextAlignmentCenter;
    NSAttributedString* notices      = [[[NSAttributedString alloc]
        initWithString:toNative (TRANS ("Third-Party Notices"))
            attributes:@{
                NSLinkAttributeName : [NSURL fileURLWithPath:toNative (noticesFile ().getFullPathName ())],
                NSFontAttributeName : [NSFont systemFontOfSize:NSFont.smallSystemFontSize],
                NSParagraphStyleAttributeName : centred
            }] autorelease];

    [NSApp activateIgnoringOtherApps:YES];
    [NSApp orderFrontStandardAboutPanelWithOptions:@{
        NSAboutPanelOptionApplicationName : toNative (JUCE_APPLICATION_NAME_STRING),
        NSAboutPanelOptionApplicationVersion : toNative (TRANS ("Version") + " " + JUCE_APPLICATION_VERSION_STRING),
        // the build number, which would repeat the version in brackets; the panel adds "Version" only with one
        NSAboutPanelOptionVersion : @"",
        NSAboutPanelOptionCredits : notices,
        @"Copyright" : toNative (TENPIN_COPYRIGHT_STRING)
    }];
}

} // namespace aboutDialog
