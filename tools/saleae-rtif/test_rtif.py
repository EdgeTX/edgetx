#!/usr/bin/env python3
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

"""Tests of the Logic 2 extension. Run: python3 tools/saleae-rtif/test_rtif.py

They need neither Logic 2 nor a radio. They compare the newest layout version
with the tables of the specification, and fail if only one of them changes.
"""

import re
import struct
import sys
import types
import unittest
from pathlib import Path

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
SPEC = REPO / "docs/development/rt-ui-interface-spec.md"
GOLDEN = REPO / "radio/src/tests/rtif/golden.txt"
sys.path.insert(0, str(HERE))


class FakeAnalyzerFrame:
    def __init__(self, type, start_time, end_time, data=None):
        self.type = type
        self.start_time = start_time
        self.end_time = end_time
        self.data = data or {}


# Logic 2 provides this module
fake = types.ModuleType("saleae.analyzers")
fake.AnalyzerFrame = FakeAnalyzerFrame
fake.HighLevelAnalyzer = object
fake.ChoicesSetting = lambda choices, label=None: choices[0]
sys.modules["saleae"] = types.ModuleType("saleae")
sys.modules["saleae.analyzers"] = fake

import rtif_decoder as decoder  # noqa: E402
import rtif_layouts as layouts  # noqa: E402
from RtifAnalyzer import RtifAnalyzer  # noqa: E402

NEWEST = layouts.VERSIONS[max(layouts.VERSIONS)]
BY_NAME = {m.name: m for m in NEWEST.values()}


def cobs_encode(raw):
    out = bytearray()
    for part in raw.split(b"\0"):
        while len(part) >= 254:
            out += b"\xff" + part[:254]
            part = part[254:]
        out += bytes([len(part) + 1]) + part
    return bytes(out)


def frame(name, payload=b"", seq=0, ack=None):
    """The bytes between the delimiters"""
    kind = next(k for k, m in NEWEST.items() if m.name == name)
    b0 = NEWEST[kind].channel << 6 | (ack is not None)
    body = bytes([b0, seq, 0xFF if ack is None else ack, kind]) + payload
    return cobs_encode(body + struct.pack("<H", decoder.crc16(body)))


def golden_frames():
    for line in GOLDEN.read_text().splitlines():
        if line and not line.startswith("#"):
            name, wire = line.split()
            yield name, bytes.fromhex(wire)


class Spec:
    """The tables of the specification: {title: rows}, each row a list of cells"""

    def __init__(self):
        self.text = SPEC.read_text(encoding="utf-8")
        self.tables = {}
        title = None
        for line in self.text.splitlines():
            found = re.match(r"\*\*Table ([\w.-]+): (.*)\*\*$", line)
            if found:
                title = found.group(1)
                self.tables[title] = []
                payload = re.match(r"Payload of ([A-Z_]+)(?: and ([A-Z_]+))?", found.group(2))
                for name in payload.groups() if payload else []:
                    if name:
                        self.tables[name] = self.tables[title]
            elif title and line.startswith("|"):
                cells = re.split(r"(?<!\\)\|", line)[1:-1]
                self.tables[title].append([c.strip().replace("`", "") for c in cells])
            elif title and line and self.tables[title]:
                title = None

    def rows(self, title):
        return self.tables[title][2:]  # without the heading


def type_text(kind):
    """A type in the words of the specification, None: not compared"""
    if isinstance(kind, str):
        return kind
    if isinstance(kind, layouts.Data) and kind.count == 8:
        return "u8[8]"
    if isinstance(kind, (layouts.Data, layouts.Text)):
        unit = "bytes" if isinstance(kind, layouts.Data) else "characters"
        if kind.count:
            return "%s %s" % (kind.count, unit)
        return "%d to %d %s" % (kind.min, kind.max, unit)
    if isinstance(kind, layouts.Array):
        if isinstance(kind.elem, str):
            return "%s × %s" % (kind.count, kind.elem)
        if kind.elem[0][0] == "protocol":  # ST_SLOW, has a table of its own
            return "%s × 22 bytes" % kind.count
        return "%s × {%s}" % (kind.count, ", ".join("%s %s" % f[:2] for f in kind.elem))
    return None


def spec_rows(fields):
    """The fields as the specification lists them: (name, type, values)"""
    result = []
    for name, kind, *values in fields:
        if name == "rt":  # HELLO
            result += spec_rows(kind.cases[2])
        elif name == "scripts":  # LUAMIX_OUT
            result += spec_rows(kind.blocks[0])
        elif name == "items":  # ST_TELEM
            result += spec_rows(kind.fields)
        elif name != "tail":
            result.append((name, type_text(kind), values[0] if values else None))
    return result


def field(message, name):
    """A field of the newest version"""
    return next(f for f in BY_NAME[message].fields if f[0] == name)


class SpecTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.spec = Spec()

    def names(self, title):
        return {int(r[0], 0): r[1] for r in self.spec.rows(title)}

    def compare_values(self, name, values, text):
        """Compares with a text like "0: radio, 1: model" or "bit 0: throttle" """
        if not isinstance(values, dict):
            return
        bits = "bit " if isinstance(values, layouts.Bits) else ""
        found = re.findall(bits + r"(\d+): ([^,;()]+)", text)
        if found:
            self.assertEqual(values, {int(k): v.strip() for k, v in found}, name)
        else:
            self.assertRegex(text, "Table|kind|type of the tail", name)

    def compare_fields(self, fields, rows):
        ours = spec_rows(fields)
        self.assertEqual([f[0] for f in ours], [r[1] for r in rows])
        for (name, kind, values), row in zip(ours, rows):
            if kind is not None:
                self.assertEqual(kind, row[2], name)
            if name != "cmdId":
                self.compare_values(name, values, row[3])
        self.compare_limits(fields, {r[1]: r[3] for r in rows})

    def compare_limits(self, fields, texts):
        """Compares the limit of each array with a text like "at most 8" """
        for _, kind, *_ in fields:
            if isinstance(kind, layouts.Array) and isinstance(kind.count, str):
                limit = re.search(r"at most (\d+)", texts[kind.count])
                self.assertEqual(kind.max, int(limit.group(1)))

    def compare_arguments(self, fields, text):
        """Compares with a text like "op u8 (0: reset, 1: set), idx u8" """
        found = re.findall(r"(\w+) ([ui]\d+|\d+ to \d+ characters)(?: \(([^)]*)\))?", text)
        ours = spec_rows(fields)
        self.assertEqual([f[:2] for f in ours], [f[:2] for f in found])
        for (name, _, values), (_, _, words) in zip(ours, found):
            if name != "mask":
                self.compare_values(name, values, words)

    def test_layout_version(self):
        found = re.search(r"layout version of the present document is (\d+)", self.spec.text)
        self.assertEqual(int(found.group(1)), max(layouts.VERSIONS))

    def test_catalogue(self):
        rows = {int(r[0], 0): tuple(r[1:4]) for r in self.spec.rows("10.9-1")}
        ours = {k: (m.name, str(m.channel), m.direction) for k, m in NEWEST.items()}
        self.assertEqual(ours, rows)

    def test_payloads(self):
        for message in NEWEST.values():
            with self.subTest(message.name):
                if message.fields:
                    self.compare_fields(message.fields, self.spec.rows(message.name))
                else:
                    self.assertNotIn(message.name, self.spec.tables)
        self.compare_fields(field("ST_SLOW", "modules")[1].elem, self.spec.rows("10.10.33-2"))

    def test_commands(self):
        rows = self.spec.rows("10.10.17-2")
        frozen = {1: "REBOOT", 2: "CONFIRM_CANCEL"}
        names = field("CMD", "cmdId")[2]
        cases = field("CMD", "arguments")[1].cases
        self.assertEqual(names, {**frozen, **{int(r[0], 0): r[1] for r in rows}})
        for row in rows:
            with self.subTest(row[1]):
                self.compare_arguments(cases[int(row[0], 0)], row[2])

    def test_play_kinds(self):
        rows = self.spec.rows("10.10.36-2")
        cases = field("EV_PLAY", "body")[1].cases
        self.assertEqual(list(cases), [int(r[0]) for r in rows])
        for row in rows:
            with self.subTest(row[1]):
                self.compare_arguments(cases[int(row[0])], row[2])

    def test_value_tables(self):
        self.assertEqual(field("CMD_RESULT", "status")[2], self.names("10.10.18-2"))
        self.assertEqual(field("EV_CONFIRM_DONE", "result")[2], self.names("10.10.18-2"))
        self.assertEqual(field("FW_STATUS", "code")[2], self.names("10.10.30-2"))
        operations = {k: v.split(" (")[0] for k, v in self.names("10.10.13-2").items()}
        for message in ("EV_CONFIRM_REQ", "EV_CONFIRM_DONE"):
            self.assertEqual(field(message, "op")[2], operations)
        owned = self.names("10.10.20-2")
        for message in ("EV_OWNED", "OWNED_WRITE"):
            self.assertEqual(field(message, "entries")[1].elem[0][2], owned)
        newer = {k | 0x80: v + " (rtNewer)" for k, v in owned.items()}
        self.assertEqual(field("OWNED_DUMP", "entries")[1].elem[0][2], {**owned, **newer})

    def test_telemetry_tails(self):
        item = {f[0]: f for f in field("ST_TELEM", "items")[1].fields}
        rows = self.spec.rows("10.10.8-2")
        self.assertEqual(item["kind"][2], {int(r[0]): r[1] for r in rows})
        cases = item["tail"][1].cases
        self.assertEqual(list(cases), [int(r[0]) for r in rows])
        for row in rows:
            with self.subTest(row[1]):
                fields = cases[int(row[0])]
                # "year u16; month, day u8": the type applies to all names before it
                found = []
                for names, kind in re.findall(r"((?:\w+, )*\w+) ([ui]\d+)\b", row[2]):
                    found += [(name, kind) for name in names.split(", ")]
                self.assertEqual([f[:2] for f in fields if isinstance(f[1], str)], found)
                for f in fields:
                    if not isinstance(f[1], str):
                        self.assertIn(", " + type_text(f[1]), row[2])
                        limit = re.search(r"at most (\d+)", row[2]).group(1)
                        self.assertEqual(f[1].max, int(limit))
                if not fields:
                    self.assertEqual(row[2], "none")

    def test_blocks(self):
        blocks = field("LUAMIX_OUT", "scripts")[1].blocks
        last = re.match(r"bits 0 to (\d+): script contained;", self.spec.rows("LUAMIX_OUT")[0][3])
        self.assertEqual(len(blocks), int(last.group(1)) + 1)
        limits = {r[1]: r[3] for r in self.spec.rows("LUAMIX_OUT")}
        for block in blocks:
            self.compare_limits(block, limits)

        found = re.findall(
            r"(\d+) (?:values of )?(\w+)(?: inputs)? for bit (\d+)",
            self.spec.text.replace("`", ""),
        )
        ours = [
            (str(kind.count), name, str(bit))
            for bit, [(name, kind)] in enumerate(field("ST_SUB", "values")[1].blocks)
        ]
        self.assertEqual(ours, found)
        total = sum(int(f[0]) for f in found)
        self.assertEqual(self.spec.rows("ST_SUB")[1][2], "0 to %d × i16" % total)
        for [(_, kind)] in field("ST_SUB", "values")[1].blocks:
            self.assertEqual(kind.elem, "i16")

    def test_arguments_of_other_tables(self):
        cases = field("CMD", "arguments")[1].cases
        text = self.spec.rows("CMD")[2][3]
        reboot = re.match(r"REBOOT: (.*); CONFIRM_CANCEL: none;", text)
        self.compare_arguments(cases[1], reboot.group(1))
        self.assertEqual(cases[2], [])
        # It refers to the bits of another message
        extra = re.search(r"bits 0 to 2 as in Table 10.10.34-1, bit 3: (\w+);",
                          self.spec.rows("10.10.17-2")[-1][2])
        self.assertEqual(cases[0x20][0][2], {**field("ST_SUB", "mask")[2], 3: extra.group(1)})


class DecoderTest(unittest.TestCase):
    def setUp(self):
        self.line = decoder.LineDecoder(NEWEST)

    def fields(self, name, payload):
        result = self.line.decode(frame(name, payload, ack=0))
        self.assertEqual(result.message, name)
        self.assertNotIn("layout", result.note)
        return result.fields

    def test_golden_frames(self):
        seen = {}
        for name, wire in golden_frames():
            result = decoder.LineDecoder(NEWEST).decode(wire[1:-1])
            self.assertTrue(name.startswith(result.message), name)
            self.assertEqual(result.note, "", name)
            seen[name] = result
        hello = seen["HELLO_RT"]
        self.assertEqual(
            hello.fields,
            "role=RT, buildId=0102030405060708, debugBuild=1, bootId=0x11223344, "
            "peerBootId=0x55667788, boardId=0x99AA, resetCause=0x03, imageValid=1, "
            "entry=application",
        )
        self.assertEqual((hello.direction, hello.seq, hello.ack), ("RT to UI", None, None))
        heartbeat = seen["UI_HEARTBEAT"]
        self.assertEqual(
            heartbeat.fields,
            "uiState=running, luaState=running | reloading, uiLoopCounter=305419896",
        )
        self.assertEqual((heartbeat.direction, heartbeat.ack), ("UI to RT", 0x43))
        reboot = seen["CMD_REBOOT"]
        self.assertEqual(reboot.fields, "cmdId=REBOOT, token=90, target=loader")
        self.assertEqual(reboot.seq, 0x21)
        self.assertIn("GVar (rtNewer)", seen["OWNED_DUMP"].fields)

    def test_variable_payloads(self):
        self.assertEqual(
            self.fields("LUAMIX_OUT", struct.pack("<HBBhBB", 0b101, 0, 1, -5, 255, 0)),
            "mask=0x0005, 0: {state=OK, n=1, out=[-5]}, 2: {state=has not run yet, n=0, out=[]}",
        )
        self.assertEqual(
            self.fields("ST_SUB", bytes([4]) + struct.pack("<16h", *range(16))),
            "mask=trainer inputs, 2: {trainer=[%s]}" % ", ".join(map(str, range(16))),
        )
        item = struct.pack("<BBbiii", 7, 1, -1, 2, 3, 4) + struct.pack("<BH", 1, 0x8064)
        text = struct.pack("<BBbiii", 8, 4, 0, 0, 0, 0) + b"\x02OK"
        self.assertEqual(
            self.fields("ST_TELEM", item + text),
            "items={idx=7, kind=cells, timeout=-1, value=2, min=3, max=4, n=1, cells=[0x8064]}, "
            "{idx=8, kind=text, timeout=0, value=0, min=0, max=0, len=2, text=\"OK\"}",
        )
        self.assertEqual(
            self.fields("EV_PLAY", b"\x00\x01\x00hello"),
            'kind=file, playId=1, background=0, name="hello"',
        )

    def test_long_frame(self):
        data = bytes(range(1, 241))
        self.assertEqual(self.fields("PASSTHRU_DATA", data), "data=" + data.hex())

    def test_limits(self):
        for payload in (b"\0\1\0", b"\0\1\0" + b"x" * 9):
            result = self.line.decode(frame("EV_PLAY", payload))
            self.assertIn("layout version", result.note)
        item = struct.pack("<BBbiii", 7, 1, 0, 0, 0, 0)
        for name, payload in (
            ("ST_INPUTS", bytes([21]) + bytes(4 * 21 + 16)),
            ("ST_TELEM", item + bytes([9]) + bytes(18)),
            ("LUAMIX_OUT", bytes([1, 0, 0, 7]) + bytes(14)),
            ("OWNED_WRITE", bytes([0, 0, 0, 0, 17]) + b"\1\0\0\0\0\0" * 17),
        ):
            result = self.line.decode(frame(name, payload))
            self.assertIn("elements, does the layout version", result.note, name)

    def test_direction(self):
        hello = struct.pack("<B8sBII", 1, b"", 0, 1, 0)
        self.assertEqual(self.line.decode(frame("ACK")).direction, "")
        self.assertEqual(self.line.decode(frame("HELLO", hello)).direction, "UI to RT")
        result = self.line.decode(frame("STATE_MIN", bytes(5)))
        self.assertEqual((result.direction, result.note), ("UI to RT", "wrong direction"))
        result = self.line.decode(frame("ACK"))
        self.assertEqual((result.direction, result.note), ("UI to RT", ""))

    def test_other_layout(self):
        for payload in (b"\x01", b"\x01\x02\x03\x04\x05\x06"):
            result = self.line.decode(frame("STATE_MIN", payload))
            self.assertIn("layout version", result.note)
            self.assertEqual(result.fields, payload.hex())
        del_type = {k: v for k, v in NEWEST.items() if v.name != "PING"}
        result = decoder.LineDecoder(del_type).decode(frame("PING", b"\0\0\0\0"))
        self.assertEqual(result.message, "type 0x03")
        self.assertIn("layout version", result.note)

    def test_sequence_numbers(self):
        def note(seq):
            return self.line.decode(frame("FW_END", seq=seq)).note

        def hello(boot_id, peer_boot_id=1):
            payload = struct.pack("<B8sBII", 1, b"", 0, boot_id, peer_boot_id)
            self.line.decode(frame("HELLO", payload))

        note(56)
        hello(0x100)  # the recording has started in the session before
        self.assertEqual(note(0), "")
        hello(0x100)
        self.assertEqual(note(1), "")
        hello(0x101)
        self.assertEqual(note(0), "")
        self.assertEqual(note(244), "sequence number 1 expected")
        self.assertEqual(note(254), "sequence number 245 expected")
        self.assertEqual(note(255), "")
        self.assertEqual(note(0), "")
        self.assertEqual(note(255), "repeated")
        self.assertEqual(note(3), "sequence number 1 expected")
        self.assertEqual(note(4), "")
        hello(0x101)
        self.assertEqual(note(5), "")
        hello(0x102)
        self.assertEqual(note(0), "")
        note(1)
        hello(0x102, 0)  # restart of the side
        self.assertEqual(note(0), "")

    def test_reserved_bits(self):
        self.line.decode(frame("FW_END", seq=5))
        body = bytes([0x82, 6, 0xFF, 0xC2])
        with self.assertRaises(decoder.DecodeError):
            self.line.decode(cobs_encode(body + struct.pack("<H", decoder.crc16(body))))
        self.assertEqual(self.line.decode(frame("FW_END", seq=7)).note, "")

    def test_bad_runs(self):
        good = frame("ACK")
        wrong_crc = good[:-1] + bytes([good[-1] ^ 1 or 3])
        for run in (wrong_crc, b"\x01", b"\x05\x01", b"\x01" * 248):
            with self.assertRaises(decoder.DecodeError):
                self.line.decode(run)


class AnalyzerTest(unittest.TestCase):
    def run_bytes(self, analyzer, data, errors=()):
        result = []
        for i, byte in enumerate(data):
            values = {"data": bytes([byte])}
            if i in errors:
                values["error"] = "framing"
            out = analyzer.decode(FakeAnalyzerFrame("data", i, i + 1, values))
            if out:
                result.append(out)
        return result

    def test_stream(self):
        good = b"\0" + frame("PING", b"\1\0\0\0", ack=3) + b"\0"
        # The recording starts within a frame
        out = self.run_bytes(RtifAnalyzer(), good[4:] + good + good)
        self.assertEqual([o.type for o in out], ["message", "message"])
        self.assertEqual(out[0].data["message"], "PING")
        self.assertEqual(out[0].data["fields"], "t=1")
        self.assertEqual(out[0].data["ack"], 3)
        self.assertEqual((out[0].start_time, out[0].end_time), (len(good) - 3, 2 * len(good) - 5))

    def test_errors(self):
        good = b"\0" + frame("ACK") + b"\0"
        out = self.run_bytes(RtifAnalyzer(), good * 3, errors=[len(good) + 2])
        self.assertEqual([o.type for o in out], ["message", "error", "message"])
        self.assertIn("framing", out[1].data["note"])
        # An error in the delimiter after a frame, and in one without a frame
        end = 2 * len(good) - 1
        for position in (end, end + 1):
            out = self.run_bytes(RtifAnalyzer(), good * 3, errors=[position])
            errors = [o for o in out if o.type == "error"]
            self.assertEqual(len(errors), 1)
            self.assertEqual(errors[0].end_time, position + 1)
        out = self.run_bytes(RtifAnalyzer(), b"\0" + b"\1" * 5000 + good)
        self.assertEqual([o.type for o in out], ["error", "message"])


if __name__ == "__main__":
    unittest.main()
