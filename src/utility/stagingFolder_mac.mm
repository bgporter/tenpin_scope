// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#import <Foundation/Foundation.h>

#include "stagingFolder.h"

juce::File StagingFolder::makeSystemFolder (const juce::File& destination)
{
    JUCE_AUTORELEASEPOOL
    {
        NSString* path = [NSString stringWithUTF8String:destination.getFullPathName ().toRawUTF8 ()];
        NSURL* folder  = [NSFileManager.defaultManager URLForDirectory:NSItemReplacementDirectory
                                                             inDomain:NSUserDomainMask
                                                    appropriateForURL:[NSURL fileURLWithPath:path]
                                                               create:YES
                                                                error:nil];
        return folder != nil ? juce::File (juce::String::fromUTF8 (folder.path.UTF8String)) : juce::File {};
    }
}
