#!/bin/bash
# Small helpers to drive the app on the AYN Thor over adb (touch overlay coordinates, 1920x1080).
export ANDROID_SERIAL=${ANDROID_SERIAL:-192.168.10.106:45819}
press() { case $1 in a) x=1705 y=840;; b) x=1820 y=680;; x) x=1590 y=680;; y) x=1705 y=518;; start) x=1113 y=75;; back) x=806 y=75;;
  up) x=192 y=215;; down) x=192 y=392;; left) x=103 y=303;; right) x=282 y=303;; rt) x=1782 y=190;; lt) x=106 y=190;; esac
  adb shell input swipe $x $y $x $y ${2:-250}; }
shot() { adb exec-out screencap -p > ${1:-/tmp/shot.png}; }
# measure <map> <seconds>: start the campaign/zombies executable on a map from the console, keep the player moving and firing, then print the run's performance lines.
measure() {
  adb shell am force-stop com.bo1.recomp
  adb shell "printf 'MW2_REPORT=1\nMW2_INPUT_SCRIPT=22:start\nMW2_CONSOLE=28:map $1\n' > /sdcard/Android/data/com.bo1.recomp/files/options.txt"
  adb shell monkey -p com.bo1.recomp -c android.intent.category.LAUNCHER 1 >/dev/null 2>&1
  sleep 60
  local end=$((SECONDS + ${2:-120}))
  while [ $SECONDS -lt $end ]; do
    press a 150; adb shell input swipe 268 777 268 640 2500; adb shell input swipe 1200 500 1450 520 600; press rt 700; sleep 1
  done
  shot /tmp/measure_$1.png
  adb shell "grep -E 'performance:|this run is on' /sdcard/Android/data/com.bo1.recomp/files/game.log"
}
# pad <a|b|x|y|start|back|up|down|left|right|lb|rb>: a gamepad key event (when the touch controls are hidden).
pad() { local k; case $1 in a) k=96;; b) k=97;; x) k=99;; y) k=100;; start) k=108;; back) k=109;; up) k=19;; down) k=20;; left) k=21;; right) k=22;; lb) k=102;; rb) k=103;; esac
  adb shell input gamepad keyevent $k; }
# live "<script line>": appended to the running game's MW2_INPUT_LIVE file ("0:down,0.4:a", or "!console command").
LIVE=/sdcard/Android/data/com.bo1.recomp/files/live.txt
live() { adb shell "echo '$1' >> $LIVE"; }
