#!/system/bin/sh
# Runs on a soft reboot, before modules are mounted.
MODDIR=${0%/*}
. "$MODDIR/common.sh"
if [ -f "$MODDIR/.starting" ]; then
  off "the last start did not finish."
elif [ "$(system_id)" != "$(cat "$MODDIR/system_id")" ]; then
  off "Android was updated. Flash the module again."
else
  touch "$MODDIR/.starting"
  rm -f "$MODDIR/skip_mount"
  # Drops an old "Switched itself off" note.
  sed -i "s/^description=.*/$(cat "$MODDIR/description.txt")/" "$MODDIR/module.prop"
fi
