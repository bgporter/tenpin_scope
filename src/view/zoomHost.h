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

#include "accessibleItem.h"
#include "model/appContext.h"
#include "model/persistentContext.h"

/**
 * The main window's content: holds the app's real content and draws it at the saved zoom (see GLOSSARY.md). The
 * window keeps its size; the content is laid out in a smaller area and drawn enlarged by a scale transform, so mouse
 * clicks, popup menus and tooltips all follow it. When the window is narrower than the content's least width at this
 * zoom, a scroll bar along the bottom reaches the rest.
 *
 * A window can't put a transform on its own content component, which is why this sits between them.
 */
class ZoomHost final : public juce::Component
{
public:
    /**
     * @param content         What to draw zoomed; this host's starting size is its size.
     * @param minContentWidth The narrowest `content` may be laid out, before zooming.
     */
    ZoomHost (AppContext& appContext, std::unique_ptr<juce::Component> content, int minContentWidth);

    void resized () override;
    /// Only holds the content: a screen reader finds the content's parts directly in the window.
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler () override
    {
        return createIgnoredAccessibilityHandler (*this);
    }

private:
    PersistentContext persistentContext;
    std::unique_ptr<juce::Component> content;
    const int minContentWidth;
    /**
     * Scrolls only sideways, and only for a sideways wheel or trackpad move: keys and vertical wheel moves the
     * content doesn't use would otherwise move the whole window sideways. Never takes the keyboard focus.
     */
    class SidewaysViewport final : public PassThrough<juce::Viewport>
    {
    public:
        SidewaysViewport ();
        bool keyPressed (const juce::KeyPress&) override { return false; }
        void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    };

    /// What the viewport scrolls: `content` at its zoomed size.
    PassThrough<juce::Component> zoomedArea;
    SidewaysViewport viewport;
    /// Shows every tooltip in the app, scaled to the zoom of the component under the mouse.
    juce::TooltipWindow tooltips;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ZoomHost)
};
