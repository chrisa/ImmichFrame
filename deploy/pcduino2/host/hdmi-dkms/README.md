# pcDuino HDMI DKMS fix

Source: Linux v6.12.122, drivers/gpu/drm/sun4i (GPL-2.0-or-later; see each file).
The four HDMI C files and accompanying local headers are vendored for rebuilding.

Backports upstream commit 84e541b1e58e04d808e1bb13ef566ffbe87aa89b:
replace the obsolete clock check with `drm_atomic_helper_connector_hdmi_check`.
A wrapper skips the helper for detached connectors (no CRTC or best encoder),
matching the upstream January 2025 HDMI connector-disablement fix. Without that
guard, the 6.12 helper passes a NULL mode to drm_match_cea_mode during shutdown.
Reference: https://patchew.org/linux/20250110084821.3239518-1-victor.liu%40nxp.com/20250110084821.3239518-2-victor.liu%40nxp.com/
The 6.12 mode_valid callback is deliberately retained.

Install matching kernel headers and dkms, copy this directory to
`/usr/src/pcduino-hdmi-6.12.122-2`, then run:

```sh
sudo dkms add -m pcduino-hdmi -v 6.12.122-2
sudo dkms install -m pcduino-hdmi -v 6.12.122-2 -k "$(uname -r)"
```

DKMS rebuilds automatically for 6.12 kernel updates. Reassess the backport when
moving to another kernel series. The Debian module remains intact; DKMS installs
its replacement in updates/dkms. Reboot to load it; do not live-unload the
HDMI module. The stock 6.12.122 driver faulted in DRM connector cleanup when
unloaded during testing.

Remove with `sudo dkms remove -m pcduino-hdmi -v 6.12.122-2 --all`, then reboot.
