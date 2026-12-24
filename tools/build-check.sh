#!/usr/bin/env bash
# build-check.sh BRINGUP_DIR OUTPUT.exe: คอมไพล์ composition-animation-check.c
# mingw ไม่มี header ของ Windows.UI.Composition จึงใช้ header และ import library จาก build ของ Wine
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
src=$1/wine-merged build=$1/build-merged
x86_64-w64-mingw32-gcc -O2 -Wall -D__WINE_PE_BUILD -D_UCRT \
  -I"$build/include" -I"$src/include" -I"$src/include/msvcrt" \
  -o "$2" "$here/composition-animation-check.c" \
  "$build/dlls/combase/x86_64-windows/libcombase.a" -luser32 -lgdi32 -lucrtbase
