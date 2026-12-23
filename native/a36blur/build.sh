#!/bin/sh
# Builds libcompiler_rt.so (our own code, no Samsung files) and the test zip.
# Needs clang, lld and zip. With a JDK, "build.sh test" checks the Java side.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=${OUT:-$here/../../dist}
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
mkdir -p "$out"; out=$(cd "$out" && pwd)

if [ "${1:-}" = test ]; then
  javac -d "$tmp/classes" $(find "$here/test/src" -name '*.java')
  clang -O1 -fPIC -shared -Wall -idirafter "$here/../include" "$here/a36blur.c" "$here/test/host.c" -o "$tmp/test.so"
  exec java -cp "$tmp/classes" android.view.SurfaceControl "$tmp/test.so"
fi

cc="clang --target=aarch64-linux-android30 -ffreestanding -fPIC -shared -nostdlib -fuse-ld=lld -O2"
# Empty stand-ins: the linker only needs the names, the phone has the real ones.
sym=$(sed -n 's/.*"\(_ZN7android21[A-Za-z0-9_]*\)".*/\1/p;' "$here/a36blur.c")RKNSt3__16vectorINS_10BlurRegionENS7_9allocatorIS9_EEEE
stub() {
  _so=$1; shift
  for _s in "$@"; do printf '.globl %s\n.type %s,%%function\n%s: ret\n' "$_s" "$_s" "$_s"; done > "$tmp/stub.s"
  $cc -Wl,-soname,"$_so" -o "$tmp/$_so" "$tmp/stub.s"
}
stub libgui.so "$sym"
stub liblog.so __android_log_print
stub libc.so calloc free
mkdir -p "$tmp/zip/system/lib64"
$cc -Wall -Wextra -fvisibility=hidden -mbranch-protection=standard -idirafter "$here/../include" \
  -Wl,-soname,libcompiler_rt.so -Wl,-z,max-page-size=16384 -Wl,--hash-style=both \
  -Wl,-z,now -Wl,-z,relro -Wl,--no-undefined -Wl,--build-id=sha1 -Wl,-s \
  -o "$tmp/zip/system/lib64/libcompiler_rt.so" "$here/a36blur.c" "$tmp/libgui.so" "$tmp/liblog.so" "$tmp/libc.so"
cp "$here/test-module/"* "$tmp/zip/"
cp "$here/../../module/features/live_blur.system.prop" "$tmp/zip/system.prop"
rm -f "$out/a36-own-blur-test.zip"
(cd "$tmp/zip" && zip -qr -X "$out/a36-own-blur-test.zip" .)
ls -l "$out/a36-own-blur-test.zip"
