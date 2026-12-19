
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

#import <AppKit/AppKit.h>

#include "nativePrompt.h"

namespace nativePrompt
{

namespace
{
NSString* toNative (const juce::String& text)
{
    return [NSString stringWithUTF8String:text.toRawUTF8 ()];
}
} // namespace

void ask (juce::Component& owner, const Question& question, std::function<void (Reply)> reply)
{
    NSAlert* alert        = [[NSAlert alloc] init];
    alert.messageText     = toNative (question.title);
    alert.informativeText = toNative (question.message);
    [alert addButtonWithTitle:toNative (question.accept)];
    [alert addButtonWithTitle:toNative (question.alternative)];
    [alert addButtonWithTitle:toNative (question.cancel)].keyEquivalent = @"\033";
    if (question.suppression.isNotEmpty ())
    {
        alert.showsSuppressionButton  = YES;
        alert.suppressionButton.title = toNative (question.suppression);
    }

    const auto answered = [alert, reply = std::move (reply)] (NSModalResponse response)
    {
        const auto button = response == NSAlertFirstButtonReturn    ? Button::accept
                            : response == NSAlertSecondButtonReturn ? Button::alternative
                                                                    : Button::cancel;
        const bool suppress = alert.showsSuppressionButton && alert.suppressionButton.state == NSControlStateValueOn;
        [alert release];
        // after the sheet has gone, so what follows can open one of its own
        juce::MessageManager::callAsync ([reply, answer = Reply { button, suppress }] { reply (answer); });
    };

    auto* peer       = owner.getPeer ();
    NSWindow* window = peer != nullptr ? static_cast<NSView*> (peer->getNativeHandle ()).window : nil;
    // a quit can be asked for from the Dock while the window is away
    [NSApp activateIgnoringOtherApps:YES];
    if (window == nil)
        return answered ([alert runModal]);

    if (window.miniaturized)
        [window deminiaturize:nil];
    __block auto handler = answered;
    [alert beginSheetModalForWindow:window
                  completionHandler:^(NSModalResponse chosen) {
                    handler (chosen);
                  }];
}

} // namespace nativePrompt

