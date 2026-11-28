#!/system/bin/sh
# Safe Cold Reboot helper for KernelSU Manager's Action button.
# Disables SamsungSmartSuggestions before cold reboot to prevent F4 crash on stock.

MODDIR=${0%/*}
PKG="com.samsung.android.smartsuggestions"

echo "A36 to Flagship: Safe Cold Reboot"
echo
echo "This disables SmartSuggestions for user 0 so stock boot stays clean,"
echo "then performs a cold reboot. (boot-completed.sh re-enables it after"
echo "you run DFRoot + Soft Reboot.)"
echo
echo "VOLUME DOWN: confirm cold reboot"
echo "VOLUME UP:   cancel (15s timeout)"

EVENT_FILE=$(mktemp "$MODDIR/.reboot-key.XXXXXX") || exit 1
EVENT_PID=
cleanup() {
  if [ -n "$EVENT_PID" ]; then
    kill "$EVENT_PID" 2>/dev/null || true
    wait "$EVENT_PID" 2>/dev/null || true
  fi
  rm -f "$EVENT_FILE"
}
trap cleanup EXIT
trap 'exit 130' INT TERM

getevent -ql > "$EVENT_FILE" 2>/dev/null &
EVENT_PID=$!
ATTEMPTS=0
CHOICE=
while [ "$ATTEMPTS" -lt 150 ] && kill -0 "$EVENT_PID" 2>/dev/null; do
  CHOICE=$(awk '
    /EV_KEY[[:space:]]+KEY_VOLUMEDOWN[[:space:]]+DOWN/ { print "down"; exit }
    /EV_KEY[[:space:]]+KEY_VOLUMEUP[[:space:]]+DOWN/ { print "up"; exit }
  ' "$EVENT_FILE")
  [ -n "$CHOICE" ] && break
  sleep 0.1
  ATTEMPTS=$((ATTEMPTS + 1))
done
cleanup
EVENT_PID=
trap - EXIT INT TERM

if [ "$CHOICE" != "down" ]; then
  echo "Cancelled."
  exit 0
fi

echo "Disabling $PKG..."
am force-stop "$PKG" >/dev/null 2>&1 || true
if ! pm disable-user --user 0 "$PKG"; then
  echo "ERROR: failed to disable $PKG. Reboot cancelled."
  exit 1
fi
echo "Waiting for PackageManager to flush settings..."
sleep 11
sync
echo "Rebooting..."
svc power reboot || reboot
