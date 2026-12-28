#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ -x "$HERE/Mowsie" ]; then
    BINARY="$HERE/Mowsie"
elif [ -x "$HERE/build/Mowsie" ]; then
    BINARY="$HERE/build/Mowsie"
else
    echo "Mowsie is not built here. Compile the source with CMake first." >&2
    exit 1
fi
if [ -d "$HERE/lib" ]; then
    export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
SEED="$HERE/Relic/Invoke"
if [ ! -f "$SEED" ]; then SEED="$HERE/Invoke"; fi
export MOWSIE_INVOKE="${MOWSIE_INVOKE-$SEED}"
exec "$BINARY" "$@"
