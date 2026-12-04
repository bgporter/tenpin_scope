# 10-Pin Scope

A debug and monitor tool for MIDI 2.0 traffic: it captures what endpoints send and receive, assembles it into
higher-level messages, and shows it for inspection.

## Capture

**Capture**:
Everything recorded from all endpoints since the last clear, in arrival order.
_Avoid_: session (that is the MIDI connection), log file

**Capture log**:
The single ordered store of every record in the current capture.
_Avoid_: event list, midiEvents

**Record**:
One entry in the capture log: either a packet or a message, tagged with its endpoint, direction and time.
_Avoid_: event, item, entry

**Direction**:
Whether a record was received from an endpoint (RX) or sent to it (TX).
_Avoid_: isReceived, input/output

**Pause**:
Stopping the capture from growing, for all endpoints or one. Traffic still flows in both directions; it is just
not recorded.
_Avoid_: mute, stop, hold

**Hide**:
Leaving one endpoint's records out of the filtered view while still recording them, so showing it again brings
back its earlier traffic. Lasts only until the app quits; a newly connected endpoint is always shown.
_Avoid_: mute, pause (pause stops recording)

**Filtered view**:
The subset of the capture log currently shown, chosen by the active filters. Packets and messages are filtered
independently: hiding a packet type does not hide the messages assembled from those packets, and the reverse. A group or channel filter only tests records that
carry a group or channel (a MIDI-CI message's device ID counts as its channel); records without one always pass.
_Avoid_: event list

## Traffic

**Packet**:
One Universal MIDI Packet of one to four 32-bit words: exactly as received, or, when sent, exactly as handed to
the endpoint's output. Any protocol conversion the system applies on the way out is not shown.
_Avoid_: UMP event, event, raw event

**Message**:
A complete higher-level unit (sysex, mixed data set, text, MIDI-CI) that spans one or more packets.
_Avoid_: assembled event, Msg

**Payload**:
The bytes a message carries once its packets are joined, without packet framing.
_Avoid_: buffer, data

**Assembly**:
Joining received packets into a message. Sent messages are never assembled; they are recorded as the message
first, then the packets it was split into.
_Avoid_: building, parsing

**Incomplete message**:
A message whose packets stopped arriving before its end, kept as what arrived rather than discarded.
_Avoid_: partial, abandoned, dropped message

**Raw send**:
Sending packets directly rather than a message; recorded as packets only.

## Devices

**Endpoint**:
A MIDI 2.0 device connection the app can receive from and send to.
_Avoid_: device, port

**Synthetic endpoint**:
A fake endpoint, in debug builds only, that plays scripted traffic for testing. Anything sent to it is recorded
and then dropped.
_Avoid_: test device, mock endpoint

## Display

**Row**:
What one record looks like in the event list, as text: its time, endpoint, name, style and labelled fields in
lines, before any layout. Every record has a row; one the app has no specific display for gets a fallback row with
its generic name and raw contents.
_Avoid_: event view (that is the component that draws a row), cell

**Record rendering**:
Turning a record and the current display settings into its row. It reads nothing else, so a row can be checked
without drawing it.
_Avoid_: formatting (that is turning one value into text), displaying
