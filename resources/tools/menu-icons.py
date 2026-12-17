#!/usr/bin/env python3
"""Build resources/icons/MenuIcons.bin from Fluent UI System Icons.

The mapping in resources/icons/menu-icons.json pins the upstream commit and
names one Fluent regular icon for every menu command. This script downloads the
SVGs into a temporary cache, rasterizes the alpha mask of each icon at the
supported menu sizes, packbits-compresses the masks and writes the RCDATA file
embedded as IDR_MENUICONS. The generated file is checked in, so a normal build
needs neither Python nor ImageMagick.

Requirements: Python 3.8+, ImageMagick 7 (magick on PATH or MAGICK=...) and
network access to raw.githubusercontent.com.
"""

import argparse
import concurrent.futures
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import urllib.error
import urllib.parse
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MAPPING = os.path.join(ROOT, "resources", "icons", "menu-icons.json")
OUTPUT = os.path.join(ROOT, "resources", "icons", "MenuIcons.bin")
RESOURCE_HEADER = os.path.join(ROOT, "src", "resource.h")
RESOURCE_SCRIPT = os.path.join(ROOT, "src", "Notepad2.rc")
MAGIC = 0x494D504E  # "NPMI", little-endian
VERSION = 1
DENSITY = "384"  # 4x the 96 DPI base size, so resizing always downsamples


def parse_defines(path):
    values = {}
    pattern = re.compile(r"^\s*#define\s+([A-Za-z_]\w*)\s+(\d+)\b", re.MULTILINE)
    with open(path, "r", encoding="utf-8") as handle:
        for name, value in pattern.findall(handle.read()):
            values[name] = int(value)
    return values


def parse_menu_commands(path):
    pattern = re.compile(
        r'\bMENUITEM\s+"(?:[^"]|"")*"\s*,\s*([A-Za-z_]\w*)',
        re.DOTALL,
    )
    with open(path, "r", encoding="utf-8") as handle:
        return set(pattern.findall(handle.read()))


def icon_file_name(icon, size):
    slug = icon.lower().replace(" ", "_")
    return f"ic_fluent_{slug}_{size}_regular.svg"


def fetch_svg(cache_dir, source, icon, size):
    folder = os.path.join(cache_dir, icon)
    os.makedirs(folder, exist_ok=True)
    target = os.path.join(folder, f"{size}.svg")
    if os.path.isfile(target) and os.path.getsize(target) > 0:
        return target

    slug = icon.lower().replace(" ", "_")
    url = (
        f"{source['repository'].rstrip('/')}/raw/{source['commit']}/assets/"
        f"{urllib.parse.quote(icon)}/SVG/{icon_file_name(icon, size)}"
    )
    request = urllib.request.Request(url, headers={"User-Agent": "notepad2-mod-menu-icons"})
    try:
        with urllib.request.urlopen(request, timeout=30) as response:
            data = response.read()
    except urllib.error.HTTPError as error:
        if error.code == 404:
            return None
        raise
    if not data:
        raise RuntimeError(f"empty SVG for {icon} {size}")
    with open(target, "wb") as handle:
        handle.write(data)
    return target


def rasterize(magick, svg_path, size):
    command = [
        magick,
        "-background", "none",
        "-density", DENSITY,
        svg_path,
        "-filter", "Lanczos",
        "-resize", f"{size}x{size}!",
        "-alpha", "extract",
        "-depth", "8",
        "gray:-",
    ]
    result = subprocess.run(command, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    data = result.stdout
    if len(data) != size * size:
        raise RuntimeError(f"{svg_path}: expected {size * size} mask bytes, got {len(data)}")
    if max(data) == 0:
        raise RuntimeError(f"{svg_path}: rendered an empty mask")
    return data


def packbits(data):
    out = bytearray()
    literal = bytearray()

    def flush_literals():
        while literal:
            chunk = literal[:128]
            del literal[:128]
            out.append(len(chunk) - 1)
            out.extend(chunk)

    index = 0
    length = len(data)
    while index < length:
        run = 1
        while index + run < length and data[index + run] == data[index] and run < 128:
            run += 1
        if run >= 3:
            flush_literals()
            out.append((257 - run) & 0xFF)
            out.append(data[index])
            index += run
        else:
            literal.append(data[index])
            index += 1
            if len(literal) == 128:
                flush_literals()
    flush_literals()

    decoded = bytearray()
    pos = 0
    while pos < len(out):
        control = out[pos]
        pos += 1
        if control < 128:
            count = control + 1
            decoded.extend(out[pos:pos + count])
            pos += count
        elif control != 128:
            count = 257 - control
            decoded.extend([out[pos]] * count)
            pos += 1
    if bytes(decoded) != data:
        raise RuntimeError("packbits self-check failed")
    return bytes(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", default=None, help="SVG cache directory")
    args = parser.parse_args()

    with open(MAPPING, "r", encoding="utf-8") as handle:
        spec = json.load(handle)
    source = spec["source"]
    sizes = [int(size) for size in spec["sizes"]]
    if not sizes or any(size < 1 or size > 255 for size in sizes):
        raise SystemExit("invalid size table in menu-icons.json")

    defines = parse_defines(RESOURCE_HEADER)
    commands = {}
    for name, icon in spec["commands"].items():
        if name not in defines:
            raise SystemExit(f"{name} is not defined in src/resource.h")
        command_id = defines[name]
        if command_id > 0xFFFFFFFF:
            raise SystemExit(f"{name} does not fit a 32-bit command id")
        if command_id in commands:
            raise SystemExit(f"duplicate command id {command_id}")
        commands[command_id] = icon

    menu_commands = parse_menu_commands(RESOURCE_SCRIPT)
    missing = sorted(menu_commands - set(spec["commands"]))
    if missing:
        raise SystemExit("menu commands without an icon mapping: " + ", ".join(missing))

    icons = sorted(set(commands.values()))
    icon_index = {icon: index for index, icon in enumerate(icons)}
    cache_dir = args.cache or os.path.join(
        tempfile.gettempdir(), "notepad2-menu-icons", source["commit"]
    )

    magick = os.environ.get("MAGICK") or shutil.which("magick")
    if not magick:
        raise SystemExit("ImageMagick 7 (magick) was not found on PATH; set MAGICK")

    svgs = {}
    workers = max(1, min(8, os.cpu_count() or 4))
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        futures = {
            pool.submit(fetch_svg, cache_dir, source, icon, size): (icon, size)
            for icon in icons
            for size in sizes
        }
        for future in concurrent.futures.as_completed(futures):
            icon, size = futures[future]
            path = future.result()
            if path:
                svgs[(icon, size)] = path

    for icon in icons:
        if not any((icon, size) in svgs for size in sizes):
            raise SystemExit(f"no Fluent SVG found for {icon}")

    def build_one(icon, target_size):
        available = [size for size in sizes if (icon, size) in svgs]
        source_size = min(available, key=lambda size: (abs(size - target_size), -size))
        mask = rasterize(magick, svgs[(icon, source_size)], target_size)
        return icon, target_size, packbits(mask), len(mask)

    compressed = {}
    raw_total = 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=workers) as pool:
        futures = [
            pool.submit(build_one, icon, size)
            for icon in icons
            for size in sizes
        ]
        for future in concurrent.futures.as_completed(futures):
            icon, size, packed, raw_length = future.result()
            compressed[(icon, size)] = (packed, raw_length)
            raw_total += raw_length

    header_size = 16 + 2 * len(sizes)
    commands_offset = header_size
    entries_offset = commands_offset + 8 * len(commands)
    data_offset = entries_offset + 12 * len(icons) * len(sizes)

    output = bytearray()
    output.extend(struct.pack("<IHHII", MAGIC, VERSION, len(sizes), len(icons), len(commands)))
    for size in sizes:
        output.extend(struct.pack("<H", size))

    for command_id in sorted(commands):
        output.extend(struct.pack("<IHH", command_id, icon_index[commands[command_id]], 0))

    data = bytearray()
    for icon in icons:
        for size in sizes:
            packed, raw_length = compressed[(icon, size)]
            output.extend(struct.pack("<III", data_offset + len(data), len(packed), raw_length))
            data.extend(packed)
    output.extend(data)
    if len(output) != data_offset + len(data):
        raise RuntimeError("layout error")

    temp_output = OUTPUT + ".tmp"
    with open(temp_output, "wb") as handle:
        handle.write(output)
    os.replace(temp_output, OUTPUT)

    print(
        f"MenuIcons.bin: {len(commands)} commands, {len(icons)} icons, {len(sizes)} sizes, "
        f"{raw_total} mask bytes -> {len(data)} compressed bytes ({len(output)} total)"
    )


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        print(f"error: {error}", file=sys.stderr)
        sys.exit(1)
