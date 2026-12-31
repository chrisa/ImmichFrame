#!/bin/bash
# Run as chris on the board after loading the locally built image.
set -euo pipefail
cd "$(dirname "$0")"
/usr/bin/docker image inspect localhost/immichframe-native:pcduino2 >/dev/null 2>&1 ||
    sudo /usr/bin/docker image inspect localhost/immichframe-native:pcduino2 >/dev/null
backup=/root/pcduino2-deploy-backup-$(date +%Y%m%d-%H%M%S)
sudo mkdir -p "$backup"
for path in /etc/default/flash-kernel /boot/boot.scr /etc/flash-kernel/dtbs/sun4i-a10-pcduino2.dtb /etc/systemd/system/immichframe.service /etc/systemd/system/immichframe-native.service /etc/xdg/weston/kiosk.ini; do
    if [ -f "$path" ]; then
        sudo mkdir -p "$backup$(dirname "$path")"
        sudo cp -a "$path" "$backup$path"
    fi
done
# Compile the DTB before stopping the working display.
sh boot/build-dtb.sh
bash host/install-hdmi-dkms.sh
bash host/install-wifi-dkms.sh
for service in immichframe-native immichframe-boot-progress immichframe kiosk-browser; do
    if systemctl cat "$service" >/dev/null 2>&1; then sudo systemctl stop "$service"; fi
done
sudo cp -a /home/chris/immichframe/config "$backup/config"
for service in immichframe-native kiosk-browser; do
    if systemctl cat "$service" >/dev/null 2>&1; then sudo systemctl disable "$service"; fi
done
mkdir -p /home/chris/immichframe/cache
install -m 644 compose.yaml /home/chris/immichframe/compose.native.yaml
printf 'RENDER_GID=%s\nVIDEO_GID=%s\n' "$(getent group render | cut -d: -f3)" "$(getent group video | cut -d: -f3)" > /home/chris/immichframe/native.env
sudo install -m 755 host/weston/kiosk-weston /usr/local/bin/kiosk-weston
sudo install -m 644 host/weston/kiosk.ini /etc/xdg/weston/kiosk.ini
sudo install -m 644 host/systemd/kiosk-weston.service host/systemd/immichframe.service host/systemd/nand-data.service /etc/systemd/system/
sudo install -m 755 host/mount-nand-data /usr/local/sbin/mount-nand-data
sudo install -m 644 boot/flash-kernel /etc/default/flash-kernel
sudo install -m 644 boot/10-pcduino2-hdmi /etc/flash-kernel/ubootenv.d/10-pcduino2-hdmi
sudo install -m 644 boot/sun4i-a10-pcduino2.dtb /etc/flash-kernel/dtbs/
sudo /usr/sbin/flash-kernel
sudo systemctl daemon-reload
sudo systemctl disable nand-data
sudo systemctl enable docker immichframe
sudo systemctl restart kiosk-weston
sudo systemctl start immichframe
printf 'Backup: %s\n' "$backup"
