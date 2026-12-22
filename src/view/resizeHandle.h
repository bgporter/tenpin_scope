// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

class ResizeHandle : public juce::Component,
                     public juce::Timer
{
public:
    enum class LinePosition
    {
        left,
        centre,
        right
    };

    /// What a handle drags, and where it tells the owner what happened.
    struct Binding
    {
        /// The value being dragged, as it is now.
        std::function<int ()> get;
        /// Sets it, as the drag moves; the owner holds it in range.
        std::function<void (int)> set;
        /// Called when a drag ends: the owner saves the value.
        std::function<void ()> commit;
        /// Called with true when a drag starts and false when it ends: the owner holds off saving meanwhile.
        std::function<void (bool)> dragging;
    };

    ResizeHandle (Binding binding, LinePosition linePosition = LinePosition::centre);

    /// Drags the runtime value \c rcValue, and saves it in \c pcValue when the drag ends, raising \c dragging
    /// meanwhile.
    ResizeHandle (cello::Value<int>& rcValue,
                  cello::Value<int>& pcValue,
                  cello::Value<bool>& dragging,
                  LinePosition linePosition = LinePosition::centre);
    ~ResizeHandle () override = default;

    void paint (juce::Graphics& g) override;

    void mouseDown (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

    void timerCallback () override;

    void setHeaderHeight (int h) { headerHeight = h; }

    /**
     * @brief If set, called as each drag starts, before the dragged value is read; returns the largest value
     * this drag may reach.
     */
    std::function<int ()> onDragStart;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResizeHandle)
    Binding binding;
    LinePosition linePosition;
    int headerHeight { 0 };
    int dragStartValue { 0 };
    int dragMaxValue { 0 };
    bool isHovered { false };
    bool isBeingDragged { false };
    bool hasMoved { false };
};
