#!/bin/bash
# Scripted play session: restore the fixed save, load Continue, walk forward
# with LUp stick holds (optionally skip the forklift cutscene with X), press A
# for prompts, screenshot each round, print the last guest frame and stats.
#
# usage: [env as bench_anchor.sh] play_session.sh <tag> [rounds=8] [skip_from_round=0]
#  skip_from_round > 0: from that round on, hold LUp 6 s + X 4 s (skips cutscenes)
set -u
TAG=${1:-play}; ROUNDS=${2:-8}; SKIP_FROM=${3:-0}
ADB_SERIAL=${ADB_SERIAL:-}
APP_FILES=${APP_FILES:-/sdcard/Android/data/dev.nxnative.android.requiem/files}
SAVE_BACKUP_DIR=${SAVE_BACKUP_DIR:-/sdcard/Games/Switch 2/save-backups/0400A58024718000}
FIXED_BACKUP=${FIXED_BACKUP:-20261222-214451}
ARCHIVE_DIR=${ARCHIVE_DIR:-/sdcard/Games/Switch 2/quad-ab/archived-backups}
OUT=${OUT:-./out}
PKG=dev.nxnative.android.requiem
mkdir -p "$OUT"/{logs,screenshots}
sh_q() { if [ -n "$ADB_SERIAL" ]; then adb -s "$ADB_SERIAL" shell "$@"; else adb shell "$@"; fi; }
tap() { sh_q "input tap $1 $2"; }
pull() { if [ -n "$ADB_SERIAL" ]; then adb -s "$ADB_SERIAL" pull "$1" "$2"; else adb pull "$1" "$2"; fi; }

sh_q "input keyevent KEYCODE_WAKEUP"; sh_q "svc power stayon usb"; sleep 1
sh_q "am force-stop $PKG"; sleep 2
sh_q "am start -n $PKG/dev.nxnative.android.MainActivity" >/dev/null; sleep 8
tap 1512 789; sleep 6
sh_q "mkdir -p '$ARCHIVE_DIR'"
sh_q "for x in '$SAVE_BACKUP_DIR'/*; do b=\$(basename \"\$x\"); case \"\$b\" in $FIXED_BACKUP|$FIXED_BACKUP.manifest.tsv) ;; *) mv \"\$x\" '$ARCHIVE_DIR/' ;; esac; done"
tap 232 674; sleep 4
tap 912 642; sleep 5
tap 1519 866; sleep 5
tap 2168 1203; sleep 12
tap 361 346; sleep 5
BEFORE=$(sh_q "ls $APP_FILES/logs/ | grep '\\.log$'" | tr -d '\r')
LOG=""
for i in $(seq 1 45); do
  for f in $(sh_q "ls -t $APP_FILES/logs/ | grep '\\.log$'" | tr -d '\r'); do
    case " $BEFORE " in *" $f "*) ;; *) LOG=$f; break ;; esac
  done
  [ -n "$LOG" ] && break; sleep 2
done
for i in $(seq 1 60); do sh_q "ps -A | grep -q 'requiem:game'" && break; sleep 2; done
echo "log $LOG"
for i in $(seq 1 60); do sh_q "grep -q 'nxhost_main starts' $APP_FILES/logs/$LOG" && break; sleep 2; done
sleep 20
sh_q "printf 'A~1.0\\n' >> $APP_FILES/dmctl.txt"; sleep 6
sh_q "printf 'A~1.0\\n' >> $APP_FILES/dmctl.txt"
F0=""
for i in $(seq 1 60); do F0=$(sh_q "awk '/gpu prof: frame/{split(\$0,a,\"frame \"); f=a[2]+0} / 18 draws/{print f; exit}' $APP_FILES/logs/$LOG" | tr -d '\r'); [ -n "$F0" ] && break; sleep 5; done
echo "anchor $F0"
sleep 15
for r in $(seq 1 $ROUNDS); do
  if [ "$SKIP_FROM" -gt 0 ] && [ "$r" -ge "$SKIP_FROM" ]; then
    sh_q "printf 'LUp~6\\nX~4\\nA~0.4\\n' >> $APP_FILES/dmctl.txt"; sleep 12
  else
    sh_q "printf 'LUp~18\\n' >> $APP_FILES/dmctl.txt"; sleep 19
    sh_q "printf 'A~0.4\\n' >> $APP_FILES/dmctl.txt"; sleep 2
  fi
  sh_q "printf 'screenshot $APP_FILES/$TAG-$r.png\\n' >> $APP_FILES/dmctl.txt"; sleep 4
  CF=$(sh_q "grep -o 'gpu prof: frame [0-9]*' $APP_FILES/logs/$LOG | tail -1" | tr -d '\r')
  echo "round $r $CF"
done
sh_q "printf 'stats\\n' >> $APP_FILES/dmctl.txt"; sleep 5
pull "$APP_FILES/logs/$LOG" "$OUT/logs/$TAG.log" >/dev/null 2>&1
for r in $(seq 1 $ROUNDS); do pull "$APP_FILES/$TAG-$r.png" "$OUT/screenshots/$TAG-$r.png" >/dev/null 2>&1; done
grep -c '\[RED\]' "$OUT/logs/$TAG.log" || true
sh_q "am force-stop $PKG"
