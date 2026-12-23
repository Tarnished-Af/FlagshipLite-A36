#!/system/bin/sh
LIB=/system/lib64
sum() { sha256sum "$1" 2>/dev/null | cut -d' ' -f1; }

[ "$(sum $LIB/libandroid_runtime.so)" = 787b05aacd621f8a9fd0e078ce4702afcf9ea721c07355348a3cfb3e9c5cc374 ] &&
[ "$(sum $LIB/libgui.so)" = c542510f0157e0da5967233d8fc15f1aaa5464a9f4930acca4ba322f5d96e544 ] ||
  abort "! These are not the A366EXXUCDZIF stock libraries. Turn Live blur off, soft reboot, then flash again."

# Android has to load this file at startup, or our code never runs.
[ -f $LIB/libcompiler_rt.so ] || abort "! This phone has no libcompiler_rt.so. Nothing was changed."
[ -d "/data/adb/modules/a36_own_blur_test/system" ] ||
  grep -q libcompiler_rt.so "/proc/$(pidof zygote64)/maps" ||
  abort "! Android does not load libcompiler_rt.so at startup. Nothing was changed."

# Our file carries the same open-source helper functions as the original. These
# three only mention its name and were checked; stop if anything else does.
users=$(grep -l libcompiler_rt.so $LIB/*.so /system_ext/lib64/*.so /vendor/lib64/*.so /product/lib64/*.so 2>/dev/null |
  grep -vE '/(libcompiler_rt|libRSCpuRef|libgraphicsenv)\.so$')
[ -z "$users" ] || { ui_print "$users"; abort "! These files also use libcompiler_rt.so. Nothing was changed."; }

MAIN=/data/adb/modules/a36_flagship_clean
[ -f "$MAIN/disable" ] || [ -f "$MAIN/update" ] || [ ! -f "$MAIN/system/etc/floating_feature.xml" ] &&
  abort "! FlagshipLite A36 must be installed, on, and not waiting for a reboot."
[ ! -f "$MAIN/system/lib64/libgui.so" ] || abort "! Turn Live blur off in FlagshipLite and soft reboot first."

set_perm_recursive "$MODPATH" 0 0 0755 0644
set_perm "$MODPATH/system/lib64/libcompiler_rt.so" 0 0 0644 u:object_r:system_lib_file:s0
sh "$MODPATH/flag.sh" on || abort "! Could not turn on the live blur flag. Nothing was changed."
ui_print "- Checks passed, live blur flag on. Soft reboot to test."
