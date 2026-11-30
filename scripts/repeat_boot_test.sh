#!/bin/bash
# Repeat a RAM-boot test N times (no persistent writes): adb->fastboot, `fastboot boot`,
# wait for the Linux USB gadget + SSH, hold HOLD seconds, PS_HOLD reset back to Android.
# Stops at the first failure (device then needs a manual power cycle).
# usage: repeat_boot_test.sh <test-image> <count> [hold-seconds] [label]
set -u
IMG="$1"; N="${2:-3}"; HOLD="${3:-60}"; LABEL="${4:-$(basename "$IMG")}"
KEY="${OPENDUO1_SSH_KEY:-$HOME/.ssh/openduo1_ed25519}"
S="ssh -i $KEY -o IdentitiesOnly=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=5 -o BatchMode=yes"
[ -r "$KEY" ] || { echo "KEY MISSING"; exit 2; }
[ -r "$IMG" ] || { echo "IMAGE MISSING $IMG"; exit 2; }
pass=0
for r in $(seq 1 "$N"); do
  adb reboot bootloader >/dev/null 2>&1
  for i in $(seq 1 25); do [ -n "$(fastboot devices)" ] && break; sleep 2; done
  [ -n "$(fastboot devices)" ] || { echo "$LABEL run $r: NO FASTBOOT"; exit 3; }
  fastboot boot "$IMG" >/dev/null 2>&1
  up=""
  for i in $(seq 1 45); do
    if ifconfig en9 >/dev/null 2>&1; then
      ip=$(ifconfig en9 | awk '/inet /{print $2}')
      $S -b "$ip" root@10.66.0.1 true >/dev/null 2>&1 && { up=$i; break; }
    fi; sleep 4
  done
  if [ -z "$up" ]; then
    echo "$LABEL run $r: FAIL (no Linux USB/SSH within 180 s; usb=$(ioreg -p IOUSB -l -w0 | grep -c 'Surface Duo mainline'))"
    echo "$LABEL summary: $pass/$((r)) passed before first failure"; exit 1
  fi
  sleep "$HOLD"
  alive=$($S -b "$ip" root@10.66.0.1 'uptime | sed "s/.*up/up/"' 2>&1 | tail -1)
  case "$alive" in up*) echo "$LABEL run $r: PASS (up after ~$((up*4))s, still alive after ${HOLD}s: $alive)";; *) echo "$LABEL run $r: FAIL (died within ${HOLD}s: $alive)"; exit 1;; esac
  pass=$((pass+1))
  $S -b "$ip" root@10.66.0.1 'sync; devmem 0x0c264000 32 0' >/dev/null 2>&1
  for i in $(seq 1 40); do [ -n "$(adb devices | sed -n 2p)" ] && break; sleep 4; done
  [ -n "$(adb devices | sed -n 2p)" ] || { echo "$LABEL run $r: did not return to Android"; exit 4; }
done
echo "$LABEL summary: $pass/$N passed"
