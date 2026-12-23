#!/system/bin/sh
# flag.sh on|off: add or remove the live blur flag in FlagshipLite's flag file.
KEY=SEC_FLOATING_FEATURE_GRAPHICS_SUPPORT_3D_SURFACE_TRANSITION_FLAG
FF=${FF:-/data/adb/modules/a36_flagship_clean/system/etc/floating_feature.xml}
[ -f "$FF" ] || exit 1
new=$FF.blurtest
grep -v "<$KEY>" "$FF" > "$new"
if [ "$1" = on ]; then
  sed "s|^\(.*\)</SecFloatingFeatureSet>|    <$KEY>TRUE</$KEY>\n\1</SecFloatingFeatureSet>|" "$new" > "$new.2" && mv "$new.2" "$new"
  grep -q "<$KEY>TRUE</$KEY>" "$new" || { rm -f "$new"; exit 1; }
fi
grep -q '</SecFloatingFeatureSet>' "$new" || { rm -f "$new"; exit 1; }
chmod 0644 "$new"
if [ -z "$TEST" ]; then
  chown 0:0 "$new" && chcon u:object_r:system_file:s0 "$new" || { rm -f "$new"; exit 1; }
fi
mv "$new" "$FF"
