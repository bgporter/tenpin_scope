// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/**
 * @brief The drag handle between the event list and the device panel below it. Dragging it up makes the panel
 * taller. The height is kept in a runtime value while dragging and copied to the saved one when the drag ends,
 * as ResizeHandle does for the sidebar.
 */
class PanelDivider : public juce::Component
{
public:
    PanelDivider (cello::Value<int>& runtimeHeight, cello::Value<int>& savedHeight, cello::Value<bool>& dragging);

    void paint (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent& e) override;
    void mouseExit (const juce::MouseEvent& e) override;

    /// If set, called as a drag starts; returns the tallest the panel may become.
    std::function<int ()> onDragStart;

    static constexpr int kThickness { 5 };

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PanelDivider)
    cello::Value<int>& runtimeHeight;
    cello::Value<int>& savedHeight;
    cello::Value<bool>& dragging;
    int dragStartHeight { 0 };
    int dragMaxHeight { 0 };
    bool isHovered { false };
    bool isBeingDragged { false };
};
