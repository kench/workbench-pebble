# Watch ↔ Workbench protocol

The watch app talks only to Workbench on the phone (kench/workbench-android), over AppMessage with
PebbleKit Android. Workbench does the work with its own sign-in: it reaches a stream's board on
the same network, or the Helios cloud otherwise.

- App UUID: `6737f749-7f2f-467b-8a8b-455d0c01a139`
- `package.json`'s `companionApp` names Workbench's package, `tv.kenley.workbench`: PebbleKit
  Android 2 only connects the watch app to the Android apps listed there.
- Keys are numbered explicitly in `package.json` (`pebble.messageKeys`), and Workbench uses the
  same numbers. Never renumber one: add new keys at the end.

| Key | # | Type | Direction | Meaning |
| --- | --- | --- | --- | --- |
| `COMMAND` | 0 | uint8 | watch → phone | 1 list streams, 2 start, 3 stop |
| `DEVICE_ID` | 1 | string | both | The Helios device ID a stream is on |
| `STREAM_ID` | 2 | string | both | The stream's ID on that device |
| `INDEX` | 3 | uint8 | phone → watch | The stream's position in the list, from 0 |
| `COUNT` | 4 | uint8 | phone → watch | How many streams the list has (at most 16 are shown) |
| `LABEL` | 5 | string | phone → watch | What the row says, such as `pocket · main` |
| `STATE` | 6 | uint8 | phone → watch | 0 stopped, 1 starting, 2 live, 3 trouble (reconnecting or failed), 4 not reported |
| `WANTED_LIVE` | 7 | uint8 | phone → watch | 1 if the stream should be live: the watch offers Stop, else Start |
| `STATUS` | 8 | string | phone → watch | A message shown instead of the list |

## Exchanges

**List.** The watch sends `{COMMAND: 1}` when it opens, when it reconnects to the phone and on a
long press of Select. Workbench answers with one message per stream:
`{INDEX, COUNT, DEVICE_ID, STREAM_ID, LABEL, STATE, WANTED_LIVE}`, sending each after the watch
has acknowledged the one before (AppMessage carries one message at a time). With no streams it
sends `{COUNT: 0}`.

**Start and stop.** The watch sends `{COMMAND: 2 or 3, DEVICE_ID, STREAM_ID}` and shows
"Starting…" or "Stopping…" until Workbench sends the list again, which it does once the change is
made (and again a few seconds later, when the stream has usually settled). Stop asks on the watch
first.

**Status.** Instead of a list or after a failed change, Workbench sends `{STATUS: "..."}`, such as
"Sign in to Workbench on your phone.", "Couldn't reach the device." or "The device refused the
change." The watch shows it until the next list. Selecting it asks for the list again.

Secrets never cross this link: no tokens, passwords or stream destinations.
