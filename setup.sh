#!/bin/sh
# turboQS setup for macOS and Linux.
#
# Builds the whole toolchain from our own C sources. Nothing is
# downloaded: no Foundry, no solc, and no Unicorn. You only need a C
# compiler (Xcode Command Line Tools on macOS, gcc/clang on Linux) and
# make, with a direct-compile fallback when make is missing.
set -e
cd "$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"

OS=$(uname -s)
ARCH=$(uname -m)
echo "turboQS setup: $OS $ARCH"

CCBIN=${CC:-}
if [ -z "$CCBIN" ]; then
  if command -v gcc >/dev/null 2>&1; then CCBIN=gcc;
  elif command -v clang >/dev/null 2>&1; then CCBIN=clang;
  elif command -v cc >/dev/null 2>&1; then CCBIN=cc;
  fi
fi
if [ -z "$CCBIN" ]; then
  case "$OS" in
    Darwin)
      echo "error: no C compiler found. Install the Xcode Command Line Tools:"
      echo "  xcode-select --install"
      ;;
    *)
      echo "error: no C compiler found. Install one first, for example:"
      echo "  Debian/Ubuntu: sudo apt install gcc make"
      echo "  Fedora/RHEL:   sudo dnf install gcc make"
      echo "  Arch:          sudo pacman -S gcc make"
      ;;
  esac
  exit 1
fi
echo "compiler: $CCBIN"

CFLAGS="-std=c11 -O2 -Wall -Wextra -s"
if command -v make >/dev/null 2>&1; then
  JOBS=2
  if command -v nproc >/dev/null 2>&1; then JOBS=$(nproc);
  elif command -v sysctl >/dev/null 2>&1; then JOBS=$(sysctl -n hw.ncpu 2>/dev/null || echo 2); fi
  make CC="$CCBIN" CFLAGS="$CFLAGS" clean
  make -j"$JOBS" CC="$CCBIN" CFLAGS="$CFLAGS"
else
  echo "make not found, compiling directly"
  "$CCBIN" $CFLAGS -o turboqs turboqs.c
  "$CCBIN" $CFLAGS -o turboqs_vm vm.c
  "$CCBIN" $CFLAGS -pthread -o rvm rvm.c
  "$CCBIN" $CFLAGS -o pevm pevm.c
fi

# Smoke tests (no emulator: the VMs execute the source directly, and the
# compilers only emit binaries).
TMPD=$(mktemp -d)
trap 'rm -rf "$TMPD"' EXIT

OUT=$(./rvm testsimple.sld)
case "$OUT" in
  *55*) echo "smoke: rvm fib(10) = 55 OK" ;;
  *) echo "smoke: rvm unexpected output: $OUT"; exit 1 ;;
esac

./turboqs hello.sld -o "$TMPD/hello.out" >/dev/null
if [ ! -s "$TMPD/hello.out" ]; then echo "smoke: turboqs produced no Mach-O"; exit 1; fi
echo "smoke: turboqs Mach-O output OK"

./pevm hello2.sld -o "$TMPD/hello2.exe" >/dev/null
if [ ! -s "$TMPD/hello2.exe" ]; then echo "smoke: pevm produced no PE"; exit 1; fi
echo "smoke: pevm PE output OK"

echo ""
echo "Done. Binaries: ./turboqs ./turboqs_vm ./rvm ./pevm"
echo "Run a Solidify program:  ./rvm examples-or-file.sld"
echo "Compile to macOS Mach-O: ./turboqs prog.sld -o prog.out"
echo "Compile to Windows PE:   ./pevm prog.sld -o prog.exe"
