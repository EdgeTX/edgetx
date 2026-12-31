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

"""Logic 2 extension: messages of the RT/UI link of a split EdgeTX radio.

Input is the analyzer "Async Serial". See README.md.
"""

from saleae.analyzers import AnalyzerFrame, ChoicesSetting, HighLevelAnalyzer

from rtif_decoder import MAX_RUN, DecodeError, LineDecoder
from rtif_layouts import VERSIONS

NEWEST = "Newest"


class RtifAnalyzer(HighLevelAnalyzer):
    layout_version = ChoicesSetting(
        [NEWEST] + [str(v) for v in sorted(VERSIONS)], label="Layout version"
    )

    result_types = {
        "message": {"format": "{{data.message}} {{data.fields}}"},
        "note": {"format": "{{data.message}} ({{data.note}}) {{data.fields}}"},
        "error": {"format": "Error: {{data.note}}"},
    }

    def __init__(self):
        version = self.layout_version
        if version not in [str(v) for v in VERSIONS]:
            version = max(VERSIONS)
        self.line = LineDecoder(VERSIONS[int(version)])
        self.synchronised = False  # the recording can start within a frame
        self._clear()

    def _clear(self):
        self.run = bytearray()
        self.serial_error = None
        self.start = None
        self.end = None

    def decode(self, frame):
        if frame.type != "data":
            return None
        byte = frame.data["data"][0]
        if "error" in frame.data:
            self.serial_error = str(frame.data["error"])
        if byte or "error" in frame.data:
            if self.start is None:
                self.start = frame.start_time
            self.end = frame.end_time
        if byte == 0:
            result = self._finish() if self.run or self.serial_error else None
            self.synchronised = True
            self._clear()
            return result
        if len(self.run) <= MAX_RUN:
            self.run.append(byte)
        return None

    def _finish(self):
        try:
            if self.serial_error:
                raise DecodeError("serial error: " + self.serial_error)
            result = self.line.decode(bytes(self.run))
        except DecodeError as e:
            if not self.synchronised:
                return None
            data = {"message": "", "note": str(e), "fields": bytes(self.run).hex()}
            return AnalyzerFrame("error", self.start, self.end, data)
        data = {
            "message": result.message,
            "direction": result.direction,
            "channel": result.channel,
            "fields": result.fields,
            "note": result.note,
        }
        if result.seq is not None:
            data["seq"] = result.seq
        if result.ack is not None:
            data["ack"] = result.ack
        return AnalyzerFrame("note" if result.note else "message", self.start, self.end, data)
