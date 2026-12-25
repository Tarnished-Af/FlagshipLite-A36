#!/system/bin/sh

[ -d "$MODPATH/payload/system" ] && [ -f "$MODPATH/features/files.tsv" ] || abort "! Module payload is incomplete"

# Two modules replacing the same files would fight over them.
_other=/data/adb/modules/a36_highend_blur
if [ -d "$_other" ] && [ ! -f "$_other/disable" ] && [ ! -f "$_other/remove" ]; then
  abort "! The original A36 to Flagship module is still active. Disable it, soft reboot, then flash this again."
fi

# Our blur code is part of this module now. Its uninstall script would take the
# live blur flag out of this module, so it must not run.
_test=/data/adb/modules/a36_own_blur_test
if [ -d "$_test" ]; then
  printf '#!/system/bin/sh\nexit 0\n' > "$_test/uninstall.sh"
  touch "$_test/remove"
  ui_print "- The separate blur test module will be removed at the next soft reboot."
fi
[ "$(getprop ro.build.version.incremental)" = A366EXXUCDZIF ] ||
  ui_print "! Live blur only works on A366EXXUCDZIF. Turn it off on this firmware."

set_perm_recursive "$MODPATH" 0 0 0755 0644
for _s in action.sh boot-completed.sh uninstall.sh bin/a36ff bin/dex-watch.sh; do
  set_perm "$MODPATH/$_s" 0 0 0755
done

# Keep a stock copy of the flag file. The live file may already be patched by
# an earlier version, so every key this module knows goes back to stock first.
ui_print "- Reading /system/etc/floating_feature.xml..."
. "$MODPATH/lib/ff_patch.sh"
mkdir -p "$MODPATH/base"
{ printf 'KEY\tACTION\tVALUE\n'; sed 1d "$MODPATH/patch/feature_flags.tsv" | cut -f 1,3,4; } > "$MODPATH/base/reset.tsv"
ff_patch_file /system/etc/floating_feature.xml "$MODPATH/base/reset.tsv" "$MODPATH/base/floating_feature.xml"
rm -f "$MODPATH/base/reset.tsv"

# Carry over what is applied now, so features you turned off stay off cleanly.
_live="/data/adb/modules/${MODPATH##*/}"
for _s in .applied .remove; do
  [ -f "$_live/$_s" ] && cp "$_live/$_s" "$MODPATH/$_s"
done

ui_print "- Building your feature set..."
sh "$MODPATH/bin/a36ff" apply 2>&1 | while IFS= read -r _l; do ui_print "  $_l"; done
[ -f "$MODPATH/system/etc/floating_feature.xml" ] || abort "! Could not build the feature set"

ui_print "- FlagshipLite A36 installed."
sh "$MODPATH/bin/a36ff" umount | while IFS= read -r _l; do ui_print "  $_l"; done
sh "$MODPATH/bin/a36ff" files | while IFS= read -r _l; do ui_print "  $_l"; done
ui_print "- Choose features on the module's screen in KernelSU Manager."
ui_print "- Use the module Action button before planned cold reboots."
