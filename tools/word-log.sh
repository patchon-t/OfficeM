#!/usr/bin/env bash
# word-log.sh: เก็บ log ของ Word ใน sandbox เดียวกับ launcher
#
#   tools/word-log.sh             เปิด Word และเก็บ log จนกว่า Word จะปิด
#   tools/word-log.sh --hooks     เหมือนกัน แต่บันทึกการแก้โค้ดในหน่วยความจำด้วย (หาบั๊ก App-V)
#   tools/word-log.sh --quiet     บันทึกน้อยที่สุด ใกล้การใช้งานจริงที่สุด
#   tools/word-log.sh --csi       บันทึกการเรียก API จาก csi.dll (ตั้ง RelayFromInclude ก่อน ดู docs/csi-crash.md)
#   tools/word-log.sh --hang      ตอน Word ค้าง: เก็บ backtrace ทุกเธรด ก่อนกดปิดหน้าต่าง
#
# ใช้คำสั่งและ environment เดียวกับ bottles-cli ของ launcher เปลี่ยนเฉพาะ WINEDEBUG
# Bottles 67.12 ไม่รับ WINEDEBUG จากข้างนอก เพราะ bottle ตั้ง Limit_System_Environment ไว้และค่านี้ไม่อยู่ใน
# รายการที่อนุญาต แล้วจึงใส่ fixme-all เอง สคริปต์นี้เปลี่ยนค่าตอนที่ Bottles เรียก Wine ไม่แก้ bottle.yml
#
# log อยู่ใน ~/office-logs อาจมีอีเมล ชื่อไฟล์ และ token ห้ามส่งหรือ commit ส่งได้เฉพาะไฟล์สรุปหลังอ่านแล้ว
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
launcher=${LAUNCHER:-$here/openWithOffice}
dir=${OFFICE_LOGS:-$HOME/office-logs}
program="Microsoft Word"
bottle=office
max_mb=600

# อย่าใช้ -all: Wine จะไม่เปิด winedbg แล้วโปรแกรมที่รายงานว่าค้างจะถูกปิดทันที
base=fixme-all,+timestamp,+pid,+tid
mode=${1:-}
case "$mode" in
  '') channels=$base,+seh,+loaddll ;;
  --hooks) channels=$base,+seh,+loaddll,+virtual ;;
  --quiet) channels=$base ;;
  --csi) channels=$base,+seh,+loaddll,+relay ;;
  --hang) channels= ;;
  *) sed -n '2,10p' "$0" >&2; exit 2 ;;
esac
[ -x "$launcher" ] || { echo "ไม่พบ $launcher (อยู่ใน branch personal-plan)" >&2; exit 1; }
umask 077
mkdir -p "$dir"
stamp=$(date +%Y%m%d-%H%M%S)

if [ "$mode" = --hang ]; then
  out=$dir/word-hang-$stamp.txt
  # shellcheck disable=SC2016  # ตัวแปรเหล่านี้ขยายใน sandbox
  OFFICE_TEST='
    for p in /proc/[0-9]*; do
      case "$(tr "\0" " " < "$p/cmdline" 2>/dev/null)" in *WINWORD.EXE*) ;; *) continue ;; esac
      wine=$(tr "\0" "\n" < "$p/environ" 2>/dev/null | sed -n "s/^WINE=//p")
      [ -x "$wine" ] && break
      wine=
    done
    [ -n "$wine" ] || { echo "ไม่พบ Word ที่เปิดอยู่"; exit 1; }
    exec python3 -I -c "
import os, re, subprocess, sys
env = dict(e.split(b\"=\", 1) for e in open(sys.argv[1] + \"/environ\", \"rb\").read().split(b\"\0\") if b\"=\" in e)
env[b\"WINEDEBUG\"] = b\"-all\"
def dbg(*args, limit=60):
    done = subprocess.run([sys.argv[2], \"winedbg\", *args], env=env, stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=limit)
    return done.stdout.decode(errors=\"replace\").replace(\"\r\", \"\")
word = re.search(r\"^\W*([0-9a-f]+) .*WINWORD\.EXE\", dbg(\"--command\", \"info process\"), re.M | re.I)
if not word: sys.exit(\"winedbg ไม่พบ Word\")
tids, inside = [], False
for line in dbg(\"--command\", \"info thread\").splitlines():
    if re.match(r\"[0-9a-f]{8} \", line): inside = int(line[:8], 16) == int(word[1], 16)
    elif inside and re.match(r\"\s+[0-9a-f]+ \", line): tids.append(line.split()[0])
path = \"/tmp/word-hang.cmd\"
open(path, \"w\").write(\"\".join(\"echo thread %s\nbt 0x%s\n\" % (t, t) for t in tids) + \"detach\nquit\n\")
print(len(tids), \"threads\")
print(dbg(\"--file\", \"Z:\" + path.replace(\"/\", chr(92)), \"0x\" + word[1], limit=240))
" "$p" "$wine"' "$launcher" word 2>&1 | tee "$out" | grep -E 'threads$|ไม่พบ' || true
  echo "backtrace: $out"
  exit 0
fi

log=$dir/word-$stamp.log
echo "เปิด Word แล้วเก็บ log ที่ $log (สูงสุด $max_mb MB) ปิด Word ตามปกติเมื่อเสร็จ"
echo "ถ้าค้าง อย่าเพิ่งกดปิดหน้าต่าง ให้เปิด Terminal อีกอันแล้วรัน tools/word-log.sh --hang"
# runner ปล่อย log ทาง stderr; ตัด log ที่เกินทิ้งแต่ยังอ่านต่อ เพื่อไม่ให้ Word ค้างเพราะ pipe เต็ม
OFFICE_TEST="exec python3 -c '
import os, runpy, shutil, subprocess, sys
real = subprocess.Popen
class Popen(real):
    def __init__(self, *args, **kwargs):
        env = kwargs.get(\"env\")
        if env and env.get(\"WINEDEBUG\") in (\"fixme-all\", \"+fixme-all\"):
            kwargs[\"env\"] = {**env, \"WINEDEBUG\": \"$channels\"}
        super().__init__(*args, **kwargs)
subprocess.Popen = Popen
cli = shutil.which(\"bottles-cli\")
sys.argv = [cli, \"run\", \"-p\", \"$program\", \"-b\", \"$bottle\"]
sys.path[0] = os.path.dirname(cli)
runpy.run_path(cli, run_name=\"__main__\")
'" "$launcher" word 2>&1 | { head -c "${max_mb}M" > "$log"; cat > /dev/null; } || true

grep -qE '^[0-9]+\.[0-9]+:[0-9a-f]{4}:' "$log" ||
  echo "เตือน: ไม่มีเวลาและเลข process ใน log แปลว่า WINEDEBUG ไม่ถูกใช้" >&2
if grep -aq 'safe mode' "$log"; then
  echo "Word ถามเรื่อง Safe Mode รอบนี้: จดไว้ว่าตอบอะไร"
fi
python3 -I "$here/crash-summary.py" "$log" > "${log%.log}-summary.txt" || true
echo "สรุป: ${log%.log}-summary.txt (อ่านก่อนส่งต่อ)"
