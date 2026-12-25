#!/system/bin/sh
# Runs after Android finishes booting with KernelSU active.
MODDIR=${0%/*}

# Wait briefly for PackageManager / users to be ready after soft reboot.
ATTEMPTS=0
while [ "$ATTEMPTS" -lt 30 ]; do
  if [ "$(getprop sys.boot_completed)" = "1" ] && pm list users >/dev/null 2>&1; then
    break
  fi
  sleep 1
  ATTEMPTS=$((ATTEMPTS + 1))
done

pm list users >/dev/null 2>&1 || exit 0
LOG_FILE=/data/local/tmp/a36flagship.log
note() {
  log -t a36flagship "$1"
  echo "$(date '+%F %T') $1" >> "$LOG_FILE"
}
enabled() { sh "$MODDIR/bin/a36ff" enabled "$1"; }

rm -f "$LOG_FILE"
note "boot-completed.sh started"
sh "$MODDIR/bin/a36ff" booted
note "Features on: $(cat "$MODDIR/.booted" 2>/dev/null)"

# Re-enable SmartSuggestions (disabled before cold reboots to prevent F4 on stock).
SS_PKG="com.samsung.android.smartsuggestions"
if enabled now_brief && pm list packages -d --user 0 "$SS_PKG" 2>/dev/null | grep -Fxq "package:$SS_PKG"; then
  if pm enable --user 0 "$SS_PKG" >/dev/null 2>&1; then
    note "Re-enabled $SS_PKG for user 0"
  else
    note "Failed to re-enable $SS_PKG for user 0"
  fi
fi

# Install or remove the apps that live in /data, to match the chosen features.
sh "$MODDIR/bin/a36ff" apps 2>&1 | while IFS= read -r LINE; do note "$LINE"; done

# A soft reboot leaves an old watcher running.
pkill -f "$MODDIR/bin/dex-watch.sh" 2>/dev/null
if enabled dex; then
  setsid sh "$MODDIR/bin/dex-watch.sh" </dev/null >/dev/null 2>&1 &
  note "DeX watcher started"
fi

# Grant missing runtime permissions (e.g. after cold-reboot reinstall of overlaid priv-apps).
grant_if_missing() {
  [ -n "$2" ] && [ -n "$(pm path "$1" 2>/dev/null)" ] || return 0
  dumpsys package "$1" 2>/dev/null | grep -Fq "${2}: granted=true" && return 0
  if pm grant --user 0 "$1" "$2" >/dev/null 2>&1; then
    note "Granted $2 to $1 for user 0"
  else
    note "Failed to grant $2 to $1 for user 0"
  fi
}

if enabled nl_search; then
  grant_if_missing "com.samsung.mediasearch" "android.permission.READ_MEDIA_IMAGES"
  grant_if_missing "com.samsung.mediasearch" "android.permission.READ_MEDIA_VIDEO"
  grant_if_missing "com.samsung.mediasearch" "android.permission.ACCESS_MEDIA_LOCATION"
fi

exit 0
