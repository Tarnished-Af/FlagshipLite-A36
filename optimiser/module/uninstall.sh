#!/system/bin/sh
# Puts back what the optimiser changed. KernelSU runs this early in a start and
# then deletes the module, so a copy waits until Android is ready.
MODDIR=${0%/*}
STATE=/data/adb/a36_optimiser
[ -s "$STATE/changed" ] || { rm -rf "$STATE"; exit 0; }
cp "$MODDIR/a36opt" "$STATE/a36opt"
(
  n=0
  until [ "$(getprop sys.boot_completed)" = 1 ] && pm path android >/dev/null 2>&1; do
    [ $n -lt 60 ] || exit
    sleep 5
    n=$((n + 1))
  done
  sleep 20
  sh "$STATE/a36opt" undo && rm -rf "$STATE"
) >/dev/null 2>&1 </dev/null &
