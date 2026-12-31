#!/bin/sh
# Run on pcduino2 after copying hdmi.dtso alongside it.
set -eu
cd "$(dirname "$0")"
kernel=${1:-$(uname -r)}
dtc -@ -I dts -O dtb -o hdmi.dtbo hdmi.dtso
fdtoverlay -i "/usr/lib/linux-image-$kernel/sun4i-a10-pcduino2.dtb" \
    -o sun4i-a10-pcduino2.dtb hdmi.dtbo
# Keep only the A10 HDMI frontend framebuffer pipeline that U-Boot fills in.
# This preserves the early-console workaround used with Linux 6.1.
# NAND stays disabled in the stock device tree.
for node in framebuffer-lcd0-hdmi framebuffer-fe0-lcd0 framebuffer-fe0-lcd0-tve0; do
    fdtput -r sun4i-a10-pcduino2.dtb "/chosen/$node"
done
echo 'Built sun4i-a10-pcduino2.dtb; install with:'
echo 'sudo install -m 644 sun4i-a10-pcduino2.dtb /etc/flash-kernel/dtbs/'
echo 'sudo flash-kernel'
