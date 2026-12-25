#!/usr/bin/env bash
# office-anim.sh excel|powerpoint on|off   เปิด/ปิดการวาดผ่าน Windows.UI.Composition ให้แอปเดียว
# office-anim.sh status                    ดูค่าปัจจุบัน
#
# แพตช์ 0001 ทำให้แอนิเมชันของโหมดนี้เปลี่ยนตามเวลา ต้องใช้ runner oow-full
# Office อ่าน _all ก่อน แล้วค่าชื่อเดียวกับแอป (excel, powerpnt) ทับ จึงคง _all=0 ไว้ให้ Word ได้
# ยังไม่ได้ทดสอบกับ Office จริง โหมดนี้เคยทำให้ Word ค้างและเคอร์เซอร์หาย จึงไม่รับ word
set -euo pipefail
bottle=${BOTTLE:-office}
id=com.usebottles.bottles
key='HKEY_CURRENT_USER\Software\Microsoft\Office\16.0\Common\Graphics\EnableWinCompBackEnd'
reg="$HOME/.var/app/$id/data/bottles/bottles/$bottle/user.reg"

die() { echo "$*" >&2; exit 1; }
usage() { sed -n '2,3p' "$0" | sed 's/^# //' >&2; exit 2; }
status() {
  awk '/^\[/ { on = index($0, "EnableWinCompBackEnd]") } on && /^"/' "$reg" | tr -d '\r'
}

[[ -f $reg ]] || die "ไม่พบ bottle $bottle"
case "${1:-}" in
  status) status; exit 0 ;;
  excel) name=excel ;;
  powerpoint) name=powerpnt ;;
  *) usage ;;
esac
case "${2:-}" in on) value=1 ;; off) value=0 ;; *) usage ;; esac

if pgrep -x wineserver > /dev/null; then
  die "ปิดแอป Office กับ Bottles ก่อน แล้วรัน: systemctl --user stop office-session"
fi
status | grep -q '^"_all"=dword:00000000$' || die "_all ไม่ใช่ 0 หยุดไว้ก่อน เพราะ Word อาจได้รับผลด้วย"

flatpak run --command=bottles-cli "$id" reg add -b "$bottle" -k "$key" -v "$name" -d "$value" -t REG_DWORD
for _ in $(seq 20); do
  status | grep -q "^\"$name\"=dword:0000000$value\$" && { echo "ตั้ง $name=$value แล้ว"; status; exit 0; }
  sleep 0.5
done
die "สั่งแล้วแต่ยังไม่เห็นค่าใน user.reg รัน status ดูอีกครั้ง"
