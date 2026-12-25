#!/system/bin/sh
MODDIR=${0%/*}
. "$MODDIR/common.sh"
# Right after DFRoot, System UI is still stock.
[ ! -f "$MODDIR/skip_mount" ] || exit 0
(
  sleep 10
  first=$(pidof com.android.systemui)
  sleep 60
  last=$(pidof com.android.systemui)
  status=$(tool status "$APK")
  echo "$(date) System UI $first, 60 s later $last, $status" >> "$MODDIR/log.txt"
  case "$status" in
    *status=speed]*) ;;
    *) off "Android stopped using the compiled code. Flash the module again."; exit ;;
  esac
  if [ -z "$first" ] || [ "$first" != "$last" ]; then
    off "System UI restarted during its first minute."
    exit
  fi
  rm -f "$MODDIR/.starting"
) &
