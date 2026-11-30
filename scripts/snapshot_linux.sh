#!/bin/bash
# Read-only state snapshot of a running workbench Linux over USB-NCM SSH (root@10.66.0.1).
# usage: snapshot_linux.sh <out-dir>
set -u
OUT="$1"; mkdir -p "$OUT"
KEY="${OPENDUO1_SSH_KEY:-$HOME/.ssh/openduo1_ed25519}"
ip=$(ifconfig en9 | awk '/inet /{print $2}')
S="ssh -b $ip -i $KEY -o IdentitiesOnly=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=8 -o BatchMode=yes root@10.66.0.1"
run() { $S "$2" > "$OUT/$1" 2>&1; }
run cmdline      'cat /proc/cmdline'
run iomem        'cat /proc/iomem'
run dmesg        'dmesg'
run interrupts   'cat /proc/interrupts'
run dt-memory    'for d in /proc/device-tree/memory*; do echo $d; od -An -tx4 -v $d/reg; done'
run dt-chosen    'cd /proc/device-tree/chosen && for f in *; do printf "%s: " $f; od -An -c $f | tr -s " " | head -c 300; echo; done'
run dt-reserved  'cd /proc/device-tree/reserved-memory && for d in */; do printf "%s " $d; od -An -tx4 ${d}reg 2>/dev/null | tr -s " "; echo; done'
run cpus         'cat /sys/devices/system/cpu/online; grep -c ^processor /proc/cpuinfo'
run remoteproc   'for r in /sys/class/remoteproc/*; do echo "$r $(cat $r/name) $(cat $r/state)"; done'
ls -la "$OUT" | tail -n +2 | awk '{print $5, $9}'
