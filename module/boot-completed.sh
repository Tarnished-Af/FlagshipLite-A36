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

# Install the bundled /data/app APK (PhotoEditor) on fresh/factory-reset installs (never downgrades).
# The OfflineLanguageModel APK is no longer bundled; it is a separate release file the user installs once.
ensure_apk() {
  PKG="$1"
  TARGET_VER="$2"
  APK="$MODDIR/assets/apks/$3"
  [ -f "$APK" ] || return 0
  CUR_VER=$(dumpsys package "$PKG" 2>/dev/null | sed -n 's/.*versionCode=\([0-9][0-9]*\).*/\1/p' | head -n 1)
  if [ -z "$CUR_VER" ] || [ "$CUR_VER" -lt "$TARGET_VER" ] 2>/dev/null; then
    SIZE=$(wc -c < "$APK" 2>/dev/null | tr -d ' ')
    if [ -n "$SIZE" ] && [ "$SIZE" -gt 0 ] 2>/dev/null; then
      if pm install -r -S "$SIZE" < "$APK" >/dev/null 2>&1; then
        note "Installed $3"
      else
        note "Failed to install $3"
      fi
    fi
  fi
}

enabled photo_assist && ensure_apk "com.sec.android.mimage.photoretouching" "390916100" "PhotoEditor_3.9.09.16.apk"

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
