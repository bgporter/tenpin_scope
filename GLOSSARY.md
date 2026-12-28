# 10-Pin Scope

A debug and monitor tool for MIDI 2.0 traffic: it captures what endpoints send and receive, assembles it into
higher-level messages, and shows it for inspection.

## Capture

**Capture**:
Everything recorded from all endpoints since the last clear, in arrival order; or, while **viewing**, what a **Saved
capture** holds.
_Avoid_: session (that is the MIDI connection), log file

**Capture log**:
The single ordered store of every record in the current capture.
_Avoid_: event list, midiEvents

**Saved capture**:
A copy on disk of every packet in the capture as it was when Save was invoked, whatever the filtered view showed: one
`.10-pin` file. It also keeps what reopening it needs: every endpoint and what was known of its device, the order of the
packets, each **Recording gap**, and the profiles enabled when the capture began or forgotten since. Messages are not
stored.
_Avoid_: recording, log file, clip (each file is laid out as one, but is not a conforming MIDI Clip file)

**Live**:
Recording from, and talking to, the endpoints there are now: what the app does unless it is **viewing**. It is still live
while **paused**.
_Avoid_: online, recording (it may be paused)

**Viewing**:
Showing a **Saved capture** in place of the live one, until it is closed: its records, its endpoints as they were, and
what was known of their devices, none of which can be sent to. Nothing is recorded meanwhile. Towards the real devices it
is like a **Pause**, though it is not one: subscriptions are **suspended**, the app still answers MIDI-CI, and its own
endpoint stays published. Closing it starts an empty capture.
_Avoid_: playback, offline, read-only mode

**Unsaved capture**:
A capture holding a packet that no successful save includes. Clearing it, or quitting with it, would lose that
packet, so the app asks first; a message alone does not make it unsaved, as only packets are saved.
_Avoid_: dirty, edited, modified

**Event limit**:
The most records the live capture keeps, whether or not the filters show them ("Maximum events" in the settings).
Past it the oldest records are dropped, saved or not. A saved capture being viewed is never cut down to it.
_Avoid_: buffer size, capacity

**Record**:
One entry in the capture log: either a packet or a message, tagged with its endpoint, direction and time.
_Avoid_: event, item, entry

**Direction**:
Whether a record was received from an endpoint (RX) or sent to it (TX).
_Avoid_: isReceived, input/output

**Recording gap**:
A place in the capture where packets received from an endpoint were not recorded, because it was paused or its
connection was opened again. It lasts until the endpoint is heard again, however many packets that is. Clearing the
capture clears its gaps.
_Avoid_: dropout, missing packets (what a device failed to send is a **Spec problem**)

**Pause**:
Stopping the capture from growing, for all endpoints or one. Traffic still flows in both directions; it is just
not recorded. Because what arrives is not heard either, each Property Exchange subscription is ended as recording
pauses (it is **suspended**) and started again when it resumes. The app still answers MIDI-CI while paused, as a
**Responder** must: its replies go out unrecorded, and an Invalidate MUID still takes effect. All a pause
adds to the capture is a **Recording gap** where a packet was first dropped, and each message that was in progress
then, kept as an **Incomplete message**.
Only a **live** app can be paused: opening a saved capture ends a pause of all endpoints, and closing it goes back to
recording.
_Avoid_: mute, stop, hold

**Mute**:
Leaving one endpoint's records out of the filtered view while still recording them, so unmuting it brings back its
earlier traffic. Its M button. Lasts only until the app quits, or a saved capture is opened or closed; a newly connected endpoint is never muted, though it may
be muted by a **Solo**. The header's "Clear filters" unmutes every endpoint.
_Avoid_: hide, pause (pause stops recording)

**Solo**:
Showing only the soloed endpoints' records, chosen with their S buttons; any number can be soloed, and a shift+click on
S solos one alone. While any is, every other endpoint is **muted by solo**. No endpoint is both soloed and muted:
soloing a muted one unmutes it for good, and muting a soloed one takes it out of the solo. The other endpoints' mutes
are left as they are. "Clear filters" ends a solo too.
Lasts only until the app quits, or a saved capture is opened or closed.
_Avoid_: hide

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
A complete higher-level unit (sysex, mixed data set, text, MIDI-CI) that spans one or more packets. A SysEx 7
message that is MIDI-CI is recorded twice, one record after the other over the same packets: first as the SysEx 7
message it is on the wire, then read as MIDI-CI; each has its own filter toggle.
_Avoid_: assembled event, Msg

**Payload**:
The bytes a message carries once its packets are joined, without packet framing.
_Avoid_: buffer, data

**Assembly**:
Joining packets into a message. While **live**, only received ones are: a sent message is recorded first (a MIDI-CI
message as its SysEx 7 message and then as MIDI-CI), then the packets it was split into. Opening a **Saved capture**
assembles the sent packets too, to record them that way again.
_Avoid_: building, parsing

**Incomplete message**:
A message without a good end, kept as what arrived rather than discarded: packets it should have had never arrived,
or arrived and were not recorded (the endpoint was paused or reconnecting), or it is a Mixed Data Set that its sender
ended as not known to be good (a chunk numbered 0). Any packet not recorded cuts off every message in progress on its
endpoint, whether or not it was part of one, so a whole message may be kept as incomplete.
_Avoid_: partial, abandoned, dropped message

**Raw send**:
Sending packets directly rather than a message; recorded as packets only. A **Saved capture** doesn't say which sends were
raw, so one that makes a whole message reopens with that message.

**Spec problem**:
A way something a device sent breaks a rule of the MIDI specs, such as a packet with a reserved bit set or a Property
Exchange reply with no status. A value one spec reserves and a later one defines is not reserved any more.
What was sent is still read as far as it can be; the problem is noted beside it, not used to throw it away. A reply
with no status can't be read as saying the request worked, so that request fails as well. An event list row whose record
has a spec problem is marked with a warning triangle under its time.
_Avoid_: error (that is a status the device reports itself), violation, invalid message

## Devices

**Device**:
What the app talks to, as the MIDI specs use the word: the equipment (or Synthetic Device) behind a UMP Endpoint,
or behind a MIDI 1.0 In/Out Pair, and what its device info describes. Windows lists a MIDI 1.0 device
as one endpoint. macOS lists its two ports, which the app matches, by the device macOS says each is on and then by
name, and records as one endpoint. MIDI 1.0 ports that can't be told apart, or that have no partner, are each shown as
a device that can't be asked.
_Avoid_: endpoint (a device in an older saved capture can be two of them)

**MIDI 2.0 device**:
A Device that answers UMP Stream endpoint discovery or MIDI-CI. MIDI-CI is enough by itself: it travels in System
Exclusive messages, so a device can answer it over a MIDI 1.0 byte stream, with no UMP. A **MIDI 1.0 device** is one that
answers neither. The app asks each device as it connects; until that is settled, it goes by how the system lists it.
_Avoid_: UMP device (a MIDI 2.0 device need not support UMP)

**Endpoint**:
One entry in the app's endpoint list, with one card: a UMP Endpoint, a whole MIDI 1.0 device (its In and Out
together), or a single MIDI 1.0 port (a MIDI In or a MIDI Out) with no partner to be matched with. Narrower than the
spec's MIDI Endpoint, which is always a whole Device. The system's own list can differ: macOS lists the In and Out of
a MIDI 1.0 device apart, and in captures saved by older versions of the app they are two endpoints. Its received and
sent counts are UMP packets, never messages. Said from the app's side, an endpoint is **receive only**, **send only**
or **receive and send**; a single MIDI 1.0 port is always one of the first two.
_Avoid_: connection; input and output for what an endpoint does (whose input?)

**Disconnected**:
What an endpoint is once the system no longer lists it, nor either port of one that has two. It stays in the endpoint
list with its counts and its records until the app quits, and is connected again if the system lists it again.
_Avoid_: offline, dead

**Asking endpoint**:
The endpoint that sends to a Device: a UMP Endpoint itself, a MIDI 1.0 device that is one endpoint, or
the MIDI Out of a MIDI 1.0 In/Out Pair recorded as two. Its pause and its output decide whether the device can be sent
to. A device that can't be asked has none.
_Avoid_: sender, output endpoint

**MIDI-CI conversation**:
Everything the app, as MIDI-CI Initiator, says to one Device and hears back: asking it about itself, its Profiles
and its Property Exchange resources, and keeping its device info up to date from the answers. One per device,
however many endpoints the device has; its device info is the record of it.
_Avoid_: session (the JUCE MIDI session is something else), connection

**Responder**:
The app's other MIDI-CI role, which the spec requires of every MIDI-CI device: answering what other devices send it.
The app answers a Discovery with its own identity (manufacturer 00 03 06), claims no Profiles, Property Exchange or
Process Inquiry, answers Inquiry: Endpoint Information with its **Product Instance ID**, and answers any inquiry it
does not support with a NAK. It answers through the device's asking
endpoint, and only devices that can be asked can be answered. It also handles Invalidate MUID: for the app's own
MUID, the app takes a new one and asks every device again; for a device's MUID, that device has **left MIDI-CI**.
Unlike a **MIDI-CI conversation**, it holds nothing per device.
_Avoid_: server, slave

**Left MIDI-CI**:
What a function block reads as once the device has invalidated the MUID the block answered Discovery with: every
transaction with it is over, what it said through MIDI-CI is forgotten, and the app does not ask it again. The
device most often was simply switched off. It comes back when the device sends its own Discovery, or when the user
presses Refresh.
_Avoid_: no reply, failed (the device refused nothing), disconnected (that is the endpoint)

**App's own endpoint**:
The UMP Endpoint the app **publishes** for other MIDI 2.0 apps and devices to find: one static Function Block over
groups 1 to 16, MIDI 2.0 protocol only, with the app's identity and **Product Instance ID**. Its row is always first
in the endpoint list, as "*name* (this app)", and records what other apps send it and what the app sends back. The
app answers its Stream discovery and its MIDI-CI itself, as that block's Responder, but never starts a **MIDI-CI
conversation** with it. It is not a **Device**: the app is.
_Avoid_: virtual device, virtual port (MIDI 1.0 virtual ports are something else)

**Publish**:
To make the **app's own endpoint** exist on the system, so other apps can list and open it. Off by default, since a
published endpoint shows in every MIDI app's port list; a saved setting turns it on, also at launch. Where the system
can't (macOS before 15, Windows without Windows MIDI Services, its virtual MIDI 2.0 service not running) the switch
is greyed out with the reason. Losing the service unpublishes it with the setting left on, and it is published again
when the service returns. Its name can change only while it is not published.
_Avoid_: share, advertise, open

**Product Instance ID**:
The spec's per-unit identifier, "where possible, the same as the Serial Number of the Device", unique per
manufacturer, family and model, and kept across power cycles (M2-104-UM §7.1.5, MIDI-CI §5.8.3.1): ASCII 32 to 126,
at most 42 bytes. The app's is 16 random hex digits, chosen on its first publish and saved. Instances on one machine
share the saved one; the first to publish holds it until it quits, and no other uses it. Another instance uses a
fresh one for that run, unsaved,
as does one that finds the saved one taken by an endpoint it lists when it publishes, or later through its own
discovery of one listed before its own: the newcomer yields.
_Avoid_: serial number, UUID

**Synthetic endpoint**:
A fake endpoint, in debug builds only, that plays scripted traffic for testing. Anything sent to it is recorded
and then dropped.
_Avoid_: test device, mock endpoint

**Synthetic Device**:
A made-up MIDI 2.0 device, in debug builds only, behind its own endpoint: it answers Stream discovery, MIDI-CI
Discovery, Profile Configuration and Property Exchange as hardware would, so the detail panel can be tried without
hardware. One of its profiles cannot be switched, to show a rejected switch. Its Restart
button switches it off and on. Unlike a **Synthetic endpoint**, it is queried like a real device.

**resId**:
The Resource ID a Property Exchange request names to pick one entry of a resource whose ResourceList entry says
`requireResId`, such as one program of a program resource. Such a resource is never asked for without one. The app
learns resIds from links in data the device has sent, or the user types them; each one is a row of its own under its
resource, read, set and subscribed to like an ordinary resource.
_Avoid_: resource ID, sub-resource, entry

**Page**:
Part of a list resource that the device lets the app read in parts (`canPaginate`): up to a fixed number of entries
from a given offset, with the total the device has. A list read this way is **partly read** until every page is in;
what has been read is kept and shown, and more is read only when asked for.
_Avoid_: chunk (that is a piece of one message), batch

**No reply**:
What a request the app sent to a device reads as once it has waited three seconds without an answer. It is not
final: if the answer comes later, while no newer request holds its request ID, it is taken as the answer.
_Avoid_: timeout, failed (a failure is a refusal, with a reason), not sent (that one never reached the device)

**Not sent**:
What a request the app asked for reads as when it never reached the device: it could not be sent, or it had not
gone out three seconds after it was asked for. It is the app's doing, not the device's, and it is final: the app
gives it up and does not send it late.
_Avoid_: no reply, timeout, failed, rejected (both mean it was refused, with a reason: by the device, or, for a Set
the app cannot build, by the app)

**Profile**:
A named set of behaviour a device can switch on, identified by a five-byte Profile ID: a standard one (first byte 7EH) or
a manufacturer's own. A device lists its profiles by Profile Inquiry, and each is enabled or disabled at an address.
_Avoid_: mode, preset

**Enabled profile**:
A profile a device has switched on at an address: one channel, a Manager Channel with a number of channels above it, a
group or the whole function block. It covers the channels that address reaches and no others. A record is covered by a profile only if the app had heard that profile was enabled
for the record's channel when the record arrived. The app forgets it when the device's endpoint disconnects or is
connected again, and, for one function block, when that block's MUID is invalidated or changes.
_Avoid_: active profile, current profile

**Zone**:
The contiguous channels an enabled MPE profile covers: one Manager Channel and the Member Channels above it.

**Manager Channel**:
A channel reserved for messages that apply to a whole **Zone**; it is the Zone's lowest.
_Avoid_: master channel

**Member Channel**:
Any channel of a **Zone** that is not its Manager Channel.
_Avoid_: note channel, voice channel

**Melody Channel**:
A General MIDI 2 channel whose program selects a timbre and whose notes are pitches.

**Rhythm Channel**:
A General MIDI 2 channel whose program selects a drum set and whose note numbers select percussion instruments.
_Avoid_: drum channel, percussion channel

## Display

**Row**:
What one record looks like in the event list, as text: its time, endpoint, name, style and labelled fields in
lines, before any layout. Every record has a row; one the app has no specific display for gets a fallback row with
its name and raw contents (for a MIDI-CI message, its address, then the rest of its payload).
_Avoid_: event view (that is the component that draws a row), cell

**Expandable row**:
A row that shows less than its whole record: something in it was cut short, it holds Property Exchange JSON written on
one line, or it has a spec problem, whose section only the record shown in full gives. An expandable row carries an
icon at the end of its first line that shows its record in the detail panel, filled while that record is in the panel.
Any row can be shown there from the keyboard; the icon marks the rows that have more to show. Changing a display
setting can change which rows are expandable.
_Avoid_: truncated row, detailed row

**Selected row**:
The one row in the event list the keyboard stands on: arrow keys move it, and it is what a screen reader reads.
Selecting a row doesn't show it in the detail panel; asking for it does. There is at most one, and it can be none.
_Avoid_: current row, focused row, highlighted row

**Following**:
Whether the event list scrolls to show new rows as they arrive: following (at the bottom), held (at the bottom, but
a selected row other than the last keeps the list where it is), or scrolled away (the user has scrolled up).
_Avoid_: auto-scroll, tailing, sticky bottom

**Detail panel**:
The panel under the event list that shows more about one thing than a row or the sidebar can: either a device
(its endpoint info, profiles and properties) or one record in full, as text. It shows one at a time: whatever was asked
for last, and asking again for what it shows hides it. A record that leaves the capture keeps its text there, marked
as gone.
_Avoid_: device panel, info panel, inspector

**Value column**:
Where every value starts in a record shown in full in the detail panel: one character past that record's widest
label, so the values line up under one another. A value that takes several lines keeps that left edge on each.
_Avoid_: tab stop, indent

**Record rendering**:
Turning a record and the current display settings into its row. It reads nothing else, so a row can be checked
without drawing it.
_Avoid_: formatting (that is turning one value into text), displaying

**Interpretation**:
What an enabled profile says a record, or a field of it, means, such as the articulation a Note On's attribute selects. It is
worked out when the record arrives and kept with it, so a profile switched off later does not change an old row.
It is text added to the row and the detail panel; the setting decides whether it is shown, and nothing captured is lost.
_Avoid_: decoding, annotation

**Field kind**:
What sort of value a field in a row holds. The kind decides how the value is written and which display setting,
if any, applies. Every field has exactly one kind: identifier, data, number, quantity or named.
_Avoid_: format type, value type

**Identifier**:
A field that names something rather than measuring it: a status, raw words, a manufacturer or sub ID, a device
identity, a profile ID, a MUID. Always hex, at its fixed width; no setting changes it.
_Avoid_: ID value, code

**Data**:
A field that lists payload bytes: sysex and Mixed Data Set data, MIDI-CI extra and detail bytes, a Property
Exchange body preview. Written in the Data format setting (hex or decimal), up to the most bytes a row shows; in the
detail panel, in full, in columns of 16 bytes side by side as many as fit.
_Avoid_: dump, raw (that is a packet's words)

**Number**:
A field that counts or picks out: group, channel, an ID that is just a number, chunk N of M, a byte count. Always
plain decimal; group and channel are 1-based.
_Avoid_: index, value

**Quantity**:
A field that measures something on a scale: velocity, a controller value, pressure, pitch bend. Written in the
Value format setting (decimal, hex, float, MIDI or percent) and its precision.
_Avoid_: value (every field has one), level

**Named field**:
A field whose numbers mean names: a note, a controller, an enum, a MIDI-CI device ID. Written `Name (n)`, with the
number as the specification writes it; one the app doesn't know reads `Reserved (n)`.
_Avoid_: label (that is a field's caption), enum field

**Palette**:
A named set of colours for the whole app, holding a light set and a dark set; colours only, never fonts. One that
defines only one set uses it in both. Choosing a palette and choosing light or dark are separate settings.
_Avoid_: theme, colour scheme (that is the JUCE look-and-feel's subset)

**Appearance**:
Whether the app shows the palette's light set or its dark set: Light, Dark, or Match System, which follows the
operating system's own setting as it changes.
_Avoid_: mode, theme, dark mode (as a setting name)

**Zoom**:
How large the whole window's contents are drawn: text, controls and spacing together, in fixed steps from 100 % to
300 %. The window keeps its size on screen, so a higher zoom shows less at once. The app remembers it between runs.
An accessibility setting, separate from text size.
_Avoid_: scale, magnification, UI size

**Text size**:
How tall the text in the event list, sidebar and detail panel is; buttons, menus and spacing stay as they are. A
density preference, so more or fewer rows fit. Separate from zoom, which enlarges everything.
_Avoid_: font size, zoom
