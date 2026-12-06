---
status: accepted
---

# The Properties tab edits a property as raw JSON text

ADR 0002 made the data viewer read-only: the tab was for reading what a device said. Set Property Data changes
that for resources the device lets us set. The edit could be a form built from the resource's schema, or the JSON
text itself.

## Decision

- **Raw text, as typed.** Edit turns the viewer into an editable text editor, filled from the decoded bytes the
  device sent (ADR 0003), not the pretty-printed, cut-off display text. Send sends the text exactly as typed,
  spacing included, so a device can be tried with exactly the value wanted, odd ones too.
- **It must be one JSON value.** Send is enabled only while the text passes a strict RFC 8259 check
  (`scope::jsonError`): JUCE's parser takes anything after a value, and so would the device. Under ASCII, characters
  past 7 bits are written as `\u` escapes, which keeps the meaning.
- **Only JSON resources** get an editor; the others say why.
- **The device has the last word.** The stored value changes only when the device is read again after it accepts
  the Set, so what the tab shows is what the device has, including anything it clamped or ignored.

## Consequences

- Most devices send no schema, and some only part of one; a form built from a schema can be added later beside the
  text editor without replacing it.
- The user writes JSON by hand, including the JSON Pointer object of a partial Set.
