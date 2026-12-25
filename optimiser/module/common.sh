# Shared by the installer and the scripts. MODDIR must be set.
APP_DIR=/system_ext/priv-app/SystemUI
APK=$APP_DIR/SystemUI.apk
tool() { CLASSPATH=$MODDIR/tool.dex /system/bin/app_process /system/bin Tool "$@" 2>&1; }
# The compiled code only fits this firmware and these Android components.
system_id() { { getprop ro.build.version.incremental; ls -d /apex/*@* | sort; } | sha256sum | cut -d' ' -f1; }
# Stock System UI from the next soft reboot on, until switched on again in KernelSU.
off() {
  touch "$MODDIR/disable" "$MODDIR/skip_mount"
  rm -f "$MODDIR/.starting"
  echo "$(date) off: $1" >> "$MODDIR/log.txt"
  sed -i "s/^description=.*/description=Switched itself off: $1/" "$MODDIR/module.prop"
}
