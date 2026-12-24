#!/usr/bin/env python3
"""สรุป log ของ Wine รอบแครช โดยตัดข้อความส่วนตัวออก

    tools/crash-summary.py LOG [--lines 60] [--module csi]

log ต้องเก็บด้วย WINEDEBUG=+timestamp,+pid,+tid,+seh,+loaddll,+relay
และจำกัด relay ไว้ที่ csi.dll ก่อน (วิธีตั้งอยู่ใน docs/csi-crash.md)

แสดงการเรียก API ล่าสุดบนเธรดที่แครช การเรียกที่คืน 0 หรือ error และฟังก์ชันที่ Wine ไม่มี
ข้อความในเครื่องหมายคำพูด (ยกเว้นชื่อคลาส Windows.* และชื่อ DLL) พาธ และ URL ถูกแทนด้วย <...> เพราะ log อาจมีอีเมล ชื่อไฟล์ และ token
อ่านผลก่อนส่งต่อทุกครั้ง และอย่าส่ง log ต้นฉบับให้ใคร
"""
import argparse
import collections
import re
import sys

PREFIX = re.compile(r"^(?:\d+\.\d+:)?((?:[0-9a-f]{4,8}:){1,2})")
FATAL = re.compile(r"code=c0000005\b.*addr=(\S+)")
RETURN = re.compile(r"Ret\s+(\S+?)\(\) retval=([0-9a-f]+)")
GAP = re.compile(r"unimplemented|No implementation for|not found in|could not load|"
                 r"failed to load|\bstub\b|:fixme:|:err:", re.I)
LOADED = re.compile(r'Loaded L"([^"]*)" at ([0-9A-Fa-f]+)')
QUOTED = re.compile(r'L?"(?:[^"\\]|\\.)*"(?:\.\.\.)?')
# ชื่อคลาส WinRT ของ Windows และชื่อ DLL ล้วน ๆ ไม่ใช่ข้อมูลส่วนตัวและจำเป็นต่อการหาสาเหตุ
SAFE = re.compile(r'L?"(?:Windows\.[A-Za-z0-9.]{1,100}|[A-Za-z0-9_-]{1,40}\.dll)"$')
SECRETS = (
    (re.compile(r"\b[a-z][a-z0-9+.-]*://\S+", re.I), "<url>"),
    (re.compile(r"[\w.+-]+@[\w-]+\.[\w.-]+"), "<email>"),
    (re.compile(r"\b[A-Za-z]:\\\S*"), "<path>"),
    (re.compile(r"/(?:home|run/user|var)/\S+"), "<path>"),
    (re.compile(r"\b[A-Za-z0-9_\-.]{40,}\b"), "<long>"),
)


def redact(line: str) -> str:
    line = QUOTED.sub(lambda m: m.group() if SAFE.match(m.group()) else '"<text>"', line)
    for pattern, text in SECRETS:
        line = pattern.sub(text, line)
    return line.rstrip()


def main() -> int:
    ap = argparse.ArgumentParser(description="summarise a Wine crash log without private text")
    ap.add_argument("log")
    ap.add_argument("--lines", type=int, default=60)
    ap.add_argument("--module", default="csi")
    args = ap.parse_args()

    threads = collections.defaultdict(lambda: collections.deque(maxlen=args.lines))
    failed = collections.defaultdict(lambda: collections.deque(maxlen=args.lines))
    gaps, crashes, bases = collections.Counter(), [], {}
    following = collections.Counter()

    with open(args.log, encoding="utf-8", errors="replace") as log:
        for line in log:
            match = PREFIX.match(line)
            thread = match.group(1) if match else ""
            loaded = LOADED.search(line)
            if loaded:
                name = re.split(r"[\\/]", loaded.group(1))[-1].lower()
                bases.setdefault((thread.split(":")[0], int(loaded.group(2), 16)), name)
            if following[thread]:      # info[] และ register ที่ตามหลัง exception
                following[thread] -= 1
                if "seh:" in line:
                    crashes[-1][3].append(redact(line))
            fatal = FATAL.search(line)
            if fatal and "dispatch_exception" in line:
                crashes.append((thread, fatal.group(1), list(threads[thread]), [],
                                list(failed[thread]), dict(bases)))
                following[thread] = 12
            threads[thread].append(redact(line))
            ret = RETURN.search(line)
            if ret:
                value = int(ret.group(2), 16)
                low = value & 0xffffffff
                if value == 0 or low >= 0x80000000 and value >> 32 in (0, 0xffffffff):
                    failed[thread].append(redact(line))
            elif GAP.search(line):
                gaps[redact(PREFIX.sub("", line))] += 1

    def where(process: str, address: str, known: dict) -> str:
        value = int(address, 16)
        below = [(base, name) for (pid, base), name in known.items() if pid == process and base <= value]
        if not below:
            return address
        base, name = max(below)
        return f"{name}+0x{value - base:x}"

    located = [(crash, where(crash[0].split(":")[0], crash[1], crash[5])) for crash in crashes]
    wanted = [item for item in located if item[1].startswith(args.module)]
    print(f"access violation ทั้งหมด {len(crashes)} ครั้ง อยู่ใน {args.module} {len(wanted)} ครั้ง")
    for place, count in collections.Counter(place for _, place in located).most_common(15):
        print(f"  {count:5} {place}")
    chosen = (wanted or located)[-1:]
    for (thread, _, before, after, fails, _), place in chosen:
        print(f"\n== {place} thread {thread.rstrip(':')}")
        print("\n".join(after))
        print("\n-- การเรียกที่คืน 0 หรือ error ล่าสุดบนเธรดนี้")
        print("\n".join(fails))
        print("\n-- log ล่าสุดบนเธรดนี้")
        print("\n".join(before))
    print("\n== สิ่งที่ Wine บอกว่าไม่มีหรือไม่ครบ")
    for text, count in gaps.most_common(60):
        print(f"{count:5} {text}")
    return 0 if crashes else 1


if __name__ == "__main__":
    sys.exit(main())
