#!/system/bin/sh
# Safe uninstall: leave all stock apps enabled and all /data permissions and app data intact.
# Only our own DeX button app is removed, once Android is ready.
(
  i=0
  until pm list users >/dev/null 2>&1 || [ "$i" -ge 60 ]; do sleep 5; i=$((i + 1)); done
  pm uninstall io.github.tarnishedaf.dexbutton
) </dev/null >/dev/null 2>&1 &
exit 0
