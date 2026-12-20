"""Inspect the finished F7 updater directly. Uses only the Python standard library."""
from argparse import ArgumentParser
from hashlib import md5, sha256
from io import BytesIO
from pathlib import Path
from struct import unpack_from
import re
import tarfile
import zlib


def require(condition, message):
    if not condition:
        raise ValueError(message)


def archive(stream):
    with tarfile.open(fileobj=stream, mode="r:*") as tar:
        files = {}
        for entry in tar:
            if entry.isdir():
                continue
            require(entry.isfile() and entry.name not in files, f"Unexpected entry {entry.name}")
            files[entry.name] = tar.extractfile(entry).read()
        return files


def package(path):
    with path.open("rb") as stream:
        contents = archive(stream)
    root, = {name.split("/")[0] for name in contents}
    parts = {name.split("/", 1)[1]: data for name, data in contents.items()}
    config = dict(line.split(": ", 1) for line in parts["update.fuf"].decode().splitlines()
                  if ": " in line and not line.startswith("#"))
    require(root == "f7-update-" + config["Info"] and config["Target"] == "7", "Wrong F7 target")
    return config, parts, archive(BytesIO(parts[config["Resources"]]))


def verify_firmware(config, parts):
    def little(key):
        return int.from_bytes(bytes.fromhex(config[key]), "little")

    for item in ("Loader", "Radio"):
        require(zlib.crc32(parts[config[item]]) == little(item + " CRC"), f"Bad {item} CRC")
    # Address from ST's v1.20.0 Release_Notes.html for the light BLE image on the 1 MiB part.
    radio_path = (Path(__file__).resolve().parents[2] / "lib/stm32wb_copro/firmware"
                  / "stm32wb5x_BLE_Stack_light_fw.bin")
    require(parts[config["Radio"]] == radio_path.read_bytes(), "Radio differs from pinned light BLE image")
    dfu = parts[config["Firmware"]]
    require(dfu[:6] == b"DfuSe\x01" and dfu[10:17] == b"\x01Target", "Unexpected DFU format")
    require(zlib.crc32(dfu) == 0xFFFFFFFF, "Bad DFU CRC")
    require(b"Flipper Renewed\0" in dfu, "Firmware origin missing or truncated")
    count, base, length = unpack_from("<III", dfu, 281)
    require(count == 1 and base == 0x08000000 and len(dfu) == length + 293 + 16, "Bad DFU range")
    radio = little("Radio address")
    require(radio == 0x080D7000 and 0 < length <= radio - base, "Check radio placement and image size")
    print(f"F7 firmware {length:,} bytes, {radio-base-length:,} bytes before radio. All CRCs pass.")


RENEWED_APPS = {
    "apps/Sub-GHz/subghz.fap": "Sub-GHz",
    "apps/Infrared/infrared.fap": "Infrared",
    "apps/USB/u2f.fap": "Flipkey",
    "apps/Tools/bad_kb.fap": "BadBT",
    "apps/assets/momentum_app.fap": "Renewed",
    "apps/assets/app_search.fap": "App Search",
}


def verify_app(name, data):
    require(data[:6] == b"\x7fELF\x01\x01", f"Bad ELF header in {name}")
    table, = unpack_from("<I", data, 32)
    stride, count, names_index = unpack_from("<HHH", data, 46)

    def section(i):
        return unpack_from("<10I", data, table + i * stride)

    _, _, _, _, start, length, *_ = section(names_index)
    names = data[start:start+length]
    if name in RENEWED_APPS:
        # A matching API version does not guarantee that every import is exported.
        root = Path(__file__).resolve().parents[2]
        table_path = root / "build/f7-firmware-C/assets/compiled/firmware_api_table.h"
        exports = set(re.findall(r"API_(?:METHOD|VARIABLE)\((\w+),", table_path.read_text()))
        symbols, = [section(i) for i in range(count) if section(i)[1] == 2]
        strings = section(symbols[6])
        pool = data[strings[4]:strings[4]+strings[5]]
        imports = set()
        for offset in range(symbols[4], symbols[4]+symbols[5], symbols[9]):
            index, _, _, _, _, target = unpack_from("<IIIBBH", data, offset)
            if not target and index:
                imports.add(pool[index:].split(b"\0", 1)[0].decode())
        require(imports and imports <= exports, f"Missing {name} imports {sorted(imports - exports)}")
        print(f"All {len(imports)} {RENEWED_APPS[name]} imports resolved.")
    for i in range(count):
        key, _, _, _, start, length, *_ = section(i)
        if names.startswith(b".fapmeta\0", key):
            magic, version, minor, major, hw, stack = unpack_from("<IIHHHH", data, start)
            require((magic, version, hw) == (0x52474448, 1, 7), f"Bad FAP metadata in {name}")
            require(stack % 4 == 0 and (stack or name.endswith(".fal")), f"Bad stack in {name}")
            if name in RENEWED_APPS:
                # V1 contains a 32-bit app version between the stack size and name.
                label = data[start+20:start+52].split(b"\0", 1)[0].decode()
                require(label == RENEWED_APPS[name], f"Unexpected app name {label} in {name}")
            return major, minor
    raise ValueError(f"No app metadata in {name}")


def verify_resources(files, firstboot):
    inventory = {}
    for line in files["Manifest"].decode().splitlines():
        if line.startswith("F:"):
            _, digest, length, name = line.split(":", 3)
            require(name not in inventory, f"Duplicate record {name}")
            inventory[name] = digest, int(length)
    # The updater adds firstboot after the SD manifest is generated.
    extra = {"Manifest"}
    if "dolphin/firstboot.bin" not in inventory and "dolphin/firstboot.bin" in files:
        require(firstboot and files["dolphin/firstboot.bin"] == firstboot, "Different firstboot images")
        extra.add("dolphin/firstboot.bin")
    require(inventory.keys() == files.keys() - extra, "Resource list mismatch")
    for name, (digest, length) in inventory.items():
        require(len(files[name]) == length and md5(files[name]).hexdigest() == digest,
                f"Damaged resource {name}")
    apps = {name for name in inventory if name.endswith((".fap", ".fal"))}
    apis = {verify_app(name, files[name]) for name in apps}
    require(len(apis) == 1, f"Inconsistent app API versions {apis}")
    major, minor = apis.pop()
    count = sum(name.endswith(".fap") for name in apps)
    print(f"{len(inventory)} resource digests pass. {count} apps and {len(apps)-count} plugins, API {major}.{minor}.")
    required = {"apps/GPIO/ESP/esp_backup.fap", "apps/GPIO/ESP/esp_flasher.fap",
                "dolphin/Levelup_128x64/meta.txt"}
    required.update(RENEWED_APPS)
    required.update({"u2f/assets/cert.der", "u2f/assets/cert_key.u2f", "infrared/assets/tv.ir",
                     "apps_data/subghz/plugins/subghz_frequency_analyzer.fal"})
    require(firstboot and firstboot[:8] == b"hdgr\x01\x80\x40\x07", "Expected seven 128x64 intro frames")
    require(any(p.startswith("asset_packs/Renewed/Anims/Renewed_") for p in files), "No Renewed pack")
    require(not any(p.startswith("asset_packs/Momentum/") for p in files), "Stale Momentum pack")
    required.update(f"dolphin/Levelup_128x64/frame_{i}.bm" for i in range(11))
    require(required <= files.keys(), f"Missing required resources {required - files.keys()}")
    return apps


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("file", type=Path)
    parser.add_argument("--baseline", type=Path, help="Earlier F7 updater for path comparison")
    args = parser.parse_args()
    config, parts, files = package(args.file)
    print(config["Info"])
    verify_firmware(config, parts)
    apps = verify_resources(files, parts.get("firstboot.bin"))
    ir_prefix = "infrared/repo/"
    bundled = {name for name in files if name.startswith(ir_prefix)}
    if config["Info"].endswith("-ir"):
        library = Path(__file__).resolve().parents[2] / "applications/main/infrared/library"
        expected = {ir_prefix + path.relative_to(library).as_posix(): path
                    for path in library.rglob("*.ir")}
        require(expected and bundled == expected.keys(), "IR package remote paths mismatch")
        for name, path in expected.items():
            require(files[name] == path.read_bytes(), f"Different remote in package: {name}")
        print(f"All {len(bundled)} bundled IR remotes match the source.")
    else:
        require(not bundled, "Standard package contains the optional IR library")
    if args.baseline:
        earlier, _, baseline = package(args.baseline)
        older = {p for p in baseline if p.endswith((".fap", ".fal"))}
        require(older <= apps, f"Removed apps or plugins {sorted(older - apps)}")
        print(f"Retained all {len(older)} app and plugin paths from {earlier['Info']}.")
    print(f"SHA-256 {sha256(args.file.read_bytes()).hexdigest()}")


if __name__ == "__main__":
    main()
