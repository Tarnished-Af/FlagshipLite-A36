#!/bin/sh
# Builds the DeX button app. Needs the Android SDK build-tools, android.jar and a JDK.
#
# Usage: BUILD_TOOLS=<dir> ANDROID_JAR=<file> KEYSTORE=<file> KEYSTORE_PASS=<password> ./build.sh <output.apk>
#
# Updates must be signed with the same key as the copy in native/prebuilt.
set -eu
OUT=$(CDPATH= cd -- "$(dirname -- "$1")" && pwd)/$(basename -- "$1")
cd "$(dirname -- "$0")"
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
"$BUILD_TOOLS/aapt2" compile --dir res -o "$W/res.zip"
"$BUILD_TOOLS/aapt2" link -I "$ANDROID_JAR" --manifest AndroidManifest.xml --java "$W/gen" -o "$W/app.apk" "$W/res.zip"
mkdir "$W/classes"
find src "$W/gen" -name '*.java' > "$W/sources"
javac -Xlint:all -Werror --release 17 -cp "$ANDROID_JAR" -d "$W/classes" @"$W/sources"
"$BUILD_TOOLS/d8" --release --min-api 34 --lib "$ANDROID_JAR" --output "$W" $(find "$W/classes" -name '*.class')
python3 -c 'import sys, zipfile; z = zipfile.ZipFile(sys.argv[1], "a"); z.writestr(zipfile.ZipInfo("classes.dex"), open(sys.argv[2], "rb").read(), zipfile.ZIP_DEFLATED)' "$W/app.apk" "$W/classes.dex"
"$BUILD_TOOLS/zipalign" -f 4 "$W/app.apk" "$W/aligned.apk"
"$BUILD_TOOLS/apksigner" sign --ks "$KEYSTORE" --ks-pass env:KEYSTORE_PASS --out "$OUT" "$W/aligned.apk"
rm -f "$OUT.idsig"
