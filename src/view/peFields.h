// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "midi/ci/peMessage.h"
#include "midi/ci/propertyExchange.h"
#include "view/row.h"
#include "view/valueFormat.h"

/**
 * @brief Renders Property Exchange fields into a Row, the same way for a chunk row and a joined PE message row.
 *
 * Both rows start with the address (device ID and group, then the MUIDs, request ID and chunk info), then one
 * field per top-level header property. A joined message shows its body decoded. A chunk sent as 1 of 1 is a whole
 * message, so it shows its body decoded too and reads the same as its joined row. Any other chunk shows only its
 * byte count and bytes: only chunk 1 carries the header that names the encoding, and a zlib stream can't be
 * inflated a chunk at a time, so the joined row is where the content is read.
 */
namespace peFields
{
/// Device ID and group; then, on the next line, both MUIDs. Every MIDI-CI row and PE message row starts so.
template <typename T> void addCiAddress (RowBuilder& row, const T& m)
{
    row.addValue ("device ID", fmt::deviceId (m.deviceId ()));
    row.addValue ("grp", fmt::number (static_cast<int> (m.userGroup ())));
    row.addLine ();
    row.addValue ("src MUID", fmt::muid (m.sourceMuid ()));
    row.addValue ("dst MUID", fmt::muid (m.destMuid ()));
}

/// The fields of a joined PE message. The caller sets the row's name.
void renderPeMessage (RowBuilder& row, const scope::PeMessage& message, const RenderSettings& settings);

/// The fields of one PE data chunk (0x34-0x39, 0x3F). The caller sets the row's name.
void renderPeChunk (RowBuilder& row, const scope::CiPeData& chunk, const fmt::Settings& settings);
} // namespace peFields
