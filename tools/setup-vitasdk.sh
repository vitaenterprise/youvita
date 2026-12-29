#!/usr/bin/env bash
# Installs the VitaSDK release and the libraries YouVita is built with. Usage: tools/setup-vitasdk.sh /absolute/new/directory
set -euo pipefail
dir=${1:?usage: tools/setup-vitasdk.sh /absolute/new/directory}
# Pinned so that builds do not change on their own. After changing them, test video on a real console.
VDPM_COMMIT=3e1cef9b2cfea36dba0ce7b03f32ee6c52499e3b
export VITASDK_CHANNEL=2026.08

tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
git clone -q https://github.com/vitasdk/vdpm "$tmp/vdpm"
git -C "$tmp/vdpm" checkout -q "$VDPM_COMMIT"
"$tmp/vdpm/bootstrap-vitasdk.sh" --install-dir "$dir"
export VITASDK=$dir PATH="$dir/bin:$PATH"
packages=(curl-mbedtls mbedtls zlib zstd bzip2 libvita2d freetype libpng libjpeg-turbo harfbuzz fribidi)
# vdpm asks before installing.
printf 'y\ny\ny\n' | vdpm install "${packages[@]}"
for lib in curl mbedtls z zstd bz2 vita2d freetype png16 jpeg harfbuzz fribidi; do
  [ -f "$dir/arm-vita-eabi/lib/lib$lib.a" ] || { echo "missing library: $lib" >&2; exit 1; }
done
