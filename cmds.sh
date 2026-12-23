#!/usr/bin/env bash
# usage: CODENAME=xxx ./neoteric.sh sync|trees|check|build|run [file]
ROM_DIR="${ROM_DIR:-$HOME/neoteric}"
HERE="$PWD"
TREES="$HERE/trees.txt"   # lines: url branch path
LOG="$HERE/logs"; mkdir -p "$LOG" "$ROM_DIR"
set -o pipefail
die() { echo "ERROR: $*" >&2; exit 1; }
need() { [ -n "$CODENAME" ] || die "set CODENAME=yourdevice"; }
file=""; [ -n "$2" ] && file="$(realpath "$2")"
cd "$ROM_DIR" || die "cannot open $ROM_DIR"

case "$1" in
sync)
  repo init --depth=1 -u https://github.com/Neoteric-OS/android_manifest -b cnb || die "init"
  repo sync -c -j16 --force-sync --no-clone-bundle --no-tags || die "sync" ;;
trees)
  [ -f "$TREES" ] || die "create trees.txt first"
  while read -r url branch path _; do
    [[ -z "$url" || "$url" == \#* ]] && continue
    [ -e "$path" ] || git clone --depth=1 -b "$branch" "$url" "$path" || die "clone $url"
  done < <(tr -d '\r' < "$TREES"; echo) ;;
check)
  need
  {
    nproc; free -h; df -h .
    echo "== GAPPS HOOKS"
    grep -rnE "vendor/(google/)?gms|vendor/google|WITH_GMS|WITH_GAPPS|inherit.*(gms|gapps)" vendor/neoteric device/*/"$CODENAME" --include=*.mk
    echo "== MANIFEST"; grep -nE "gms|google" .repo/manifests/vendor.xml
    echo "== neoteric-target.mk"; cat vendor/neoteric/target/product/neoteric-target.mk
    echo "== MICROG"; grep -rniI microg frameworks/base | head -n 30
  } 2>&1 | tee "$LOG/report.txt" ;;
build)
  need
  source build/envsetup.sh
  lunch "$CODENAME-userdebug" || die "lunch"
  m otapackage -j"$(nproc)" 2>&1 | tee "$LOG/build.log" || die "build failed: grep -A10 FAILED: $LOG/build.log" ;;
run)
  if [ -z "$file" ]; then
    file="$LOG/paste.sh"; echo "Paste commands, then Ctrl-D:"; cat > "$file"
  fi
  bash "$file" 2>&1 | tee "$LOG/run.log" ;;
*) echo "usage: CODENAME=xxx ./neoteric.sh sync|trees|check|build|run [file]" ;;
esac
