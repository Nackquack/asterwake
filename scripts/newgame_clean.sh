#!/bin/bash
# Fresh New Game attempt from the title, clean config (no breadcrumbs).
# Sends X~4 once at guest frame >= SKIP_AT, then watches to TARGET frame,
# process death (GPU hang) or timeout; pulls the device log to OUT.
# usage: newgame_clean.sh <tag> [timeout_s] [skip_frame] [target_frame]
set -u
ADB="adb -s ${ADB_SERIAL:?set ADB_SERIAL}"
FILES=/sdcard/Android/data/dev.nxnative.android.requiem/files
PKG=dev.nxnative.android.requiem
OUT=${OUT:-$PWD/out}; mkdir -p "$OUT/logs" "$OUT/screenshots"
TAG=${1:-ng}
DT=${2:-600}
SKIP_AT=${3:-5401}
TARGET=${4:-8500}
sh_q() { $ADB shell "$@"; }
tap() { sh_q "input tap $1 $2"; }
sh_q "input keyevent KEYCODE_WAKEUP"; sh_q "svc power stayon usb"; sleep 1
sh_q "am force-stop $PKG"; sleep 2
sh_q "am start -n $PKG/dev.nxnative.android.MainActivity" >/dev/null; sleep 8
tap 1512 789; sleep 6
OLD=$(sh_q "ls -t $FILES/logs/*.log 2>/dev/null | head -1" | tr -d '\r')
tap 300 343; sleep 42
LOG=""
for i in $(seq 1 45); do
  NEW=$(sh_q "ls -t $FILES/logs/*.log 2>/dev/null | head -1" | tr -d '\r')
  if [ -n "$NEW" ] && [ "$NEW" != "$OLD" ]; then LOG=$(basename "$NEW"); break; fi
  sleep 2
done
echo "log $LOG"
if [ -z "$LOG" ]; then echo "RESULT $TAG NOLOG"; exit 1; fi
# title -> A (menu) -> Down x2 -> A (New Game) -> A (Standard Modern)
sh_q "printf 'A~1.0\\n' >> $FILES/dmctl.txt"; sleep 5
sh_q "printf 'Down~0.8\\n' >> $FILES/dmctl.txt"; sleep 1
sh_q "printf 'Down~0.8\\n' >> $FILES/dmctl.txt"; sleep 2
sh_q "printf 'A~1.0\\n' >> $FILES/dmctl.txt"; sleep 4
sh_q "printf 'A~1.0\\n' >> $FILES/dmctl.txt"
T0=$(date +%s); XS=0; RESULT=TIMEOUT; XFR=0; FR=0
for i in $(seq 1 $((DT/5))); do
  sleep 5
  ALIVE=$(sh_q "ps -A | grep -c 'requiem:game'" | tr -d '\r')
  FR=$(sh_q "grep -o 'gpu prof: frame [0-9]*' $FILES/logs/$LOG | tail -1 | grep -o '[0-9]*'" | tr -d '\r'); FR=${FR:-0}
  RED=$(sh_q "grep -c '\\[RED\\]' $FILES/logs/$LOG" | tr -d '\r')
  if [ $((i % 6)) -eq 1 ] || { [ "$XS" = "0" ] && [ "$FR" -ge "$SKIP_AT" ]; } || [ "$ALIVE" = "0" ]; then
    echo "t=$(( $(date +%s)-T0 ))s alive=$ALIVE frame=$FR red=$RED x=$XS"
  fi
  if [ "$ALIVE" = "0" ]; then RESULT=DIED; break; fi
  if [ "$XS" = "0" ] && [ "$FR" -ge "$SKIP_AT" ]; then
    sh_q "printf 'X~4\\n' >> $FILES/dmctl.txt"; XS=1; XFR=$FR; echo "sent X~4 at frame $FR"
  fi
  if [ "$FR" -ge "$TARGET" ]; then RESULT=SURVIVED; break; fi
done
echo "RESULT $TAG $RESULT log=$LOG x_at=$XFR last_frame=$FR"
if [ "$RESULT" = "SURVIVED" ]; then
  sh_q "printf 'screenshot $FILES/ng_$TAG.png\\n' >> $FILES/dmctl.txt" 2>/dev/null || true
  sleep 3
  $ADB pull "$FILES/ng_$TAG.png" "$OUT/screenshots/newgame_clean_$TAG.png" >/dev/null 2>&1 || true
fi
$ADB pull "$FILES/logs/$LOG" "$OUT/logs/newgame_clean_$TAG.log" >/dev/null 2>&1 || true
echo "$TAG $RESULT log=$LOG x_at=$XFR last_frame=$FR" >> "$OUT/newgame_clean_results.txt" 2>/dev/null || true
sh_q "am force-stop $PKG"
