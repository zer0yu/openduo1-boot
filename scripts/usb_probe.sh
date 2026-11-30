#!/bin/bash
# Poll the host for the Duo's USB-Ethernet gadget and try an SSH command
# bound to that interface (macOS routes 169.254/16 via Wi-Fi otherwise).
# Usage: scripts/usb_probe.sh [seconds] [command]
set -u
SECS="${1:-90}"; CMD="${2:-uname -a; cat /proc/cmdline | cut -c1-120}"
KEY="${OPENDUO1_SSH_KEY:-${OBM_SSH_KEY:-$HOME/.ssh/openduo1_ed25519}}"
end=$((SECONDS+SECS))
while [ $SECONDS -lt $end ]; do
  for i in $(ifconfig -l); do
    case $i in en[0-9]*) ;; *) continue ;; esac
    ifconfig "$i" 2>/dev/null | grep -q "169.254" || continue
    PROXY="python3 -c \"
import socket,sys,os,select
s=socket.socket();s.setsockopt(socket.IPPROTO_IP,25,socket.if_nametoindex('$i'));s.settimeout(6)
s.connect(('169.254.66.1',22));s.settimeout(None)
fds=[0,s.fileno()]
while True:
  r,_,_=select.select(fds,[],[])
  if s.fileno() in r:
    d=s.recv(65536)
    if not d:break
    os.write(1,d)
  if 0 in r:
    d=os.read(0,65536)
    if not d:break
    s.sendall(d)
\""
    echo "iface $i has 169.254; trying ssh"
    ssh -i "$KEY" -o IdentitiesOnly=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null \
        -o ConnectTimeout=8 -o ProxyCommand="$PROXY" duo@169.254.66.1 "$CMD" && exit 0
  done
  sleep 3
done
echo "no reachable USB gadget in ${SECS}s"; exit 1
