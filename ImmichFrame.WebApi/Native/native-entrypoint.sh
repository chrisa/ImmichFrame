#!/bin/sh
set -eu
if [ "${IMMICHFRAME_NATIVE_DISPLAY:-0}" = 1 ]; then
    # Orphan the helper before exec so tini adopts and reaps it, rather than
    # leaving it as a child of the application (which does not wait for it).
    (python3 /app/boot-progress.py &)
fi
# tini forwards signals to the process group, including the startup helper.
exec "$@"
