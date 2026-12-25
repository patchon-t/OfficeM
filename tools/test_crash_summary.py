#!/usr/bin/env python3
"""เทสต์ crash-summary.py ด้วย log จำลอง: ขนาดใหญ่ บรรทัดวนซ้ำ และข้อความส่วนตัว

    python3 tools/test_crash_summary.py
"""
import subprocess
import sys
import tempfile
import time
from pathlib import Path

SCRIPT = Path(__file__).with_name("crash-summary.py")
START = r""" 99.000:0020:01f8:trace:loaddll:build_module Loaded L"C:\\windows\\system32\\winhttp.dll" at 0000000000010000: builtin
 99.500:0020:0300:trace:seh:dispatch_exception code=c0000094 (EXCEPTION_INT_DIVIDE_BY_ZERO) flags=0 addr=0000000000010010
100.000:0020:0024:trace:loaddll:build_module Loaded L"C:\\windows\\system32\\kernelbase.dll" at 00006FFFFFBE0000: builtin
100.100:0020:01f8:warn:seh:dispatch_exception backtrace: --- Exception 0xc0000005.
100.100:0020:01f8:trace:seh:dispatch_exception code=c0000005 (EXCEPTION_ACCESS_VIOLATION) flags=0 addr=0000000000000000
100.100:0020:01f8:warn:seh:virtual_unwind backtrace: 00006FFFFCB88EA6: L"AppVIsvSubsystems64.dll" + 0000000000078EA6.
101.000:0020:0024:trace:seh:dispatch_exception code=e06d7363 (EXCEPTION_WINE_CXX_EXCEPTION) flags=1 addr=00006FFFFFBED957
102.000:0020:0024:trace:seh:dispatch_exception code=e0000002 (unknown) flags=0 addr=00006FFFFFBED957
wine: Unhandled exception 0xe0000002 in thread 24 at address 00006FFFFFBED957 (thread 0024), starting debugger...
	winedbg [ [ --gdb ] [ <prog-name> [ <prog-args> ] | <num> | <file.mdmp> | --help ]
103.000:0020:0024:fixme:ole:something (L"teacher@example.com") stub
103.000:0020:0024:trace:module:open L"C:\\users\\somchai\\secret.docx" https://example.com/?token=abc
220.000:0020:0024:trace:seh:dispatch_exception code=80000101 (EXCEPTION_WINE_ASSERTION) flags=1 addr=00007B63D462AED0
"""
LOOP = """220.%03d:0020:0024:trace:seh:handle_syscall_fault code=c0000005 flags=0 addr=0x7b63d44e1a48 ip=7b63d44e1a48 tid=0024
220.%03d:0020:0024:trace:seh:handle_syscall_fault  info[0]=0000000000000001
220.%03d:0020:0024:trace:seh:handle_syscall_fault  rax=0000000000001f80 rbx=0000000000000000 rcx=00006ffffffa51d1
"""
ROUNDS = 400000


def main() -> int:
    with tempfile.TemporaryDirectory() as tmp:
        log = Path(tmp, "word.log")
        with log.open("w") as out:
            out.write(START)
            for i in range(ROUNDS):
                out.write(LOOP % ((i // 1000 % 1000,) * 3))
        begin = time.monotonic()
        run = subprocess.run([sys.executable, "-I", str(SCRIPT), str(log)], capture_output=True, text=True, timeout=600)
        seconds = time.monotonic() - begin
        size = log.stat().st_size / 1e6
    text = run.stdout
    checks = {
        "exit status": run.returncode == 0,
        "loop is counted once": f"x{ROUNDS}" in text and text.count("handle_syscall_fault code=") <= 2,
        "summary stays small": len(text.splitlines()) < 200,
        "time padded with a space": "99.500 x1       thread 0020:0300 c0000094 winhttp.dll+0x10" in text,
        "office exception with module": "e0000002 kernelbase.dll+0xd957" in text,
        "C++ exceptions are left out of the list": "e06d7363 kernelbase" not in text,
        "failed winedbg is reported": "ล้มหลัง attach" in text,
        "silence is reported": "117 วินาที" in text,
        "app-v frame is kept": 'L"AppVIsvSubsystems64.dll" + 0000000000078EA6' in text,
        "private text is removed": not any(s in text for s in ("teacher", "somchai", "secret", "token", "example.com")),
        # เผื่อเครื่องช้า 324 MB ควรใช้ราว 10 วินาที
        "fast enough": seconds < 60 * max(size / 324, 1),
    }
    for name, ok in checks.items():
        print("PASS" if ok else "FAIL", name)
    print(f"{size:.0f} MB in {seconds:.1f} s")
    if run.stderr:
        print(run.stderr)
    return 0 if all(checks.values()) else 1


if __name__ == "__main__":
    sys.exit(main())
