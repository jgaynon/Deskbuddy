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
mkdir -p "$out/site/firmware"

for display in st7789 ili9341; do
    case $display in
        st7789) flags= ; label=ST7789 ;;
        ili9341) flags=-DGHOSTLIGHT_ILI9341 ; label=ILI9341 ;;
    esac
    echo "== Building for the $label display"
    PLATFORMIO_BUILD_FLAGS="$flags" $pio run -e lowmem

    cp "$build/firmware.factory.bin" "$out/ghostlight-$version-$display-full.bin"
    cp "$build/firmware.bin" "$out/ghostlight-$version-$display-update.bin"
    cp "$build/firmware.factory.bin" "$out/site/firmware/$display.bin"

    # The installer reads this to know what to write and where.
    cat > "$out/site/manifest-$display.json" <<EOF
{
  "name": "Ghostlight for the $label display",
  "version": "$version",
  "new_install_prompt_erase": true,
  "builds": [
    {
      "chipFamily": "ESP32",
      "parts": [{ "path": "firmware/$display.bin", "offset": 0 }]
    }
  ]
}
EOF
done

cp site/index.html "$out/site/"
mkdir -p "$out/site/fonts"
cp tools/fonts/*.ttf tools/fonts/OFL.txt "$out/site/fonts/"
# Tells GitHub Pages to serve the files as they are.
touch "$out/site/.nojekyll"
ls -l "$out" "$out/site" "$out/site/firmware"
