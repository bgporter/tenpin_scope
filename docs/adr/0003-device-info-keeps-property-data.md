---
status: accepted
---

# DeviceInfo keeps a property's whole data and its whole ResourceList entry

ADR 0002 kept only the text the Properties tab shows of a property (cut off at 256 K characters), not its bytes,
and the ResourceList parser kept only `resource`, `canGet` and `canSet`. That was enough for reading. Setting a
property and subscribing to it need more: an edit starts from the whole value, a partial subscription update is
applied to the whole value, and whether Set or Subscribe is offered, and how a request is encoded, depends on the
rest of the entry.

## Decision

- **The decoded bytes are kept.** `ResourceInfo::body` holds the property data with its encoding undone, untruncated,
  next to the display text. This supersedes the "the DeviceInfo keeps the text, not the bytes" part of ADR 0002.
- **The display text stays as ADR 0002 has it**: made when the reply is recorded, cut off at `kPeViewMaxChars`, so the
  view still only reads strings.
- **The whole ResourceList entry is kept**: `canSubscribe`, `requireResId`, `canPaginate`, `fcOnGet`, `fcOnSet`,
  `mediaTypes`, `encodings`, with the spec's defaults where the entry says nothing, and `schema` and `columns` as
  their JSON text. The tab shows them in a line above the data.

## Consequences

- A large property costs memory about twice: once as bytes, once as text. For a desktop debugging tool that is fine.
- Nothing has to go back to the capture log to edit or patch a property, and what is edited is what the device sent,
  not a pretty-printed copy cut off at 256 K.
