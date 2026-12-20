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

#include <vector>

#include <JuceHeader.h>

/**
 * @brief The outline around whatever has the keyboard focus, drawn in the palette's focusOutline, for the whole
 * window: the one place it is drawn.
 *
 * It shows only where the keyboard moved the focus (Tab, the area shortcuts). A click hides it, and it stays hidden
 * until a key moves the focus again, so clicking a row or a button draws no ring. It is drawn just inside the
 * focused component's edge, so it sits within VoiceOver's own cursor when that is on the same component, and it is
 * cut to what holds the component, as a row scrolled half out of a list is.
 *
 * A child of the area it covers, on top of the rest; it takes no clicks and a screen reader doesn't find it.
 */
class FocusRing final : public juce::Component,
                        public juce::KeyListener,
                        private juce::FocusChangeListener,
                        private juce::ComponentListener
{
public:
    /// Covers \c area, as its last child; outlines focused components inside it.
    explicit FocusRing (juce::Component& area);
    ~FocusRing () override;

    /// The keyboard is in use: the next focus move shows the ring. A key reaching the area calls this, and so do
    /// the area shortcuts, whose keys go to the menu instead.
    void useKeyboard ();

    /// The ring's width in pixels: thicker in High Contrast.
    static int thickness (const juce::String& shownPaletteName);
    /// Where \c target shows within \c area: its bounds cut to each component between them; empty when it is
    /// hidden, out of sight or not inside \c area.
    static juce::Rectangle<int> visibleArea (juce::Component& target, juce::Component& area);

#if RUN_UNIT_TESTS
    /// Where the ring is drawn, in the area's coordinates; empty when none is drawn.
    juce::Rectangle<int> ringArea () const;
#endif

    /// What happens when the focus moves (to nothing: nullptr), or a mouse button goes down.
    void focusMoved (juce::Component* focused);
    void mouseWentDown ();

    void paint (juce::Graphics& g) override;
    bool keyPressed (const juce::KeyPress& key, juce::Component* origin) override;
    using juce::Component::keyPressed;

private:
    void globalFocusChanged (juce::Component* focused) override;
    void componentMovedOrResized (juce::Component& component, bool moved, bool resized) override;
    void componentVisibilityChanged (juce::Component& component) override;
    void componentBeingDeleted (juce::Component& component) override;

    /// Listens to the target and everything between it and the area, so the ring follows any of them moving.
    void watch (juce::Component* target);
    void unwatch ();
    void update ();

    /// Hears every mouse button go down in the app.
    struct Clicks final : juce::MouseListener
    {
        explicit Clicks (FocusRing& theRing)
        : ring { theRing }
        {
        }
        void mouseDown (const juce::MouseEvent&) override { ring.mouseWentDown (); }
        FocusRing& ring;
    };

    juce::Component& area;
    Clicks clicks { *this };
    juce::Component::SafePointer<juce::Component> target;
    std::vector<juce::Component::SafePointer<juce::Component>> watched;
    /// The keyboard was used since the last click. Not at launch: the focus the window gives its first control
    /// as it opens shows no ring.
    bool keyboard { false };
    /// The ring shows on the current target: the keyboard moved the focus there.
    bool shown { false };
    juce::Rectangle<int> drawn;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FocusRing)
};
