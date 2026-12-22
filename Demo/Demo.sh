#!/bin/sh
# Disposable network and profile; fail closed if user namespaces are unavailable.
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/.." && pwd)
if [ -x "$HERE/DemoSeed" ] && [ -x "$ROOT/Mowsie" ]; then
    SEED="$HERE/DemoSeed"; BINARY="$ROOT/Mowsie"
else
    BUILD=${1:-"$ROOT/build"}
    BUILD=$(CDPATH= cd -- "$BUILD" && pwd)
    SEED="$BUILD/DemoSeed"; BINARY="$BUILD/Mowsie"
fi
[ -x "$SEED" ] && [ -x "$BINARY" ] || { echo 'Build with -DMOWSIE_BUILD_DEMO=ON first.' >&2; exit 1; }
if [ -d "$ROOT/lib" ]; then export LD_LIBRARY_PATH="$ROOT/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"; fi
WORK=$(mktemp -d)
trap 'rm -rf -- "$WORK"' EXIT
trap 'exit 130' INT
trap 'exit 143' TERM
mkdir "$WORK/config"
unshare --user --map-root-user --net sh -eu -c '
    ip link set lo up
    export HOME="$1" XDG_CONFIG_HOME="$1/config" XDG_DATA_HOME="$1/data" XDG_CACHE_HOME="$1/cache" XDG_STATE_HOME="$1/state"
    unset DISPLAY WAYLAND_DISPLAY XDG_RUNTIME_DIR DBUS_SESSION_BUS_ADDRESS
    export MOWSIE_INVOKE=""
    cd "$1"
    "$2" "$XDG_CONFIG_HOME" 42424 >"$1/peers.log" 2>&1 &
    peers=$!
    cleanup(){
        kill "$peers" 2>/dev/null || :; wait "$peers" 2>/dev/null || :
        lock="$XDG_CONFIG_HOME/Observer/.observer.lock"
        if [ -s "$lock" ] && [ -S "$XDG_CONFIG_HOME/Observer/.observer.sock" ]; then
            read -r pid < "$lock" || return 0
            case "$pid" in *[!0-9]*|"") return 0;; esac
            kill -TERM "$pid" 2>/dev/null || :
            i=0; while [ -S "$XDG_CONFIG_HOME/Observer/.observer.sock" ] && [ "$i" -lt 50 ]; do sleep .1; i=$((i+1)); done
        fi
    }
    trap cleanup EXIT
    trap "exit 130" INT
    trap "exit 143" TERM
    i=0
    while [ ! -f "$XDG_CONFIG_HOME/ready" ]; do
        if ! kill -0 "$peers" 2>/dev/null || [ "$i" -ge 300 ]; then cat "$1/peers.log" >&2; exit 1; fi
        sleep .1; i=$((i+1))
    done
    printf "Demo profile ready. Press Enter at the secret prompt (empty demo secret).\n"
    "$3" --bind 127.0.0.1 --listen 42424
' demo "$WORK" "$SEED" "$BINARY"
