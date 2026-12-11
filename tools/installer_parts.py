"""Puts one build's firmware into the browser installer, as separate pieces.

    python tools/installer_parts.py <build dir> <site dir> <display> <label> <version>

Writes <site dir>/firmware/<display>/*.bin and <site dir>/manifest-<display>.json.
tools/build_release.sh runs it after each build.

The pieces are written at their own addresses rather than as one merged image,
because the merged image also covers the settings area (NVS, 0x9000 to 0xDFFF)
with blank bytes. Separately, the installer leaves that area alone unless
"Erase device" is ticked, so reinstalling keeps the settings and WiFi.

Everything comes from the build folder: the merged image (firmware.factory.bin)
says where each piece goes. This doesn't call PlatformIO, which can clear the
build folder when it runs again after a build.
"""
import json
import os
import struct
import sys

BOOTLOADER = 0x1000  # where the ESP32's ROM looks for the bootloader
PARTITIONS = 0x8000  # where the bootloader looks for the partition table


def partition_table(data):
    """Yields (type, subtype, offset, size, label) for each entry."""
    for i in range(0, len(data) - 31, 32):
        magic, ptype, subtype, offset, size, label = struct.unpack_from('<HBBII16s', data, i)
        if magic != 0x50AA:  # bytes AA 50: anything else ends the table
            return
        yield ptype, subtype, offset, size, label.rstrip(b'\0').decode()


def main(build, site, display, label, version):
    merged = open(os.path.join(build, 'firmware.factory.bin'), 'rb').read()
    bootloader = open(os.path.join(build, 'bootloader.bin'), 'rb').read()
    table = open(os.path.join(build, 'partitions.bin'), 'rb').read()
    app = open(os.path.join(build, 'firmware.bin'), 'rb').read()

    entries = list(partition_table(table))
    otadata = next(e for e in entries if e[0] == 1 and e[1] == 0x00)   # data, ota
    app0 = next(e for e in entries if e[0] == 0 and e[1] == 0x10)      # app, ota_0
    nvs = next(e for e in entries if e[0] == 1 and e[1] == 0x02)       # data, nvs

    pieces = [
        (BOOTLOADER, 'bootloader.bin', bootloader),
        (PARTITIONS, 'partitions.bin', table),
        # "Start from app0", which is where the app goes. A board updated over
        # WiFi may be running from app1 until this is rewritten.
        (otadata[2], 'boot_app0.bin', merged[otadata[2]:otadata[2] + otadata[3]]),
        (app0[2], 'firmware.bin', app),
    ]

    # Check the pieces against the merged image, and that none reaches into the
    # settings area.
    for offset, name, data in pieces:
        if merged[offset:offset + len(data)] != data:
            sys.exit(f'{name} is not at {offset:#x} in the merged image')
        if offset < nvs[2] + nvs[3] and offset + len(data) > nvs[2]:
            sys.exit(f'{name} would overwrite the settings at {nvs[2]:#x}')
    if len(merged) != app0[2] + len(app):
        sys.exit('the merged image does not end with the app')

    folder = os.path.join(site, 'firmware', display)
    os.makedirs(folder, exist_ok=True)
    parts = []
    for offset, name, data in pieces:
        with open(os.path.join(folder, name), 'wb') as f:
            f.write(data)
        parts.append({'path': f'firmware/{display}/{name}', 'offset': offset})
        print(f'  {offset:#07x}  {name}  ({len(data)} bytes)')

    manifest = {
        'name': f'Ghostlight for the {label} display',
        'version': version,
        'new_install_prompt_erase': True,
        'builds': [{'chipFamily': 'ESP32', 'parts': parts}],
    }
    with open(os.path.join(site, f'manifest-{display}.json'), 'w') as f:
        json.dump(manifest, f, indent=2)
        f.write('\n')


if __name__ == '__main__':
    if len(sys.argv) != 6:
        sys.exit(__doc__)
    main(*sys.argv[1:])
