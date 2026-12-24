#!/usr/bin/env bash
# check-glibc.sh DIR MAX: ล้มถ้าไฟล์ ELF ใน DIR ต้องการ glibc ใหม่กว่า MAX
# runner รันใน Flatpak ของ Bottles จึงใช้ glibc ของ runtime ไม่ใช่ของเครื่อง
set -euo pipefail
dir=$1 max=$2
found=$(find "$dir" -type f \( -name '*.so*' -o -path '*/bin/*' -o -name 'wine*' \) -print0 |
  xargs -0 -n1 sh -c 'objdump -T "$0" 2>/dev/null | grep -o "GLIBC_[0-9.]*" | sort -u | sed "s|\$| $0|"' |
  sort -V)
[ -n "$found" ] || { echo "check-glibc: no ELF files in $dir" >&2; exit 1; }
top=$(tail -n1 <<<"$found") version=${top%% *}
version=${version#GLIBC_}
echo "newest glibc symbol: $version (${top#* }), limit $max"
[ "$(printf '%s\n' "$version" "$max" | sort -V | tail -n1)" = "$max" ] || {
  grep -F "GLIBC_$version " <<<"$found"
  exit 1
}
