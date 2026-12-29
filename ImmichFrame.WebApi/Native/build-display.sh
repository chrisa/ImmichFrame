#!/bin/sh
set -eu
cd "$(dirname "$0")"
# Build on the target architecture; install this beside ImmichFrame.WebApi.dll.
cc -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter -fPIC -shared \
  display.c -o libimmichframe-display.so \
  $(pkg-config --cflags --libs sdl2 SDL2_ttf gdk-pixbuf-2.0)
