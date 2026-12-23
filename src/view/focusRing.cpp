// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "focusRing.h"

#include "lookAndFeel.h"
#include "paletteContrast.h"

FocusRing::FocusRing (juce::Component& theArea)
: area { theArea }
{
    setInterceptsMouseClicks (false, false);
    setWantsKeyboardFocus (false);
    setAccessible (false);
    area.addAndMakeVisible (this);
    setBounds (area.getLocalBounds ());
    area.addComponentListener (this);
    area.addKeyListener (this);
    juce::Desktop::getInstance ().addFocusChangeListener (this);
    juce::Desktop::getInstance ().addGlobalMouseListener (&clicks);
}

FocusRing::~FocusRing ()
{
    juce::Desktop::getInstance ().removeGlobalMouseListener (&clicks);
    juce::Desktop::getInstance ().removeFocusChangeListener (this);
    area.removeKeyListener (this);
    area.removeComponentListener (this);
    unwatch ();
}

void FocusRing::useKeyboard ()
{
    keyboard = true;
}

int FocusRing::thickness (const juce::String& shownPaletteName)
{
    return shownPaletteName == PaletteSpec::highContrastName ? 3 : 2;
}

juce::Rectangle<int> FocusRing::visibleArea (juce::Component& target, juce::Component& area, int outset)
{
    if (!area.isParentOf (&target))
        return {};
    if (outset > 0 && visibleArea (target, area).isEmpty ())
        return {};
    auto bounds = target.getLocalBounds ().expanded (outset);
    for (auto* c = &target; c != &area; c = c->getParentComponent ())
    {
        if (!c->isVisible ())
            return {};
        // into the parent's coordinates (following any transform), cut to the parent
        bounds = c->getParentComponent ()->getLocalArea (c, bounds)
                     .getIntersection (c->getParentComponent ()->getLocalBounds ());
        if (bounds.isEmpty ())
            return {};
    }
    return bounds;
}

#if RUN_UNIT_TESTS
juce::Rectangle<int> FocusRing::ringArea () const
{
    return drawn;
}
#endif

void FocusRing::focusMoved (juce::Component* focused)
{
    watch (focused);
    shown = keyboard;
    update ();
}

void FocusRing::mouseWentDown ()
{
    keyboard = false;
    shown    = false;
    update ();
}

bool FocusRing::keyPressed (const juce::KeyPress&, juce::Component*)
{
    // Tab reaches the area before the focus moves; never used up here
    useKeyboard ();
    return false;
}

void FocusRing::globalFocusChanged (juce::Component* focused)
{
    focusMoved (focused);
}

void FocusRing::componentMovedOrResized (juce::Component& component, bool, bool)
{
    if (&component == &area)
        setBounds (area.getLocalBounds ());
    update ();
}

void FocusRing::componentVisibilityChanged (juce::Component&)
{
    update ();
}

void FocusRing::componentBeingDeleted (juce::Component& component)
{
    if (&component == target.getComponent ())
        watch (nullptr);
    update ();
}

void FocusRing::watch (juce::Component* newTarget)
{
    unwatch ();
    target = newTarget;
    for (auto* c = newTarget; c != nullptr && c != &area; c = c->getParentComponent ())
    {
        c->addComponentListener (this);
        watched.emplace_back (c);
    }
}

void FocusRing::unwatch ()
{
    for (auto& c : watched)
        if (c != nullptr)
            c->removeComponentListener (this);
    watched.clear ();
}

void FocusRing::update ()
{
    const auto now = shown && target != nullptr ? visibleArea (*target, area, outsetFor (*target))
                                                : juce::Rectangle<int> {};
    if (now == drawn)
        return;
    repaint (drawn);
    drawn = now;
    toFront (false);
    repaint (drawn);
}

int FocusRing::outsetFor (const juce::Component& component)
{
    const auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr || dynamic_cast<const juce::ToggleButton*> (&component) == nullptr)
        return 0;
    return thickness (laf->getShownPaletteName ()) + 1; // and the hairline
}

void FocusRing::paint (juce::Graphics& g)
{
    if (drawn.isEmpty ())
        return;
    auto* laf = _10PinLookAndFeel::getFrom (*this);
    if (laf == nullptr)
        return;
    const juce::Colour outline = laf->getPalette ().focusOutline.get ();
    const int width            = thickness (laf->getShownPaletteName ());
    // just inside the edge of the area drawn, with a hairline inside that, so it reads on a light face or a dark one
    g.setColour (outline);
    g.drawRect (drawn, width);
    g.setColour (paletteContrast::focusHairline (outline));
    g.drawRect (drawn.reduced (width), 1);
}

#if RUN_UNIT_TESTS
#include "paletteSpec.h"
#include "test/test_FocusRing.inl"
#endif
