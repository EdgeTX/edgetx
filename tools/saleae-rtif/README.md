# EdgeTX RT/UI link: extension for Saleae Logic 2

Decodes the serial link between the two processors of a split EdgeTX radio: the
RT (radio core) and the UI (user interface). It checks every frame and shows the
messages with the names and values of their fields. The protocol is specified in
[rt-ui-interface-spec.md](../../docs/development/rt-ui-interface-spec.md).

## Installation

Clone or download the EdgeTX repository. In Logic 2, open the *Extensions*
panel, load an existing extension from disk and select `extension.json` in this
folder.

## Use

1. Connect one channel to each of the two lines of the link, and ground. Sample
   with at least 8 times the baud rate.
2. Add one *Async Serial* analyzer per line: 8 data bits, no parity, 1 stop bit,
   least significant bit first, not inverted. The baud rate is
   `RTIF_LINK_BAUDRATE` of the target.
3. Add one *EdgeTX RT/UI link* analyzer per line, with the *Async Serial*
   analyzer of this line as its input.

Both lines need their own analyzer, because an extension receives only one line.
It finds out by itself which direction it decodes.

Start the recording before the radio is switched on if you want to see how the
link comes up.

## Columns of the data table

| Column | Content |
|---|---|
| `message` | name of the message |
| `direction` | direction of the line, empty until a message shows it |
| `channel` | 0: link, 1: state, 2: reliable |
| `seq` | sequence number, only on channel 2 |
| `ack` | last reliable frame that the sender has received, only while it is UP |
| `fields` | content of the message |
| `note` | what is unusual, see below |

Logic 2 can search these columns. A request and its reply are on different
lines; they have the same `token` or `txn`.

Notes:

- `repeated`: the sender has sent this reliable frame before.
- `sequence number N expected`: reliable frames are missing in the recording.
- `wrong channel`: the message belongs to another channel.
- `wrong direction`: the messages before came from the other side.
- `does the layout version match?`: the message is not known, has another length
  or contains an unknown kind. Its content is shown as hexadecimal bytes.
- Frames of type `error` are damaged: serial error, COBS code, length, CRC or
  header.

The model and the settings of the radio are sent as an image in parts
(`SYNC_DATA`). The extension shows the parts, but not the settings in them.

## Layout versions

The messages can change between EdgeTX versions. Clause 10.10.1 of the
specification numbers the layouts, and the setting *Layout version* selects one
for a recording. *Newest* is the default.

The link does not transmit the layout version, so the extension cannot select it
by itself. `HELLO` shows the `buildId` of the firmware.

## Changing the protocol

A change of the messages needs these steps in the same pull request:

1. Change the tables in clauses 10.9 and 10.10 of the specification, and increase
   the layout version in clause 10.10.1.
2. Add the new version at the end of `rtif_layouts.py`. Keep the earlier ones.
3. Run `python3 tools/saleae-rtif/test_rtif.py`. It compares the newest version
   with the tables of the specification. The automatic checks run it as well.
