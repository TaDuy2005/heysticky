#!/bin/sh
# Turns the code addresses of a crash (a /logs/crash.txt line, or "Last crash" in a report) into function and line.
#   tools/crash.sh 1.3.2 4203823e 420c531a 4037f5e5
# Needs the .elf of that exact build: release/v<version>/heysticky.elf (tools/release.sh keeps it). Without one it
# uses the last tools/build.sh -e build, which only matches if that is the firmware that crashed.
cd "$(dirname "$0")/.." || exit 1
[ $# -ge 2 ] || { echo "usage: tools/crash.sh <version> <address>..."; exit 1; }
V=${1#v}; shift
ELF=release/v$V/heysticky.elf
if [ ! -f "$ELF" ]; then
  ELF=heysticky/build/esp32.esp32.XIAO_ESP32S3/heysticky.ino.elf
  [ -f "$ELF" ] || { echo "no .elf for v$V: run tools/release.sh (or tools/build.sh -e for a test build)"; exit 1; }
  echo "no release/v$V/heysticky.elf, using the last exported build ($ELF): right only if that build crashed"
fi
A2L=$(ls ~/Library/Arduino15/packages/esp32/tools/esp-x32/*/bin/xtensa-esp32s3-elf-addr2line 2>/dev/null | tail -1)
[ -x "$A2L" ] || { echo "xtensa-esp32s3-elf-addr2line not found (install the esp32 core in arduino-cli)"; exit 1; }
for a in "$@"; do set -- "$@" "0x${a#0x}"; shift; done
"$A2L" -pfiaC -e "$ELF" "$@"
