#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
host=${1:-chris@192.168.3.106}
ssh_options=()
if [ -n "${SSH_CONFIG:-}" ]; then ssh_options=(-F "$SSH_CONFIG"); fi
archive=out/immichframe-native-armv7.tar
[ -f "$archive" ] || { echo 'Run build-image.sh first.' >&2; exit 1; }
tar --exclude=out -czf out/host-config.tar.gz .
scp "${ssh_options[@]}" "$archive" out/host-config.tar.gz "$host:/tmp/"
ssh "${ssh_options[@]}" "$host" 'set -eu; sudo docker load -i /tmp/immichframe-native-armv7.tar; mkdir -p /home/chris/pcduino2-deploy; tar -xzf /tmp/host-config.tar.gz -C /home/chris/pcduino2-deploy; bash /home/chris/pcduino2-deploy/install-host.sh'
