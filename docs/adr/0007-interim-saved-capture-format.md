---
status: accepted
---

# A saved capture is a zip of clip-style files, until the container file format is published

A capture has several endpoints, sends as well as receives, and holds Property Exchange traffic. A MIDI Clip file
(M2-116) holds one stream and may not carry Property Exchange; M2-116 leaves that to a MIDI container file, whose
specification is not yet published. So the app saves in a format of its own, to be revisited when it is.

## Decision

- **A save is one zip file**, `.10-pin`: `manifest.xml`, and one packet file per endpoint and direction that has
  packets. (Until #169 it was a directory with a `manifest.json`. Nothing reads that, and `formatVersion` is still 1.)
- **The manifest identifies the file**: its root `Capture` element has `format` ("10-Pin Scope capture") and
  `formatVersion`. It holds:
  - `Files`: each packet file's name, endpoint index, direction and number of packets. A reader checks the number, as
    `juce::ZipFile` does not check checksums. The number does not count the file's own framing (below).
  - `Order`: the order of the packets across the files, as runs of `file:packets`, each file by its place in `Files`
    from 0. `0:1 1:3` is one packet of the first file, then three of the second. Times alone can't say this: a request
    and its reply can have the same one.
  - `Gaps`: where packets from an endpoint were not recorded (a pause, a reconnect), as how many packets of the whole
    capture come before the gap. There is one gap until the endpoint is heard again, however many packets it lost.
    A gap is where the live capture noted it, which for a device that disconnected is when it came back: messages in
    progress were cut off there, so replaying the gap there gives the same records.
  - `StartingProfiles`: the profiles, of those the app knows, already enabled when the capture began, at launch or
    the last clear, with where each was enabled. What an interpreter had built up by then (GM2's bank, say) is not
    kept.
  - `ForgottenProfiles`: where the app forgot the profiles enabled on some groups of an endpoint (the device
    disconnected or came back, or a function block's MUID went or changed), as how many packets come before it. The
    packets can't show this: a reconnect's gap looks like a pause's, and a MUID change counts even while paused. A
    replay that forgets them there interprets later packets as they were live. A file without this list, as the first
    were saved, has none.
  - `Endpoints`: every endpoint in the sidebar, with or without packets: its card's state, its MIDI 1.0 pairing and
    its DeviceInfo. These are the app's own trees written as XML (`juce::ValueTree::fromXml` reads them). Finished
    requests are kept (answered, refused, no reply or not sent), with the spec problems in their replies; requests
    and subscriptions still in progress are not. The endpoint index keeps endpoints with the same name apart.
- **Each packet file is laid out as a clip file** (`.midi2`): the `SMF2CLIP` header, Delta Ticks Per Quarter Note (5000),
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
- **Messages are not saved.** They are made again from the packets (see ADR 0008, which has what that can't restore).
- **A save is written to one temporary file beside its destination and moved into place**, so a failed write leaves
  the file that was there, and nothing that looks saved. The save dialog asks before replacing a file; nothing else does.

## Considered options

- **A directory**, as it first was. It is awkward to copy or attach, and can be saved over or added to by mistake.
- **One clip file for the whole capture.** A clip file has nowhere to say which endpoint or direction a packet belongs
  to, short of inventing packets for it.
- **A conforming clip file without Property Exchange.** It would drop part of what was captured.
