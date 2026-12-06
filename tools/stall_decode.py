#!/usr/bin/env python3
"""Decode /stall-diag.txt written by a STALL_DIAG firmware build.

usage: stall_decode.py stall-diag.txt firmware.elf

Needs arm-none-eabi-nm and arm-none-eabi-addr2line on PATH. The .elf must be
the one of the exact firmware that wrote the report (see its 'firmware:' line).
"""

import re
import struct
import subprocess
import sys

STATES = {0: "running", 1: "ready", 2: "blocked", 3: "suspended", 4: "deleted"}


class Elf:
    """Minimal ELF32 little-endian reader: section bytes by address."""

    def __init__(self, path):
        self.data = open(path, "rb").read()
        d = self.data
        if d[:4] != b"\x7fELF" or d[4] != 1 or d[5] != 1:
            raise SystemExit("not an ELF32 little-endian file: " + path)
        shoff, = struct.unpack_from("<I", d, 0x20)
        shentsize, shnum = struct.unpack_from("<HH", d, 0x2E)
        self.sections = []
        for i in range(shnum):
            off = shoff + i * shentsize
            (_, stype, flags, addr, offset, size) = struct.unpack_from(
                "<IIIIII", d, off)
            # SHT_PROGBITS with SHF_EXECINSTR
            if stype == 1 and (flags & 0x4) and addr:
                self.sections.append((addr, size, offset))

    def is_code(self, addr):
        return any(a <= addr < a + s for a, s, _ in self.sections)

    def u16(self, addr):
        for a, s, o in self.sections:
            if a <= addr and addr + 2 <= a + s:
                return struct.unpack_from("<H", self.data, o + addr - a)[0]
        return None


def is_return_address(elf, value):
    """Thumb return address: odd, in code, right after a BL or BLX."""
    if not value & 1:
        return False
    ret = value & ~1
    if not elf.is_code(ret):
        return False
    # BL imm: 32-bit, first halfword 11110xxx xxxxxxxx, second 11x1xxxx xxxxxxxx
    hw1, hw2 = elf.u16(ret - 4), elf.u16(ret - 2)
    if hw1 is not None and hw2 is not None:
        if (hw1 & 0xF800) == 0xF000 and (hw2 & 0xD000) == 0xD000:
            return True
    # BLX Rm: 16-bit 010001111 Rm 000
    if hw2 is not None and (hw2 & 0xFF87) == 0x4780:
        return True
    return False


class Symbols:
    def __init__(self, elf_path):
        out = subprocess.run(["arm-none-eabi-nm", "-n", "-S", "-C", elf_path],
                             capture_output=True, text=True, check=True).stdout
        self.syms = []
        for line in out.splitlines():
            parts = line.split(None, 3)
            if len(parts) == 4 and re.fullmatch(r"[0-9a-f]+", parts[1]):
                self.syms.append((int(parts[0], 16), int(parts[1], 16),
                                  parts[3]))

    def lookup(self, addr):
        best = None
        for a, s, name in self.syms:
            if a <= addr < a + max(s, 1):
                if best is None or s < best[1]:
                    best = (a, s, name)
        if best is None:
            return None
        off = addr - best[0]
        return best[2] + (f"+0x{off:x}" if off else "")


class Lines:
    def __init__(self, elf_path):
        self.elf_path = elf_path
        self.cache = {}

    def resolve(self, addrs):
        todo = sorted({a for a in addrs if a not in self.cache})
        if todo:
            out = subprocess.run(
                ["arm-none-eabi-addr2line", "-f", "-C", "-i", "-p", "-e",
                 self.elf_path] + [f"0x{a:x}" for a in todo],
                capture_output=True, text=True, check=True).stdout
            # with -i, inlined frames follow on lines starting with " (inlined by)"
            entries, cur = [], []
            for line in out.splitlines():
                if line.startswith(" (inlined by)") and cur:
                    cur.append(line.strip())
                else:
                    if cur:
                        entries.append(cur)
                    cur = [line.strip()]
            if cur:
                entries.append(cur)
            for a, e in zip(todo, entries):
                self.cache[a] = e
        return {a: self.cache.get(a, ["??"]) for a in addrs}


def bin_to_text(data):
    """Raw StallRecord (e.g. dumped over SWD from 0x2002F000) to the text
    report the firmware writes at boot."""
    u = lambda off, n=1: struct.unpack_from(f"<{n}I", data, off)
    (magic, version, size, reason, uptime, tmr10ms, stall_ms, window_ms,
     timer_cb, timer_cb_enter, timer_cb_last, async_fn, async_enter,
     current_task, overflow_task) = u(0, 15)
    if magic != 0x4C4C5453:
        raise SystemExit("no stall record (bad magic)")
    name = lambda off: data[off:off + 12].split(b"\0")[0].decode(errors="replace")
    out = [f"=== EdgeTX stall diagnostic v{version} ===",
           "firmware: (raw record dump)",
           "reason: " + ("timer-task-stall" if reason == 1 else "stack-overflow"),
           f"uptime_ms: {uptime}", f"tmr10ms: {tmr10ms}",
           f"stall_ms: {stall_ms}", f"window_ms: {window_ms}",
           f"timer_cb: {timer_cb:08x} enter_ms {timer_cb_enter}",
           f"timer_cb_last: {timer_cb_last:08x}",
           f"async_fn: {async_fn:08x} enter_ms {async_enter}",
           f"current_task: {current_task:08x}"]
    if reason == 2:
        out.append(f"overflow_task: {overflow_task:08x} {name(60)}")
    off = 72
    icsr, = u(off); off += 4
    iser = u(off, 3); off += 12
    ispr = u(off, 3); off += 12
    n_tasks, = u(off); off += 4
    out += [f"icsr: {icsr:08x}", "nvic_iser: " + " ".join(f"{v:08x}" for v in iser),
            "nvic_ispr: " + " ".join(f"{v:08x}" for v in ispr)]
    max_tasks = 10 if version < 3 else 8 if version < 5 else 7
    for i in range(min(n_tasks, max_tasks)):
        t = off + i * 360
        (handle, state, prio_cur, prio_base, cpu_us, stack_base, stack_end,
         stack_free, sp, state_list, event_list, exc_return) = u(t + 12, 12)
        r4_r11 = u(t + 60, 8)
        hw = u(t + 92, 8)
        frame_end, n_stack = u(t + 124, 2)
        stack = u(t + 132, 40)
        queue_addr, = u(t + 292)
        queue = u(t + 296, 16)
        out.append(f"task {name(t)} handle={handle:08x} state={state} "
                   f"prio={prio_cur}/{prio_base} cpu_us={cpu_us}")
        out.append(f"  stack={stack_base:08x}-{stack_end:08x} free_words={stack_free} "
                   f"sp={sp:08x} frame_end={frame_end:08x}")
        out.append(f"  state_list={state_list:08x} event_list={event_list:08x} "
                   f"exc_return={exc_return:08x}")
        out.append("  r0=%08x r1=%08x r2=%08x r3=%08x r12=%08x" % hw[:5])
        out.append("  lr=%08x pc=%08x xpsr=%08x" % hw[5:8])
        out.append("  r4-r11: " + " ".join(f"{v:08x}" for v in r4_r11))
        for j in range(0, min(n_stack, 40), 8):
            out.append(f"  stack@{frame_end + j * 4:08x}: " +
                       " ".join(f"{v:08x}" for v in stack[j:min(j + 8, n_stack)]))
        if queue_addr:
            for j in range(0, 16, 8):
                out.append(f"  queue@{queue_addr + j * 4:08x}: " +
                           " ".join(f"{v:08x}" for v in queue[j:j + 8]))
    if version >= 2:
        sd = 104 + max_tasks * 360
        hexs = lambda vals: " ".join(f"{v:08x}" for v in vals)
        out.append("sdio: " + hexs(u(sd, 13)))
        out.append("sd_dma: " + hexs(u(sd + 52, 6)))
        out.append("telem_usart: " + hexs(u(sd + 76, 4)))
        out.append("sd_hal: " + hexs(u(sd + 92, 5)))
        out.append("sd_counters: " + " ".join(str(v) for v in u(sd + 112, 17)))
    if version >= 3:
        m = sd + 180
        nr = 32 if version == 3 else 64
        runs, overruns, max_us, ring_next = u(m, 4)
        ring = [u(m + 16 + i * 12, 3) for i in range(nr)]
        o = m + 16 + nr * 12
        sched, p0, p1 = u(o, 3)
        tim = u(o + 12, 5)
        sync = struct.unpack_from("<IiiI", data, o + 32)
        notify, = u(o + 48)
        out.append(f"mixer: {runs} {overruns} {max_us} {ring_next} {sched} "
                   f"{p0} {p1} {notify}")
        out.append("mixer_tim: " + " ".join(f"{v:08x}" for v in tim))
        out.append("mixer_sync: " + " ".join(str(v) for v in sync))
        if version == 3:  # flags were bit 0, no calc_us
            ring = [(a, b, (c & 0xFFFF0000) | (0x8000 if c & 1 else 0))
                    for a, b, c in ring]
        for i in range(nr):
            e = ring[(ring_next + i) % nr]
            out.append("mixer_run: " + " ".join(f"{v:08x}" for v in e))
    if version >= 5:
        y = o + 52
        count, nxt = u(y, 2)
        out.append(f"sync: {count}")
        for i in range(32):
            e = u(y + 8 + ((nxt + i) % 32) * 12, 3)
            out.append("sync_upd: " + " ".join(f"{v:08x}" for v in e))
    out.append("=== end ===")
    return [l + "\n" for l in out]


def parse(path):
    reports, cur, task = [], None, None
    data = open(path, "rb").read()
    if data[:4] == struct.pack("<I", 0x4C4C5453):
        source = bin_to_text(data)
    else:
        source = data.decode(errors="replace").splitlines(True)
    for raw in source:
        line = raw.rstrip("\n")
        if line.startswith("=== EdgeTX stall diagnostic"):
            cur = {"header": {}, "tasks": []}
            reports.append(cur)
            task = None
            continue
        if cur is None or line.startswith("=== end"):
            continue
        if line.startswith("task "):
            m = re.match(r"task (.*?) (handle=.*)", line)
            if not m:
                continue
            task = {"name": m.group(1), "stack_words": [], "queue_words": []}
            task.update(dict(kv.split("=", 1) for kv in m.group(2).split()))
            cur["tasks"].append(task)
            continue
        if line.startswith("  ") and task is not None:
            s = line.strip()
            m = re.match(r"(stack|queue)@([0-9a-f]+):(.*)", s)
            if m:
                words = [int(w, 16) for w in m.group(3).split()]
                if not task[m.group(1) + "_words"]:
                    task[m.group(1) + "_addr"] = int(m.group(2), 16)
                task[m.group(1) + "_words"].extend(words)
            elif s.startswith("r4-r11:"):
                task["r4_r11"] = [int(w, 16) for w in s.split()[1:]]
            else:
                task.update(dict(kv.split("=", 1) for kv in s.split()))
            continue
        if line.startswith("sync_upd:"):
            cur.setdefault("sync_updates", []).append(
                [int(w, 16) for w in line.split()[1:]])
            continue
        if line.startswith("mixer_run:"):
            cur.setdefault("mixer_runs", []).append(
                [int(w, 16) for w in line.split()[1:]])
            continue
        if ":" in line:
            k, v = line.split(":", 1)
            cur["header"][k.strip()] = v.strip()
    return reports


SDIO_REGS = ["POWER", "CLKCR", "ARG", "CMD", "RESPCMD", "RESP1", "DTIMER",
             "DLEN", "DCTRL", "DCOUNT", "STA", "MASK", "FIFOCNT"]
SDIO_STA = ["CCRCFAIL", "DCRCFAIL", "CTIMEOUT", "DTIMEOUT", "TXUNDERR",
            "RXOVERR", "CMDREND", "CMDSENT", "DATAEND", "STBITERR", "DBCKEND",
            "CMDACT", "TXACT", "RXACT", "TXFIFOHE", "RXFIFOHF", "TXFIFOF",
            "RXFIFOF", "TXFIFOE", "RXFIFOE", "TXDAVL", "RXDAVL", "SDIOIT",
            "CEATAEND"]
SDMMC_ERRORS = ["CMD_CRC_FAIL", "DATA_CRC_FAIL", "CMD_RSP_TIMEOUT",
                "DATA_TIMEOUT", "TX_UNDERRUN", "RX_OVERRUN", "ADDR_MISALIGNED",
                "BLOCK_LEN_ERR", "ERASE_SEQ_ERR", "BAD_ERASE_PARAM",
                "WRITE_PROT_VIOLATION", "LOCK_UNLOCK_FAILED", "COM_CRC_FAILED",
                "ILLEGAL_CMD", "CARD_ECC_FAILED", "CC_ERR",
                "GENERAL_UNKNOWN_ERR", "STREAM_READ_UNDERRUN",
                "STREAM_WRITE_OVERRUN", "CID_CSD_OVERWRITE", "WP_ERASE_SKIP",
                "CARD_ECC_DISABLED", "ERASE_RESET", "AKE_SEQ_ERR",
                "INVALID_VOLTRANGE", "ADDR_OUT_OF_RANGE",
                "REQUEST_NOT_APPLICABLE", "INVALID_PARAMETER",
                "UNSUPPORTED_FEATURE", "BUSY", "DMA", "TIMEOUT"]
USART_SR = ["PE", "FE", "NF", "ORE", "IDLE", "RXNE", "TC", "TXE", "LBD", "CTS"]
HAL_SD_STATES = {0: "RESET", 1: "READY", 2: "TIMEOUT", 3: "BUSY",
                 4: "PROGRAMMING", 5: "RECEIVING", 6: "TRANSFER", 15: "ERROR"}
SD_COUNTERS = ["reads", "read_hal_err", "read_timeout", "writes",
               "write_hal_err", "write_timeout", "state_timeout",
               "state_error", "error_cb", "syncs", "read_max_ms",
               "write_max_ms", "sync_max_ms", "last_err_ms", "last_err_code",
               "last_err_where", "last_err_sector"]
SD_ERR_WHERE = {0: "-", 1: "read start", 2: "read timeout", 3: "write start",
                4: "write timeout", 5: "state timeout", 6: "state error",
                7: "error callback"}


def bits(value, names):
    return " ".join(n for i, n in enumerate(names) if value >> i & 1) or "-"


def decode_sd(h):
    if "sdio" not in h:
        return
    words = lambda k: [int(w, 16) for w in h[k].split()]
    print("-" * 78)
    print("SD card")
    r = dict(zip(SDIO_REGS, words("sdio")))
    print(f"  sdio  power {r['POWER'] & 3}  clkcr {r['CLKCR']:08x} "
          f"(div {r['CLKCR'] & 0xff}, clken {r['CLKCR'] >> 8 & 1}, "
          f"hwfc {r['CLKCR'] >> 14 & 1})")
    cmd = r["CMD"]
    print(f"        cmd CMD{cmd & 0x3f} cpsmen {cmd >> 10 & 1} arg "
          f"{r['ARG']:08x}  respcmd {r['RESPCMD']}  resp1 {r['RESP1']:08x}")
    d = r["DCTRL"]
    print(f"        dctrl dten {d & 1} dir {'read' if d & 2 else 'write'} "
          f"dmaen {d >> 3 & 1}  dlen {r['DLEN']}  dcount {r['DCOUNT']}  "
          f"fifocnt {r['FIFOCNT']}  dtimer {r['DTIMER']}")
    print(f"        sta {r['STA']:08x} {bits(r['STA'], SDIO_STA)}")
    print(f"        mask {r['MASK']:08x} {bits(r['MASK'], SDIO_STA)}")
    cr, ndtr, par, m0ar, fcr, lisr = words("sd_dma")
    s3 = lisr >> 22
    print(f"  dma   cr {cr:08x} (en {cr & 1}, ch {cr >> 25 & 7})  ndtr {ndtr}  "
          f"m0ar {m0ar:08x}  fcr {fcr:08x}  stream flags "
          f"{bits(s3, ['FE', '', 'DME', 'TE', 'HT', 'TC'])}")
    sr, cr1, cr3, brr = words("telem_usart")
    print(f"  usart sr {sr:08x} {bits(sr, USART_SR)}  cr1 {cr1:08x}  "
          f"cr3 {cr3:08x}  brr {brr:08x}")
    state, err, ctx, rs, ws = words("sd_hal")
    print(f"  hal   state {HAL_SD_STATES.get(state, state)}  error {err:08x} "
          f"{bits(err, SDMMC_ERRORS)}  context {ctx:02x}  "
          f"ReadStatus {rs}  WriteStatus {ws}")
    c = dict(zip(SD_COUNTERS, (int(w) for w in h["sd_counters"].split())))
    print("  counters " + "  ".join(f"{k} {c[k]}" for k in SD_COUNTERS[:13]))
    if c["last_err_where"]:
        print(f"  last error {SD_ERR_WHERE.get(c['last_err_where'])} at "
              f"{c['last_err_ms']} ms (uptime {h.get('uptime_ms')}), code "
              f"{c['last_err_code']:08x} {bits(c['last_err_code'], SDMMC_ERRORS)}"
              f", sector {c['last_err_sector']}")


def decode_mixer(report):
    h = report["header"]
    if "mixer" not in h:
        return
    runs, overruns, max_us, _, sched, p0, p1, notify = \
        (int(v) for v in h["mixer"].split())
    arr, cnt, sr, dier, psc = (int(v, 16) for v in h["mixer_tim"].split())
    rate, in_lag, cur_lag, last = (int(v) for v in h["mixer_sync"].split())
    print("-" * 78)
    print("Mixer")
    print(f"  runs {runs}  overruns {overruns}  max {max_us} us  "
          f"trigger pending at capture {notify}")
    print(f"  scheduler period {sched} us (internal {p0}, external {p1})  "
          f"timer ARR {arr} CNT {cnt} SR {sr:x} DIER {dier:x} PSC {psc}")
    print(f"  external sync: refresh {rate} us  input lag {in_lag} us  "
          f"current lag {cur_lag} us  last update {last} (10 ms ticks, "
          f"tmr10ms {h.get('tmr10ms')})")
    ring = report.get("mixer_runs", [])
    if not ring:
        return
    print("  last runs (oldest first; wait = idle time before the run):")
    print("       t(us)   dur  calc   wait  period  overrun")
    t0 = ring[0][0]
    for start, dw, pf in ring:
        if not start and not dw:
            continue
        print(f"    {(start - t0) & 0xFFFFFFFF:8d} {dw >> 16:5d} {pf & 0x7FFF:5d} "
              f"{dw & 0xFFFF:6d} {pf >> 16:7d}  {'yes' if pf & 0x8000 else ''}")


def decode_sync(report):
    ups = [e for e in report.get("sync_updates", []) if e[0]]
    if not ups:
        return
    print("-" * 78)
    print(f"Module sync updates (total {report['header'].get('sync')}), "
          "oldest first, t relative to the last mixer run in the ring:")
    runs = report.get("mixer_runs", [])
    ref = runs[-1][0] if runs else ups[-1][0]
    for t, rl, fl in ups:
        lag = rl & 0xFFFF
        lag = lag - 0x10000 if lag & 0x8000 else lag
        dt = ((t - ref + 0x80000000) & 0xFFFFFFFF) - 0x80000000
        print(f"    {dt / 1000:9.1f} ms  rate {rl >> 16}  lag {lag:6d} us"
              + ("  (mixer overloaded)" if fl & 1 else ""))


def hexv(t, key):
    return int(t.get(key, "0"), 16)


def describe_code(lines, addr):
    if not addr:
        return "-"
    e = lines.resolve([addr & ~1])[addr & ~1]
    return "\n        ".join(e)


def decode(report, elf, syms, lines):
    h = report["header"]
    print("=" * 78)
    for k in ("firmware", "reason", "uptime_ms", "tmr10ms", "stall_ms",
              "window_ms"):
        print(f"{k:14} {h.get(k, '')}")

    for key in ("timer_cb", "timer_cb_last", "async_fn"):
        v = h.get(key, "")
        addr = int(v.split()[0], 16) if v else 0
        extra = ""
        if key != "timer_cb_last" and addr and "enter_ms" in v:
            enter = int(v.split()[2])
            extra = f"  (running for {int(h['uptime_ms']) - enter} ms)"
        name = syms.lookup(addr & ~1) if addr else "none"
        print(f"{key:14} {name}{extra}")

    if h.get("reason") == "stack-overflow":
        print(f"{'overflow':14} {h.get('overflow_task', '')}")

    decode_sd(h)
    decode_mixer(report)
    decode_sync(report)

    window = int(h.get("window_ms", "0") or 0)
    handles = {hexv(t, "handle"): t["name"] for t in report["tasks"]}
    current = int(h.get("current_task", "0"), 16)

    for t in report["tasks"]:
        state = STATES.get(int(t.get("state", "9")), t.get("state"))
        cpu = int(t.get("cpu_us", "0"))
        cpu_s = "?" if cpu == 0xFFFFFFFF or not window else \
            f"{cpu / 10 / window:.1f}%"
        print("-" * 78)
        print(f"task {t['name']:10} {state:9} prio {t.get('prio')}  "
              f"cpu {cpu_s}  stack free {t.get('free_words')} words"
              + ("  <-- capturing (mixer)" if hexv(t, "handle") == current
                 else ""))

        ev = hexv(t, "event_list")
        if ev:
            q = t.get("queue_words", [])
            qaddr = t.get("queue_addr", ev - 36)
            what = syms.lookup(qaddr) or syms.lookup(ev) or "?"
            line = f"  waits on     {what} (list 0x{ev:08x})"
            # Queue_t: pcHead == NULL means a mutex; holder at +8
            if len(q) >= 3 and q[0] == 0:
                holder = q[2]
                line += (f"\n  mutex holder {handles.get(holder, '?')} "
                         f"(0x{holder:08x})" if holder else
                         "\n  mutex holder none")
            print(line)
        sl = hexv(t, "state_list")
        if sl:
            print(f"  state list   {syms.lookup(sl) or hex(sl)}")

        pc, lr = hexv(t, "pc"), hexv(t, "lr")
        if pc:
            print(f"  pc  {pc:08x} {describe_code(lines, pc)}")
            print(f"  lr  {lr:08x} {describe_code(lines, lr)}")
            frames = [w for w in t.get("stack_words", [])
                      if is_return_address(elf, w)]
            if frames:
                print("  backtrace (return addresses found on the stack):")
                res = lines.resolve([(w & ~1) - 2 for w in frames])
                for w in frames:
                    e = res[(w & ~1) - 2]
                    print(f"    {w:08x} " + "\n             ".join(e))


def main():
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    reports = parse(sys.argv[1])
    if not reports:
        raise SystemExit("no report found in " + sys.argv[1])
    elf = Elf(sys.argv[2])
    syms = Symbols(sys.argv[2])
    lines = Lines(sys.argv[2])
    for r in reports:
        decode(r, elf, syms, lines)


if __name__ == "__main__":
    main()
