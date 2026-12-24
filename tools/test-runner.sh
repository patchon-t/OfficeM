#!/usr/bin/env bash
# test-runner.sh BRINGUP_DIR: ทดสอบ runner ที่ build แล้วใน prefix ชั่วคราว ต้องมี DISPLAY
# (ใช้ dist-merged, build-merged, wine-merged และ tools ของ office-bringup)
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$1" && pwd)
wine=$root/dist-merged/bin/wine
tmp=$(mktemp -d)
export WINEPREFIX=$tmp/pfx WINEDEBUG=${WINEDEBUG:--all} WINEDLLOVERRIDES="mscoree,mshtml=;winemenubuilder.exe=d"
export HOME=$tmp XDG_RUNTIME_DIR=${XDG_RUNTIME_DIR:-$tmp}
mkdir -p "$WINEPREFIX"
trap '"$root/dist-merged/bin/wineserver" -k 2>/dev/null; rm -rf "$tmp"' EXIT
failures=0

check() { # NAME PASS_REGEX COMMAND...
  local name=$1 want=$2 out status
  shift 2
  out=$(timeout 300 "$@" 2>&1 | tr -d '\r'); status=$?
  sed 's/^/     /' <<<"$out"
  if grep -qE "$want" <<<"$out"; then echo "PASS $name"
  else echo "FAIL $name (exit $status)"; failures=$((failures + 1)); fi
}

# window manager เพื่อให้หน้าต่างถูกจัดการเหมือนบนเดสก์ท็อปจริง
command -v openbox > /dev/null && { openbox > /dev/null 2>&1 & }

check "wineboot" 'Microsoft Windows' sh -c '"$0" wineboot -i && "$0" cmd /c ver' "$wine"

x86_64-w64-mingw32-gcc -O2 -Wall -o "$tmp/race.exe" "$root/tools/layered-child-race.c" -luser32 -lgdi32 || exit 1
check "layered-child-race" '^survived [0-9]+ rounds' "$wine" "$tmp/race.exe"

"$here/build-check.sh" "$root" "$tmp/animation.exe" || exit 1
check "composition animations" '^all checks passed' "$wine" "$tmp/animation.exe"

echo "$failures failure(s)"
[ "$failures" = 0 ]
