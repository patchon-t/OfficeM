#!/usr/bin/env bash
# office-log.sh: เก็บ log ของ Office ใน sandbox เดียวกับ launcher
#
#   tools/office-log.sh word|excel|powerpoint [โหมด]
#
#   (ไม่ใส่โหมด)   เปิดโปรแกรมและเก็บ log จนกว่าโปรแกรมจะปิด
#   --hooks       เหมือนกัน แต่บันทึกการแก้โค้ดในหน่วยความจำด้วย (หาบั๊ก App-V)
#   --quiet       บันทึกน้อยที่สุด ใกล้การใช้งานจริงที่สุด
#   --csi         บันทึกการเรียก API จาก csi.dll (ตั้ง RelayFromInclude ใน registry ให้ แล้วเอาออกตอนจบ)
#   --msi         บันทึกการถามที่อยู่ไฟล์ของ Office ผ่าน msi.dll (หาบั๊ก 0x1e2634db ของ Excel)
#   --hang        ตอนค้างหรือจอดำ: เก็บ backtrace ทุกเธรด ก่อนกดปิดหน้าต่าง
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
app=${1:-}
case "$app" in
  word) program="Microsoft Word" exe=WINWORD.EXE ;;
  excel) program="Microsoft Excel" exe=EXCEL.EXE ;;
  powerpoint) program="Microsoft PowerPoint" exe=POWERPNT.EXE ;;
  *) sed -n '2,11p' "$0" >&2; exit 2 ;;
esac
bottle=office
max_mb=600

# อย่าใช้ -all: Wine จะไม่เปิด winedbg แล้วโปรแกรมที่รายงานว่าค้างจะถูกปิดทันที
base=fixme-all,+timestamp,+pid,+tid
mode=${2:-}
case "$mode" in
  '') channels=$base,+seh,+loaddll ;;
  --hooks) channels=$base,+seh,+loaddll,+virtual ;;
  --quiet) channels=$base ;;
  --csi) channels=$base,+seh,+loaddll,+relay ;;
  --msi) channels=$base,+msi,+file,+seh ;;
  --hang) channels= ;;
  *) sed -n '2,11p' "$0" >&2; exit 2 ;;
esac
[ -x "$launcher" ] || { echo "ไม่พบ $launcher (อยู่ใน branch personal-plan)" >&2; exit 1; }
umask 077
mkdir -p "$dir"
stamp=$(date +%Y%m%d-%H%M%S)

if [ "$mode" = --hang ]; then
  out=$dir/$app-hang-$stamp.txt
  # shellcheck disable=SC2016  # ตัวแปรเหล่านี้ขยายใน sandbox
  OFFICE_TEST="exe=$exe"'
    for p in /proc/[0-9]*; do
      case "$(tr "\0" " " < "$p/cmdline" 2>/dev/null)" in *"$exe"*) ;; *) continue ;; esac
      wine=$(tr "\0" "\n" < "$p/environ" 2>/dev/null | sed -n "s/^WINE=//p")
      [ -x "$wine" ] && break
      wine=
    done
    [ -n "$wine" ] || { echo "ไม่พบ $exe ที่เปิดอยู่"; exit 1; }
    exec python3 -I -c "
import os, re, subprocess, sys
env = dict(e.split(b\"=\", 1) for e in open(sys.argv[1] + \"/environ\", \"rb\").read().split(b\"\0\") if b\"=\" in e)
env[b\"WINEDEBUG\"] = b\"-all\"
def dbg(*args, limit=60):
    done = subprocess.run([sys.argv[2], \"winedbg\", *args], env=env, stdin=subprocess.DEVNULL,
                          stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=limit)
    return done.stdout.decode(errors=\"replace\").replace(\"\r\", \"\")
word = re.search(r\"^\W*([0-9a-f]+) .*\" + re.escape(sys.argv[3]), dbg(\"--command\", \"info process\"), re.M | re.I)
if not word: sys.exit(\"winedbg ไม่พบโปรแกรม\")
tids, inside = [], False
for line in dbg(\"--command\", \"info thread\").splitlines():
    if re.match(r\"[0-9a-f]{8} \", line): inside = int(line[:8], 16) == int(word[1], 16)
    elif inside and re.match(r\"\s+[0-9a-f]+ \", line): tids.append(line.split()[0])
path = \"/tmp/office-hang.cmd\"
open(path, \"w\").write(\"\".join(\"echo thread %s\nbt 0x%s\n\" % (t, t) for t in tids) + \"detach\nquit\n\")
print(len(tids), \"threads\")
print(dbg(\"--file\", \"Z:\" + path.replace(\"/\", chr(92)), \"0x\" + word[1], limit=240))
" "$p" "$wine" "$exe"' "$launcher" "$app" 2>&1 | tee "$out" | grep -E 'threads$|ไม่พบ' || true
  echo "backtrace: $out"
  exit 0
fi

# จำกัด +relay ให้เหลือ csi.dll ไม่งั้น log ใหญ่มากและ Office ช้าจนบริการ Click-to-Run เริ่มไม่ทัน (0x426)
# RelayFromExclude ที่ Wine ตั้งมาแต่แรกมีผลเหนือ RelayFromInclude จึงต้องเอาออกชั่วคราว
relay_excluded='winex11.drv;winemac.drv;user32;gdi32;advapi32;kernel32'
relay_reg() {
  OFFICE_TEST="bottles-cli reg $1 -b $bottle -k 'HKEY_CURRENT_USER\\Software\\Wine\\Debug' -v $2 ${3:+-d '$3' -t REG_SZ}" \
    "$launcher" "$app" > /dev/null 2>&1
}
relay_restore() {
  if relay_reg del RelayFromInclude && relay_reg add RelayFromExclude "$relay_excluded"; then return; fi
  echo "คืนค่า registry ไม่สำเร็จ ดู docs/csi-crash.md" >&2
}
if [ "$mode" = --csi ]; then
  trap relay_restore EXIT
  relay_reg add RelayFromInclude csi.dll && relay_reg del RelayFromExclude ||
    { echo "ตั้งค่า registry ไม่ได้ ปิด Office และ Bottles แล้วลองใหม่" >&2; exit 1; }
fi

log=$dir/$app-$stamp.log
echo "เปิด $program แล้วเก็บ log ที่ $log (สูงสุด $max_mb MB) ปิดตามปกติเมื่อเสร็จ"
echo "ถ้าค้าง อย่าเพิ่งกดปิดหน้าต่าง ให้เปิด Terminal อีกอันแล้วรัน tools/office-log.sh $app --hang"
# runner ปล่อย log ทาง stderr; ตัด log ที่เกินทิ้งแต่ยังอ่านต่อ เพื่อไม่ให้โปรแกรมค้างเพราะ pipe เต็ม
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
'" "$launcher" "$app" 2>&1 | { head -c "${max_mb}M" > "$log"; cat > /dev/null; } || true

grep -aqE '^ *[0-9]+\.[0-9]+:[0-9a-f]{4}:' "$log" ||
  echo "เตือน: ไม่มีเวลาและเลข process ใน log แปลว่า WINEDEBUG ไม่ถูกใช้" >&2
if [ "$mode" = --csi ] && head -c 200M "$log" | grep -aqE 'relay:load_list L"RelayFromExclude"'; then
  echo "เตือน: ตัวจำกัด log ไม่ทำงาน ผลรอบนี้ใช้ไม่ได้" >&2
fi
if grep -aq 'safe mode' "$log"; then
  echo "$program ถามเรื่อง Safe Mode รอบนี้: จดไว้ว่าตอบอะไร"
fi
python3 -I "$here/crash-summary.py" "$log" > "${log%.log}-summary.txt" || true
echo "สรุป: ${log%.log}-summary.txt (อ่านก่อนส่งต่อ)"
