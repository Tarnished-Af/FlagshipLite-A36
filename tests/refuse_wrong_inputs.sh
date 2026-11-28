#!/bin/sh
# Negative test suite for build.sh: verifies refusal on wrong-version APK,
# tampered upstream payload (sha256 mismatch), and missing upstream archive.
#
# Usage:
#   APKS_PRIV_DIR=<dir with the 6 priv-app APK folders> \
#   APKS_EXTRA_DIR=<dir with PhotoEditor and OfflineLanguageModel APKs> \
#   UPSTREAM_ZIP=<a36toflagshipdev10007.zip> \
#   sh tests/refuse_wrong_inputs.sh
# All three variables must be set (or passed as --apks-priv/--apks-extra/--upstream).

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
BUILD_SH="$REPO_DIR/build.sh"
MANIFEST="$REPO_DIR/manifest.json"

APKS_PRIV_DIR="${APKS_PRIV_DIR:-}"
APKS_EXTRA_DIR="${APKS_EXTRA_DIR:-}"
UPSTREAM_ZIP="${UPSTREAM_ZIP:-}"

while [ "$#" -gt 0 ]; do
  case "$1" in
    --apks-priv) APKS_PRIV_DIR="$2"; shift 2 ;;
    --apks-extra) APKS_EXTRA_DIR="$2"; shift 2 ;;
    --upstream) UPSTREAM_ZIP="$2"; shift 2 ;;
    *)
      printf 'Usage: %s [--apks-priv <dir>] [--apks-extra <dir>] [--upstream <zip>]\n' "$0" >&2
      exit 2
      ;;
  esac
done

if [ -z "$APKS_PRIV_DIR" ] || [ -z "$APKS_EXTRA_DIR" ] || [ -z "$UPSTREAM_ZIP" ]; then
  printf 'Usage: APKS_PRIV_DIR=<dir> APKS_EXTRA_DIR=<dir> UPSTREAM_ZIP=<zip> %s (all three required)\n' "$0" >&2
  exit 2
fi

[ -x "$BUILD_SH" ] || { printf 'ERROR: build.sh not executable: %s\n' "$BUILD_SH" >&2; exit 1; }
[ -f "$UPSTREAM_ZIP" ] || { printf 'ERROR: upstream zip not found: %s\n' "$UPSTREAM_ZIP" >&2; exit 1; }
command -v python3 >/dev/null 2>&1 || { printf 'ERROR: python3 required\n' >&2; exit 1; }

WORK=$(mktemp -d /tmp/flagshiplite-refuse.XXXXXX)
cleanup() {
  rm -rf "$WORK"
}
trap cleanup EXIT INT TERM

mkdir -p "$WORK/apks_ok" "$WORK/apks_wrong" "$WORK/out_a" "$WORK/out_b" "$WORK/out_c"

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
  "$BUILD_SH" --apks "$WORK/apks_wrong" --upstream "$UPSTREAM_ZIP" --out "$WORK/out_a"; then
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

# (b) Tampered payload file in upstream zip (1 byte flipped in system/lib64/libui.so -> sha256 mismatch)
TAMPER_TARGET="system/lib64/libui.so"
TAMPERED_ZIP="$WORK/tampered-upstream.zip"
python3 - "$MANIFEST" "$UPSTREAM_ZIP" "$TAMPERED_ZIP" "$TAMPER_TARGET" <<'PY'
import json, sys, zipfile

manifest_path, src_zip, dst_zip, target = sys.argv[1:5]
with open(manifest_path, "r", encoding="utf-8") as f:
    manifest = json.load(f)

upstream_paths = [e["path"] for e in manifest["upstream"]]
assert target in upstream_paths, f"Missing {target} in manifest upstream"

with zipfile.ZipFile(src_zip, "r") as izf, zipfile.ZipFile(dst_zip, "w", compression=zipfile.ZIP_DEFLATED) as ozf:
    for rel in upstream_paths:
        raw = izf.read(rel)
        if rel == target:
            buf = bytearray(raw)
            buf[0] ^= 0x01
            raw = bytes(buf)
        ozf.writestr(rel, raw, compress_type=zipfile.ZIP_DEFLATED)
PY

if run_expect_fail "scenario_b_tampered_upstream" "$WORK/out_b" \
  "$BUILD_SH" --apks "$WORK/apks_ok" --upstream "$TAMPERED_ZIP" --out "$WORK/out_b"; then
  if grep -q "SHA-256 mismatch" "$WORK/log_scenario_b_tampered_upstream.txt" \
    && grep -q "$TAMPER_TARGET" "$WORK/log_scenario_b_tampered_upstream.txt"; then
    printf '[PASS] Scenario (b) tampered upstream zip refused on SHA-256 mismatch naming %s:\n' "$TAMPER_TARGET"
    grep '^ERROR:' "$WORK/log_scenario_b_tampered_upstream.txt" | head -n 2
    PASS=$((PASS + 1))
  else
    printf '[FAIL] Scenario (b) did not trigger SHA-256 mismatch naming %s:\n' "$TAMPER_TARGET"
    cat "$WORK/log_scenario_b_tampered_upstream.txt"
    FAIL=$((FAIL + 1))
  fi
fi

# (c) Missing upstream archive path
MISSING_ZIP="$WORK/missing-upstream-v1.0.7.zip"
if run_expect_fail "scenario_c_missing_upstream" "$WORK/out_c" \
  "$BUILD_SH" --apks "$WORK/apks_ok" --upstream "$MISSING_ZIP" --out "$WORK/out_c"; then
  if grep -q "$MISSING_ZIP" "$WORK/log_scenario_c_missing_upstream.txt"; then
    printf '[PASS] Scenario (c) missing upstream archive refused naming %s:\n' "$MISSING_ZIP"
    grep '^ERROR:' "$WORK/log_scenario_c_missing_upstream.txt" | head -n 2
    PASS=$((PASS + 1))
  else
    printf '[FAIL] Scenario (c) did not name missing upstream archive %s:\n' "$MISSING_ZIP"
    cat "$WORK/log_scenario_c_missing_upstream.txt"
    FAIL=$((FAIL + 1))
  fi
fi

printf 'SUMMARY: PASS=%d FAIL=%d\n' "$PASS" "$FAIL"
[ "$FAIL" -eq 0 ]
