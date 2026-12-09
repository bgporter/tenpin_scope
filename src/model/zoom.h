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

#include <array>

/**
 * Zoom: how large the whole window's contents are drawn, in fixed steps (see GLOSSARY.md). Kept as a whole
 * percentage; 100 is actual size.
 */
namespace zoom
{
/// Every zoom there is, smallest first.
inline constexpr std::array<int, 8> steps { 100, 110, 125, 150, 175, 200, 250, 300 };

inline constexpr int actualSize { steps.front () };

/// The step after `percent`, or the largest step if there is none.
int zoomedIn (int percent);
/// The step before `percent`, or the smallest step if there is none.
int zoomedOut (int percent);
/// The step nearest `percent`, the smaller one when it is halfway between two: makes any saved value a zoom there is.
int nearestStep (int percent);
} // namespace zoom
