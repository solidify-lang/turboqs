#!/bin/sh
# Fast native compile: Solidify source -> macOS Mach-O (default) or
# Windows PE (--pe). Builds the needed tool first if it is missing.
#
# Usage: sh compile.sh [--pe] file.sld [-o output]
set -e
cd "$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"

pe=0
src=""
out=""
while [ $# -gt 0 ]; do
  case "$1" in
    --pe) pe=1; shift ;;
    -o) out=$2; shift 2 ;;
    *) src=$1; shift ;;
  esac
done
if [ -z "$src" ]; then
  echo "usage: sh compile.sh [--pe] file.sld [-o output]" >&2
  exit 1
fi
base=${src##*/}
base=${base%.sld}

if [ "$pe" = 1 ]; then
  tool=./pevm
  [ -n "$out" ] || out="$base.exe"
  if [ ! -x "$tool" ]; then make pevm; fi
else
  tool=./turboqs
  [ -n "$out" ] || out="$base.out"
  if [ ! -x "$tool" ]; then make turboqs; fi
fi

t0=$(date +%s%N 2>/dev/null || echo 0)
"$tool" "$src" -o "$out"
t1=$(date +%s%N 2>/dev/null || echo 0)
case "$t0$t1" in
  *N*) ;;
  *)
    if [ "$t1" -gt "$t0" ] 2>/dev/null; then
      echo "compiled in $(( (t1 - t0) / 1000000 )) ms -> $out"
    fi
    ;;
esac
