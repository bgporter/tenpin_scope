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

#include "appEndpointPanel.h"
#include "devicePanel.h"
#include "recordPanel.h"
#include "model/appContext.h"
#include "model/runtimeContext.h"

/**
 * @brief The panel under the event list that shows more about one thing than a row or the sidebar can: the
 * device of the endpoint selected in the sidebar (DevicePanel), the app's own endpoint when its row is selected
 * (AppEndpointPanel), or one record in full (RecordPanel). What it shows is chosen through DetailChoice.
 */
class DetailPanel : public juce::Component
{
public:
    explicit DetailPanel (AppContext& theAppContext);

    void resized () override;
    void visibilityChanged () override;

private:
    /// Shows the device, the app's endpoint or the record, as chosen; none while the panel is hidden, so none works
    /// unseen.
    void showChosen ();

    RuntimeContext runtimeContext;
    DevicePanel devicePanel;
    AppEndpointPanel appEndpointPanel;
    RecordPanel recordPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetailPanel)
};
