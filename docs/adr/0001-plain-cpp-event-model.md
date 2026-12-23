---
status: accepted
---

# Captured MIDI events live in a plain C++ capture log, not in cello/ValueTree

Captured MIDI traffic was stored as cello `Object`s (one ValueTree per packet, copied again into a merged list).
Measured in a Release build, that cost about 1 KB and 8 heap allocations per packet, about 2.3 µs to store and
about 420 ns to read a field, against about 84 B, 30 ns and 2 ns for plain structs. Before the cello 1.8.0 fix,
appending to a list with `onChildAdded` listeners was also O(n²). So captured events now live in one append-only
**capture log** of fixed-size records, read through typed C++ classes, and cello is kept for app state only
(prefs, settings, endpoint properties, pause flags, RX/TX counts).

## Decision

- **Source of truth.** The log holds raw UMP packets plus a record for each assembled message (sysex7/8, MDS,
  text, CI). A message record holds its payload bytes (in a separate chunked payload store), its type, and the
  range of packet records it came from. Fields are decoded lazily from the payload, never stored. A sysex7
  message that is MIDI-CI gets two records over the same packets, the sysex7 message and then the CI reading of
  it, so the uninterpreted message and the interpreted one each answer to their own filter (#85). The
  endpoint RX/TX counts count packets only, never message records.
- **One log per session**, in message-thread arrival order. Each record carries its endpoint and direction.
  Filtered views and counts are index vectors or counters over it. Record numbers are absolute 64-bit sequence
  numbers, so a later capacity limit can drop whole chunks without renumbering.
- **Typed access.** Packet types (e.g. `Midi2NoteOn`) are value types holding their 4 words, with getters,
  setters, constructors and `words()`. Message types are read-only views over payload bytes. Timestamp, endpoint,
  direction and record number are on a common base class. Handlers keep their virtual-hook style, with typed hooks
  (`onMidi2NoteOn (const Midi2NoteOn&)`).
- **The message thread is the only writer.** MIDI threads queue raw packet copies as before, and the list view
  is told about new rows once per tick (`rowsAppended` / `reset`), not per event.
- **Transmit is not reassembled.** `send (message)` records the message first, then the packets it was split
  into (its packet range points forward). Raw `send (packets)` records packets only. Only received traffic goes
  through the builders. (The exception is opening a saved capture, which has only packets: see ADR 0008.)

## Considered options

- **Keep cello and fix only the O(n²) bug.** That fixed the scaling, but it left 12× the memory and per-packet
  allocation, and every read still wrapped a ValueTree.
- **Decode messages lazily from packets alone.** Rejected because reassembly is stateful (interleaved groups and
  streams), so it would mean rescanning the log. Storing each payload once is cheap.
- **Per-endpoint logs plus a merged index.** Rejected: one log stores each event once and keeps the true
  arrival order across endpoints.
- **Delivering metadata separately from the typed message, or `std::variant` dispatch.** Rejected to keep one
  object per hook and the existing "override only what you need" handler style.
