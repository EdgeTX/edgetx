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

"""Message layouts of the RT/UI link, one catalogue per layout version.

They follow clauses 10.9 and 10.10 of docs/development/rt-ui-interface-spec.md.
test_rtif.py compares the newest catalogue with the tables of that document.

To follow a change of the protocol, add a new version at the end of this file
and keep the old ones, so that old recordings can still be decoded.

A payload is a list of fields (name, type) or (name, type, values):
  type    "u8" to "u64", "i8" to "i32", or one of the classes below
  values  a dict with the names of the values, Bits() with the names of the
          bits, or HEX
"""

from collections import namedtuple

HEX = "hex"

# elem: a scalar type or a list of fields. count: a number, or the name of an
# earlier field with the value max or less
Array = namedtuple("Array", "count elem max", defaults=[None])
# Bytes up to the end of the payload, or as many as an earlier field says
Data = namedtuple("Data", "min max count", defaults=[None])
# Characters, with the same meaning of the fields
Text = namedtuple("Text", "min max count", defaults=[None])
# The fields that follow depend on the value of an earlier field
Switch = namedtuple("Switch", "key cases")
# One element of the list for each bit that is set in an earlier field
PerBit = namedtuple("PerBit", "key blocks")
# Groups of fields up to the end of the payload, at least one
Repeat = namedtuple("Repeat", "fields")

Message = namedtuple("Message", "name channel direction fields")

RT_TO_UI = "RT to UI"
UI_TO_RT = "UI to RT"
BOTH = "both"


class Bits(dict):
    """Names of bits: {bit number: name}"""


ROLE = {1: "UI", 2: "RT", 3: "RT_BOOT"}
BOOT_ENTRY = {0: "application", 1: "UPDATE_CMD", 2: "IMAGE_BAD", 3: "GUARD", 4: "COMBO"}
UI_STATE = {0: "starting", 1: "running"}
OPERATION = {
    1: "update",
    2: "reboot",
    3: "passthrough",
    4: "module bridge",
    5: "module boot mode",
}
RESULT = {
    0: "OK",
    1: "EINVAL",
    2: "EBUSY",
    3: "PRECONDITION",
    4: "CANCELLED",
    5: "UNSUPPORTED",
}
FW_CODE = {
    0: "OK",
    1: "BUSY",
    2: "BOUNDS",
    3: "CRC",
    4: "VERIFY",
    5: "BOARD",
    6: "NEED_PRESS",
    7: "USE_LOADER",
}
IMAGE = {0: "radio", 1: "model"}
SYNC_RESULT = {0: "OK", 1: "STALE", 2: "CRC", 3: "INVALID"}
TRAINER_STATE = {0: "not connected", 1: "connected", 2: "disconnected", 3: "connected again"}
SUB_VALUES = Bits({0: "anas", 1: "ex_chans", 2: "trainer inputs"})
SUBSCRIPTION = Bits({**SUB_VALUES, 3: "TUN_TELEM_RX"})

OWNED_FIELD = {1: "trim", 2: "GVar", 3: "lsState", 4: "failsafe"}
# Bit 7 is rtNewer, only in an OWNED_DUMP
DUMPED_FIELD = dict(OWNED_FIELD)
DUMPED_FIELD.update({k | 0x80: v + " (rtNewer)" for k, v in OWNED_FIELD.items()})
OWNED_VALUE = [("field", "u8", OWNED_FIELD), ("idx", "u8"), ("value", "i32")]
DUMPED_VALUE = [("field", "u8", DUMPED_FIELD), ("idx", "u8"), ("value", "i32")]

MODULE_STATUS = [
    ("protocol", "u8"),
    ("mode", "u8"),
    ("isELRS", "u8"),
    ("major", "u8"),
    ("minor", "u8"),
    ("revision", "u8"),
    ("name", Text(16, 16, 16)),
]

COMMANDS = {
    0x01: ("REBOOT", [("target", "u8", {0: "normal", 1: "loader"})]),
    0x02: ("CONFIRM_CANCEL", []),
    0x10: ("TIMER", [("op", "u8", {0: "reset", 1: "set"}), ("idx", "u8"), ("value", "i32")]),
    0x11: ("FLIGHT_RESET", []),
    0x12: (
        "RESET_GLOBAL_TIMER",
        [("type", "u8", {0: "TOTAL", 1: "ALL", 2: "SESSION", 3: "THROTTLE", 4: "THROTTLE_PCT"})],
    ),
    0x13: ("TELEM", [("op", "u8", {0: "reset all", 1: "clear one"}), ("idx", "u8")]),
    0x14: ("DISCOVER_SENSORS", [("on", "u8")]),
    0x15: (
        "TELEM_VALUE",
        [
            ("idx", "u8"),
            ("id", "u16", HEX),
            ("subId", "u8"),
            ("instance", "u8"),
            ("value", "i32"),
            ("unit", "u8"),
            ("prec", "u8"),
        ],
    ),
    0x16: ("STICKY_LS", [("idx", "u8"), ("on", "u8")]),
    0x17: ("START_RF", [("modelId", "u32", HEX), ("lua", "u8")]),
    0x18: ("SET_MODULE_MODE", [("module", "u8"), ("mode", "u8")]),
    0x19: (
        "TRIM_OP",
        [
            (
                "op",
                "u8",
                {
                    0: "copyTrimsToOffset",
                    1: "moveTrimsToOffsets",
                    2: "copySticksToOffset",
                    3: "copyMinMaxToOutputs",
                },
            ),
            ("ch", "u8"),
        ],
    ),
    0x1A: ("PREFLIGHT_CAPTURE", []),
    0x1B: ("FAILSAFE_CAPTURE", [("module", "u8")]),
    0x1C: ("RESTART_MODULE", [("module", "u8")]),
    0x1D: (
        "CALIB",
        [("step", "u8", {0: "START", 1: "SET_MIDPOINT", 2: "MOVE_STICKS", 3: "STORE"})],
    ),
    0x1E: ("BRIDGE", [("on", "u8")]),
    0x1F: ("MODULE_BOOT", [("on", "u8")]),
    0x20: ("SUBSCRIBE", [("mask", "u8", SUBSCRIPTION)]),
}

TELEM_ITEM = [
    ("idx", "u8"),
    ("kind", "u8", {0: "no tail", 1: "cells", 2: "GPS", 3: "date and time", 4: "text"}),
    ("timeout", "i8"),
    ("value", "i32"),
    ("min", "i32"),
    ("max", "i32"),
    (
        "tail",
        Switch(
            "kind",
            {
                0: [],
                1: [("n", "u8"), ("cells", Array("n", "u16", 8), HEX)],
                2: [("latitude", "i32"), ("longitude", "i32")],
                3: [
                    ("year", "u16"),
                    ("month", "u8"),
                    ("day", "u8"),
                    ("hour", "u8"),
                    ("minute", "u8"),
                    ("second", "u8"),
                ],
                4: [("len", "u8"), ("text", Text(0, 16, "len"))],
            },
        ),
    ),
]

LUA_SCRIPT = [
    ("state", "u8", {0: "OK", 255: "has not run yet"}),
    ("n", "u8"),
    ("out", Array("n", "i16", 6)),
]

PLAY = {
    0: ("file", [("playId", "u8"), ("background", "u8"), ("name", Text(1, 8))]),
    1: ("value", [("playId", "u8"), ("source", "i16"), ("value", "i32")]),
    2: ("duration", [("seconds", "i32")]),
    3: (
        "model event",
        [
            ("category", "u8", {2: "flight mode", 3: "switch", 4: "logical switch"}),
            ("index", "u8"),
            ("on", "u8"),
        ],
    ),
    4: ("trim tone", [("value", "i16")]),
    5: ("countdown", [("timer", "u8"), ("value", "i32")]),
}

HELLO = [
    ("role", "u8", ROLE),
    ("buildId", Data(8, 8, 8)),
    ("debugBuild", "u8"),
    ("bootId", "u32", HEX),
    ("peerBootId", "u32", HEX),
]
HELLO_RT = [
    ("boardId", "u16", HEX),
    ("resetCause", "u8", HEX),
    ("imageValid", "u8"),
    ("entry", "u8", BOOT_ENTRY),
]


def _names(cases):
    return {k: v[0] for k, v in cases.items()}


def _fields(cases):
    return {k: v[1] for k, v in cases.items()}


VERSION_1 = {
    0x01: Message(
        "HELLO",
        0,
        BOTH,
        HELLO + [("rt", Switch("role", {1: [], 2: HELLO_RT, 3: HELLO_RT}))],
    ),
    0x02: Message("ACK", 0, BOTH, []),
    0x03: Message("PING", 0, BOTH, [("t", "u32")]),
    0x04: Message("PONG", 0, BOTH, [("t", "u32")]),
    0x05: Message(
        "STATE_MIN",
        0,
        RT_TO_UI,
        [
            ("rfActive", "u8"),
            ("telemQuiet", "u8"),
            ("throttleOk", "u8"),
            ("vbatOk", "u8"),
            ("usbPower", "u8"),
        ],
    ),
    0x06: Message(
        "STATE_SUMMARY",
        2,
        RT_TO_UI,
        [
            ("modelId", "u32", HEX),
            ("imageCrc", "u32", HEX),
            ("radioCrc", "u32", HEX),
            ("patchSeq", "u16"),
            (
                "flags",
                "u8",
                Bits(
                    {
                        0: "NO_RADIO",
                        1: "NO_MODEL",
                    }
                ),
            ),
        ],
    ),
    0x10: Message(
        "ST_FAST",
        1,
        RT_TO_UI,
        [
            (
                "flags",
                "u8",
                Bits(
                    {
                        0: "pulses running",
                        1: "telemetry streaming",
                        2: "NO_MODEL",
                        3: "confirmation pending",
                    }
                ),
            ),
            ("flightMode", "u8"),
            ("rssi", "u8"),
            ("cfsState", "u8", HEX),
            ("lsStates", "u64", HEX),
            ("functions", Array(2, "u32"), HEX),
            ("functionSwitches", Array(2, "u64"), HEX),
            ("channels", Array(32, "i16")),
        ],
    ),
    0x11: Message(
        "ST_INPUTS",
        1,
        RT_TO_UI,
        [
            ("n", "u8"),
            ("inputs", Array("n", [("raw", "u16"), ("calibrated", "i16")], 20)),
            ("switches", "u64", HEX),
            ("keys", "u32", HEX),
            ("trims", "u32", HEX),
        ],
    ),
    0x12: Message(
        "ST_TIMERS",
        1,
        RT_TO_UI,
        [
            ("timers", Array(3, [("value", "i32"), ("state", "u8")])),
            ("sessionTimer", "u32"),
            ("timeCumThr", "u32"),
            ("timeCum16ThrP", "u32"),
        ],
    ),
    0x13: Message("ST_TELEM", 1, RT_TO_UI, [("items", Repeat(TELEM_ITEM))]),
    0x14: Message(
        "ST_SLOW",
        1,
        RT_TO_UI,
        [
            ("vbat", "u8"),
            ("modules", Array(2, MODULE_STATUS)),
            ("allowNewSensors", "u8"),
            ("trainerState", "u8", TRAINER_STATE),
            ("telemCredit", "u8"),
        ],
    ),
    0x15: Message(
        "ST_SUB",
        1,
        RT_TO_UI,
        [
            ("mask", "u8", SUB_VALUES),
            (
                "values",
                PerBit(
                    "mask",
                    [
                        [("anas", Array(32, "i16"))],
                        [("ex_chans", Array(32, "i16"))],
                        [("trainer", Array(16, "i16"))],
                    ],
                ),
            ),
        ],
    ),
    0x16: Message("TUN_TELEM_RX", 1, RT_TO_UI, [("module", "u8"), ("data", Data(1, 128))]),
    0x30: Message(
        "LUAMIX_OUT",
        1,
        UI_TO_RT,
        [("mask", "u16", HEX), ("scripts", PerBit("mask", [LUA_SCRIPT] * 9))],
    ),
    0x31: Message(
        "UI_HEARTBEAT",
        1,
        UI_TO_RT,
        [
            ("uiState", "u8", UI_STATE),
            ("luaState", "u8", Bits({0: "running", 1: "reloading"})),
            ("uiLoopCounter", "u32"),
        ],
    ),
    0x32: Message("UI_ACTIVITY", 1, UI_TO_RT, []),
    0x40: Message("EV_AUDIO", 2, RT_TO_UI, [("event", "u8")]),
    0x41: Message(
        "EV_PLAY",
        2,
        RT_TO_UI,
        [("kind", "u8", _names(PLAY)), ("body", Switch("kind", _fields(PLAY)))],
    ),
    0x42: Message("EV_HAPTIC", 2, RT_TO_UI, [("event", "u8")]),
    0x43: Message("EV_DISPLAY", 2, RT_TO_UI, [("trims", "u8", HEX)]),
    0x44: Message("EV_CONFIRM_REQ", 2, RT_TO_UI, [("op", "u8", OPERATION), ("timeoutS", "u8")]),
    0x45: Message(
        "EV_CONFIRM_DONE", 2, RT_TO_UI, [("op", "u8", OPERATION), ("result", "u8", RESULT)]
    ),
    0x46: Message("EV_POPUP", 2, RT_TO_UI, [("msgId", "u8")]),
    0x47: Message(
        "EV_OWNED",
        2,
        RT_TO_UI,
        [("modelId", "u32", HEX), ("n", "u8"), ("entries", Array("n", OWNED_VALUE, 39))],
    ),
    0x48: Message(
        "EV_CONFIG_PATCH",
        2,
        RT_TO_UI,
        [
            ("target", "u8", IMAGE),
            ("modelId", "u32", HEX),
            ("patchSeq", "u16"),
            ("offset", "u16"),
            ("len", "u8"),
            ("bytes", Data(0, 192, "len")),
        ],
    ),
    0x49: Message(
        "EV_SENSOR_CREATED",
        2,
        RT_TO_UI,
        [
            ("modelId", "u32", HEX),
            ("idx", "u8"),
            ("protocol", "u8"),
            ("id", "u16", HEX),
            ("subId", "u8"),
            ("instance", "u8"),
            ("unit", "u8"),
            ("prec", "u8"),
        ],
    ),
    0x4A: Message("EV_MODULE", 2, RT_TO_UI, [("module", "u8")]),
    0x4B: Message("EV_MULTI_LIST", 2, RT_TO_UI, [("module", "u8"), ("data", Data(1, 126))]),
    0x60: Message(
        "CMD",
        2,
        UI_TO_RT,
        [
            ("cmdId", "u8", _names(COMMANDS)),
            ("token", "u8"),
            ("arguments", Switch("cmdId", _fields(COMMANDS))),
        ],
    ),
    0x61: Message("CMD_RESULT", 2, RT_TO_UI, [("token", "u8"), ("status", "u8", RESULT)]),
    0x62: Message(
        "OWNED_WRITE",
        2,
        UI_TO_RT,
        [("modelId", "u32", HEX), ("n", "u8"), ("entries", Array("n", OWNED_VALUE, 16))],
    ),
    0x63: Message("OWNED_DUMP_REQ", 2, UI_TO_RT, []),
    0x64: Message(
        "OWNED_DUMP",
        2,
        RT_TO_UI,
        [
            ("modelId", "u32", HEX),
            ("part", "u8"),
            ("last", "u8"),
            ("n", "u8"),
            ("entries", Array("n", DUMPED_VALUE, 38)),
        ],
    ),
    0x90: Message(
        "SYNC_BEGIN",
        2,
        UI_TO_RT,
        [
            ("txn", "u16"),
            ("target", "u8", IMAGE),
            ("modelId", "u32", HEX),
            ("patchSeqSeen", "u16"),
            ("len", "u16"),
            ("crc32", "u32", HEX),
        ],
    ),
    0x91: Message(
        "SYNC_DATA", 2, UI_TO_RT, [("txn", "u16"), ("offset", "u16"), ("bytes", Data(1, 224))]
    ),
    0x92: Message("SYNC_COMMIT", 2, UI_TO_RT, [("txn", "u16")]),
    0x93: Message(
        "SYNC_ACK",
        2,
        RT_TO_UI,
        [("txn", "u16"), ("result", "u8", SYNC_RESULT), ("crc", "u32", HEX), ("badOffset", "u16")],
    ),
    0xB0: Message("TUN_TELEM_TX", 2, UI_TO_RT, [("module", "u8"), ("data", Data(1, 64))]),
    0xB1: Message(
        "PASSTHRU_OPEN", 2, UI_TO_RT, [("token", "u8"), ("port", "u8"), ("baud", "u32")]
    ),
    0xB2: Message("PASSTHRU_DATA", 2, BOTH, [("data", Data(1, 240))]),
    0xB3: Message("PASSTHRU_CLOSE", 2, UI_TO_RT, []),
    0xC0: Message("FW_BEGIN", 2, UI_TO_RT, [("size", "u32"), ("crc32", "u32", HEX)]),
    0xC1: Message("FW_DATA", 2, UI_TO_RT, [("offset", "u32"), ("bytes", Data(1, 224))]),
    0xC2: Message("FW_END", 2, UI_TO_RT, []),
    0xC3: Message("FW_STATUS", 2, RT_TO_UI, [("code", "u8", FW_CODE)]),
}

# All layout versions. A new version starts from the one before, for example:
#   VERSION_2 = dict(VERSION_1)
#   VERSION_2[0x4C] = Message("EV_NEW", 2, RT_TO_UI, [("value", "u8")])
VERSIONS = {1: VERSION_1}
