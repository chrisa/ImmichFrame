# Experimental in-process Wayland display

Enable with `IMMICHFRAME_NATIVE_DISPLAY=1`. The normal HTTP/admin server remains
available. This hosted service uses the SAME IImmichFrameLogic and live settings
as the web server; it does not create a second server or selection engine.
Stop Cog while testing, to avoid competing slideshow consumers.

Initial implementation: single photo, fit/fill, orientation, interval, and a
minute-resolution clock with a large time, smaller date, and text shadows.
Fit mode uses an image-coloured blurred backdrop instead of black letterboxing.
The backdrop is generated once per photo from a tiny working image and retained
as one display-sized texture (about 1.8 MiB at 800x600). Fade-through-black transitions and optional slow zoom/pan use the existing
TransitionDuration, ImageZoom and ImagePan settings. TransitionDuration=0 cuts
immediately; the first photo always appears immediately. The clock stays fixed,
and outgoing photo metadata fades with its photo. Durations are bounded by the
photo interval. There is no prefetch queue, video, split view,
other metadata overlays, weather, calendars, or display schedules yet.
Photo capture date and location appear at the lower right, respecting ShowPhotoDate,
ShowImageLocation and ImageLocationFormat. PhotoDateFormat supports common date-fns
year/month/day/weekday/time tokens and quoted literals, with configured language.
Unsupported tokens log a warning and fall back to ISO date; missing EXIF dates are
omitted rather than replaced by the current date. Clock formatting
is currently fixed. These are prototype limitations, not removed server features.
Asset selection, filtering and downloads still go through the existing backend.
Webhook notifications are not yet emitted by the native renderer.

Memory: one current photo texture and backdrop, plus the outgoing pair only during
a transition, scaled replacements during loading, small clock
surfaces, plus SDL's software window buffers. GdkPixbuf requests a display-sized
decode; decoder peak memory still depends on the input codec (JPEG supports
scaled decoding; other formats may need a full-size intermediate). Compressed
input is capped at 16 MiB and stored temporarily in /dev/shm, then deleted.
This avoids adding SD writes, but tmpfs can itself be swapped under pressure.
The backend's existing DownloadImages setting still controls its own disk cache.
No measured footprint or long-run stability claim yet.

## Build and run

On Debian, native build dependencies:

```
sudo apt-get install build-essential pkg-config libsdl2-dev libsdl2-ttf-dev \
    libgdk-pixbuf-2.0-dev fonts-dejavu-core
sh ImmichFrame.WebApi/Native/build-display.sh
```

Build/publish the server using the .NET 10 SDK as usual, for linux-arm on pcDuino.
Copy libimmichframe-display.so into the publish directory beside the server DLL.
Keep the existing built wwwroot so web administration remains available.
The stock registry image does not contain this extension or its native libraries.

Run the modified server as the same user as Weston (UID 1000 here), with:

```
IMMICHFRAME_NATIVE_DISPLAY=1
SDL_VIDEODRIVER=wayland
XDG_RUNTIME_DIR=/run/user/1000
WAYLAND_DISPLAY=wayland-kiosk
```

A container also needs the Wayland socket mounted at that runtime path, native
runtime dependencies and fonts installed, and the existing config/cache volumes.
No DRM device mount is needed for this software Wayland client.
Do not start a second server against the live settings database: replace the
existing server after backing up config. Keep the stock image for rollback.

The installed Weston uses fullscreen-shell, whereas SDL's Wayland backend may
require xdg-shell. Check this on the board BEFORE changing the compositor. If
needed, test Weston's kiosk-shell with the native client; retain the known working
800x600@75 output mode. This compatibility has not yet been validated.

Validation still required: compile both components, show a photo on target,
verify rotation/fit/fill and settings refresh, network-loss recovery, graceful
shutdown, then measure RSS+swap and swap write deltas across an overnight run.

## Native effects (29 December 2026)

SDL now prefers its GLES2 renderer and falls back to software. On the A10, the
software path took 90–130 ms per moving frame; GLES2 took 10–13 ms per draw with
clock/metadata and sustained the configured 20 fps in a generated-pattern
Wayland check. Slow motion stops redrawing once it reaches its endpoint; with
zoom/pan disabled, redraws are limited to transitions and text/settings updates.
Image downloads and decoding still happen on the display thread, so motion can
pause briefly while the next image is loaded. Existing 800x600/75 Hz output and
Web API/admin remain unchanged.

Run focused headless pixel checks in `native-deploy/display` on the board:

```sh
cc -std=c11 -O2 -Wall -Wextra -Werror -Wno-unused-parameter \
  test-display.c -o test-display $(pkg-config --cflags --libs sdl2 SDL2_ttf gdk-pixbuf-2.0)
./test-display
```

`test-wayland.c` is a short visible generated-pattern timing check. Compile the
same way, then run with the kiosk's Wayland environment. It creates a temporary
window and returns to the slideshow when it exits. Headless checks cover first
photo/no fade, outgoing/midpoint/incoming fade pixels, metadata retention,
zero duration, failed-decode retention, motion completion, fill edge coverage,
repeated replacement, and cleanup.
