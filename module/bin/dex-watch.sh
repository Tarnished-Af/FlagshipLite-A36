#!/system/bin/sh
# Opens Samsung's touchpad for the DeX button app, which may not do that itself.
#
# With no arguments: wait, without polling, for the app to write its "request"
# file. inotifyd then runs this same script as: dex-watch.sh <event> <dir> <file>
HERE=${0%/*}
DIR=${A36FF_DEX_DIR:-/data/user/0/io.github.tarnishedaf.dexbutton}

if [ $# -gt 0 ]; then
  [ "${3:-}" = request ] || exit 0
  read -r WANT < "$2/request" || exit 0
  case "$WANT" in
    connect) sh "$HERE/a36ff" dex wait </dev/null >/dev/null 2>&1 & ;;
    touchpad) sh "$HERE/a36ff" dex touchpad ;;
  esac
  exit 0
fi

for TOOL in /system/bin/inotifyd "/data/adb/ksu/bin/busybox inotifyd" "busybox inotifyd"; do
  command -v "${TOOL%% *}" >/dev/null && break
done
while :; do
  # The folder appears after the first unlock, and is new after a reinstall.
  until [ -d "$DIR" ]; do sleep 10; done
  $TOOL "$HERE/dex-watch.sh" "$DIR:w"
  sleep 10
done
