#!/bin/bash
# 5 cold boots: restore the fixed save, start, load into Wrenwood, render 200
# frames past the anchor, check the log for hangs/crashes/skips, force-stop.
# usage: [env as bench_anchor.sh] cold_boots.sh <tag>
set -u
TAG=${1:-rel}
ADB_SERIAL=${ADB_SERIAL:-}
APP_FILES=${APP_FILES:-/sdcard/Android/data/dev.nxnative.android.requiem/files}
SAVE_BACKUP_DIR=${SAVE_BACKUP_DIR:-/sdcard/Games/Switch 2/save-backups/0400A58024718000}
FIXED_BACKUP=${FIXED_BACKUP:-20261222-214451}
ARCHIVE_DIR=${ARCHIVE_DIR:-/sdcard/Games/Switch 2/quad-ab/archived-backups}
OUT=${OUT:-./out}
PKG=dev.nxnative.android.requiem
mkdir -p "$OUT/logs"
sh_q() { if [ -n "$ADB_SERIAL" ]; then adb -s "$ADB_SERIAL" shell "$@"; else adb shell "$@"; fi; }
tap() { sh_q "input tap $1 $2"; }
pull() { if [ -n "$ADB_SERIAL" ]; then adb -s "$ADB_SERIAL" pull "$1" "$2"; else adb pull "$1" "$2"; fi; }
sh_q "input keyevent KEYCODE_WAKEUP"; sh_q "svc power stayon usb"; sleep 1
for boot in 1 2 3 4 5; do
  echo "===== $TAG boot $boot ====="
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
  if [ -n "$F0" ]; then
    T=$((F0+200))
    for i in $(seq 1 60); do CF=$(sh_q "grep -o 'gpu prof: frame [0-9]*' $APP_FILES/logs/$LOG | tail -1 | grep -o '[0-9]*'" | tr -d '\r'); [ -n "$CF" ] && [ "$CF" -ge "$T" ] && break; sleep 5; done
    echo "anchor $F0 reached $(sh_q "grep -o 'gpu prof: frame [0-9]*' $APP_FILES/logs/$LOG | tail -1")"
  else echo "BOOT $boot: NO WRENWOOD PASS"; fi
  HANG=$(sh_q "grep -ciE 'device lost|GPU hang|SIGSEGV|SIGABRT|out of memory|mesh.*arena overflow|shader skipped' $APP_FILES/logs/$LOG" | tr -d '\r')
  RED=$(sh_q "grep -c '\\[RED\\]' $APP_FILES/logs/$LOG" | tr -d '\r')
  echo "BOOT $boot: hang/crash markers=$HANG  RED lines=$RED"
  pull "$APP_FILES/logs/$LOG" "$OUT/logs/$TAG-boot$boot.log" >/dev/null 2>&1
  sh_q "am force-stop $PKG"; sleep 2
done
