#!/bin/sh
# Builds the module from small stand-in files and exercises every toggle on
# this computer. Uses no Samsung files and no phone.
#
# Usage: sh tests/toggles.sh   (needs python3; uses busybox and mksh if installed)
set -eu

REPO=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
W=$(mktemp -d "${TMPDIR:-/tmp}/a36ff-test.XXXXXX")
trap 'rm -rf "$W"' EXIT
PASS=0
ok() { PASS=$((PASS + 1)); printf '[PASS] %s\n' "$1"; }
die() { printf '[FAIL] %s\n' "$1" >&2; exit 1; }

# --- 1. Real build.sh, stand-in inputs -------------------------------------
mkdir -p "$W/repo" "$W/in" "$W/tools"
cp -r "$REPO/build.sh" "$REPO/module" "$REPO/patch" "$REPO/manifest.json" "$W/repo/"
mkdir "$W/repo/native"; cp -r "$REPO/native/prebuilt" "$W/repo/native/"
cat > "$W/tools/aapt2" <<'T'
#!/usr/bin/env python3
import sys, zipfile
info = zipfile.ZipFile(sys.argv[3]).read("info").decode().split()
if sys.argv[2] == "badging":
    print(f"package: name='{info[0]}' versionCode='{info[1]}'")
else:
    print("uses-permission: name='android.permission.READ_MEDIA_IMAGES'")
T
cat > "$W/tools/apksigner" <<'T'
#!/bin/sh
echo "Signer #1 certificate SHA-256 digest: 340e7a9f"
T
chmod +x "$W/tools/aapt2" "$W/tools/apksigner"
python3 - "$W" <<'P'
import hashlib, json, os, sys, zipfile
w = sys.argv[1]
mp = f"{w}/repo/manifest.json"
m = json.load(open(mp))
def seal(e, data):
    e["size"], e["sha256"] = len(data), hashlib.sha256(data).hexdigest()
for e in m["mediasearch_libs"]:
    seal(e, b"lib " + e["path"].encode())
for i, e in enumerate(m["apks"]):
    p = f"{w}/in/{i}.apk"
    with zipfile.ZipFile(p, "w") as z:
        z.writestr("info", f"{e['package']} {e['versionCode']}")
        for l in m["mediasearch_libs"]:
            if l["apk_package"] == e["package"]:
                z.writestr(l["apk_entry"], b"lib " + l["path"].encode())
    seal(e, open(p, "rb").read())
    e["signing_cert_sha256"] = "34:0E:7A:9F"
json.dump(m, open(mp, "w"))

# Stock flag file: the stock value of every known key plus unrelated keys.
rows = [l.rstrip("\n").split("\t") for l in open(f"{w}/repo/patch/feature_flags.tsv")][1:]
body = [("SEC_FLOATING_FEATURE_LCD_CONFIG_HFR_MODE", "2"), ("SEC_FLOATING_FEATURE_LCD_CONFIG_AOD_REFRESH_RATE", "0")]
body += [(r[0], r[3]) for r in rows if r[2] == "set"]
open(f"{w}/stock.xml", "w").write(
    '<?xml  version="1.0" encoding="UTF-8" ?>\n<SecFloatingFeatureSet>\n'
    + "".join(f"    <{k}>{v}</{k}>\n" for k, v in body) + "</SecFloatingFeatureSet>\n")
P
[ -z "${A36_STOCK_XML:-}" ] || cp "$A36_STOCK_XML" "$W/stock.xml"
PATH="$W/tools:$PATH" sh "$W/repo/build.sh" --apks "$W/in" --out "$W/out" >"$W/build.log" 2>&1 \
  || { cat "$W/build.log"; die "build.sh"; }
ZIP=$(ls "$W"/out/*.zip)
ok "build.sh packs every file and maps it to a feature"
# No tools and no inputs needed for the code-only zip.
sh "$W/repo/build.sh" --no-apks --out "$W/out2" >"$W/build.log" 2>&1 || { cat "$W/build.log"; die "--no-apks"; }
python3 - "$W" "$ZIP" <<'P'
import glob, sys, zipfile
full = {i.filename: i.CRC for i in zipfile.ZipFile(sys.argv[2]).infolist()}
code = {i.filename: i.CRC for i in zipfile.ZipFile(glob.glob(f"{sys.argv[1]}/out2/*code-only.zip")[0]).infolist()}
assert [n for n in code if n.endswith((".apk", ".so"))] == ["payload/system/lib64/libcompiler_rt.so", "assets/apks/DexButton_1.0.apk"]  # our own
missing = {n for n in full if n not in code}
assert len(missing) == 7 + 4, missing            # APKs, MediaSearch libraries
P
ok "--no-apks leaves out exactly the APKs and what is inside them"

# --- 2. Reference: what 1.11.3 puts on the phone, with our blur file ---------------------------
cat > "$W/ref.sh" <<'T'
abort() { echo "$1" >&2; exit 1; }
. "$1/repo/module/lib/ff_patch.sh"
ff_patch_file "$1/stock.xml" "$1/repo/patch/floating_feature.patch.tsv" "$1/ref.xml"
T
sh "$W/ref.sh" "$W"
python3 - "$W" <<'P'
import json, sys
w = sys.argv[1]
m = json.load(open(f"{w}/repo/manifest.json"))
p = [e.get("module_path") or e["path"] for e in m["apks"] if not e.get("optional")]
p += [e["path"] for k in ("mediasearch_libs", "generated_xmls", "own") for e in m[k]]
open(f"{w}/ref.files", "w").write("".join(x + "\n" for x in sorted(p + ["system/etc/floating_feature.xml"]) if x.startswith("system/")))
P

cat > "$W/compare.py" <<'P'
# compare.py <work> <module> <on features...>: is the built module exactly right?
import json, os, re, sys
w, mod, on = sys.argv[1], sys.argv[2], set(sys.argv[3:])
kv = lambda p: re.findall(r"<(SEC_\w+)>([^<]*)</\1>", open(p).read())
got = kv(f"{mod}/system/etc/floating_feature.xml")
assert len(got) == len(dict(got)), "duplicate keys"
stock, ref = dict(kv(f"{w}/stock.xml")), dict(kv(f"{w}/ref.xml"))
want = dict(stock)
for l in open(f"{w}/repo/patch/feature_flags.tsv").read().splitlines()[1:]:
    k, f = l.split("\t")[:2]
    if f in on:
        want.pop(k, None)
        if k in ref: want[k] = ref[k]
assert dict(got) == want, set(want.items()) ^ set(got)
fmap = dict(l.split("\t") for l in open(f"{mod}/features/files.tsv").read().splitlines())
exp = {p for p, f in fmap.items() if f in on and p.startswith("system/")} | {"system/etc/floating_feature.xml"}
have = {os.path.relpath(os.path.join(r, f), mod) for r, _, fs in os.walk(f"{mod}/system") for f in fs}
assert have == exp, have ^ exp
for p in have - {"system/etc/floating_feature.xml"}:
    assert open(f"{mod}/{p}", "rb").read() == open(f"{mod}/payload/{p}", "rb").read(), p
assert bool(open(f"{mod}/system.prop").read()) == ("live_blur" in on), "system.prop"
json.loads(os.popen(f"A36FF_CONF_DIR={mod}/../../conf sh {mod}/bin/a36ff json").read())
P

# --- 3. Run the same checks in every shell we have -------------------------
suite() {
  SH=$1; NAME=$2; R="$W/run-$NAME"; M="$R/modules/a36_flagship_clean"; CALLS="$R/calls"
  mkdir -p "$M" "$R/bin" "$R/sys"
  python3 -c 'import sys,zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])' "$ZIP" "$M"
  : > "$CALLS"; echo enabled > "$R/ss"; echo boot-1 > "$R/boot"
  cat > "$R/bin/pm" <<T
#!/bin/sh
echo "pm \$*" >> "$CALLS"
S=\$(cat "$R/ss")
case "\$*" in
  "list packages -d"*) [ "\$S" = disabled ] && echo package:com.samsung.android.smartsuggestions ;;
  "list packages -s com.samsung.android.offline"*) ;;
  "list packages -s"*) echo "package:\$4" ;;
  "install "*) N=\$(wc -c | tr -d ' '); [ "\$N" = "\$4" ] || exit 1; echo "\$N" > "$R/app-size" ;;
  "list packages"*) echo package:com.samsung.android.smartsuggestions ;;
  disable-user*) [ "\$S" = stuck ] && exit 1; echo disabled > "$R/ss" ;;
esac
exit 0
T
  for t in am cmd; do printf '#!/bin/sh\necho "%s $*" >> "%s"\n' $t "$CALLS" > "$R/bin/$t"; done
  printf '#!/bin/sh\necho "    versionCode=$(cat "%s/code-$2" 2>/dev/null) minSdk=33"\n' "$R" > "$R/bin/dumpsys"
  chmod +x "$R/bin/pm" "$R/bin/am" "$R/bin/cmd" "$R/bin/dumpsys"
  mkdir -p "$R/dl"
  ff() {
    PATH="$R/bin:$PATH" A36FF_SHELL=1 A36FF_NO_LABEL=1 A36FF_FLUSH_WAIT=0 A36FF_BOOT_ID="$R/boot" \
      A36FF_CONF_DIR="$R/conf" A36FF_SYSROOT="$R/sys" A36FF_DOWNLOADS="$R/dl" A36FF_DATA="$R" $SH "$M/bin/a36ff" "$@"
  }
  check() { python3 "$W/compare.py" "$W" "$M" "$@"; }

  # Base file as customize.sh makes it, from an already patched live file.
  mkdir -p "$M/base"
  { printf 'KEY\tACTION\tVALUE\n'; sed 1d "$M/patch/feature_flags.tsv" | cut -f 1,3,4; } > "$R/reset.tsv"
  # shellcheck disable=SC2016
  $SH -c 'abort() { echo "$1" >&2; exit 1; }; . "$1/lib/ff_patch.sh"; ff_patch_file "$2" "$3" "$1/base/floating_feature.xml"' \
    x "$M" "$W/ref.xml" "$R/reset.tsv"
  python3 - "$W/stock.xml" "$M/base/floating_feature.xml" <<'P'
import re, sys
a, b = (dict(re.findall(r"<(SEC_\w+)>([^<]*)</\1>", open(p).read())) for p in sys.argv[1:])
assert a == b, set(a.items()) ^ set(b.items())
P
  ok "$NAME: stock flags are recovered from a file that is already patched"

  ALL=$(ls "$M/features" | sed -n 's/\.prop$//p' | grep -v '\.system$' | tr '\n' ' ')
  ff apply >/dev/null
  check $ALL
  (cd "$M" && find system -type f | sort) | cmp - "$W/ref.files"
  python3 - "$W/ref.xml" "$M/system/etc/floating_feature.xml" <<'P'
import re, sys
a, b = (dict(re.findall(r"<(SEC_\w+)>([^<]*)</\1>", open(p).read())) for p in sys.argv[1:])
assert a == b
P
  cmp "$M/system.prop" "$REPO/module/features/live_blur.system.prop"
  grep -q disable-user "$CALLS" && die "$NAME: default apply disabled an app"
  ok "$NAME: everything on equals 1.11.3 (flags, files, system.prop)"

  for f in $ALL; do
    rest=$(echo " $ALL" | sed "s/ $f / /")
    ff off "$f" >/dev/null; check $rest
    ff on "$f" >/dev/null; check $ALL
  done
  ok "$NAME: each feature off, then on again"

  # shellcheck disable=SC2086
  ff off $ALL >/dev/null; check
  for f in $ALL; do ff on "$f" >/dev/null; check "$f"; ff off "$f" >/dev/null; done
  ok "$NAME: all off, and each feature on alone"

  echo enabled > "$R/ss"; ff on now_brief >/dev/null
  ff off now_brief >/dev/null
  [ "$(cat "$R/ss")" = disabled ] || die "$NAME: Smart Suggestions left enabled"
  echo enabled > "$R/ss"; ff on now_brief >/dev/null
  echo stuck > "$R/ss"
  if ff off now_brief >/dev/null 2>&1; then die "$NAME: ignored a failed disable"; fi
  check now_brief
  grep -q '^now_brief=on$' "$R/conf/features.conf" || die "$NAME: failed apply changed the config"
  ok "$NAME: Now Brief off disables Smart Suggestions first; a failure changes nothing"

  mv "$M/payload/system/priv-app/HWResourceShare/HWResourceShare.apk" "$R/x"
  ff on camera_share | grep -q '^Waiting: Camera Share' || die "$NAME: missing file not reported"
  check now_brief; ff list | grep -q '^camera_share  *wait' || die "$NAME: wait state"
  ff off camera_share >/dev/null
  mv "$R/x" "$M/payload/system/priv-app/HWResourceShare/HWResourceShare.apk"; mv "$M/patch/feature_flags.tsv" "$R/x"
  if ff on extras >/dev/null 2>&1; then die "$NAME: ignored a failed build"; fi
  mv "$R/x" "$M/patch/feature_flags.tsv"; check now_brief
  [ ! -e "$M/.build" ] && [ ! -e "$M/.lock" ] || die "$NAME: leftovers"
  if ff on nonsense >/dev/null 2>&1; then die "$NAME: accepted an unknown feature"; fi
  if ff apply animations=maybe >/dev/null 2>&1; then die "$NAME: accepted a bad value"; fi
  ok "$NAME: a broken build or bad name leaves the module as it was"

  before=$(ls "$M/.old" | wc -l); echo boot-2 > "$R/boot"
  ff booted; [ "$before" -gt 0 ] && [ -z "$(ls "$M/.old")" ] || die "$NAME: old folders"
  ff list | grep -q 'Soft reboot needed' && die "$NAME: reboot flag stuck"
  ff on animations >/dev/null; [ "$(ls "$M/.old")" = boot-2.0 ] || die "$NAME: live folder not kept"
  ff list | grep -q 'Soft reboot needed' || die "$NAME: reboot flag missing"
  ok "$NAME: folders that may be mounted are kept until the next full boot"

  cp -r "$M/system" "$R/sys/"; ff check >/dev/null || die "$NAME: check"
  mkdir -p "$R/sys/system/lib64"; cp "$M/payload/system/lib64/libcompiler_rt.so" "$R/sys/system/lib64/"
  if ff check > "$R/c"; then die "$NAME: check missed a leftover"; fi
  grep -q 'LEFTOVER system/lib64/libcompiler_rt.so' "$R/c" || die "$NAME: check"
  ok "$NAME: check finds files that should not be there"

  # Apps in /data. The model is not bundled, so it must come from Download.
  PE=com.sec.android.mimage.photoretouching; LM=com.samsung.android.offline.languagemodel; DB=io.github.tarnishedaf.dexbutton
  # shellcheck disable=SC2086
  ff on $ALL >/dev/null; rm -f "$M/.remove"; mv "$CALLS" "$CALLS.apps"; : > "$CALLS"
  if ff apps > "$R/a"; then die "$NAME: missing model not reported"; fi
  grep -q '^Installed PhotoEditor' "$R/a" && grep -q '^OfflineLanguageModel.*is not installed' "$R/a" || die "$NAME: apps"
  LMF=$(ls "$W"/out/OfflineLanguageModel*.apk)
  tr 'a-z' 'b-za' < "$LMF" > "$R/dl/bad.apk"
  if ff install offline_llm > "$R/a"; then die "$NAME: installed a damaged file"; fi
  grep -q 'damaged' "$R/a" || die "$NAME: damaged file message"
  rm "$R/dl/bad.apk"; cp "$LMF" "$R/dl/renamed (1).apk"
  ff install offline_llm | grep -q '^Installed OfflineLanguageModel' || die "$NAME: install from Download"
  [ "$(cat "$R/app-size")" = "$(wc -c < "$LMF" | tr -d ' ')" ] || die "$NAME: wrong file installed"
  grep -q "^cmd statusbar add-tile $DB/.DexTile" "$CALLS" || die "$NAME: DeX button not added"
  echo 390916100 > "$R/code-$PE"; echo 1 > "$R/code-$DB"; echo 400119000 > "$R/code-$LM"; : > "$CALLS"
  ff apps; grep -q '^pm install' "$CALLS" && die "$NAME: reinstalled a current app"
  ok "$NAME: apps install once, by size and checksum, under any file name"

  ff off photo_assist offline_llm >/dev/null
  grep -q '^pm uninstall' "$CALLS" && die "$NAME: removed an app before the reboot"
  ff on photo_assist >/dev/null; ff apps >/dev/null
  grep '^pm uninstall' "$CALLS" > "$R/a" || true
  echo "pm uninstall $LM" | cmp - "$R/a" || die "$NAME: wrong removal"
  : > "$CALLS"; ff apps; grep -q '^pm uninstall' "$CALLS" && die "$NAME: removed an app twice"
  ff off photo_assist >/dev/null; ff apps >/dev/null
  grep -Fxq "pm uninstall-system-updates $PE" "$CALLS" || die "$NAME: Photo Editor not reverted"
  ok "$NAME: turning a feature off removes only its own app, after the reboot, once"
  mv "$CALLS.apps" "$CALLS"

  # A zip without Samsung files, filled from Download.
  FULL=$M; M="$R/two/modules/a36_flagship_clean"; mkdir -p "$M"; rm -rf "$R/conf" "$R/dl"; mkdir -p "$R/dl/sub"
  python3 -c 'import sys,zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])' "$W"/out2/*code-only.zip "$M"
  mkdir -p "$M/base"; cp "$FULL/base/floating_feature.xml" "$M/base/"
  FREE="animations aod_wallpaper camera_gallery dex extras live_blur offline_llm photo_assist"
  echo enabled > "$R/ss"
  : > "$CALLS"; ff apply | grep -q '^Waiting: Galaxy AI core' || die "$NAME: waiting not reported"
  # shellcheck disable=SC2086
  check $FREE
  [ ! -e "$M/.remove" ] || die "$NAME: missing files planned an app removal"
  [ "$(ff files | grep -c 'https://www.apkmirror.com')" = 6 ] || die "$NAME: download pages"
  i=0; for f in "$W"/in/*; do i=$((i + 1)); cp "$f" "$R/dl/sub/file ($i)"; done
  AI=$(awk -F '\t' '$5 ~ /^SamsungAiCore/ { print $4 }' "$M/features/needs.tsv")
  for f in "$R"/dl/sub/*; do
    case "$(sha256sum "$f")" in *"$AI"*) mv "$f" "$R/ai"; tr 'a-z' 'b-za' < "$R/ai" > "$f" ;; esac
  done
  ff import > "$R/a"; grep -q 'SamsungAiCore.*damaged' "$R/a" || die "$NAME: damaged APK accepted"
  # shellcheck disable=SC2046
  check $(echo "$ALL" | sed 's/galaxy_ai_core//')
  mv "$R/ai" "$R/dl/ai.apk"; ff import >/dev/null; check $ALL
  (cd "$M" && find system payload -type f ! -name '*.part' | sort) > "$R/a"
  (cd "$FULL" && ff_sys=$(cat "$W/ref.files") && printf '%s\n' "$ff_sys"; cd "$FULL" && find payload -type f) | sort | cmp - "$R/a" \
    || die "$NAME: imported module differs from the full one"
  ok "$NAME: a code-only zip works alone, and equals the full one once files are in Download"

  rm -rf "$R/dl"; mkdir "$R/dl"; OLD=$M; M="$R/two/modules_update/a36_flagship_clean"; mkdir -p "$M"
  python3 -c 'import sys,zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])' "$W"/out2/*code-only.zip "$M"
  mkdir -p "$M/base"; cp "$OLD/base/floating_feature.xml" "$M/base/"
  ff apply >/dev/null; check $ALL
  rm -rf "$M/payload" "$M/system" "$OLD/payload"
  python3 -c 'import sys,zipfile; zipfile.ZipFile(sys.argv[1]).extractall(sys.argv[2])' "$W"/out2/*code-only.zip "$M"
  ff apply >/dev/null; check $ALL
  ok "$NAME: updating reuses the files already installed, also from version 1.x"

  if grep -Ev '^(am force-stop|pm (list packages|disable-user --user 0)) ?.*com.samsung.android.smartsuggestions$' "$CALLS"; then
    die "$NAME: unexpected package command"
  fi
  ok "$NAME: switching features runs no other package command"

  # Samsung DeX: the picker first, then the touchpad once a screen is connected.
  mv "$R/bin/dumpsys" "$R/bin/dumpsys.apps"
  printf '#!/bin/sh\ncat "%s/display"\n' "$R" > "$R/bin/dumpsys"; chmod +x "$R/bin/dumpsys"
  echo '    mBaseDisplayInfo=DisplayInfo{"TV", displayId 6, FLAG_WIFI_DISPLAY}' > "$R/display"
  export A36FF_DEX_POLL=0.1 A36FF_DEX_SETTLE=0
  rm -f "$M/.booted"; ff dex >/dev/null 2>&1 && die "$NAME: DeX opened while it is off"
  ff booted; : > "$CALLS"
  ff dex touchpad 2>/dev/null && die "$NAME: touchpad opened without a DeX screen"
  ff dex >/dev/null; sleep 0.5
  [ "$(grep -c . "$CALLS")" = 1 ] && grep -q ConnectivityDialogHostActivity "$CALLS" || die "$NAME: DeX picker"
  echo '    mBaseDisplayInfo=DisplayInfo{"TV", displayId 7, FLAG_WIRELESS_DEX_DISPLAY}' > "$R/display"
  i=0; while [ "$i" -lt 50 ] && ! grep -q TouchpadActivity "$CALLS"; do sleep 0.1; i=$((i + 1)); done
  ff dex touchpad
  [ "$(grep -c TouchpadActivity "$CALLS")" = 2 ] || die "$NAME: DeX touchpad"
  mv "$R/bin/dumpsys.apps" "$R/bin/dumpsys"
  ok "$NAME: DeX opens the picker, then the touchpad once a screen is connected"
}

# The shells run side by side; each works in its own folder.
PIDS=""
run() { if command -v "${1%% *}" >/dev/null; then suite "$1" "$2" > "$W/log-$2" 2>&1 & PIDS="$PIDS $!:$2"; fi; }
run sh sh
run "busybox sh" busybox
run mksh mksh
BAD=0
for p in $PIDS; do
  wait "${p%%:*}" || BAD=1
  cat "$W/log-${p#*:}"
done
[ "$BAD" = 0 ] || die "see above"

grep -h '^[a-z]*=' "$REPO"/module/features/*[!m].prop 2>/dev/null | grep '["\\]' && die "quotes in a feature file"
printf 'All %s checks passed.\n' "$((PASS + $(cat "$W"/log-* | grep -c '^\[PASS\]')))"
