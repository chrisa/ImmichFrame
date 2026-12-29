#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/nand-module"
make -j2
sudo install -D -m 644 sunxi_nand.ko "/lib/modules/$(uname -r)/updates/sunxi_nand.ko"
sudo depmod -a
# Reboot to use the module; do not unload it while NAND is mounted.
