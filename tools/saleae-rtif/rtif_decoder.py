# Copyright (C) EdgeTX
#
# License GPLv2: http://www.gnu.org/licenses/gpl-2.0.html
#
# This program is free software; you can redistribute it and/or modify
# it under the terms of the GNU General Public License version 2 as
# published by the Free Software Foundation.
#
# This program is distributed in the hope that it will be useful,
# but WITHOUT ANY WARRANTY; without even the implied warranty of
# MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
# GNU General Public License for more details.

"""Decoder of the RT/UI link, independent of the Logic 2 software"""

import struct
from collections import namedtuple

from rtif_layouts import (
    BOTH,
    HEX,
    RT_TO_UI,
    UI_TO_RT,
    Array,
    Bits,
    Data,
    PerBit,
    Repeat,
    Switch,
    Text,
)

HEADER = 4
CRC = 2
MAX_RUN = 247  # bytes between two delimiters
WINDOW = 4  # reliable frames that can be unacknowledged
CH_REL = 2

SCALARS = {
    "u8": "<B",
    "u16": "<H",
    "u32": "<I",
    "u64": "<Q",
    "i8": "<b",
    "i16": "<h",
    "i32": "<i",
}

Frame = namedtuple("Frame", "message direction channel seq ack fields note")


class DecodeError(Exception):
    pass


def crc16(data):
    crc = 0xFFFF
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = (crc << 1 ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def cobs_decode(run):
    out = bytearray()
    pos = 0
    while pos < len(run):
        code = run[pos]
        if pos + code > len(run):
            raise DecodeError("COBS code points beyond the end of the frame")
        out += run[pos + 1 : pos + code]
        pos += code
        if code != 0xFF and pos < len(run):
            out.append(0)
    return bytes(out)


class _Payload:
    def __init__(self, data):
        self.data = data
        self.pos = 0

    def left(self):
        return len(self.data) - self.pos

    def take(self, count):
        if count > self.left():
            raise DecodeError("payload too short")
        self.pos += count
        return self.data[self.pos - count : self.pos]

    def scalar(self, kind):
        fmt = SCALARS[kind]
        return struct.unpack(fmt, self.take(struct.calcsize(fmt)))[0]


def _show(value, kind, values):
    if values == HEX:
        return "0x%0*X" % (2 * struct.calcsize(SCALARS[kind]), value)
    if isinstance(values, Bits):
        names = [values.get(b, "bit %d" % b) for b in range(64) if value >> b & 1]
        return " | ".join(names) or "0"
    if values and value in values:
        return values[value]
    return str(value)


def _text(raw):
    return '"%s"' % raw.split(b"\0")[0].decode("ascii", "backslashreplace")


def _decode_fields(payload, fields):
    """Returns the fields as a text"""
    seen = {}  # the plain values, for counts, kinds and masks
    out = []

    def count_of(count):
        return seen[count] if isinstance(count, str) else count

    for name, kind, *rest in fields:
        values = rest[0] if rest else None
        if isinstance(kind, str):
            seen[name] = payload.scalar(kind)
            text = _show(seen[name], kind, values)
        elif isinstance(kind, Array):
            items = []
            count = count_of(kind.count)
            if kind.max is not None and count > kind.max:
                raise DecodeError("%s has %d elements" % (name, count))
            for _ in range(count):
                if isinstance(kind.elem, str):
                    items.append(_show(payload.scalar(kind.elem), kind.elem, values))
                else:
                    items.append("{%s}" % _decode_fields(payload, kind.elem))
            text = "[%s]" % ", ".join(items)
        elif isinstance(kind, (Data, Text)):
            count = payload.left() if kind.count is None else count_of(kind.count)
            if not kind.min <= count <= kind.max:
                raise DecodeError("%s has %d bytes" % (name, count))
            raw = payload.take(count)
            text = raw.hex() if isinstance(kind, Data) else _text(raw)
        elif isinstance(kind, Switch):
            if seen[kind.key] not in kind.cases:
                raise DecodeError("unknown %s %d" % (kind.key, seen[kind.key]))
            text = _decode_fields(payload, kind.cases[seen[kind.key]])
            if text:
                out.append(text)
            continue
        elif isinstance(kind, PerBit):
            mask = seen[kind.key]
            if mask >> len(kind.blocks):
                raise DecodeError("unknown bit in %s" % kind.key)
            for bit, block in enumerate(kind.blocks):
                if mask >> bit & 1:
                    out.append("%d: {%s}" % (bit, _decode_fields(payload, block)))
            continue
        elif isinstance(kind, Repeat):
            items = ["{%s}" % _decode_fields(payload, kind.fields)]
            while payload.left():
                items.append("{%s}" % _decode_fields(payload, kind.fields))
            text = ", ".join(items)
        out.append("%s=%s" % (name, text))
    return ", ".join(out)


def decode_payload(fields, data):
    payload = _Payload(data)
    text = _decode_fields(payload, fields)
    if payload.left():
        raise DecodeError("payload has %d bytes too many" % payload.left())
    return text


class LineDecoder:
    """Decodes the frames of one line, that is of one direction"""

    def __init__(self, layouts):
        self.layouts = layouts
        self.direction = ""  # known after the first message that shows it
        self.boot_id = None
        self.next_seq = None  # None: not known yet

    def decode(self, run):
        """Decodes the bytes between two delimiters"""
        if len(run) > MAX_RUN:
            raise DecodeError("more than %d bytes without a delimiter" % MAX_RUN)
        raw = cobs_decode(run)
        if len(raw) < HEADER + CRC:
            raise DecodeError("frame too short")
        body = raw[:-CRC]
        if crc16(body) != int.from_bytes(raw[-CRC:], "little"):
            raise DecodeError("wrong CRC")

        b0, b1, b2, kind = body[:HEADER]
        payload = body[HEADER:]
        channel = b0 >> 6
        ack = b2 if b0 & 1 else None
        notes = []

        # A frame with a valid CRC uses its sequence number, whatever it contains
        seq = None
        if channel == CH_REL:
            seq = b1
            notes += self._check_seq(seq)
        if b0 & 0x3E:
            raise DecodeError("reserved bits set in the header")

        message = self.layouts.get(kind)
        if message is None:
            name = "type 0x%02X" % kind
            fields = payload.hex()
            notes.append("unknown message, does the layout version match?")
        else:
            name = message.name
            direction = message.direction
            if name == "HELLO" and payload:
                direction = UI_TO_RT if payload[0] == 1 else RT_TO_UI
            if direction != BOTH:
                self.direction = self.direction or direction
                if direction != self.direction:
                    notes.append("wrong direction")
            if channel != message.channel:
                notes.append("wrong channel")
            try:
                fields = decode_payload(message.fields, payload)
            except DecodeError as e:
                fields = payload.hex()
                notes.append("%s, does the layout version match?" % e)
            else:
                if name == "HELLO":
                    self._hello(payload)
        return Frame(name, self.direction, channel, seq, ack, fields, "; ".join(notes))

    def _hello(self, payload):
        # These fields are the same in all layout versions
        boot_id = int.from_bytes(payload[10:14], "little")
        peer_boot_id = int.from_bytes(payload[14:18], "little")
        if peer_boot_id == 0:
            self.next_seq = 0  # the side has just started
        elif boot_id != self.boot_id:
            # New session. The first HELLO of a recording can also belong to the
            # session that already runs.
            self.next_seq = None if self.boot_id is None else 0
        self.boot_id = boot_id

    def _check_seq(self, seq):
        expected = self.next_seq
        if expected is not None:
            if 1 <= (expected - seq) & 0xFF <= WINDOW:
                return ["repeated"]
            if seq != expected:
                self.next_seq = (seq + 1) & 0xFF
                return ["sequence number %d expected" % expected]
        self.next_seq = (seq + 1) & 0xFF
        return []
