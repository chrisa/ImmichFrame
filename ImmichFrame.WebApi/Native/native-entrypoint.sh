#!/bin/sh
set -eu
if [ "${IMMICHFRAME_NATIVE_DISPLAY:-0}" = 1 ]; then
    python3 /app/boot-progress.py &
fi
# tini forwards signals to the process group and reaps the startup helper.
exec "$@"
