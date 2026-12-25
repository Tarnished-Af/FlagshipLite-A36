#!/bin/sh
# Runs the module's start scripts with stand-ins for Android's commands and
# checks when the module stays on and when it switches itself off.
# Usage: sh tests/switch_off.sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
mkdir "$T/bin"
printf '#!/bin/sh\ncat "%s/firmware"\n' "$T" > "$T/bin/getprop"
printf '#!/bin/sh\necho "[status=$(cat %s/status)] [reason=unknown]"\n' "$T" > "$T/bin/tool"
printf '#!/bin/sh\n' > "$T/bin/sleep"
chmod +x "$T/bin"/*
PATH=$T/bin:$PATH
M=$T/module

pid() { printf '#!/bin/sh\necho %s\n' "$1" > "$T/bin/pidof"; chmod +x "$T/bin/pidof"; }

install_module() {
  rm -rf "$M"
  cp -r "$HERE/module" "$M"
  sed -i 's/^tool() .*/tool() { command tool; }/' "$M/common.sh"
  echo A > "$T/firmware"; echo speed > "$T/status"; pid 100
  (MODDIR=$M; . "$M/common.sh"; system_id > "$M/system_id" 2>/dev/null)
  grep '^description=' "$M/module.prop" > "$M/description.txt"
}

# The background part of boot-completed.sh holds this pipe open until it ends.
stage() { sh "$M/$1.sh" 2>/dev/null | cat; }

expect() {
  now=$(cd "$M" && for f in disable skip_mount .starting; do [ ! -f $f ] || printf '%s ' $f; done)
  [ "$now" = "$2" ] || { echo "FAIL $1: '$now', expected '$2'"; exit 1; }
  echo "ok   $1"
}

install_module; stage post-fs-data; expect "soft reboot starts" ".starting "
stage boot-completed; expect "good start stays on" ""
stage late-load; expect "DFRoot waits for the soft reboot" "skip_mount "
stage boot-completed; expect "and changes nothing else" "skip_mount "
stage post-fs-data; stage boot-completed; expect "next soft reboot is on again" ""

stage post-fs-data; stage late-load; expect "force restart during a start" "disable skip_mount "
grep -q '^description=Switched itself off' "$M/module.prop"
rm "$M/disable"; stage post-fs-data; expect "switched on again by hand" ".starting "
cmp -s "$M/module.prop" "$HERE/module/module.prop" || { echo "FAIL old note stays"; exit 1; }

install_module; stage post-fs-data; stage post-fs-data; expect "two starts, none finished" "disable skip_mount "
install_module; echo B > "$T/firmware"; stage post-fs-data; expect "Android updated" "disable skip_mount "
install_module; echo verify > "$T/status"; stage post-fs-data; stage boot-completed; expect "compiled code not used" "disable skip_mount "
install_module; pid '$$'; stage post-fs-data; stage boot-completed; expect "System UI restarted" "disable skip_mount "
