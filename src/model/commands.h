// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

namespace AppCommands
{
enum CommandID
{
    incTextHeight = 0x2000,
    decTextHeight,
    toggleDetailPanel,
    copy,
    zoomIn,
    zoomOut,
    actualSize,
    focusSidebar,
    focusEventList,
    focusDetailPanel,
    pauseRecording,
    clearCapture,
    filterAndDisplay,
    saveCapture,
    openCapture,
    closeSavedCapture,
    showAbout,
    showNotices,
};
} // namespace AppCommands
