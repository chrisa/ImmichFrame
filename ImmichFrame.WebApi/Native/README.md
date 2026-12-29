# Native Wayland display

Enable with `IMMICHFRAME_NATIVE_DISPLAY=1`. The hosted display service shares the
existing backend/settings graph; it does not create a second asset-selection
engine. The HTTP server and admin UI remain available. Stop Cog when using the
native renderer.

The current implementation supports one photo, orientation, fit/fill with an
image-coloured blurred backdrop, clock/date, photo date/location, fade-through-
black transitions and optional slow zoom/pan. Effects use the existing admin
settings. The first photo appears immediately; TransitionDuration=0 cuts.
The clock stays stationary while photo metadata fades with its image.

SDL prefers GLES2, falling back to software. Startup logs include the actual
GL renderer (Mali400 on the frame), since GLES2 can otherwise hide a software
llvmpipe fallback. On the pcDuino2, moving frames cost
90–130 ms in software versus 10–13 ms with GLES2, which sustained 20 fps in the
Wayland generated-pattern check. The managed loop redraws only during effects
or when text/settings change. Memory includes the current photo/backdrop and,
only during a fade, the outgoing pair. Compressed inputs are limited to 16 MiB
and temporarily stored in `/dev/shm`; there is no extra SD photo history.

Downloads and decode remain on the display thread and can pause motion briefly.
Video, split view, schedules, other metadata overlays, weather and calendars
are not implemented. The clock format is currently fixed. PhotoDateFormatter
supports common date-fns tokens; unsupported formats log a warning and use ISO.

Build the complete image with `deploy/pcduino2/build-image.sh` (workstation
.NET/web build, then native C/runtime image build on the frame). Host services, boot fixes,
Compose configuration, build/deployment and rollback instructions are in
[deploy/pcduino2](../../deploy/pcduino2/README.md).

For a direct native build, install build-essential, pkg-config, libsdl2-dev,
libsdl2-ttf-dev, libgdk-pixbuf-2.0-dev and fonts-dejavu-core, then run
`sh build-display.sh`. Place the library beside `ImmichFrame.WebApi.dll`.
The Wayland environment must point to the running compositor and use its UID.

`test-display.c` provides headless pixel/lifecycle checks. `test-wayland.c` is a
short visible generated-pattern GPU timing check. Compile either with:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter \
  test-display.c -o test-display $(pkg-config --cflags --libs sdl2 SDL2_ttf gdk-pixbuf-2.0)
./test-display
```

For the visible check, use test-wayland.c and set SDL_VIDEODRIVER=wayland,
XDG_RUNTIME_DIR=/run/user/1000 and WAYLAND_DISPLAY=wayland-kiosk.
