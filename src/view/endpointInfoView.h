// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "accessibleItem.h"
#include "columnSet.h"
#include "deviceInfoText.h"
#include "detailTable.h"
#include "model/deviceInfo.h"

/**
 * @brief The Endpoint tab: the endpoint's fields, then a table with a row for each of its function blocks,
 * headed "Function Blocks".
 *
 * Shows a snapshot of a DeviceInfo, taken by update (); the owner calls it when the DeviceInfo may have changed.
 * The fields are labels in as many columns as the width holds; the table is a DetailTable, whose columns are dragged
 * like the event list's (see ColumnSet). A screen reader finds each field and each function block's row as an
 * AccessibleItem.
 */
class EndpointInfoView : public juce::Component,
                         private juce::ChangeListener
{
public:
    /// \c theColumns are the widths the owner keeps for the function block table; a view made without any has its own.
    explicit EndpointInfoView (std::shared_ptr<ColumnSet> theColumns = std::make_shared<ColumnSet> (columnSpecs ()));
    ~EndpointInfoView () override;

    /// The function block table's columns, one for each of deviceInfoText::functionBlockColumns ().
    static std::vector<ColumnSet::Spec> columnSpecs ();

    /// Takes a fresh snapshot of this DeviceInfo (none: shows nothing). The owner then calls layoutForWidth, since
    /// the height depends on what is shown. A MIDI 1.0 device has no endpoint fields to show, only its function
    /// block, so \c showEndpointFields is false for it; nor was that block declared by it, so the table has no heading.
    void update (std::optional<DeviceInfo> info, bool showEndpointFields = true);

    /// Sizes this view to \c width wide (or the least the table needs), and as tall as its content; returns the
    /// height. The fields are laid out within \c width, however wide the table makes the view.
    int layoutForWidth (int width);

    /// Called when a column is dragged, which can change how wide the view needs to be: the owner lays it out again.
    std::function<void ()> onColumnsChanged;

    void resized () override;
    void lookAndFeelChanged () override;
    void parentHierarchyChanged () override;

    static constexpr int kRowHeight { 20 };

private:
    /// One endpoint field: its label, its value, and what a screen reader finds over them.
    struct FieldParts
    {
        juce::Label label;
        juce::Label value;
        std::unique_ptr<AccessibleItem> item;
    };

    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    int fieldColumns (int width) const;
    void style ();
    /// Puts the fields in their places for the current width.
    void placeFields ();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EndpointInfoView)
    std::shared_ptr<ColumnSet> columns;
    std::vector<deviceInfoText::Field> fields;
    std::vector<std::unique_ptr<FieldParts>> fieldParts;
    std::vector<std::vector<juce::String>> rows;
    /// The table's heading, and what a screen reader finds over it; hidden when there is no heading to show.
    juce::Label heading;
    AccessibleItem headingItem { juce::AccessibilityRole::staticText, "Function Blocks" };
    bool showHeading { false };
    /// The width that can be seen, which the fields are laid out in.
    int fieldsWidth { 0 };
    DetailTable table;
};
