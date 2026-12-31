#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
kernel=${1:-$(uname -r)}
version=6.12.122-1
sudo apt-get install -y dkms firmware-realtek linux-headers-armmp "linux-headers-$kernel"
sudo mkdir -p "/usr/src/pcduino-wifi-$version"
sudo cp -a wifi-dkms/. "/usr/src/pcduino-wifi-$version/"
if ! sudo dkms status -m pcduino-wifi -v "$version" | grep -q .; then
    sudo dkms add -m pcduino-wifi -v "$version"
fi
sudo dkms install -m pcduino-wifi -v "$version" -k "$kernel"
echo 'Wi-Fi module installed; reboot to load it. A live reload disconnects SSH.'
