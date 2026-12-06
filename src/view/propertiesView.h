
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

#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "deviceInfoText.h"
#include "model/deviceInfo.h"

/**
 * @brief The Properties tab: the resources each function block lists on the left, grouped by function block, and
 * the data of the selected resource on the right.
 *
 * A block with no resource list to show says why instead (a device without Property Exchange reads as "not
 * supported"). The data is the decoded property data: JSON pretty-printed, other text as it is, anything else as a
 * hex dump, cut off at scope::kPeViewMaxChars.
 *
 * Shows a snapshot of a DeviceInfo, taken by update (); the owner calls it when the DeviceInfo may have changed.
 * Unlike the other tabs it fills the space it is given, with a scroll bar of its own for each side.
 */
class PropertiesView : public juce::Component,
                       private juce::ListBoxModel
{
public:
    PropertiesView ();

    /// Takes a fresh snapshot of this DeviceInfo (none: shows nothing) and updates what changed.
    void update (std::optional<DeviceInfo> info);

    void resized () override;
    void paint (juce::Graphics& g) override;
    void lookAndFeelChanged () override;
    void parentHierarchyChanged () override;

    static constexpr int kRowHeight { 22 };
    static constexpr int kListWidth { 340 };

private:
    /// One line of the list: a function block's title, a resource of it, or a note under the title.
    struct Row
    {
        enum class Kind
        {
            block,
            resource,
            note
        };
        Kind kind { Kind::note };
        /// The function block number, and (for a resource) its name; they say what the row stands for.
        int block { -1 };
        juce::String resource;
        /// The title, resource name or note.
        juce::String text;
        /// For a block: why there is no list. For a resource: why it has no data, if it does not.
        juce::String status;
        bool warn { false };
        bool operator== (const Row&) const = default;
    };

    /// What the data side shows.
    struct Detail
    {
        /// What the ResourceList entry allows.
        juce::String capabilities;
        juce::String summary;
        juce::String text;
        bool operator== (const Detail&) const = default;
    };

    // ListBoxModel
    int getNumRows () override { return static_cast<int> (rows.size ()); }
    void paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool rowIsSelected) override;
    void selectedRowsChanged (int lastRowSelected) override;

    void applyColours ();
    void showDetail (const Detail& detail);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PropertiesView)
    std::vector<Row> rows;
    juce::String emptyMessage;
    /// The resource whose data is shown, kept by name so it stays selected while the list is rebuilt.
    int selectedBlock { -1 };
    juce::String selectedResource;
    Detail detail;
    /// True while the list is being rebuilt: the list box may move its selection then, and that is not the user.
    bool rebuilding { false };
    /// The DeviceInfo the last snapshot came from (a copy shares its data), to redo it when the selection moves.
    std::optional<DeviceInfo> lastInfo;
    juce::ListBox list { "resources", this };
    juce::Label capabilitiesLabel;
    juce::Label summaryLabel;
    juce::TextEditor viewer;
};
