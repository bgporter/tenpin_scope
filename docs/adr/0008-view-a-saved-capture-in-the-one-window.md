---
status: accepted
---

# A saved capture is viewed in the one window, in place of the live capture

The app has one capture, one endpoint list and one window. Opening a saved capture (ADR 0007) could show it beside the
live one, or in place of it.

## Decision

- **The app is either live or viewing a saved capture.** Opening one replaces the live capture, which is asked about first
  if it is unsaved; closing it returns to live with an empty capture. The state is one property,
  `MidiProperties::savedCapture` in the `RuntimeContext`: the file's name, or empty while live.
- **There is one `Capture` and one endpoint list for the views to show.** `CaptureViewer` changes what is in them: it moves
  the real endpoints into a list of its own and lists the saved ones. A view asks whether a saved capture is being viewed
  only to say so, or to disable what makes no sense then.
- **What is about the real devices uses `CaptureViewer::devices ()`**, never the list on screen. The endpoint indexes of the
  two mean different endpoints, so looking a device up in the wrong one would find another device.
- **Viewing is not a pause**, but acts like one towards the devices: subscriptions are ended and started again, the app
  answers MIDI-CI, and nothing is recorded, not even the messages that end the subscriptions. Changes to the system's
  endpoints wait for the return to live.
- **Closing ends a pause of all endpoints, not one endpoint's own.** An endpoint paused on its card is still paused after.
- **The records are made again, not read.** `replay` puts the packets through an `Ingest` of their own, so a record is shown
  as this version of the app understands it. The live `Ingest` keeps what the real devices have enabled.
  - Ingest does not assemble sent traffic, so `replay` finds the sent messages first and records each as a live send is.
  - A message sent as raw packets, one after the other, reopens with a message record it did not have live: nothing in the
    file tells them apart. The app sends its own UMP Stream answers so, and those that carry text gain one.
  - A Property Exchange message gets a record of its own where the app gives it one when sending: a Set, or several chunks.
  - A capture may begin in the middle of a message (it was cleared then), and the file does not say so. So a message whose
    start is missing at the beginning is not reported as a spec problem.
- **A file is read and checked in full before anything changes**, so one that can't be opened leaves what is shown alone.

## Considered options

- **A separate window for each saved capture.** It would allow comparing two, and recording while reading. But every view
  and command would have to be about one of several captures, with the endpoints, mutes, detail panel and menus of each.
- **A second `Capture` that the views are switched to.** Each view would have to let go of one and take up the other, where
  clearing and filling the one they have is something they already do.
