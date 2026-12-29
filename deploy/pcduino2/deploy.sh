#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
host=${1:-chris@192.168.3.106}
ssh_options=()
if [ -n "${SSH_CONFIG:-}" ]; then ssh_options=(-F "$SSH_CONFIG"); fi
archive=out/immichframe-native-armv7.tar
[ -f "$archive" ] || { echo 'Run build-image.sh first.' >&2; exit 1; }
tar --exclude=out -czf out/host-config.tar.gz .
expected=$(cat out/image-id 2>/dev/null || true)
actual=$(ssh "${ssh_options[@]}" "$host" 'sudo docker image inspect --format "{{.Id}}" localhost/immichframe-native:pcduino2 2>/dev/null' || true)
if [ -n "$expected" ] && [ "$expected" = "$actual" ]; then
    echo 'Matching image is already on the frame.'
else
    scp "${ssh_options[@]}" "$archive" "$host:/tmp/immichframe-native-armv7.tar"
    ssh "${ssh_options[@]}" "$host" 'sudo docker load -i /tmp/immichframe-native-armv7.tar'
fi
scp "${ssh_options[@]}" out/host-config.tar.gz "$host:/tmp/host-config.tar.gz"
ssh "${ssh_options[@]}" "$host" 'set -eu; mkdir -p /home/chris/pcduino2-deploy; tar -xzf /tmp/host-config.tar.gz -C /home/chris/pcduino2-deploy; bash /home/chris/pcduino2-deploy/install-host.sh'
