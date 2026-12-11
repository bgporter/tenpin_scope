---
status: accepted
---

# One MIDI-CI conversation module per device; the model stays its record

Following one request to a device meant reading `Endpoint`, `CiInitiator`, `DeviceInfoUpdater` and `MidiController`,
and callers had to know unwritten rules: the tick order, "mark before send", the flag that let subscription ends out
of a paused send path, and pause, quit and reconnect handled partly in `Endpoint` and partly in `MidiController`. For
a MIDI 1.0 device the conversation was split across its two endpoints.

## Decision

- **One module per device, owned by `MidiController`.** A device (see the glossary) is one UMP endpoint or a paired
  MIDI 1.0 input and output. The module is built from the device's `DeviceInfo`, the endpoint whose received records it
  reads, the asking endpoint's send path and whether it can send, and knows nothing of pairing. `MidiController` calls
  its tick, refresh, pause, resume, reconnect and close; `Endpoint` keeps capture, timestamps, pause, its send path and
  counts.
- **`DeviceInfo` stays the record of the conversation.** What was asked, what is waited for, what was answered and
  the request IDs live in the model, where the views, the announcer and a reconnect find them. The module keeps only
  what runs the conversation and nothing else reads, such as the queue of replies to the device's own Subscription
  messages.
- **Each step marks, then sends.** The module first marks every request it will send and collects the messages, then
  sends them in order. Sending flushes every endpoint's received packets, which can update the same `DeviceInfo`; by
  then nothing is half-marked.
- **A closing send.** The send path has an ordinary send, which obeys "can send", and a closing send that goes out as
  the path closes, used only for subscription ends at pause and close, and, as the app quits, the Invalidate MUID
  that tells each device the app's MUID is no longer in use (#81).

## Considered options

- **The module holds the conversation's state, the model a copy.** The module now lives as long as the device, so
  this is tempting, but it makes two records that can disagree and takes from the views what they read today.
- **The asking endpoint owns the module.** For a MIDI 1.0 device it would still have to read its partner's received
  records, so the endpoint would keep knowing about pairing.
- **A re-entrancy guard instead of mark-then-send** would hold replies that arrive during a send until the next tick
  and adds a flag to reason about.
