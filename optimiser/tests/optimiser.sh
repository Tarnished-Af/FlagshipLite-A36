#!/bin/sh
# Runs a36opt against a small pretend phone: files stand in for Android's state.
# Usage: sh tests/optimiser.sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
mkdir "$T/bin" "$T/wake"
export T A36OPT_STATE="$T/state" A36OPT_WAKE="$T/wake"
cat > "$T/bin/pm" <<'P'
#!/bin/sh
case "$*" in
  "list packages -3 --user 0") sed 's/^/package:/' "$T/user" ;;
  "list packages -d --user 0") sed 's/^/package:/' "$T/disabled" ;;
  "list packages -e --user 0") cat "$T/user" "$T/system" | grep -Fxv -f "$T/disabled" | sed 's/^/package:/' ;;
  "list packages --user 0") cat "$T/user" "$T/system" | sed 's/^/package:/' ;;
  "disable-user --user 0 com.qti.qcc") [ ! -f "$T/stubborn" ] || exit 1; echo com.qti.qcc >> "$T/disabled" ;;
  "disable-user --user 0 "*) echo "$4" >> "$T/disabled" ;;
  "enable --user 0 "*) grep -Fxv "$4" "$T/disabled" > "$T/d"; mv "$T/d" "$T/disabled" ;;
  *) echo "pm $*" >> "$T/unknown"; exit 1 ;;
esac
P
cat > "$T/bin/cmd" <<'P'
#!/bin/sh
case "$*" in
  "appops query-op --user 0 RUN_ANY_IN_BACKGROUND ignore") cat "$T/quiet" ;;
  "appops set --user 0 "*" ignore") echo "$5" >> "$T/quiet" ;;
  "appops set --user 0 "*" allow") grep -Fxv "$5" "$T/quiet" > "$T/q"; mv "$T/q" "$T/quiet" ;;
  "appops get --user 0 "*) if grep -Fxq "$5" "$T/quiet"; then echo "RUN_ANY_IN_BACKGROUND: ignore"; else echo "RUN_ANY_IN_BACKGROUND: allow"; fi ;;
  "package query-activities --brief "*) printf '2 activities found:\n  com.sec.camera/.Main\n  com.android.systemui/.Egg\n' ;;
  "package compile -m speed-profile "*) echo "$5" >> "$T/compiled"; [ ! -f "$T/slow" ] || sleep 1; [ "$5" = com.bad ] && echo Failure || echo Success ;;
  *) echo "cmd $*" >> "$T/unknown"; exit 1 ;;
esac
P
cat > "$T/bin/settings" <<'P'
#!/bin/sh
case "$1" in get) cat "$T/scan" ;; put) echo "$4" > "$T/scan" ;; esac
P
printf '#!/bin/sh\nsed "s/.*/  [status=speed-profile] &/" "$T/compiled"\n' > "$T/bin/dumpsys"
chmod +x "$T/bin"/*
PATH=$T/bin:$PATH

printf 'com.whatsapp\ncom.bad\ncom.kotak.finance\n' > "$T/user"
printf 'com.qti.qcc\ncom.samsung.attribution\ncom.google.android.feedback\ncom.sec.camera\n' > "$T/system"
echo com.google.android.feedback > "$T/disabled"
: > "$T/quiet"; : > "$T/compiled"; echo 1 > "$T/scan"

opt() { sh "$HERE/module/a36opt" "$@"; }
ok() { echo "ok   $1"; }
bad() { echo "FAIL $1"; opt status || true; exit 1; }
shows() { opt status | grep -Eq "^$2\$" && ok "$1" || bad "$1"; }
refuses() { name=$1; shift; if opt "$@" 2>/dev/null; then bad "$name"; else ok "$name"; fi; }
finish() { n=0; while opt status | grep -q '^job running'; do [ $n -lt 100 ] || bad "job never ends"; sleep 0.1; n=$((n + 1)); done; }

shows "extra that is off already" "extra off com.google.android.feedback"
shows "extra that runs" "extra on com.qti.qcc"
opt status | grep -q finance && bad "finance app hidden" || ok "finance app hidden"
refuses "finance app cannot be changed" quiet com.kotak.finance on
refuses "only listed extras can be turned off" extra com.sec.camera off
refuses "unknown app" quiet com.nothing on
refuses "anything but on or off" extra com.qti.qcc maybe

opt optimise; finish
shows "optimise compiles and counts" "job done [0-9]+ 4 1 4 [0-9]+ 0"
[ "$(sort "$T/compiled" | tr '\n' ' ')" = "com.bad com.kotak.finance com.sec.camera com.whatsapp " ] && ok "right apps" || bad "right apps"
shows "extras are off" "extra off com.samsung.attribution"
[ ! -f "$T/state/job.pid" ] && [ "$(cat "$T/wake/wake_unlock")" = a36opt ] && ok "job cleans up" || bad "job cleans up"

opt quiet com.whatsapp on; shows "app is quiet" "app quiet com.whatsapp"
opt scan off; shows "scan off" "scan off"
opt undo
shows "undo: app" "app normal com.whatsapp"
shows "undo: scan" "scan on"
shows "undo: extra" "extra on com.qti.qcc"
shows "undo leaves older choices" "extra off com.google.android.feedback"

touch "$T/slow"; opt optimise; opt optimise; opt stop; finish
shows "stop" "job stopped.*"
rm "$T/slow"; opt undo; touch "$T/stubborn"; opt optimise; finish
shows "extra that Android refuses is reported" "job done [0-9]+ 4 1 .* 1"
[ ! -f "$T/unknown" ] && ok "only known commands" || { cat "$T/unknown"; bad "only known commands"; }
