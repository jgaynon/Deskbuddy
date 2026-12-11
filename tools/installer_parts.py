"""Puts one build's firmware into the browser installer, as separate pieces.

    python tools/installer_parts.py <env> <site dir> <display> <label> <version>

Writes <site dir>/firmware/<display>/*.bin and <site dir>/manifest-<display>.json.
tools/build_release.sh runs it after each build.

The pieces are written at their own addresses rather than as one merged image,
because the merged image also covers the settings area (NVS, 0x9000 to 0xDFFF)
with blank bytes. Separately, the installer leaves that area alone unless
"Erase device" is ticked, so reinstalling keeps the settings and WiFi.
"""
import json
import os
import shutil
import subprocess
import sys


def main(env, site, display, label, version):
    # PlatformIO knows where the bootloader, partition table and boot_app0 go.
    out = subprocess.run(
        [sys.executable, '-m', 'platformio', 'project', 'metadata', '-e', env, '--json-output'],
        check=True, capture_output=True, text=True).stdout
    meta = json.loads(out[out.index('{'):])[env]
    build = os.path.dirname(meta['prog_path'])
    images = [(int(i['offset'], 16), i['path']) for i in meta['extra']['flash_images']]

    # The merged image is those pieces followed by the app, so the app starts
    # where the merged image stops minus the app's size.
    app = os.path.join(build, 'firmware.bin')
    factory = os.path.join(build, 'firmware.factory.bin')
    app_offset = os.path.getsize(factory) - os.path.getsize(app)
    images.append((app_offset, app))

    # Check that the pieces really are the merged image, byte for byte, apart
    # from the blank gaps between them.
    merged = open(factory, 'rb').read()
    for offset, path in images:
        data = open(path, 'rb').read()
        if merged[offset:offset + len(data)] != data:
            sys.exit(f'{os.path.basename(path)} is not at {offset:#x} in the merged image')

    folder = os.path.join(site, 'firmware', display)
    os.makedirs(folder, exist_ok=True)
    parts = []
    for offset, path in sorted(images):
        name = os.path.basename(path)
        shutil.copyfile(path, os.path.join(folder, name))
        parts.append({'path': f'firmware/{display}/{name}', 'offset': offset})
        print(f'  {offset:#07x}  {name}')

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
