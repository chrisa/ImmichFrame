# pcDuino2 native ImmichFrame

This is the source of truth for the local picture frame. Clone
`git@github.com:chrisa/ImmichFrame.git` and use the `pcduino-native` branch.
The host runs Debian Trixie and kernel `6.12.122+deb13-armmp`, with
local HDMI and Wi-Fi fixes maintained through DKMS. Weston
owns HDMI; one locally built ARMv7 container runs the API/admin UI, native
SDL/GLES2 slideshow and startup indicator. Photos/settings use the same backend
as the web client. There is no browser in the display path.

## Trixie host update (30 December 2026)

The host now runs Debian Trixie with `6.12.122+deb13-armmp`. Wi-Fi uses
`rtl8xxxu` and needs `firmware-realtek`. Weston 14 uses `--backend=drm`
without the removed `--tty` option. The HDMI-only DTB build retains the early
framebuffer workaround and leaves NAND disabled; the NAND instructions below
are historical.

The 6.12 HDMI connector state check rejects modes with an uninitialised TMDS
rate. `host/hdmi-dkms` backports upstream commit
`84e541b1e58e04d808e1bb13ef566ffbe87aa89b` into the HDMI module only.
Run `bash host/install-hdmi-dkms.sh` on the board to install it with matching
headers. DKMS rebuilds it for subsequent 6.12 kernels. See its README for
source provenance and removal instructions. Deployment installs this DKMS
package and keeps NAND mounting disabled.

The unused Ethernet port is managed by NetworkManager; remove the legacy
`auto end0` / `iface end0 inet dhcp` stanza from `/etc/network/interfaces`
to avoid boot waiting for DHCP when there is no carrier.

## Wi-Fi group rekey fix (31 December 2026)

`host/wifi-dkms` backports the upstream rtl8xxxu group-key slot fix onto
6.12.122. This addresses broadcast reception failing after GTK renewal while
unicast/Tailscale remains functional. Run `bash host/install-wifi-dkms.sh` on
the board; deployment installs both HDMI and Wi-Fi DKMS packages. A reboot
loads the new Wi-Fi driver. The Wi-Fi DKMS README records patch provenance,
removal and the AP rekey test procedure.

## Build and deploy from the workstation

A local Docker or Podman installation is required. No ARM emulation or local
administrator access is needed. From the repository root:

```sh
SSH_CONFIG=/dev/null ./deploy/pcduino2/build-image.sh chris@192.168.3.106
SSH_CONFIG=/dev/null ./deploy/pcduino2/deploy.sh chris@192.168.3.106
```

Omit SSH_CONFIG when using your normal SSH configuration. Set
`CONTAINER_ENGINE=docker` to use Docker instead of Podman. The workstation
builds .NET for ARM and the web UI using `Dockerfile.native-build`. It sends a
prepared context to the frame, where `Dockerfile.native` compiles the C bridge
and builds the ARM runtime image with Docker. The frame needs network access
to fetch the runtime base and Debian/Ubuntu packages on the first build.
Subsequent builds use the two machines' normal image-layer caches.

Everything is built from source: API, frontend, native library, startup helper,
fonts and SDL/GLES2 runtime dependencies. The runtime filesystem and graphics
libraries use Debian Bookworm to match the host compositor; .NET itself is
copied from Microsoft's ARMv7 ASP.NET runtime image. The final runtime includes
libGL explicitly because SDL loads it dynamically, even for GLES2. Nothing is
extracted from the previous
published image. The standard upstream Dockerfile remains available for web-only
use. The build leaves the running slideshow untouched until `deploy.sh` is run.

The generated Docker archive is `out/immichframe-native-armv7.tar` and the local
tag is `localhost/immichframe-native:pcduino2`. Build output is ignored by Git.
`deploy.sh` copies the image and host configuration, loads the image, backs up
existing configuration, then installs and starts the new service. A matching
image already built on the frame is reused without retransferring the archive. It preserves
`/home/chris/immichframe/config` and `cache`. Account credentials and the settings
DB are never image inputs or repository files.

If your SSH configuration needs `-F /dev/null`, use `SSH_CONFIG=/dev/null` with
the deployment script. No reboot is performed by deployment.

## Host setup

This deployment is intentionally specific to user `chris` (UID/GID 1000),
800x600 at 75 Hz, and the pcDuino2. Existing host prerequisites:

```sh
sudo apt-get install docker.io docker-compose weston device-tree-compiler flash-kernel
sudo usermod -aG video,render chris
```

The working board already has these prerequisites. `install-host.sh` installs:

| Source | Host destination |
| --- | --- |
| `boot/hdmi.dtso`, `nand.dtso`, `build-dtb.sh` | Inputs used to rebuild the DTB |
| Generated `boot/sun4i-a10-pcduino2.dtb` | `/etc/flash-kernel/dtbs/sun4i-a10-pcduino2.dtb` |
| `boot/flash-kernel` | `/etc/default/flash-kernel` |
| `boot/10-pcduino2-hdmi` | `/etc/flash-kernel/ubootenv.d/10-pcduino2-hdmi` |
| `host/weston/kiosk.ini` | `/etc/xdg/weston/kiosk.ini` |
| `host/weston/kiosk-weston` | `/usr/local/bin/kiosk-weston` |
| `host/systemd/*.service` | `/etc/systemd/system/` |
| `host/mount-nand-data` | `/usr/local/sbin/mount-nand-data` |
| `compose.yaml` | `/home/chris/immichframe/compose.native.yaml` |

The installer derives host video/render group IDs into `native.env`; Compose
passes them to the container along with the Wayland socket and `/dev/dri`.
The container runs as UID/GID 1000 without privileged mode. Compose does not
restart it independently: `immichframe.service` owns its lifecycle and starts
after Docker and Weston. Restarting Weston also restarts ImmichFrame.

The old host-only `immichframe-native.service`, host boot-progress helper and
Cog browser are stopped; the host-only native service and Cog stay disabled.
The old native application/runtime remain on disk for rollback. The container's
entrypoint shows the startup indicator before .NET finishes loading; `tini`
handles process signals and child cleanup.

## Boot display

U-Boot remains the SD-card installation (`2023.07+dfsg-1`), with a 2-second boot
prompt and `serial,vidconsole` output. The installer does not flash U-Boot.
The separate experimental NAND bootloader is not part of the working boot path.

Kernel arguments add:

```
console=tty0 video=HDMI-A-1:800x600@75e systemd.show_status=1
```

U-Boot still supplies `console=ttyS0,115200`. Linux reuses U-Boot's framebuffer
around 5 seconds into boot. `build-dtb.sh` removes three disabled framebuffer
placeholders, retaining `de_fe0-de_be0-lcd0-hdmi` for U-Boot to populate. Without
this, Linux 6.1 selects a disabled placeholder and misses the early console.
The `e` suffix forces HDMI enabled because hotplug detection otherwise reported
the fixed LCD disconnected after native DRM takeover. 800x600/60 produced bad
A10 display clocks on this screen; both console and Weston use 75 Hz.

After changing boot settings, regenerate with `sudo flash-kernel` and reboot to
verify them. Rebuilding the device tree uses Debian's installed kernel DTB plus
the HDMI and NAND overlays. The root filesystem stays on SD.

## NAND

The H27UBG8T2BTR NAND is used only for `/mnt/nand` experimental data storage.
Its page-pairing scheme requires the patched `sunxi_nand` module in
`host/nand-module`. With matching kernel headers and build tools installed,
run `bash host/install-nand-module.sh` on the board. Build/install the module
before booting a different kernel; the tested source is Linux 6.1.195.
Do not unload the module while NAND is mounted. Deployment leaves the working
installed module intact. Details and the unsuccessful NAND boot experiments
are recorded in `research/NAND.md` and `research/nand-boot/`.

## Operation and rollback

```sh
sudo systemctl status immichframe
sudo journalctl -u immichframe -b
sudo docker logs --tail 100 immichframe-native
sudo systemctl restart immichframe
```

The admin UI is at `http://192.168.3.106:8080/admin`. Existing transition duration,
zoom and pan settings also control the native display. Zero duration cuts
immediately. The renderer prefers GLES2 and falls back to software; the target
GPU sustained 20 fps in the generated-pattern check. Downloads/decode can pause
motion briefly because they still run on the display thread.

Each host installation creates `/root/pcduino2-deploy-backup-TIMESTAMP/`, holding
the replaced host/boot files and a copy of the stopped settings directory. To
return to the previous host-only native display:

```sh
sudo systemctl disable --now immichframe
sudo systemctl enable --now immichframe-native
```

The former native service's boot-progress drop-in is retained. Restore the
backed-up files under their original `/etc` and `/boot` paths if undoing boot
configuration, then run `systemctl daemon-reload`. The legacy published image is retained locally; Compose may replace its
container. Do not run it against the same settings database alongside this
server.
