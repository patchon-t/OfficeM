#!/usr/bin/env bash
# office-on-wine: เตรียม cpak + Bottles สำหรับติดตั้ง Microsoft 365 บน Linux
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# สคริปต์นี้ไม่ดาวน์โหลด Office ไม่ล็อกอิน และไม่เรียก sudo เอง
# ขั้นที่ต้องใช้สิทธิ์ผู้ดูแล (cpak system setup) จะถามแยกทุกครั้ง
set -euo pipefail

readonly CPAK_REPO="https://github.com/containerpak/cpak"
readonly BOTTLES_ORIGIN="github.com/bottlesdevs/bottles"
readonly BOTTLES_BRANCH="main"
readonly MIN_CPAK="2.14.13"                 # ขั้นต่ำตาม bottlesdevs/programs#500
readonly RUNNER="soda-11.0-39-experimental" # ใหม่สุดเมื่อ 24 ธ.ค. 2026
readonly MIN_FREE_GB=30                     # ค่าประมาณของโปรเจกต์นี้ ไม่ใช่ตัวเลขทางการ
readonly MIN_RAM_GB=8                       # ค่าประมาณเช่นกัน
readonly BIN_DIR="$HOME/.local/bin"
readonly CPAK_DATA="${CPAK_INSTALLATION_PATH:-$HOME/.local/share/cpak}"
readonly BOTTLES_DATA="$HOME/.local/share/bottles"

MODE=install
ASSUME_YES=0
FAILS=0
WARNS=0
CPAK_BIN=""
CPAK_OK=0
TMP=""

cleanup() { if [[ -n "$TMP" ]]; then rm -rf -- "$TMP"; fi; }
trap cleanup EXIT

ok()   { printf '  [ผ่าน]   %s\n' "$*"; }
info() { printf '  [ข้อมูล] %s\n' "$*"; }
warn() { printf '  [เตือน]  %s\n' "$*"; WARNS=$((WARNS + 1)); }
bad()  { printf '  [ไม่ผ่าน] %s\n' "$*"; FAILS=$((FAILS + 1)); }
die()  { printf 'หยุด: %s\n' "$*" >&2; exit 1; }
head_() { printf '\n== %s\n' "$*"; }

usage() {
  cat <<'USAGE'
วิธีใช้: ./install.sh [--check] [--yes] [--help]

  (ไม่ใส่อะไร)  ตรวจเครื่อง แสดงแผน ถามยืนยัน แล้วติดตั้ง cpak และ Bottles
  --check       ตรวจอย่างเดียว ไม่ติดตั้งและไม่แก้ไฟล์ของคุณ
                (จบด้วยรหัส 1 ถ้ามีข้อที่ไม่ผ่าน)
  --yes         ไม่ถามยืนยันแผน แต่ยังถามก่อนใช้สิทธิ์ผู้ดูแลเสมอ
  --help        แสดงข้อความนี้

รันซ้ำได้: ส่วนที่ติดตั้งแล้วจะข้าม
USAGE
}

confirm() { # confirm "คำถาม"; ถ้าไม่มีเทอร์มินัลให้ถือว่าไม่ตกลง
  local answer=""
  [[ -t 0 ]] || return 1
  read -r -p "$1 [y/N] " answer || return 1
  [[ "$answer" == [yY] || "$answer" == [yY][eE][sS] ]]
}

version_ge() { [[ "$(printf '%s\n%s\n' "$2" "$1" | sort -V | head -n 1)" == "$2" ]]; }

existing_parent() { # โฟลเดอร์ที่มีอยู่จริงซึ่งใกล้ path นั้นที่สุด
  local path="$1"
  while [[ ! -e "$path" ]]; do path="$(dirname -- "$path")"; done
  readlink -f -- "$path"
}

is_linux_fs() {
  case "$1" in
    ext2/ext3 | ext3 | ext4 | btrfs | xfs | f2fs | zfs | bcachefs) return 0 ;;
    *) return 1 ;;
  esac
}

find_cpak() {
  CPAK_BIN=""
  if [[ -x "$BIN_DIR/cpak" ]]; then
    CPAK_BIN="$BIN_DIR/cpak"
  elif command -v cpak >/dev/null 2>&1; then
    CPAK_BIN="$(command -v cpak)"
  fi
}

cpak_version() { "$CPAK_BIN" --version 2>/dev/null | grep -oE '[0-9]+\.[0-9]+\.[0-9]+' | head -n 1 || true; }

# cpak สร้างที่เก็บข้อมูลทุกครั้งที่ถูกเรียก แม้แค่ doctor
# ตอนตรวจจึงชี้ไปโฟลเดอร์ชั่วคราวถ้ายังไม่มีของจริง
cpak_readonly() {
  if [[ -d "$CPAK_DATA" ]]; then
    "$CPAK_BIN" "$@"
  else
    [[ -n "$TMP" ]] || TMP="$(mktemp -d)"
    CPAK_INSTALLATION_PATH="$TMP/cpak-data" "$CPAK_BIN" "$@"
  fi
}

bottles_installed() {
  [[ -n "$CPAK_BIN" && -d "$CPAK_DATA" ]] || return 1
  local listing
  listing="$("$CPAK_BIN" list --json 2>/dev/null)" || return 1
  grep -qiF "\"origin\": \"$BOTTLES_ORIGIN\"" <<<"$listing"
}

check_storage() { # check_storage "ชื่อ" path
  local real fstype free_gb
  real="$(existing_parent "$2")"
  fstype="$(stat -f -c %T -- "$real")"
  free_gb="$(df -PB1G -- "$real" | awk 'NR==2 {print $4}')"
  if is_linux_fs "$fstype"; then
    ok "$1 อยู่บนระบบไฟล์ Linux ($fstype)"
  else
    bad "$1 อยู่บน '$fstype' ซึ่งไม่อยู่ในรายการที่รองรับ ห้ามวางบน NTFS/exFAT"
  fi
  if ((free_gb >= MIN_FREE_GB)); then
    ok "$1 มีที่ว่าง ${free_gb} GB"
  else
    bad "$1 มีที่ว่าง ${free_gb} GB (โปรเจกต์นี้แนะนำอย่างน้อย ${MIN_FREE_GB} GB)"
  fi
}

run_checks() {
  local distro="ไม่ทราบ" ram_gb value tool version

  head_ "ระบบ"
  if [[ "$(uname -m)" == x86_64 ]]; then ok "CPU x86_64"; else bad "สคริปต์นี้รองรับเฉพาะ x86_64 (พบ $(uname -m))"; fi
  if [[ -r /etc/os-release ]]; then
    # shellcheck disable=SC1091
    distro="$(. /etc/os-release && printf '%s' "${PRETTY_NAME:-ไม่ทราบ}")"
  fi
  info "ระบบ: $distro, เคอร์เนล $(uname -r)"
  info "เดสก์ท็อป: ${XDG_CURRENT_DESKTOP:-ไม่ทราบ}, session: ${XDG_SESSION_TYPE:-ไม่ทราบ}"
  ram_gb="$(awk '/^MemTotal:/ {printf "%d", ($2 + 524288) / 1048576}' /proc/meminfo)"
  if ((ram_gb >= MIN_RAM_GB)); then ok "RAM ${ram_gb} GB"; else warn "RAM ${ram_gb} GB น้อยกว่าที่แนะนำ (${MIN_RAM_GB} GB)"; fi
  if [[ -e /dev/ntsync ]]; then ok "มี /dev/ntsync"; else info "ไม่มี /dev/ntsync (ไม่บังคับ แต่อาจช้ากว่า)"; fi

  head_ "ที่เก็บข้อมูล"
  check_storage "ข้อมูล Bottles ($BOTTLES_DATA)" "$BOTTLES_DATA"
  check_storage "ข้อมูล cpak ($CPAK_DATA)" "$CPAK_DATA"

  head_ "เครื่องมือ"
  for tool in curl sha256sum install awk sort; do
    if command -v "$tool" >/dev/null 2>&1; then ok "มี $tool"; else bad "ไม่พบ $tool"; fi
  done
  value="$(cat /proc/sys/kernel/apparmor_restrict_unprivileged_userns 2>/dev/null || echo 0)"
  if [[ "$value" == 1 ]]; then
    info "ระบบจำกัด user namespace: ต้องรัน 'cpak system setup' ซึ่งใช้สิทธิ์ผู้ดูแล"
  fi

  head_ "cpak และ Bottles"
  find_cpak
  if [[ -z "$CPAK_BIN" ]]; then
    info "ยังไม่มี cpak (จะติดตั้งให้)"
  else
    version="$(cpak_version)"
    if [[ -n "$version" ]] && version_ge "$version" "$MIN_CPAK"; then
      CPAK_OK=1
      ok "cpak $version ที่ $CPAK_BIN"
      if cpak_readonly doctor >/dev/null 2>&1; then
        ok "cpak doctor ผ่าน"
      else
        warn "cpak doctor ไม่ผ่าน อาจต้องรัน 'cpak system setup'"
      fi
    else
      warn "cpak ${version:-ไม่ทราบรุ่น} เก่ากว่า $MIN_CPAK (จะอัปเดตให้)"
    fi
  fi
  if bottles_installed; then ok "ติดตั้ง Bottles ผ่าน cpak แล้ว"; else info "ยังไม่มี Bottles ผ่าน cpak (จะติดตั้งให้)"; fi
  if command -v flatpak >/dev/null 2>&1 && flatpak info com.usebottles.bottles >/dev/null 2>&1; then
    warn "มี Bottles แบบ Flatpak อยู่ด้วย ข้อมูลแยกกัน อย่าเปิด bottle เดียวกันจากสองที่"
  fi

  head_ "ภาษาไทยและการพิมพ์"
  if ! command -v fc-list >/dev/null 2>&1; then
    info "ไม่มี fc-list จึงตรวจฟอนต์ไม่ได้"
  elif [[ -n "$(fc-list 2>/dev/null | grep -iE 'TH ?Sarabun ?PSK' || true)" ]]; then
    ok "พบ TH SarabunPSK บนเครื่อง (ยังต้องใส่ใน bottle เอง ดู docs/test-plan.md)"
  else
    warn "ไม่พบ TH SarabunPSK บนเครื่อง"
  fi
  if [[ -S /run/cups/cups.sock ]]; then
    info "พบ CUPS แต่ Bottles แบบ cpak ปิดการเข้าถึงไว้เป็นค่าเริ่มต้น ดู docs/fixes.md"
  else
    info "ไม่พบ CUPS (ส่งออก PDF ไม่ควรต้องใช้ แต่พิมพ์ออกเครื่องพิมพ์ต้องใช้)"
  fi

  printf '\nสรุป: ไม่ผ่าน %d ข้อ, เตือน %d ข้อ\n' "$FAILS" "$WARNS"
}

install_cpak() {
  local url tag file
  [[ -n "$TMP" ]] || TMP="$(mktemp -d)"
  # หาเลขรุ่นก่อน เพื่อให้ทุกไฟล์มาจาก release เดียวกัน
  url="$(curl -fsS --retry 3 -o /dev/null -w '%{redirect_url}' "$CPAK_REPO/releases/latest/download/SHA256SUMS")"
  tag="${url%/*}"
  tag="${tag##*/}"
  [[ "$tag" =~ ^v[0-9]+\.[0-9]+\.[0-9]+$ ]] || die "อ่านรุ่นล่าสุดของ cpak ไม่ได้ (ได้ '$tag')"
  version_ge "${tag#v}" "$MIN_CPAK" || die "cpak รุ่นล่าสุด $tag เก่ากว่า $MIN_CPAK"
  printf 'ดาวน์โหลด cpak %s\n' "$tag"
  for file in cpak-linux-amd64 cpak-storaged-linux-amd64 SHA256SUMS; do
    curl -fsSL --retry 3 -o "$TMP/$file" "$CPAK_REPO/releases/download/$tag/$file"
  done
  # ต้องเจอ checksum ครบสองไฟล์ ไม่ใช่แค่ไฟล์ที่มีอยู่ผ่าน
  (cd "$TMP" && grep -E ' [ *]?(cpak-linux-amd64|cpak-storaged-linux-amd64)$' SHA256SUMS >wanted \
    && [[ "$(wc -l <wanted)" -eq 2 ]] && sha256sum -c wanted) || die "checksum ของ cpak ไม่ตรง ไม่ได้ติดตั้งอะไร"
  install -Dm755 "$TMP/cpak-storaged-linux-amd64" "$BIN_DIR/cpak-storaged"
  install -Dm755 "$TMP/cpak-linux-amd64" "$BIN_DIR/cpak"
  find_cpak
}

do_install() {
  head_ "แผนการทำงาน"
  if ((CPAK_OK)); then
    echo "  1. cpak: มีแล้ว ข้าม"
  else
    echo "  1. ดาวน์โหลด cpak รุ่นล่าสุดจาก GitHub ตรวจ SHA-256 แล้ววางใน $BIN_DIR"
  fi
  echo "  2. ตรวจ/ติดตั้งส่วนระบบของ cpak (ถามก่อน เพราะใช้สิทธิ์ผู้ดูแล)"
  if bottles_installed; then
    echo "  3. Bottles: มีแล้ว ข้าม"
  else
    echo "  3. ติดตั้ง Bottles (สาขา $BOTTLES_BRANCH) ผ่าน cpak; cpak จะแสดงสิทธิ์ให้ยืนยันเอง"
  fi
  echo "  4. บอกขั้นตอนที่คุณต้องทำเองใน Bottles"
  echo "  ไม่แตะพาร์ทิชันอื่น ไม่แตะ VM ไม่ดาวน์โหลด Office"

  if ! ((ASSUME_YES)); then
    confirm "ทำตามแผนนี้หรือไม่?" || die "ยังไม่ได้ทำอะไร"
  fi

  if ! ((CPAK_OK)); then
    head_ "ติดตั้ง cpak"
    if [[ -n "$CPAK_BIN" && "$CPAK_BIN" != "$BIN_DIR/cpak" ]]; then
      die "cpak รุ่นเก่าอยู่ที่ $CPAK_BIN ให้อัปเดตด้วยวิธีที่ใช้ติดตั้งเดิม"
    fi
    install_cpak
  fi
  # cpak ต้องหา cpak-storaged เจอ
  export PATH="$BIN_DIR:$PATH"

  head_ "ส่วนระบบของ cpak"
  if "$CPAK_BIN" system status >/dev/null 2>&1; then
    ok "ติดตั้งแล้ว"
  else
    echo "  คำสั่ง 'cpak system setup' ติดตั้งส่วนเสริมระดับระบบ และโปรไฟล์ AppArmor บน Ubuntu ที่ต้องใช้"
    echo "  จะมีหน้าต่างหรือข้อความถามรหัสผ่านผู้ดูแล"
    if confirm "อนุญาตให้รัน cpak system setup หรือไม่?"; then
      "$CPAK_BIN" system setup
    else
      warn "ข้าม cpak system setup"
    fi
  fi
  if ! "$CPAK_BIN" doctor; then
    die "cpak doctor ไม่ผ่าน ยังไม่ได้ติดตั้ง Bottles แก้ตามข้อความด้านบนแล้วรันสคริปต์นี้อีกครั้ง"
  fi

  if ! bottles_installed; then
    head_ "ติดตั้ง Bottles"
    "$CPAK_BIN" install -b "$BOTTLES_BRANCH" "$BOTTLES_ORIGIN"
    bottles_installed || die "ติดตั้ง Bottles ไม่สำเร็จ หรือคุณเลือกยกเลิก"
  fi

  head_ "ขั้นต่อไป (ทำเองใน Bottles)"
  cat <<NEXT
  1. เปิด Bottles จากเมนูแอป หรือ: $CPAK_BIN run $BOTTLES_ORIGIN bottles
  2. Preferences > Advanced > เปิด Pre-Release
  3. Runners > ติดตั้ง $RUNNER หรือรุ่นใหม่กว่า
  4. สร้าง bottle แบบ Software ด้วย runner นั้น
  5. Programs > Microsoft > เลือกตัวที่ตรงกับไลเซนส์ของคุณ (Business หรือ Enterprise)
  6. ล็อกอินด้วยบัญชีของคุณ แล้วทดสอบตาม docs/test-plan.md
  ข้อมูล bottle อยู่ที่ $BOTTLES_DATA/bottles
  สคริปต์นี้เตรียมเครื่องเท่านั้น ยังไม่ได้พิสูจน์ว่า Office ใช้งานได้
NEXT
}

main() {
  while (($#)); do
    case "$1" in
      --check) MODE=check ;;
      --yes | -y) ASSUME_YES=1 ;;
      --help | -h) usage; exit 0 ;;
      *) usage >&2; die "ไม่รู้จักตัวเลือก: $1" ;;
    esac
    shift
  done
  if ((EUID == 0)); then die "ห้ามรันด้วย root หรือ sudo ให้รันด้วยผู้ใช้ปกติ"; fi

  run_checks
  if [[ "$MODE" == check ]]; then
    echo "โหมดตรวจ: ไม่ได้ติดตั้งหรือแก้ไขอะไร"
    if ((FAILS)); then exit 1; fi
    exit 0
  fi
  if ((FAILS)); then die "แก้ข้อที่ไม่ผ่านก่อน แล้วรันใหม่"; fi
  do_install
}

main "$@"
