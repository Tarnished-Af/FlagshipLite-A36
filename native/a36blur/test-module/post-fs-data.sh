#!/system/bin/sh
# If the last start never finished, switch this module off.
MODDIR=${0%/*}
if [ -f "$MODDIR/.starting" ]; then
  touch "$MODDIR/disable" "$MODDIR/skip_mount"
  rm -f "$MODDIR/.starting"
  sh "$MODDIR/flag.sh" off
else
  touch "$MODDIR/.starting"
fi
