#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/../.."
repo=$PWD
host=${1:-${NATIVE_BUILD_HOST:-chris@192.168.3.106}}
engine=${CONTAINER_ENGINE:-}
if [ -z "$engine" ]; then
    if command -v podman >/dev/null; then engine=podman; else engine=docker; fi
fi
case $(uname -m) in
    x86_64) build_platform=linux/amd64 ;;
    aarch64) build_platform=linux/arm64 ;;
    *) echo 'Build .NET/web artifacts on an x86-64 or ARM64 workstation.' >&2; exit 1 ;;
esac
ssh_options=()
if [ -n "${SSH_CONFIG:-}" ]; then ssh_options=(-F "$SSH_CONFIG"); fi
out=$repo/deploy/pcduino2/out
mkdir -p "$out"
"$engine" build --build-arg "BUILDPLATFORM=$build_platform" \
    --build-arg TARGETARCH=arm --build-arg VERSION=1.0.25.0 \
    -f Dockerfile.native-build -t localhost/immichframe-native-artifacts .
context=$(mktemp -d "$out/context.XXXXXX")
container=$("$engine" create localhost/immichframe-native-artifacts /bin/true)
trap '"$engine" rm "$container" >/dev/null' EXIT
"$engine" cp "$container:/app" "$context/app"
cp -a ImmichFrame.WebApi/Native "$context/native"
cp Dockerfile.native "$context/Dockerfile"
tar -C "$context" -czf "$out/native-context.tar.gz" .
scp "${ssh_options[@]}" "$out/native-context.tar.gz" "$host:/tmp/immichframe-native-context.tar.gz"
ssh "${ssh_options[@]}" "$host" 'set -eu; mkdir -p /home/chris/immichframe-image-build; tar -xzf /tmp/immichframe-native-context.tar.gz -C /home/chris/immichframe-image-build; cd /home/chris/immichframe-image-build; sudo docker build -t localhost/immichframe-native:pcduino2 .'
ssh "${ssh_options[@]}" "$host" 'sudo docker image inspect --format "{{.Id}}" localhost/immichframe-native:pcduino2' > "$out/image-id.part"
ssh "${ssh_options[@]}" "$host" 'sudo docker save localhost/immichframe-native:pcduino2' > "$out/immichframe-native-armv7.tar.part"
mv "$out/immichframe-native-armv7.tar.part" "$out/immichframe-native-armv7.tar"
mv "$out/image-id.part" "$out/image-id"
echo "Built ARMv7 image on $host; archive: $out/immichframe-native-armv7.tar"
