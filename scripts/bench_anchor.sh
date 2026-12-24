#!/bin/bash
# Anchored benchmark run for Resident Evil Requiem on the Y700 (or a similar device).
# Restores the fixed save through the app UI, cold-starts the app, loads Continue,
# waits for the first 18-draw G-buffer pass (anchor) + OFFSET guest frames, then
# records three 112-frame captures, stats, a screenshot and pulls the log/env.
#
# usage: ADB_SERIAL=<serial> OUT=<dir> bench_anchor.sh <label> <QUAD_BFLY 0|1> [offset=900]
# Environment:
#   ADB_SERIAL        adb device serial (blank = single device)
#   APP_FILES         default /sdcard/Android/data/dev.nxnative.android.requiem/files
#   SAVE_BACKUP_DIR   default "/sdcard/Games/Switch 2/save-backups/0400A58024718000"
#   FIXED_BACKUP      default 20261222-214451 (backup name shown in the Restore list)
#   ARCHIVE_DIR       default "/sdcard/Games/Switch 2/quad-ab/archived-backups" (other backups are moved here, never deleted)
#   OUT               local output directory (logs/, screenshots/, envs/)
# Touch coordinates below target a 3040x1904 screen (Y700 Gen 4).
set -u
LABEL=${1:?label}; QUAD=${2:?0|1}; OFF=${3:-900}
ADB_SERIAL=${ADB_SERIAL:-}
APP_FILES=${APP_FILES:-/sdcard/Android/data/dev.nxnative.android.requiem/files}
SAVE_BACKUP_DIR=${SAVE_BACKUP_DIR:-/sdcard/Games/Switch 2/save-backups/0400A58024718000}
FIXED_BACKUP=${FIXED_BACKUP:-20261222-214451}
ARCHIVE_DIR=${ARCHIVE_DIR:-/sdcard/Games/Switch 2/quad-ab/archived-backups}
OUT=${OUT:-./out}
PKG=dev.nxnative.android.requiem
mkdir -p "$OUT"/{logs,screenshots,envs}
sh_q() { if [ -n "$ADB_SERIAL" ]; then adb -s "$ADB_SERIAL" shell "$@"; else adb shell "$@"; fi; }
tap() { sh_q "input tap $1 $2"; }
pull() { if [ -n "$ADB_SERIAL" ]; then adb -s "$ADB_SERIAL" pull "$1" "$2"; else adb pull "$1" "$2"; fi; }
cur_frame() { sh_q "grep -o 'gpu prof: frame [0-9]*' $APP_FILES/logs/$LOG | tail -1 | grep -o '[0-9]*'" | tr -d '\r'; }

echo "== $LABEL: QUAD=$QUAD offset=$OFF =="
sh_q "input keyevent KEYCODE_WAKEUP"; sh_q "svc power stayon usb"; sleep 1
sh_q "sed -i 's/^DM_VK_QUAD_BFLY=.*/DM_VK_QUAD_BFLY=$QUAD/' $APP_FILES/env.txt"
sh_q "cp $APP_FILES/env.txt $APP_FILES/env-$LABEL.txt"

# restore the fixed save: only the fixed backup is left visible in Restore saves
sh_q "am force-stop $PKG"; sleep 2
sh_q "am start -n $PKG/dev.nxnative.android.MainActivity" >/dev/null; sleep 8
tap 1512 789; sleep 6                       # game tile
sh_q "mkdir -p '$ARCHIVE_DIR'"
sh_q "for x in '$SAVE_BACKUP_DIR'/*; do b=\$(basename \"\$x\"); case \"\$b\" in $FIXED_BACKUP|$FIXED_BACKUP.manifest.tsv) ;; *) mv \"\$x\" '$ARCHIVE_DIR/' ;; esac; done"
tap 232 674; sleep 4                        # Saves
tap 912 642; sleep 5                        # Restore saves
tap 1519 866; sleep 5                       # the fixed backup
tap 2168 1203; sleep 12                     # Restore (confirmed)
sh_q "uiautomator dump /sdcard/ui.xml >/dev/null 2>&1"
if sh_q "cat /sdcard/ui.xml | grep -q 'Restored'"; then tap 2143 1098; sleep 3; fi

# play to the title, Main Story -> Continue
tap 361 346; sleep 5
BEFORE=$(sh_q "ls $APP_FILES/logs/ | grep '\\.log$'" | tr -d '\r')
LOG=""
for i in $(seq 1 45); do
  for f in $(sh_q "ls -t $APP_FILES/logs/ | grep '\\.log$'" | tr -d '\r'); do
    case " $BEFORE " in *" $f "*) ;; *) LOG=$f; break ;; esac
  done
  [ -n "$LOG" ] && break
  sleep 2
done
for i in $(seq 1 60); do sh_q "ps -A | grep -q 'requiem:game'" && break; sleep 2; done
echo "log: $LOG"
for i in $(seq 1 60); do sh_q "grep -q 'nxhost_main starts' $APP_FILES/logs/$LOG" && break; sleep 2; done
sleep 20
sh_q "printf 'A~1.0\\n' >> $APP_FILES/dmctl.txt"; sleep 6
sh_q "printf 'A~1.0\\n' >> $APP_FILES/dmctl.txt"

# find the first G-buffer pass (the anchor), wait for anchor + OFF guest frames
F0=""
for i in $(seq 1 60); do
  F0=$(sh_q "awk '/gpu prof: frame/{split(\$0,a,\"frame \"); f=a[2]+0} / 18 draws/{print f; exit}' $APP_FILES/logs/$LOG" | tr -d '\r')
  [ -n "$F0" ] && break
  sleep 5
done
if [ -z "$F0" ]; then echo "NO ANCHOR"; exit 1; fi
TARGET=$((F0 + OFF))
echo "anchor $F0 target $TARGET"
for i in $(seq 1 120); do
  CF=$(cur_frame)
  [ -n "$CF" ] && [ "$CF" -ge "$TARGET" ] && break
  sleep 5
done
echo "at frame $(cur_frame)"

# three 112-frame captures (capture ring maximum), stats and screenshot
for c in 1 2 3 4; do
  sh_q "printf 'capture 112\\n' >> $APP_FILES/dmctl.txt"; sleep 16
done
sh_q "printf 'stats\\nscreenshot $APP_FILES/$LABEL.png\\n' >> $APP_FILES/dmctl.txt"
sleep 6

pull "$APP_FILES/logs/$LOG" "$OUT/logs/$LABEL.log" >/dev/null 2>&1
pull "$APP_FILES/$LABEL.png" "$OUT/screenshots/$LABEL.png" >/dev/null 2>&1
pull "$APP_FILES/env-$LABEL.txt" "$OUT/envs/env-$LABEL.txt" >/dev/null 2>&1
echo "done $LABEL"
