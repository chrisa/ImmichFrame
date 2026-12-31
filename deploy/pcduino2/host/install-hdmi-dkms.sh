#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
kernel=${1:-$(uname -r)}
version=6.12.122-2
sudo apt-get install -y dkms linux-headers-armmp "linux-headers-$kernel"
sudo mkdir -p "/usr/src/pcduino-hdmi-$version"
sudo cp -a hdmi-dkms/. "/usr/src/pcduino-hdmi-$version/"
if ! sudo dkms status -m pcduino-hdmi -v "$version" | grep -q .; then
    sudo dkms add -m pcduino-hdmi -v "$version"
fi
sudo dkms install -m pcduino-hdmi -v "$version" -k "$kernel"
echo 'HDMI module installed; reboot to load it.'
