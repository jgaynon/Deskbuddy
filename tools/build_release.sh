#!/bin/sh
# Builds the files for a Ghostlight release into dist/:
#
#   dist/ghostlight-<version>-<display>-full.bin    whole flash image, for USB
#   dist/ghostlight-<version>-<display>-update.bin  for updates over WiFi
#   dist/site/                                      the browser installer page
#
# for both display chips (st7789 and ili9341). GitHub Actions runs it for each
# version tag (.github/workflows/release.yml).
#
#   sh tools/build_release.sh v1.2.0
#
# It uses the lowmem build ([env:lowmem] in platformio.ini). On Windows, run
# tools/build_lowmem.ps1 once first, then run this from Git Bash with
#   PLATFORMIO_CORE_DIR=/d/dbx/.platformio MSYSTEM= sh tools/build_release.sh
# so it uses the same copy of the ESP32 tools.
set -eu
cd "$(dirname "$0")/.."

version=${1:-dev}
out=dist
build=.pio/build/lowmem

if command -v pio >/dev/null 2>&1; then pio=pio; else pio="python -m platformio"; fi

rm -rf "$out"
mkdir -p "$out/site"

for display in st7789 ili9341; do
    case $display in
        st7789) flags= ; label=ST7789 ;;
        ili9341) flags=-DGHOSTLIGHT_ILI9341 ; label=ILI9341 ;;
    esac
    echo "== Building for the $label display"
    # Exported, so installer_parts.py's call to PlatformIO sees the same flags:
    # PlatformIO clears the build folder when the flags change.
    export PLATFORMIO_BUILD_FLAGS="$flags"
    $pio run -e lowmem

    cp "$build/firmware.factory.bin" "$out/ghostlight-$version-$display-full.bin"
    cp "$build/firmware.bin" "$out/ghostlight-$version-$display-update.bin"

    # The installer writes the pieces separately, so it can keep the settings.
    python tools/installer_parts.py lowmem "$out/site" "$display" "$label" "$version"
done

cp site/index.html "$out/site/"
mkdir -p "$out/site/fonts"
cp tools/fonts/*.ttf tools/fonts/OFL.txt "$out/site/fonts/"
# Tells GitHub Pages to serve the files as they are.
touch "$out/site/.nojekyll"
ls -l "$out" "$out/site" "$out/site/firmware"
