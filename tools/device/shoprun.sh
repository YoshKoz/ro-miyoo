#!/bin/sh
# usage: shoprun.sh <name> <fixture-or-save> <keytap args...>   exclusive device run, own save, SELECT saves and quits
cd /mnt/SDCARD/App/ROMiyoo || exit 1
name=$1; fx=$2; shift 2
if [ "${RO_LOCK_HELD:-0}" != 1 ]; then
  mkdir /tmp/ro-device.lock 2>/dev/null || { echo "lock held"; exit 1; }
  trap "rmdir /tmp/ro-device.lock" EXIT INT TERM
fi
mkdir -p shop
cp "$fx" shop/"$name".dat
ps > shop/"$name".ps-before.txt
./run_camera.sh shop/"$name".log --save-path shop/"$name".dat --run-ms 60000 &
sleep 14
./keytap 600 "$@"
sleep 2
./keytap 600 97
for _ in 1 2 3 4 5 6 7 8 9 10; do pidof ro_miyoo >/dev/null || break; sleep 1; done
wait
ps > shop/"$name".ps-after.txt
tail -3 shop/"$name".log | tr '\n' ' '; echo
