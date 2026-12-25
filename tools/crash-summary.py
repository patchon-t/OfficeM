#!/usr/bin/env python3
"""สรุป log ของ Wine รอบแครชหรือค้าง โดยตัดข้อความส่วนตัวออก

    tools/crash-summary.py LOG [--lines 60] [--module csi] [--gap 30]

เก็บ log ด้วย tools/office-log.sh (docs/csi-crash.md) หรือ WINEDEBUG=+timestamp,+pid,+tid,+seh,+loaddll

แสดง exception แยกตามเธรดและตำแหน่ง ผลของ winedbg ช่วงที่ log เงียบ การเรียก API ที่คืน 0 หรือ error
และสิ่งที่ Wine ไม่มี บรรทัดที่วนซ้ำบนเธรดเดียวกันถูกยุบเป็นบรรทัดเดียวพร้อมจำนวนครั้ง (xN)
ข้อความในเครื่องหมายคำพูด (ยกเว้นชื่อคลาส Windows.* และชื่อ DLL) พาธ และ URL ถูกแทนด้วย <...> เพราะ log อาจมีอีเมล ชื่อไฟล์ และ token
อ่านผลก่อนส่งต่อทุกครั้ง และอย่าส่ง log ต้นฉบับให้ใคร
"""
import argparse
import collections
import re
import sys

PREFIX = re.compile(r" *(?:(\d+\.\d+):)?((?:[0-9a-f]{4,8}:){1,2})")
EXCEPTION = re.compile(r"(?:dispatch_exception|handle_syscall_fault) code=([0-9a-f]+)\b.*?addr=(\S+)")
RETURN = re.compile(r"Ret\s+(\S+?)\(\) retval=([0-9a-f]+)")
GAP = re.compile(r"unimplemented|No implementation for|not found in|could not load|"
                 r"failed to load|\bstub\b|fixme:|err:", re.I)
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
# exception ที่โปรแกรมใช้เป็นปกติ: C++, ตั้งชื่อเธรด, ข้อความ debug และ RPC
ROUTINE = {"e06d7363", "406d1388", "40010006", "4001000a", "6ba"}
NAMES = {
    "c0000005": "access violation",
    "e0000002": "Office ยกเอง (office-bringup ระบุว่าเป็นรายงานว่าเธรดหลักค้าง)",
    "80000101": "ถูก abort (SIGABRT เช่น KWin สั่งปิดหน้าต่างที่ไม่ตอบ หรือ assert ล้ม)",
}


def redact(line: str) -> str:
    line = QUOTED.sub(lambda m: m.group() if SAFE.match(m.group()) else '"<text>"', line)
    for pattern, text in SECRETS:
        line = pattern.sub(text, line)
    return line.rstrip()


class Recent:
    """บรรทัดล่าสุดที่ไม่ซ้ำกันของเธรดหนึ่ง บรรทัดที่วนซ้ำเลื่อนมาท้ายพร้อมจำนวนครั้ง"""

    def __init__(self, size: int):
        self.size, self.seen = size, {}

    def add(self, body: str, stamp: str) -> bool:
        old = self.seen.pop(body, None)
        self.seen[body] = (old[0] + 1 if old else 1, stamp)
        if len(self.seen) > self.size:
            del self.seen[next(iter(self.seen))]
        return old is None

    def lines(self):
        return [f"{stamp} {redact(body)}" + (f"  (x{count})" if count > 1 else "")
                for body, (count, stamp) in self.seen.items()]


def main() -> int:
    ap = argparse.ArgumentParser(description="summarise a Wine crash log without private text")
    ap.add_argument("log")
    ap.add_argument("--lines", type=int, default=60)
    ap.add_argument("--module", default="csi")
    ap.add_argument("--gap", type=float, default=30, help="รายงานช่วงที่ log เงียบนานกว่านี้ (วินาที)")
    args = ap.parse_args()

    recent = collections.defaultdict(lambda: Recent(args.lines))
    failed = collections.defaultdict(lambda: Recent(args.lines))
    gaps, crashes, bases = collections.Counter(), {}, {}
    following = {}          # เธรด -> [crash, จำนวนบรรทัดที่ยังต้องเก็บ]
    silences, last_time, last_line, debugger = [], None, "", []

    with open(args.log, encoding="utf-8", errors="replace") as log:
        for line in log:
            match = PREFIX.match(line)
            if match:
                stamp, thread = match.group(1) or "", match.group(2)
                body = line[match.end():]
            else:
                stamp, thread, body = "", "", line
            if stamp:
                now = float(stamp)
                if last_time is not None and now - last_time > args.gap:
                    silences.append((last_time, now, last_line, line))
                last_time, last_line = now, line

            # register, info[] และขั้นการ unwind ของ exception ปกติมีมากจนบังบรรทัดที่มีประโยชน์
            new = "trace:seh:" not in body or "code=" in body
            new = new and "code=e06d7363" not in body and recent[thread].add(body, stamp)
            extra = following.get(thread)
            if extra:               # info[] และ register ที่ตามหลัง exception ครั้งแรก
                if "seh:" in body:
                    extra[0]["after"].append(body)
                extra[1] -= 1
                if not extra[1]:
                    del following[thread]

            if "code=" in body:
                fault = EXCEPTION.search(body)
                if fault and fault.group(1) not in ROUTINE:
                    key = (thread, *fault.groups())
                    if key in crashes:
                        crashes[key]["count"] += 1
                        crashes[key]["last"] = stamp
                    else:
                        crashes[key] = {"count": 1, "first": stamp, "last": stamp, "after": [],
                                        "before": recent[thread].lines(), "failed": failed[thread].lines(),
                                        "bases": dict(bases)}
                        following[thread] = [crashes[key], 12]
            elif 'Loaded L"' in body:
                loaded = LOADED.search(body)
                if loaded:
                    name = re.split(r"[\\/]", loaded.group(1))[-1].lower()
                    bases.setdefault((thread.split(":")[0], int(loaded.group(2), 16)), name)
            elif "retval=" in body:
                ret = RETURN.search(body)
                if ret:
                    value = int(ret.group(2), 16)
                    low = value & 0xffffffff
                    if value == 0 or low >= 0x80000000 and value >> 32 in (0, 0xffffffff):
                        failed[thread].add(body, stamp)
            elif "starting debugger" in body:
                debugger.append(redact(line))
            elif "winedbg [ [" in body:
                debugger.append("winedbg พิมพ์วิธีใช้แล้วจบ แปลว่าล้มหลัง attach และโปรแกรมที่กำลังตรวจถูกปิดไปด้วย "
                                "(แก้ในแพตช์ 0002 และ 0003)")
            elif (new or body in gaps) and GAP.search(body):
                gaps[body] += 1

    def where(process: str, address: str, known: dict) -> str:
        try:
            value = int(address, 16)
        except ValueError:          # (nil)
            return address
        below = [(base, name) for (pid, base), name in known.items() if pid == process and base <= value]
        if not below or value >> 40 != max(below)[0] >> 40:
            return address
        base, name = max(below)
        return f"{name}+0x{value - base:x}"

    located = [(key, crash, where(key[0].split(":")[0], key[2], crash["bases"])) for key, crash in crashes.items()]
    violations = [item for item in located if item[0][1] == "c0000005"]
    wanted = [item for item in violations if item[2].startswith(args.module)]
    print(f"access violation ทั้งหมด {sum(c['count'] for _, c, _ in violations)} ครั้ง "
          f"อยู่ใน {args.module} {sum(c['count'] for _, c, _ in wanted)} ครั้ง")
    print("\n== exception ตามลำดับเวลา (ไม่รวม C++ และที่ใช้เป็นปกติ)")
    for (thread, code, _), crash, place in located[:40]:
        times = f"{crash['first']}" + (f" ถึง {crash['last']}" if crash["count"] > 1 else "")
        print(f"{times:>24} x{crash['count']:<7} thread {thread.rstrip(':')} {code} {place} {NAMES.get(code, '')}".rstrip())
    if len(located) > 40:
        print(f"  และอีก {len(located) - 40} ตำแหน่ง")
    if debugger:
        print("\n== debugger")
        print("\n".join(debugger[:20]))
    if silences:
        print(f"\n== ช่วงที่ log เงียบเกิน {args.gap:g} วินาที (อาจค้างหรือแค่ว่าง ต้องดู backtrace)")
        for start, end, before, after in silences[:20]:
            print(f"{end - start:7.0f} วินาที\n    ก่อน: {redact(before)}\n    หลัง: {redact(after)}")

    fatal = [item for item in located if item[0][1] != "80000101" and "handle_syscall_fault" not in item[1]["before"][-1]]
    for (thread, code, _), crash, place in (wanted or fatal or located)[:1 if wanted else 3]:
        print(f"\n== {code} {place} thread {thread.rstrip(':')} ครั้งแรก {crash['first']}")
        print("\n".join(redact(body) for body in crash["after"]))
        print("\n-- การเรียกที่คืน 0 หรือ error ล่าสุดบนเธรดนี้")
        print("\n".join(crash["failed"]))
        print("\n-- log ล่าสุดบนเธรดนี้")
        print("\n".join(crash["before"]))
    print("\n== สิ่งที่ Wine บอกว่าไม่มีหรือไม่ครบ")
    merged = collections.Counter()
    for body, count in gaps.items():
        merged[redact(body)] += count
    for text, count in merged.most_common(60):
        print(f"{count:5} {text}")
    return 0 if crashes else 1


if __name__ == "__main__":
    sys.exit(main())
