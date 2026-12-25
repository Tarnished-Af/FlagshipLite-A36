#!/system/bin/sh
MODDIR=$MODPATH
. "$MODPATH/common.sh"
NEW=$MODPATH/system$APP_DIR
OAT=$NEW/oat/arm64

case "$(getprop ro.build.version.incremental)" in
  A366EXXUCDZIF) ;;
  *) abort "! This module only fits firmware A366EXXUCDZIF of the SM-A366E. Nothing was changed." ;;
esac
[ "$KSU_METAMODULE" = hybrid_mount ] || abort "! Hybrid Mount must be on. Nothing was changed."
[ "$(pm path com.android.systemui | tr -d '\r')" = "package:$APK" ] ||
  abort "! System UI does not run from $APK. Nothing was changed."
for other in /data/adb/modules/*/system$APK; do
  # Version 1.0 was first tried under the name a36_sysui_test.
  case "$other" in */a36_quick_panel/*|*/a36_sysui_test/*) continue ;; esac
  [ ! -f "$other" ] || abort "! ${other%%/system/*} also replaces System UI. Remove it, soft reboot, then flash again. Nothing was changed."
done
free=$(df -k /data | tail -n 1 | awk '{print $4}')
[ "$free" -gt 2000000 ] || abort "! This needs 2 GB of free space. Nothing was changed."
chmod 0444 "$MODPATH/tool.dex"

# An update with the same System UI changes takes over the compiled copy.
mkdir -p "$OAT"
reused=
for old in /data/adb/modules/a36_quick_panel /data/adb/modules/a36_sysui_test; do
  [ -f "$old/system$APP_DIR/oat/arm64/SystemUI.odex" ] || continue
  cmp -s "$old/patch.txt" "$MODPATH/patch.txt" || continue
  [ "$(cat "$old/system_id" 2>/dev/null)" = "$(system_id)" ] || continue
  ui_print "- Taking over the compiled System UI of the installed version"
  cp "$old/system$APP_DIR/SystemUI.apk" "$NEW/SystemUI.apk" &&
    cp "$old/system$APP_DIR/oat/arm64/"* "$OAT/" || abort "! Copying failed. Nothing was changed."
  reused=1
  break
done

if [ -z "$reused" ]; then
  ui_print "- Changing 5 small places in a copy of System UI"
  result=$(tool patch "$APK" "$NEW/SystemUI.apk" "$MODPATH/patch.txt")
  case "$result" in
    patched) ;;
    *"code is changed"*) abort "! The changed System UI is running. Turn this module off, soft reboot, then flash again. Nothing was changed." ;;
    *) abort "! $result. Nothing was changed." ;;
  esac

  # Changed code no longer matches the compiled code on the phone, so it is
  # compiled here. Otherwise System UI would start slowly.
  ui_print "- Compiling it. This can take a few minutes; keep the screen on"
  for key in BOOTCLASSPATH DEX2OATBOOTCLASSPATH; do
    value=$(tr '\0' '\n' < "/proc/$(pidof zygote64)/environ" | sed -n "s/^$key=//p")
    [ -n "$value" ] || abort "! Could not read $key. Nothing was changed."
    export "$key=$value"
  done
  # The same shared libraries as the compiled code in use, without their checksums.
  context=
  for old in /data/dalvik-cache/arm64/system_ext@priv-app@SystemUI@SystemUI.apk@classes.dex $APP_DIR/oat/arm64/SystemUI.odex; do
    [ -f "$old" ] || continue
    context=$(head -c 65536 "$old" | tr '\0' '\n' | grep -a -m 1 -A 1 '^classpath$' | tail -n 1 | sed 's/\*[0-9]*//g')
    case "$context" in PCL*) break ;; *) context= ;; esac
  done
  [ -n "$context" ] || abort "! Could not read how System UI was compiled. Nothing was changed."
  /apex/com.android.art/bin/dex2oat64 --dex-file="$NEW/SystemUI.apk" --dex-location="$APK" \
    --oat-file="$OAT/SystemUI.odex" --instruction-set=arm64 --compiler-filter=speed \
    --class-loader-context="$context" > "$MODPATH/compile.txt" 2>&1 ||
    { tail -n 5 "$MODPATH/compile.txt"; abort "! Compiling failed. Nothing was changed."; }
fi

# Ask Android whether it would use the new code, with the copy in place of the
# stock app for this one check only.
ui_print "- Checking that Android accepts the compiled code"
cat > "$MODPATH/check.sh" <<'CHECK'
MODDIR=$1
. "$MODDIR/common.sh"
mount -o bind "$MODDIR/system$APP_DIR" "$APP_DIR" || exit 1
tool which "$APK" "$MODDIR/patch.txt"
tool status "$APK"
umount "$APP_DIR"
CHECK
label=$(/system/bin/ls -Z "$APK" | awk '{print $1}')
set_perm_recursive "$MODPATH" 0 0 0755 0644
set_perm_recursive "$NEW" 0 0 0755 0644 "$label"
box=/data/adb/ksu/bin/busybox
[ -x "$box" ] || abort "! KernelSU's busybox is missing. Nothing was changed."
check=$("$box" unshare -m /system/bin/sh "$MODPATH/check.sh" "$MODPATH" 2>&1)
echo "$check" > "$MODPATH/check.txt"
ui_print "  $(echo "$check" | tr '\n' ' ')"
case "$check" in
  changed*status=speed]*) ;;
  *) abort "! Android would not use this compiled code. Nothing was changed." ;;
esac

# With the original date, Android keeps the app's record instead of reading it anew.
touch -r "$APK" "$NEW/SystemUI.apk"
[ "$(stat -c %Y "$NEW/SystemUI.apk")" = "$(stat -c %Y "$APK")" ] ||
  abort "! Could not keep the file date. Nothing was changed."
system_id > "$MODPATH/system_id"
grep "^description=" "$MODPATH/module.prop" > "$MODPATH/description.txt"
[ ! -d /data/adb/modules/a36_sysui_test ] || touch /data/adb/modules/a36_sysui_test/remove
ui_print "- Ready. Soft reboot once to switch it on."
