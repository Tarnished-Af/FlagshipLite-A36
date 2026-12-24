#!/bin/sh
# Builds libcompiler_rt.so (our own code, no Samsung files) and the test zip.
# Needs clang, lld, llvm, curl, dpkg-deb, python3 and zip. With a JDK, "build.sh test" checks the Java side.
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=${OUT:-$here/../../dist}
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
mkdir -p "$out"; out=$(cd "$out" && pwd)

if [ "${1:-}" = test ]; then
  javac -d "$tmp/classes" $(find "$here/test/src" -name '*.java')
  clang -O1 -fPIC -shared -Wl,-Bsymbolic -Wall -idirafter "$here/../include" "$here/a36blur.c" "$here/test/host.c" -o "$tmp/test.so"
  clang -shared -fPIC "$here/test/release.c" -o "$tmp/release.so"
  # In the launcher, and with the blur on the window itself.
  app=com.sec.android.app.launcher java -cp "$tmp/classes" android.view.SurfaceControl "$tmp/test.so" "$tmp/release.so"
  behind=0 java -cp "$tmp/classes" android.view.SurfaceControl "$tmp/test.so" "$tmp/release.so"
  java -cp "$tmp/classes" android.view.SurfaceControl "$tmp/test.so" "$tmp/release.so"
fi

cc="clang --target=aarch64-linux-android30 -ffreestanding -fPIC -shared -nostdlib -fuse-ld=lld -O2"
# Empty stand-ins: the linker only needs the names, the phone has the real ones.
stub() {
  _so=$1; shift
  for _s in "$@"; do printf '.globl %s\n.type %s,%%function\n%s: ret\n' "$_s" "$_s" "$_s"; done > "$tmp/stub.s"
  $cc -Wl,-soname,"$_so" -o "$tmp/$_so" "$tmp/stub.s"
}
stub liblog.so __android_log_print
stub libdl.so dlopen dlsym
stub libc.so pthread_mutex_lock pthread_mutex_unlock strcmp strncmp calloc free strtoul clock_gettime nanosleep pthread_create pthread_detach open read close atoi __system_property_get abort memset memcpy

# The original libcompiler_rt.so holds LLVM's open-source builtins and a few
# RenderScript files link to it, so ours carries the same functions.
rt=${RT_DEB:-$here/../../dist/.libclang-rt-arm64.deb}
rt_url=http://ports.ubuntu.com/ubuntu-ports/pool/universe/l/llvm-toolchain-18/libclang-rt-18-dev_18.1.8-20ubuntu11_arm64.deb
rt_sha=a30bdaba557fc5ce091876292183cc1c364cf6ca75f9e316c1e129fc99f162a9
[ -f "$rt" ] || { mkdir -p "$(dirname "$rt")"; curl -sSfL -o "$rt" "$rt_url"; }
echo "$rt_sha  $rt" | sha256sum -c --quiet
dpkg-deb -x "$rt" "$tmp/rt"
mkdir "$tmp/obj"
(cd "$tmp/obj" && llvm-ar x "$tmp/rt/usr/lib/llvm-18/lib/clang/18/lib/linux/libclang_rt.builtins-aarch64.a")
# These need more of libc or startup code, and nothing on the phone gets them from here.
for _o in emutls eprintf enable_execute_stack gcc_personality_v0 cpu_model aarch64; do rm -f "$tmp/obj/$_o".*o; done
python3 "$here/export_symbols.py" "$tmp"/obj/*.o
mkdir -p "$tmp/zip/system/lib64"
$cc -Wall -Wextra -fvisibility=hidden -mbranch-protection=standard -idirafter "$here/../include" \
  -Wl,-soname,libcompiler_rt.so -Wl,-z,max-page-size=16384 -Wl,--hash-style=both \
  -Wl,-z,now -Wl,-z,relro -Wl,--no-undefined -Wl,--build-id=sha1 -Wl,-s \
  -o "$tmp/zip/system/lib64/libcompiler_rt.so" "$here/a36blur.c" "$here/builtins_support.c" "$tmp"/obj/*.o "$tmp/liblog.so" "$tmp/libdl.so" "$tmp/libc.so"
[ -z "${PREBUILT:-}" ] || { mkdir -p "$here/../prebuilt"; cp "$tmp/zip/system/lib64/libcompiler_rt.so" "$here/../prebuilt/"; }
cp "$here/test-module/"* "$tmp/zip/"
cp "$here/../../module/features/live_blur.system.prop" "$tmp/zip/system.prop"
rm -f "$out/a36-own-blur-test.zip"
(cd "$tmp/zip" && zip -qr -X "$out/a36-own-blur-test.zip" .)
ls -l "$out/a36-own-blur-test.zip"
