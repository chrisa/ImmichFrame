#!/bin/sh
# Run on pcduino2 after copying hdmi.dtso and nand.dtso alongside it.
set -eu
cd "$(dirname "$0")"
kernel=${1:-$(uname -r)}
dtc -@ -I dts -O dtb -o hdmi.dtbo hdmi.dtso
dtc -@ -I dts -O dtb -o nand.dtbo nand.dtso
fdtoverlay -i "/usr/lib/linux-image-$kernel/sun4i-a10-pcduino2.dtb" \
    -o sun4i-a10-pcduino2.dtb hdmi.dtbo nand.dtbo
# Linux 6.1 instantiates only the first compatible framebuffer in /chosen,
# even when that node is disabled. Keep only the A10 HDMI frontend pipeline
# that U-Boot fills in, so a disabled LCD/TV placeholder cannot hide it.
for node in framebuffer-lcd0-hdmi framebuffer-fe0-lcd0 framebuffer-fe0-lcd0-tve0; do
    fdtput -r sun4i-a10-pcduino2.dtb "/chosen/$node"
done
echo 'Built sun4i-a10-pcduino2.dtb; install with:'
echo 'sudo install -m 644 sun4i-a10-pcduino2.dtb /etc/flash-kernel/dtbs/'
echo 'sudo flash-kernel'
