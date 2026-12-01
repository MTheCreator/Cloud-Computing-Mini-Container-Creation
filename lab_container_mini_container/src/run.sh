#!/bin/bash
# usage: sudo ./run.sh image.img [command args...]   (a command here overrides CMD from the config)
set -e
IMG=$1
[ -f "$IMG" ] || { echo "usage: sudo $0 image.img [command args...]"; exit 1; }
shift
DIR=$(mktemp -d /tmp/container.XXXXXX)
trap 'rm -rf "$DIR"' EXIT
tar -xf "$IMG" -C "$DIR"

get() { grep "^$1=" "$DIR/config" | head -n 1 | cut -d= -f2-; }
CMD=$(get CMD); MEM=$(get MEM); CPU=$(get CPU); PIDS=$(get PIDS)
BUDGET=$(get BUDGET); NET=$(get NET); OVERLAY=$(get OVERLAY); USERNS=$(get USERNS)
if [ $# -gt 0 ]; then CMDARR=("$@"); else read -ra CMDARR <<< "$CMD"; fi

OPTS=""
[ -n "$MEM" ]    && OPTS="$OPTS --mem=$MEM"
[ -n "$CPU" ]    && OPTS="$OPTS --cpu=$CPU"
[ -n "$PIDS" ]   && OPTS="$OPTS --pids=$PIDS"
[ -n "$BUDGET" ] && OPTS="$OPTS --cpu-budget=$BUDGET"
[ "$NET" = "none" ]    && OPTS="$OPTS --net=none"
[ "$OVERLAY" = "yes" ] && OPTS="$OPTS --overlay"
if [ "$USERNS" = "yes" ]; then
  U=${SUDO_UID:-1000}
  chown -R "$U:${SUDO_GID:-$U}" "$DIR"
  chmod 755 "$DIR"
  OPTS="$OPTS --userns=$U"
fi

echo "[run] image=$IMG cmd=${CMDARR[*]} opts=$OPTS"
./mycont $OPTS "$DIR/rootfs" "${CMDARR[@]}"
