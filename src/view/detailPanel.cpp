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

#include "detailPanel.h"

DetailPanel::DetailPanel (AppContext& theAppContext)
: runtimeContext { theAppContext }
, devicePanel { theAppContext }
, appEndpointPanel { theAppContext }
, recordPanel { theAppContext }
{
    setTitle ("Detail panel");
    addChildComponent (devicePanel);
    addChildComponent (appEndpointPanel);
    addChildComponent (recordPanel);
    runtimeContext.detailShowsRecord.onPropertyChange ([this] (const juce::Identifier&) { showChosen (); });
    // the app's own row has a panel of its own
    runtimeContext.selectedEndpoint.onPropertyChange ([this] (const juce::Identifier&) { showChosen (); });
}

void DetailPanel::resized ()
{
    devicePanel.setBounds (getLocalBounds ());
    appEndpointPanel.setBounds (getLocalBounds ());
    recordPanel.setBounds (getLocalBounds ());
}

void DetailPanel::visibilityChanged ()
{
    showChosen ();
}

void DetailPanel::showChosen ()
{
    const bool record   = runtimeContext.detailShowsRecord.get ();
    const int selected  = runtimeContext.selectedEndpoint.get ();
    const bool own      = selected >= 0 && selected == runtimeContext.appEndpoint.endpointIndex.get ();
    devicePanel.setVisible (isVisible () && !record && !own);
    appEndpointPanel.setVisible (isVisible () && !record && own);
    recordPanel.setVisible (isVisible () && record);
}

#if RUN_UNIT_TESTS
#include "test/test_DetailPanel.inl"
#endif
