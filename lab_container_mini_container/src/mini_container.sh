#!/bin/bash
# usage: sudo ./mini_container.sh NAME MEM_MB CPU_PERCENT [command...]
NAME=$1; MEM=$2; CPU=$3
[ $# -ge 3 ] || { echo "usage: sudo $0 NAME MEM_MB CPU_PERCENT [command...]"; exit 1; }
shift 3
CMD=${*:-/bin/sh}
ROOT=rootfs
CG=/sys/fs/cgroup/mini-$NAME

echo "+cpu +memory +pids" > /sys/fs/cgroup/cgroup.subtree_control
mkdir "$CG" || exit 1
echo $((MEM * 1024 * 1024)) > "$CG/memory.max"
echo 0 > "$CG/memory.swap.max"
echo "$((CPU * 1000)) 100000" > "$CG/cpu.max"
echo "[mini] $NAME: ${MEM} MB, ${CPU}% CPU, cgroup $CG"

( echo $BASHPID > "$CG/cgroup.procs"
  exec unshare --pid --fork --mount-proc="$PWD/$ROOT/proc" --uts --mount --ipc \
    chroot "$ROOT" /bin/sh -c "hostname $NAME; exec $CMD" )
for i in 1 2 3 4 5 6 7 8 9 10; do rmdir "$CG" 2>/dev/null && break; sleep 0.2; done
