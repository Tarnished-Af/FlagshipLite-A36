#!/bin/sh
# Negative test suite for build.sh: verifies refusal of a wrong-version APK,
# naming the file it needs.
#
# Usage:
#   APKS_PRIV_DIR=<dir with the 6 priv-app APK folders> \
#   APKS_EXTRA_DIR=<dir with PhotoEditor and OfflineLanguageModel APKs> \
#   sh tests/refuse_wrong_inputs.sh
# Both variables must be set (or passed as --apks-priv/--apks-extra).

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
BUILD_SH="$REPO_DIR/build.sh"
MANIFEST="$REPO_DIR/manifest.json"

APKS_PRIV_DIR="${APKS_PRIV_DIR:-}"
APKS_EXTRA_DIR="${APKS_EXTRA_DIR:-}"

while [ "$#" -gt 0 ]; do
  case "$1" in
    --apks-priv) APKS_PRIV_DIR="$2"; shift 2 ;;
    --apks-extra) APKS_EXTRA_DIR="$2"; shift 2 ;;
    *)
      printf 'Usage: %s [--apks-priv <dir>] [--apks-extra <dir>]\n' "$0" >&2
      exit 2
      ;;
  esac
done

if [ -z "$APKS_PRIV_DIR" ] || [ -z "$APKS_EXTRA_DIR" ]; then
  printf 'Usage: APKS_PRIV_DIR=<dir> APKS_EXTRA_DIR=<dir> %s (both required)\n' "$0" >&2
  exit 2
fi

[ -x "$BUILD_SH" ] || { printf 'ERROR: build.sh not executable: %s\n' "$BUILD_SH" >&2; exit 1; }
command -v python3 >/dev/null 2>&1 || { printf 'ERROR: python3 required\n' >&2; exit 1; }

WORK=$(mktemp -d /tmp/flagshiplite-refuse.XXXXXX)
cleanup() {
  rm -rf "$WORK"
}
trap cleanup EXIT INT TERM

mkdir -p "$WORK/apks_ok" "$WORK/apks_wrong" "$WORK/out_a"

# Locate the 8 APKs and stage them via symlinks (no multi-GB copies).
PHOTO_APK=$(find "$APKS_EXTRA_DIR" -maxdepth 1 -type f -name 'com.sec.android.mimage.photoretouching_*.apk' | head -n 1)
OLL_APK=$(find "$APKS_EXTRA_DIR" -maxdepth 1 -type f -name 'com.samsung.android.offline.languagemodel_*.apk' | head -n 1)
[ -n "$PHOTO_APK" ] && [ -f "$PHOTO_APK" ] || { printf 'ERROR: PhotoEditor APK not found in %s\n' "$APKS_EXTRA_DIR" >&2; exit 1; }
[ -n "$OLL_APK" ] && [ -f "$OLL_APK" ] || { printf 'ERROR: OfflineLanguageModel APK not found in %s\n' "$APKS_EXTRA_DIR" >&2; exit 1; }

ln -s "$PHOTO_APK" "$WORK/apks_ok/PhotoEditor.apk"
ln -s "$OLL_APK" "$WORK/apks_ok/OfflineLanguageModel.apk"
ln -s "$OLL_APK" "$WORK/apks_wrong/OfflineLanguageModel.apk"

for sub in BixbyInterpreter HWResourceShare MediaSearch SamsungAiCore SamsungSmartSuggestions SemanticSearchCore; do
  apk_path="$APKS_PRIV_DIR/$sub/$sub.apk"
  [ -f "$apk_path" ] || { printf 'ERROR: Missing APK: %s\n' "$apk_path" >&2; exit 1; }
  ln -s "$apk_path" "$WORK/apks_ok/$sub.apk"
  ln -s "$apk_path" "$WORK/apks_wrong/$sub.apk"
done

# Scenario (a): replace PhotoEditor with a different-package/versionCode APK renamed as PhotoEditor.
ln -s "$APKS_PRIV_DIR/SemanticSearchCore/SemanticSearchCore.apk" \
  "$WORK/apks_wrong/com.sec.android.mimage.photoretouching_wrong_version.apk"

PASS=0
FAIL=0

run_expect_fail() {
  _label="$1"
  _out_dir="$2"
  shift 2
  _log="$WORK/log_${_label}.txt"
  set +e
  "$@" >"$_log" 2>&1
  _rc=$?
  set -e
  if [ "$_rc" -eq 0 ]; then
    printf '[FAIL] %s: expected non-zero exit, got 0\n' "$_label"
    cat "$_log"
    FAIL=$((FAIL + 1))
    return 1
  fi
  if find "$_out_dir" -maxdepth 1 -name '*.zip' | grep -q .; then
    printf '[FAIL] %s: unexpected output zip created\n' "$_label"
    FAIL=$((FAIL + 1))
    return 1
  fi
  return 0
}

# (a) Wrong-version APK
if run_expect_fail "scenario_a_wrong_apk" "$WORK/out_a" \
  "$BUILD_SH" --apks "$WORK/apks_wrong" --out "$WORK/out_a"; then
  if grep -q "com.sec.android.mimage.photoretouching" "$WORK/log_scenario_a_wrong_apk.txt" \
    && grep -q "com.sec.android.mimage.photoretouching_wrong_version.apk" "$WORK/log_scenario_a_wrong_apk.txt"; then
    printf '[PASS] Scenario (a) wrong-version APK refused with offending file named:\n'
    grep '^ERROR:' "$WORK/log_scenario_a_wrong_apk.txt" | head -n 2
    PASS=$((PASS + 1))
  else
    printf '[FAIL] Scenario (a) error did not name expected package and offending file:\n'
    cat "$WORK/log_scenario_a_wrong_apk.txt"
    FAIL=$((FAIL + 1))
  fi
fi

printf 'SUMMARY: PASS=%d FAIL=%d\n' "$PASS" "$FAIL"
[ "$FAIL" -eq 0 ]
