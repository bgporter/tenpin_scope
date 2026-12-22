// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
