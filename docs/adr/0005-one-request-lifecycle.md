---
status: accepted
---

# Every request to a device has one lifecycle, kept as a child tree, and a late reply is still its answer

Each request the app makes to a device (the discovery inquiries, profile switches, the ResourceList Get, a resource's
Get and Set, a subscription's start and end) kept its own hand-written state machine in `DeviceInfo`, with its own
fields and its own idea of a timeout. They disagreed: a subscription took a reply that came after it read as no reply,
a Get and a Set did not. Nor did any of them tell a request the device never answered from one that never reached
it: a request that could not be sent read as failed (as if the device had refused it), and one asked for and not sent
in time read as no reply.

## Decision

- **One lifecycle.** Every request goes ask → sent → answered, failed or no reply, or ends as not sent, and has a
  status at a given time. Each ending says whose doing it was:
  - **answered**: the device answered.
  - **failed**: it was refused, with a reason to show: by the device (a NAK, or a Property Exchange error status),
    or, for a Set, by the app before it went out, because the message could not be built (a body it cannot encode,
    a header too large for the device's sysex size).
  - **no reply**: it was sent, and three seconds passed without an answer. Not final (see below).
  - **not sent**: it never reached the device. Either the send path refused it, or it had not gone out three seconds
    after it was asked for. That is the app's doing (or the connection's), not the device's. It is final: the request
    is given up, never sent late, holds no request ID, and no reply answers it, since nothing went out. Whether it
    went out (`wentOut`) is what tells it from no reply.

  Besides these, a function block can read as **left MIDI-CI**: the device sent an Invalidate MUID for the MUID the
  block answered Discovery with (MIDI-CI §5.9). That ends every transaction with that MUID at once, so the block's
  requests are not given an ending one by one: they are forgotten with what the block said through MIDI-CI, and its
  subscriptions are lost with nothing sent. It is distinct from no reply and failed, since the device did answer and
  refused nothing; most often it was simply switched off. It is not asked again (no Discovery is sent) until the
  device's own Discovery brings it back under a new MUID, or the user presses Refresh. The app's own MUID changing
  ends every transaction too, but every block is then asked Discovery again at once.

  It is one cello object, `Request`, held as a **child tree** of what it is about (a resource has a Get and a Set, a
  profile a switch, and so on), not as prefixed properties on that tree.
- **A late reply is the answer.** A request that was sent and read as no reply is still answered by a reply that
  comes later, for every kind, as long as no newer request holds its request ID. One request of each kind is held per
  owner: a newer one replaces it, and the old request's reply then matches nothing.
- **Property Exchange requests are also held in one record per function block**, which hands out request IDs, counts
  the requests in flight against the device's `peSimultaneous`, and finds the request a reply answers by its ID.
  Request IDs are given out round-robin and are kept in the model for good, not in the MIDI-CI conversation code.
  Discovery inquiries and profile switches take no request ID and stay out of that record. A reply is matched by its
  ID and the kind of request it answers.
- **One timeout walk.** `DeviceInfo::recordTimeouts` gives up every request that has timed out, numbered or not: a sent
  one stops holding its request ID and counting as in flight, one never sent is not sent late.

## Considered options

- **Prefixed properties** (`get.awaiting`, `set.time`) on the owner's tree kept the tree's shape and the tick path's
  flat peeks, but made a second naming scheme. Copying a request (a profile inquiry reply rebuilds the profiles) would
  have meant copying "every property with this prefix" instead of one child tree.
- **Not sent folded into the other endings**: a refused send as failed, a request never sent in time as no reply.
  That is what the requests did before. It blamed the device for what the app did, and only the Profiles tab worded
  the second case differently, by checking `wentOut` itself; every tab and the screen reader now say "Not sent".
- **No late replies** for any kind would have dropped what a device really did: a subscription it started or a Set it
  applied, only answered after three seconds, would show as no reply.

## Consequences

- The tick path's peeks over raw ValueTrees (`resourcesWhere`) look one child deeper; they still build no wrappers.
- What listened for request properties on a resource, profile or subscription hears them on the child tree.
- A status can go back from no reply to answered or failed. Only rises are announced, so this is silent to a screen
  reader. It never goes back from not sent.
- Each tab's own status (Discovery, a feature, a switch, a Set, a resource's Get) has a not-sent value, worded "Not
  sent" at warning level.
- Each tab's Discovery status and the screen reader's statuses have a left-MIDI-CI value, worded "Left MIDI-CI" (or
  "The device left MIDI-CI") at warning level.
- Every queued message carries what to do if the send path refuses it: mark its request not sent. A one-time inquiry
  (Discovery, the Profile and PE Capabilities inquiries, the ResourceList Get) is sent only while it was never asked,
  so one that was refused is not sent again on every tick; a Refresh or a reconnect asks it again.
