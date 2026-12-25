#!/system/bin/sh
# DFRoot runs this while stock System UI is already running, so the changed copy
# waits for the soft reboot. A leftover marker means the phone was force
# restarted during the last start.
MODDIR=${0%/*}
. "$MODDIR/common.sh"
[ ! -f "$MODDIR/.starting" ] || off "the last start did not finish."
touch "$MODDIR/skip_mount"
