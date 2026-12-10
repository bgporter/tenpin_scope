---
status: accepted
---

# Every request to a device has one lifecycle, kept as a child tree, and a late reply is still its answer

Each request the app makes to a device (the discovery inquiries, profile switches, the ResourceList Get, a resource's
Get and Set, a subscription's start and end) kept its own hand-written state machine in `DeviceInfo`, with its own
fields and its own idea of a timeout. They disagreed: a subscription took a reply that came after it read as no reply,
a Get and a Set did not.

## Decision

- **One lifecycle.** Every request goes ask → sent → answered, failed or no reply, and has a status at a given time.
  It is one cello object, `Request`, held as a **child tree** of what it is about (a resource has a Get and a Set, a
  profile a switch, and so on), not as prefixed properties on that tree.
- **A late reply is the answer.** A request that read as no reply is still answered by a reply that comes later, for
  every kind, as long as no newer request holds its request ID. One request of each kind is held per owner: a newer
  one replaces it, and the old request's reply then matches nothing.
- **Property Exchange requests are also held in one record per function block**, which hands out request IDs, counts
  the requests in flight against the device's `peSimultaneous`, and finds the request a reply answers by its ID.
  Request IDs are given out round-robin and are kept in the model for good, not in the MIDI-CI conversation code.
  Discovery inquiries and profile switches take no request ID and stay out of that record.

## Considered options

- **Prefixed properties** (`get.awaiting`, `set.time`) on the owner's tree kept the tree's shape and the tick path's
  flat peeks, but made a second naming scheme. Copying a request (a profile inquiry reply rebuilds the profiles) would
  have meant copying "every property with this prefix" instead of one child tree.
- **No late replies** for any kind would have dropped what a device really did: a subscription it started or a Set it
  applied, only answered after three seconds, would show as no reply.

## Consequences

- The tick path's peeks over raw ValueTrees (`resourcesWhere`) look one child deeper; they still build no wrappers.
- What listened for request properties on a resource, profile or subscription hears them on the child tree.
- A status can go back from no reply to answered or failed. Only rises are announced, so this is silent to a screen
  reader.
