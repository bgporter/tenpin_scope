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

#include "utility/logger.h"
#include "model/appEndpointSettings.h"
#include "model/appearance.h"
#include "model/displayFormat.h"
#include "model/zoom.h"

struct EventViewContext : public cello::Object
{
    static const inline juce::Identifier type { "EventViewContext" };

    EventViewContext (const cello::Object& parentOrSelf)
    : cello::Object { type.toString (), parentOrSelf }
    {
        textHeight.onSet = [] (float v) { return std::clamp (v, 8.f, 24.f); };
        col1Width.onSet  = [] (int v) { return std::clamp (v, 20, 200); };
        col2Width.onSet  = [] (int v) { return std::clamp (v, 20, 200); };
        col3Width.onSet  = [] (int v) { return std::clamp (v, 20, 400); };
    }

    MAKE_VALUE_MEMBER (float, textHeight, 14.f);

    /// @brief Width of the Time column in the event list view.
    MAKE_VALUE_MEMBER (int, col1Width, 90);
    /// @brief Width of the Endpoint column in the event list view.
    MAKE_VALUE_MEMBER (int, col2Width, 140);
    /// @brief Width of the Event column in the event list view.
    MAKE_VALUE_MEMBER (int, col3Width, 160);

    // Individual cell formatting things.
    MAKE_VALUE_MEMBER (OctaveType, octaveType, OctaveType::Yamaha);
    /// How quantities (velocity, controller values, pitch bend, ...) are written.
    MAKE_VALUE_MEMBER (ValueFormatType, valueFormatType, ValueFormatType::Hex);
    /// How data fields (payload bytes) are written.
    MAKE_VALUE_MEMBER (DataFormat, dataFormat, DataFormat::Hex);
    MAKE_VALUE_MEMBER (int, precision, 2);

    // if neither is set to true, we'll just show hex (raw) data.
    MAKE_VALUE_MEMBER (bool, umpShowParsedData, true);
    MAKE_VALUE_MEMBER (bool, umpShowRawData, true);
    /// Show what an enabled profile says a channel voice record means. Only the display: what was worked out when
    /// the record arrived is kept either way.
    MAKE_VALUE_MEMBER (bool, showProfileInterpretation, true);
    /// Mark received packets that break a rule of the UMP format: reserved bits set, values out of range. Only the
    /// display: the check runs as a row is written, so it marks what is already captured too.
    MAKE_VALUE_MEMBER (bool, checkSpecProblems, false);

    /// @brief Maximum number of data bytes to display for assembled messages (e.g. Sysex7Message).
    MAKE_VALUE_MEMBER (int, maxDataBytes, 32);

    // filter settings for the event list view. The on/off toggles are saved here too, by the ids in
    // model/filterToggles.h; the group and channel masks are not toggles, so they are members.
    /// Groups shown, one bit per zero-based group. Records without a group always pass.
    MAKE_VALUE_MEMBER (int, groupMask, 0xFFFF);
    /// Channels shown, one bit per zero-based channel. Records without a channel always pass.
    MAKE_VALUE_MEMBER (int, channelMask, 0xFFFF);

    /// Tell a screen reader, at most every 5 s, how many new rows the filtered view has from each endpoint.
    MAKE_VALUE_MEMBER (bool, announceTraffic, false);
};

/**
 * @class PersistentContext
 * @brief This class is used to store the persistent context of the application.
 * It is a child of the AppContext class and is used to store the persistent
 * context of the application in a .prefs file.
 *
 * The main app code will create an instance of this and add it as a child
 * of the AppContext object.
 *
 * We will load that file into this object at app startup time, and periodically
 * check to see if it needs to be saved to disk, and save it if needed.
 *
 */
class PersistentContext : public cello::Object
{
public:
    static const inline juce::Identifier type { "_10PinScope" };
    /**
     * @brief Construct a new PersistentContext object
     *
     * @param parentOrSelf If the type of the object we're passed matches our type,
     * we'll wrap that directly; otherwise we will look for (or create) a defaulted
     * instance of our type as a child of the passed object.
     */
    PersistentContext (const cello::Object& parentOrSelf)
    : cello::Object { type.toString (), parentOrSelf }
    {
        // restrict sidebar width to a reasonable range
        sidebarWidth.onSet = [] (int newValue) { return std::clamp (newValue, 150, 400); };
        detailPanelHeight.onSet = [] (int newValue) { return std::clamp (newValue, 60, 2000); };
        zoomPercent.onSet = [] (int newValue) { return zoom::nearestStep (newValue); };
    }

    PersistentContext (const juce::File& file)
    : cello::Object { type.toString (), file }
    {
        // prefs files once held every palette colour; colours now come only from the built-in data and palette files
        juce::ValueTree tree { *this };
        if (const auto oldColours = tree.getChildWithName (oldPaletteType); oldColours.isValid ())
            tree.removeChild (oldColours, nullptr);
    }

    juce::Result save (const juce::File& file)
    {
        juce::XmlElement::TextFormat textFormat;
        textFormat.lineWrapLength = 0; // don't wrap the XML, to make it easier to read in the prefs file.

        auto ok = cello::Object::save (file, PersistentContext::FileFormat::xml, textFormat);
        if (ok)
        {
            // we use the undo manager to track changes to the prefs file -- if there's nothing
            // undoable, then we know we haven't been changed.
            clearUndoHistory ();
            return ok;
        }
        return juce::Result::fail ("Failed to save file " + file.getFullPathName () + ": " + ok.getErrorMessage ());
    }

    /**
     * @brief Save the prefs file if there are any changes. We use the undo manager to track
     * changes to the prefs file -- if there's nothing undoable, then we know we haven't been changed.
     *
     * @param file
     * @return juce::Result
     */
    juce::Result saveIfNeeded (const juce::File& file) { return canUndo () ? save (file) : juce::Result::ok (); }

    MAKE_VALUE_MEMBER (juce::String, windowState, {});
    MAKE_VALUE_MEMBER (int, sidebarWidth, 200);
    /// How large the whole window's contents are drawn, as a percentage: always one of zoom::steps when set here.
    /// Read it through zoom::nearestStep, since a prefs file edited by hand can hold anything.
    MAKE_VALUE_MEMBER (int, zoomPercent, zoom::actualSize);
    /// Whether quitting with an unsaved capture asks about saving it.
    MAKE_VALUE_MEMBER (bool, askToSaveOnQuit, true);
    /// Whether clearing an unsaved capture asks about saving it.
    MAKE_VALUE_MEMBER (bool, askToSaveOnClear, true);
    /// @name The detail panel under the event list
    ///@{
    MAKE_VALUE_MEMBER (bool, detailPanelVisible, false);
    MAKE_VALUE_MEMBER (int, detailPanelHeight, 220);
    /// Which tab of the panel shows for a device: 0 is Endpoint.
    MAKE_VALUE_MEMBER (int, devicePanelTab, 0);
    /// @brief Widths of the columns of the detail panel's tables, "a,b,c", one set for each kind of table (see
    /// ColumnSet in view/); empty until one has been dragged.
    MAKE_VALUE_MEMBER (juce::String, profileColumns, {});
    MAKE_VALUE_MEMBER (juce::String, functionBlockColumns, {});
    /// The endpoint selected in the sidebar, by its endpoint ID string; empty for none.
    MAKE_VALUE_MEMBER (juce::String, selectedEndpointId, {});
    ///@}
    /// @name Colours: which palette, by its name, and which of its sets shows. Never the colours themselves.
    ///@{
    /// Kept when no palette by this name can be found, so that palette comes back when its file does. "Default" is
    /// PaletteSpec::defaultName, which lives in view/.
    MAKE_VALUE_MEMBER (juce::String, paletteName, "Default");
    MAKE_VALUE_MEMBER (Appearance, appearance, Appearance::matchSystem);
    /// The user turned the contrast override off by choosing a palette from the menu while it showed High Contrast in
    /// place of Default: Default then shows even while the system asks for more contrast. See paletteChoice, in view/.
    MAKE_VALUE_MEMBER (bool, contrastOverrideOff, false);
    ///@}
    MAKE_VALUE_MEMBER (LogWriter::Level, logLevel, LogWriter::Level::info);
    /// @brief True when we're in the middle of a drag operation, to prevent saving prefs mid-drag.
    MAKE_VALUE_MEMBER (bool, dragging, false);

    EventViewContext eventViewContext { *this };
    /// The app's own endpoint: whether to publish it, its name and its Product Instance ID.
    AppEndpointSettings appEndpoint { *this };

private:
    /// The child that held every palette colour before palettes moved out of the prefs file.
    static const inline juce::Identifier oldPaletteType { "Palette" };
};
