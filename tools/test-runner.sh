#!/usr/bin/env bash
# test-runner.sh BRINGUP_DIR [แพตช์ที่ใส่ เช่น "0002 0003"]: ทดสอบ runner ที่ build แล้วใน prefix ชั่วคราว ต้องมี DISPLAY
# (ใช้ dist-merged, build-merged, wine-merged และ tools ของ office-bringup)
# เทสต์ของแพตช์ที่ไม่ได้ใส่จะแสดงเป็น KNOWN ไม่นับว่าล้ม เพื่อให้เทียบ runner แต่ละตัวได้
set -uo pipefail
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$1" && pwd)
patches=" ${2-0001 0002 0003 0004 0005 0006 0007 0008 0009} "
wine=$root/dist-merged/bin/wine
tmp=$(mktemp -d)
failures=0

# window manager ต้องใช้ D-Bus ถ้าไม่มีให้รันตัวเองใหม่ใน session ของ D-Bus
# ใช้ xfwm4 เพราะ openbox ไม่ขยายหน้าต่างของ Wine เต็มจอ
if [ -z "${OOW_IN_DBUS:-}" ]; then
  rm -rf "$tmp"
  OOW_IN_DBUS=1 exec dbus-run-session -- "$0" "$@"
fi
mkdir -p "$tmp/pfx" "$tmp/run"
chmod 700 "$tmp/run"
trap 'clean "$root/dist-merged/bin/wineserver" -k 2>/dev/null; kill "${wm:-}" 2>/dev/null; rm -rf "$tmp"' EXIT

# environment สะอาดและคงที่ เพราะบั๊กของแพตช์ 0002 ขึ้นกับขนาดของ environment
clean() {
  env -i PATH="$PATH" HOME="$tmp" USER="${USER:-root}" LANG=C.UTF-8 DISPLAY="$DISPLAY" \
    XAUTHORITY="${XAUTHORITY:-}" XDG_RUNTIME_DIR="$tmp/run" WINEPREFIX="$tmp/pfx" \
    WINEDEBUG="${debug:--all}" WINEDLLOVERRIDES="mscoree,mshtml=;winemenubuilder.exe=d" "$@"
}

has() { # ใส่แพตช์ครบทุกตัวที่ระบุหรือไม่
  local p
  for p; do [[ $patches == *" $p "* ]] || return 1; done
}

check() { # NAME PASS_REGEX "แพตช์ที่ต้องมี" COMMAND...
  local name=$1 want=$2 needs=$3 out status
  shift 3
  out=$(clean timeout 300 "$@" 2>&1 | tr -d '\r'); status=$?
  grep -vE 'lsteamclient|^(info|warn): ' <<<"$out" | tail -n 60 | sed 's/^/     /'
  # shellcheck disable=SC2086
  if grep -qE "$want" <<<"$out"; then echo "PASS $name"
  elif ! has $needs; then echo "KNOWN $name: ล้มตามคาด runner นี้ไม่มีแพตช์ $needs"
  else echo "FAIL $name (exit $status)"; failures=$((failures + 1)); fi
}

build() { x86_64-w64-mingw32-gcc -O2 -Wall "$@" || exit 1; }

xfwm4 --compositor=off > /dev/null 2>&1 & wm=$!
for _ in $(seq 50); do xprop -root _NET_SUPPORTING_WM_CHECK 2>/dev/null | grep -q 'window id' && break; sleep 0.2; done
kill -0 "$wm" 2>/dev/null || { echo "xfwm4 ไม่ทำงาน"; exit 1; }

check "wineboot" 'Microsoft Windows' "" sh -c '"$0" wineboot -i && "$0" cmd /c ver' "$wine"

build -o "$tmp/race.exe" "$root/tools/layered-child-race.c" -luser32 -lgdi32
check "layered-child-race" '^survived [0-9]+ rounds' "" "$wine" "$tmp/race.exe"

"$here/build-check.sh" "$root" "$tmp/animation.exe" || exit 1
check "composition animations" '^all checks passed' "0001 0009" "$wine" "$tmp/animation.exe"

# ค่าเดียวกับที่ Bottles ตั้ง ห้ามใช้ -all เพราะจะปิด debugger ไปด้วย
build -municode -o "$tmp/debugger.exe" "$here/debugger-env-check.c" -ladvapi32
debug=fixme-all check "debugger environment" '^env ok' "0002" "$wine" "$tmp/debugger.exe" env
debug=fixme-all check "survive a hang report" '^survive ok' "0003" "$wine" "$tmp/debugger.exe" survive

build -D_WIN32_WINNT=0x0A00 -o "$tmp/notify.exe" "$here/reg-notify-check.c" -ladvapi32
check "async registry notification" '^notify ok' "0006" "$wine" "$tmp/notify.exe"

build -o "$tmp/msi.exe" "$here/msi-component-check.c" -lmsi -ladvapi32
check "msi component with empty product" '^msi component ok' "0007" "$wine" "$tmp/msi.exe"

if [ -d /usr/include/vulkan ] && compgen -G '/usr/share/vulkan/icd.d/lvp_icd*.json' > /dev/null; then
  mkdir -p "$tmp/inc" && cp -r /usr/include/vulkan /usr/include/vk_video "$tmp/inc/"
  build -w -I"$tmp/inc" -o "$tmp/late.exe" "$here/late-present-check.c" -luser32 -lgdi32
  gcc -std=gnu17 -shared -fPIC -w -o "$tmp/late.so" "$here/late-present.c" -ldl -lpthread || exit 1
  check "present without delay" '^late present ok' "" "$wine" "$tmp/late.exe" 3
  check "present that arrives late" '^late present ok' "0008" \
    env LD_PRELOAD="$tmp/late.so" SLOW_MS=20 "$wine" "$tmp/late.exe" 3
else
  echo "SKIP present checks: ไม่มี lavapipe หรือ Vulkan headers"
fi

build -municode -o "$tmp/ui.exe" "$here/window-ui-check.c" -luser32 -lgdi32
for round in 1 2 3 4 5; do
  check "window ui #$round" '^all checks passed' "0004 0005" "$wine" "$tmp/ui.exe"
done

echo "$failures failure(s), patches:$patches"
[ "$failures" = 0 ]
