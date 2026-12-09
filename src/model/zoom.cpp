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

#include "zoom.h"

#include <algorithm>

namespace zoom
{
int zoomedIn (int percent)
{
    const auto next = std::upper_bound (steps.begin (), steps.end (), percent);
    return next == steps.end () ? steps.back () : *next;
}

int zoomedOut (int percent)
{
    const auto atOrAbove = std::lower_bound (steps.begin (), steps.end (), percent);
    return atOrAbove == steps.begin () ? steps.front () : *std::prev (atOrAbove);
}

int nearestStep (int percent)
{
    const auto above = std::lower_bound (steps.begin (), steps.end (), percent);
    if (above == steps.begin ())
        return steps.front ();
    if (above == steps.end ())
        return steps.back ();
    const int below = *std::prev (above);
    return percent - below <= *above - percent ? below : *above;
}
} // namespace zoom

#if RUN_UNIT_TESTS
#include <JuceHeader.h>
#include "test/test_Zoom.inl"
#endif
