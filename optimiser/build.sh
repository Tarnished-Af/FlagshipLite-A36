#!/bin/sh
# Packs the A36 Optimiser module. It contains no Samsung files.
# Usage: ./build.sh --out DIR
# Set R8_JAR to R8's jar file to compile src/Tool.java again (needs a JDK);
# otherwise prebuilt/tool.dex is packed.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
[ "$#" = 2 ] && [ "$1" = --out ] || { echo "Usage: ./build.sh --out DIR" >&2; exit 2; }
mkdir -p "$2"
OUT=$(CDPATH= cd -- "$2" && pwd)
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

mkdir "$WORK/zip"
cp -R "$HERE"/module/. "$WORK/zip/"
if [ -n "${R8_JAR:-}" ]; then
  mkdir "$WORK/classes" "$WORK/dex"
  javac --release 11 -d "$WORK/classes" "$HERE/src/Tool.java"
  java -cp "$R8_JAR" com.android.tools.r8.D8 --release --min-api 34 --output "$WORK/dex" "$WORK/classes"/*.class
  cp "$WORK/dex/classes.dex" "$HERE/prebuilt/tool.dex"
fi
cp "$HERE/prebuilt/tool.dex" "$WORK/zip/"

ZIP=A36-Optimiser-$(sed -n 's/^version=//p' "$HERE/module/module.prop").zip
# Fixed dates and order, so the same sources give the same zip.
find "$WORK/zip" -exec touch -d '2026-01-01 00:00:00 UTC' {} +
rm -f "$OUT/$ZIP"
(cd "$WORK/zip" && LC_ALL=C TZ=UTC && export LC_ALL TZ && find . -type f | sort | zip -q -X -@ "$OUT/$ZIP")
(cd "$OUT" && sha256sum "$ZIP")
