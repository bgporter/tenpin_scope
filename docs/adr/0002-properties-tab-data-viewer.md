---
status: accepted (partly superseded by 0003 and 0004)
---

# The Properties tab shows a property's data as text, not as a tree

A resource's data can be JSON, other text, or bytes; it can be Mcoded7 or zlib+Mcoded7 encoded; and it can be
large (a ResourceList or a bank of patch names can run to hundreds of kilobytes). The tab is for reading what a
device said, not for editing it, and Set and Subscribe are separate work.

_ADR 0004 adds editing for resources the device lets us set; reading is as below._

## Decision

- **Text, not a tree.** The viewer is a read-only text editor with the data laid out for reading: JSON that parses
  is pretty-printed; JSON that does not parse, and other `text/*` media types, show as received; any other media
  type shows as a hex dump. A tree would hide the exact text, which is what a debugging tool is for, and would need
  its own scrolling and search; the editor has both.
- **Decoded before it is shown.** Mcoded7 and zlib+Mcoded7 are undone (`PeMessage::decodedData`). The summary line
  over the data says the encoding the device used and the size after decoding. Data that will not decode shows the
  reason and no text.
- **Large data is cut off, and says so.** The text kept in the `DeviceInfo` stops at `kPeViewMaxChars` (256 K
  characters), and the summary line says "shown in part" with the full decoded size. ~~The DeviceInfo keeps the text,
  not the bytes, so a large property costs memory once.~~ Superseded by ADR 0003: the DeviceInfo keeps the bytes too.
- **The decoding happens when the reply is recorded**, by the `DeviceInfoUpdater`, not in the view, so the view
  only reads strings and does no work on each repaint.

## Consequences

- There is no way to see more than the first 256 K characters of a property. The capture log still holds the
  complete PE message, so the event list can show all of it.
- A reply to a request someone else made names no resource, so only a ResourceList (recognised by its shape) is
  recorded from one; the data of other resources is recorded only for the requests this app made.
