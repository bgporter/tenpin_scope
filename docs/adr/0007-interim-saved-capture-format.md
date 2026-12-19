---
status: accepted
---

# A saved capture is a directory of clip-style files, until the container file format is published

A capture has several endpoints, sends as well as receives, and holds Property Exchange traffic. A MIDI Clip file
(M2-116) holds one stream and may not carry Property Exchange; M2-116 leaves that to a MIDI container file, whose
specification is not yet published. So the app saves in a format of its own, to be revisited when it is.

## Decision

- **A save is a directory**: one file per endpoint and direction that has packets, and `manifest.json`, which
  records `format` ("10-Pin Scope capture"),
  `formatVersion` (1) and each file's name, endpoint index, endpoint name and direction. The index keeps
  endpoints with the same name apart.
- **Each file is laid out as a clip file** (`.midi2`): the `SMF2CLIP` header, Delta Ticks Per Quarter Note (5000),
  Set Tempo (120 BPM, so a tick is 100 µs), Start of Clip, the captured packets, End of Clip. Every UMP has a
  Delta Clockstamp in front of it.
- **It is not always a conforming clip file**: every captured packet is kept, including Property Exchange (which
  M2-116 §7.2 excludes) and any Start of Clip or End of Clip a device sent.
- **Reading is by position.** The first two packets and Start of Clip open the file and the last packet is End of
  Clip; everything between is captured traffic, even when it looks like a clockstamp or a clip marker.
- **A long gap** is written as Delta Clockstamps of the maximum value (0xFFFFF) followed by one below it: the
  maximum always means another follows. Each maximum one has a NOOP after it, as M2-116 §3.2.2 asks; a reader
  skips it, so a captured NOOP is still read as captured.
- **All files share one zero**, so they merge into one timeline. Time never goes back within a file: a packet
  stamped before the one ahead of it is written as at the same time.
- **Only packets are saved.** Assembled messages can be made again from them. Gaps from pausing or reconnecting
  are not recorded.
- **A save is built beside its destination and moved into place**, so a failed write leaves nothing that looks
  saved. Only an empty directory, or a saved capture with nothing added to it, is ever replaced.

## Considered options

- **One file for the whole capture.** A clip file has nowhere to say which endpoint or direction a packet belongs
  to, short of inventing packets for it.
- **A conforming clip file without Property Exchange.** It would drop part of what was captured.
