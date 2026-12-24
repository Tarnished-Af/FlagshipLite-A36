#!/bin/sh
# Negative test suite for build.sh: verifies refusal on wrong-version APK,
# tampered donor library (sha256 not found), and missing donor file.
#
# Usage:
#   APKS_PRIV_DIR=<dir with the 6 priv-app APK folders> \
#   APKS_EXTRA_DIR=<dir with PhotoEditor and OfflineLanguageModel APKs> \
#   DONOR_DIR=<dir with the donor firmware library> \
#   sh tests/refuse_wrong_inputs.sh
# All three variables must be set (or passed as --apks-priv/--apks-extra/--donor-dir).

set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
REPO_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
BUILD_SH="$REPO_DIR/build.sh"
MANIFEST="$REPO_DIR/manifest.json"

APKS_PRIV_DIR="${APKS_PRIV_DIR:-}"
APKS_EXTRA_DIR="${APKS_EXTRA_DIR:-}"
DONOR_DIR="${DONOR_DIR:-}"

while [ "$#" -gt 0 ]; do
  case "$1" in
    --apks-priv) APKS_PRIV_DIR="$2"; shift 2 ;;
    --apks-extra) APKS_EXTRA_DIR="$2"; shift 2 ;;
    --donor-dir) DONOR_DIR="$2"; shift 2 ;;
    *)
      printf 'Usage: %s [--apks-priv <dir>] [--apks-extra <dir>] [--donor-dir <dir>]\n' "$0" >&2
      exit 2
      ;;
  esac
done

if [ -z "$APKS_PRIV_DIR" ] || [ -z "$APKS_EXTRA_DIR" ] || [ -z "$DONOR_DIR" ]; then
  printf 'Usage: APKS_PRIV_DIR=<dir> APKS_EXTRA_DIR=<dir> DONOR_DIR=<dir> %s (all three required)\n' "$0" >&2
  exit 2
fi

[ -x "$BUILD_SH" ] || { printf 'ERROR: build.sh not executable: %s\n' "$BUILD_SH" >&2; exit 1; }
[ -d "$DONOR_DIR" ] || { printf 'ERROR: donor directory not found: %s\n' "$DONOR_DIR" >&2; exit 1; }
command -v python3 >/dev/null 2>&1 || { printf 'ERROR: python3 required\n' >&2; exit 1; }

WORK=$(mktemp -d /tmp/flagshiplite-refuse.XXXXXX)
cleanup() {
  rm -rf "$WORK"
}
trap cleanup EXIT INT TERM

mkdir -p "$WORK/apks_ok" "$WORK/apks_wrong" "$WORK/donor_tampered" "$WORK/donor_missing" \
  "$WORK/out_a" "$WORK/out_b" "$WORK/out_c"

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
  "$BUILD_SH" --apks "$WORK/apks_wrong" --donor-dir "$DONOR_DIR" --out "$WORK/out_a"; then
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

# Stage donor scratch directories for scenarios (b) tampered lib and (c) missing donor file
TAMPER_TARGET="system/lib64/libC2paDps.camera.samsung.so"
MISSING_TARGET="system/lib64/libC2paDps.camera.samsung.so"
python3 - "$MANIFEST" "$DONOR_DIR" "$WORK/donor_tampered" "$WORK/donor_missing" "$TAMPER_TARGET" "$MISSING_TARGET" <<'PY'
import hashlib
import json
import os
import sys

manifest_path, donor_dir, dst_tampered, dst_missing, tamper_target, missing_target = sys.argv[1:7]
with open(manifest_path, "r", encoding="utf-8") as f:
    manifest = json.load(f)

donor_files = manifest["donor"]["files"]
needed = {(int(e["size"]), e["sha256"].lower()): e for e in donor_files}
needed_sizes = {sz for sz, _ in needed}

found = {}
for root, dirs, files in os.walk(donor_dir, followlinks=True):
    dirs.sort()
    for name in sorted(files):
        p = os.path.join(root, name)
        if not os.path.isfile(p):
            continue
        sz = os.path.getsize(p)
        if sz not in needed_sizes:
            continue
        h = hashlib.sha256()
        with open(p, "rb") as fh:
            for chunk in iter(lambda: fh.read(1024 * 1024), b""):
                h.update(chunk)
        key = (sz, h.hexdigest())
        if key in needed and key not in found:
            found[key] = p

for key, entry in needed.items():
    if key not in found:
        sys.stderr.write(f"ERROR: Donor dir {donor_dir} is missing {entry['path']}\n")
        sys.exit(1)
    with open(found[key], "rb") as fh:
        data = fh.read()
    rel = entry["path"]

    tampered_out = os.path.join(dst_tampered, rel)
    os.makedirs(os.path.dirname(tampered_out), exist_ok=True)
    if rel == tamper_target:
        buf = bytearray(data)
        buf[0] ^= 0x01
        out_bytes = bytes(buf)
    else:
        out_bytes = data
    with open(tampered_out, "wb") as fh:
        fh.write(out_bytes)

    if rel != missing_target:
        missing_out = os.path.join(dst_missing, rel)
        os.makedirs(os.path.dirname(missing_out), exist_ok=True)
        with open(missing_out, "wb") as fh:
            fh.write(data)
PY

# (b) Tampered donor library (1 byte flipped in system/lib64/libC2paDps.camera.samsung.so -> sha256 not found)
if run_expect_fail "scenario_b_tampered_donor" "$WORK/out_b" \
  "$BUILD_SH" --apks "$WORK/apks_ok" --donor-dir "$WORK/donor_tampered" --out "$WORK/out_b"; then
  if grep -qi "sha256 not found" "$WORK/log_scenario_b_tampered_donor.txt" \
    && grep -q "$TAMPER_TARGET" "$WORK/log_scenario_b_tampered_donor.txt"; then
    printf '[PASS] Scenario (b) tampered donor lib refused (sha256 not found) naming %s:\n' "$TAMPER_TARGET"
    grep -E '^(ERROR:|  - )' "$WORK/log_scenario_b_tampered_donor.txt" | head -n 3
    PASS=$((PASS + 1))
  else
    printf '[FAIL] Scenario (b) did not trigger sha256-not-found refusal naming %s:\n' "$TAMPER_TARGET"
    cat "$WORK/log_scenario_b_tampered_donor.txt"
    FAIL=$((FAIL + 1))
  fi
fi

# (c) Missing donor file (omits system/lib64/libC2paDps.camera.samsung.so)
if run_expect_fail "scenario_c_missing_donor" "$WORK/out_c" \
  "$BUILD_SH" --apks "$WORK/apks_ok" --donor-dir "$WORK/donor_missing" --out "$WORK/out_c"; then
  if grep -qi "sha256 not found" "$WORK/log_scenario_c_missing_donor.txt" \
    && grep -q "$MISSING_TARGET" "$WORK/log_scenario_c_missing_donor.txt"; then
    printf '[PASS] Scenario (c) missing donor file refused naming %s:\n' "$MISSING_TARGET"
    grep -E '^(ERROR:|  - )' "$WORK/log_scenario_c_missing_donor.txt" | head -n 3
    PASS=$((PASS + 1))
  else
    printf '[FAIL] Scenario (c) did not name missing donor file %s:\n' "$MISSING_TARGET"
    cat "$WORK/log_scenario_c_missing_donor.txt"
    FAIL=$((FAIL + 1))
  fi
fi

printf 'SUMMARY: PASS=%d FAIL=%d\n' "$PASS" "$FAIL"
[ "$FAIL" -eq 0 ]
